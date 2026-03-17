#include "toolbox.h"
#include "common.h"
#include "hashtable.h"
#include "arena.h"
#include "str.h"
#include "tbl.h"
#include "utf8.h"

typedef struct {
  str_t tag;
  str_t payload;
  int   n_tokens;
  bool  has_invalid_unicode: 1;
  bool  has_invalid_spacing: 1;
} toolbox_line_info_t;



#define SKIP_SPACES()                                                                   \
  while (*cstring != 0x00 && utf8_is_whitespace(next_char)) {                           \
    has_invalid_spacing |= (next_char.codepoint != 0x20);                               \
                                                                                        \
    cstring += next_char.n_bytes;                                                       \
    next_char = utf8_scan(cstring);                                                     \
  }


#define SCAN_TOKEN()                                                                    \
  while (*cstring != 0x00 && !utf8_is_whitespace(next_char)) {                          \
    has_invalid_unicode |= (next_char.codepoint < 0 || utf8_is_control(next_char));     \
                                                                                        \
    cstring += next_char.n_bytes;                                                       \
    next_char = utf8_scan(cstring);                                                     \
  }



toolbox_line_info_t scan_toolbox_line(const char* cstring) {
  utf8_info_t next_char = utf8_scan(cstring);

  bool has_invalid_unicode = false;
  bool has_invalid_spacing = false;


  // skip initial whitespaces
  SKIP_SPACES();

  // scan the line tag
  str_t tag = { .ptr = NULL, .len = 0 };
  if (*cstring == '\\') {
    tag.ptr = cstring + 1;
    SCAN_TOKEN();
    tag.len = cstring - tag.ptr;

    SKIP_SPACES();
  }

  // scan the payload and count the tokens
  int n_tokens = 0;

  str_t payload = { .ptr = cstring, .len = 0 };
  while (*cstring != 0x00) {
    // token
    SCAN_TOKEN();
    n_tokens++;
    payload.len = cstring - payload.ptr;

    SKIP_SPACES();
  }

  // Rprintf("%d tokens, %d bad chars\n", n_tokens, n_invalid_chars);
  // Rprintf("tag = '%.*s', payload = '%.*s'\n", tag.len, tag.ptr, payload.len, payload.ptr);

  // return the scanner data
  return (toolbox_line_info_t) {
    .tag = tag,
    .payload = payload,
    .n_tokens = n_tokens,
    .has_invalid_unicode = has_invalid_unicode,
    .has_invalid_spacing = has_invalid_spacing
  };
}


// R does not offer a stable resize API for vectors, so we first
// collect the information in a temporary buffer and then copy it
// to the appropriately sized tibble
typedef struct {
  int*  line;
  int*  type;
  int*  record_id;
  int*  tag;
  int*  n_tokens;
  int*  flags;
  SEXP* text;
} toolbox_lines_t;


static toolbox_lines_t alloc_toolbox_lines(size_t size) {
  return(toolbox_lines_t) {
    .line          = R_ALLOC(int, size),
    .type          = R_ALLOC(int, size),
    .record_id     = R_ALLOC(int, size),
    .tag           = R_ALLOC(int, size),
    .n_tokens      = R_ALLOC(int, size),
    .flags         = R_ALLOC(int, size),
    .text          = R_ALLOC(SEXP, size)
  };
}


static SEXP toolbox_lines_into_tbl(toolbox_lines_t lines, size_t size) {
  SEXP tbl = PROTECT(tbl_make_with_cols(size,
    "line"          , INTSXP,
    "type"          , INTSXP,
    "record_id"     , INTSXP,
    "tag"           , INTSXP,
    "n_tokens"      , INTSXP,
    "flags"         , INTSXP,
    "text"          , STRSXP,
    NULL
  ));

  // copy the data (we assume that size >= size used to allocate the structure)
  memcpy(INTEGER(get_named_elt(tbl, "line"))          , lines.line          , sizeof(int)*size);
  memcpy(INTEGER(get_named_elt(tbl, "type"))          , lines.type          , sizeof(int)*size);
  memcpy(INTEGER(get_named_elt(tbl, "record_id"))     , lines.record_id     , sizeof(int)*size);
  memcpy(INTEGER(get_named_elt(tbl, "tag"))           , lines.tag           , sizeof(int)*size);
  memcpy(INTEGER(get_named_elt(tbl, "n_tokens"))      , lines.n_tokens      , sizeof(int)*size);
  memcpy(INTEGER(get_named_elt(tbl, "flags"))         , lines.flags         , sizeof(int)*size);

  // copy the text
  SEXP text = get_named_elt(tbl, "text");
  for (size_t i = 0; i < size; i++) {
    SET_STRING_ELT(text, i, lines.text[i]);
  }

  UNPROTECT(1);
  return tbl;
}


// Implementation for scan_toolbox_lines()
//
// Taking a vector of toolbox-tagged text lines as input, produce a table that validates
// the lines and extracts the tags
R_FFI SEXP ffi_scan_toolbox_lines(SEXP text, SEXP record_tag) {
  // the line tag table
  hashtable_t* tags = hashtable_new();

  // add the record marker as first tag (if not provided, we will guess it)
  if (record_tag != R_NilValue) hashtable_set(tags, str_from_charsxp(STRING_ELT(record_tag, 0)), 1);

  // allocate the output tibble
  const size_t n_lines = XLENGTH(text);
  assert(n_lines < INT_MAX);

  toolbox_lines_t lines = alloc_toolbox_lines(n_lines);

  // next line entry counter, empty lines are skipped
  int next_idx = 0;
  int record_id = -1; // preamble

  for (int line = 0; line < n_lines; line++) {
    SEXP line_text = STRING_ELT(text, line);
    const char* cstring = CHAR(line_text);
    toolbox_line_info_t line_info = scan_toolbox_line(cstring);

    // skip empty lines
    if (line_info.tag.ptr == NULL && line_info.n_tokens == 0) continue;

    // detect line type
    int type = (line_info.tag.ptr == NULL) ? LINE_UNTAGGED : (*line_info.tag.ptr == '_' ? LINE_SYSTEM : LINE_TAGGED);
    int tag;

    if (type == 0) {
      // get tag
      tag = hashtable_get_or_set(tags, line_info.tag, tags->count + 1);

      // record marker has tag 1, always (this also works for automatic record marker detection as first tag)
      if (tag == 1) record_id++;
    } else {
      tag = NA_INTEGER;
    }

    // validate the string
    int flags = 0;
    flags |= line_info.has_invalid_unicode ? TEXT_CONTAINS_INVALID_UNICODE : 0;
    flags |= line_info.has_invalid_spacing ? TEXT_CONTAINS_INVALID_SPACING : 0;

    // save the line information
    lines.line          [next_idx] = line + 1;
    lines.type          [next_idx] = type;
    lines.record_id     [next_idx] = record_id;
    lines.tag           [next_idx] = tag;
    lines.n_tokens      [next_idx] = line_info.n_tokens;
    lines.flags         [next_idx] = flags;
    lines.text          [next_idx] = line_text;

    next_idx++;
  }

  // make the correctly sized tibble
  SEXP tbl = PROTECT(toolbox_lines_into_tbl(lines, next_idx));

  // make $tag into a factor
  SEXP tag_levels = PROTECT(Rf_allocVector(STRSXP, tags->count));
  for (int i = 0; i < tags->count; i++) {
    SET_STRING_ELT(tag_levels, tags->values[i] - 1, str_into_charsxp(tags->keys[i]));
  }

  Rf_setAttrib(get_named_elt(tbl, "tag"), R_LevelsSymbol, tag_levels);
  Rf_setAttrib(get_named_elt(tbl, "tag"), R_ClassSymbol, Rf_mkString("factor"));

  // return the table
  UNPROTECT(2);

  return tbl;
}
