#include "toolbox_tokenizer.h"
#include "common.h"
#include "tbl.h"
#include "utf8.h"
#include <string.h>



// it is assumed that the string is validated and does not contain invalid spaces
#define SKIP_SPACES()                                                               \
                                                                                    \
  if (*cstring == 0x20) {                                                           \
    const char* cstring0 = cstring;                                                 \
    while (*cstring == 0x20) cstring++;                                             \
                                                                                    \
    int count = (int) (cstring - cstring0);                                         \
    n_bytes += count;                                                               \
    n_bytes_no_mark += count;                                                       \
    n_codepoints += count;                                                          \
    width += count;                                                                 \
  }                                                                                     

#define SCAN_TOKEN()                                                                \
                                                                                    \
  while (*cstring != 0x20 && *cstring != 0x00) {                                    \
    utf8_info_t next_char = utf8_scan(cstring);                                     \
                                                                                    \
    n_bytes += next_char.n_bytes;                                                   \
    n_bytes_no_mark += (next_char.width == 0) ? 0 : next_char.n_bytes;              \
    n_codepoints += 1;                                                              \
    width += next_char.width;                                                       \
                                                                                    \
    cstring += next_char.n_bytes;                                                   \
  }                                                                                     


void tokenize_line(const char* cstring, int stride, int* start, int* end, str_t* string) {
  // location counters
  int n_bytes         = 0;
  int n_bytes_no_mark = 0;
  int n_codepoints    = 0;
  int width           = 0;

  // scan the initial tag
  SKIP_SPACES();
  SCAN_TOKEN();

  // save the tag end
  int tag_end_bytes         = n_bytes;
  int tag_end_bytes_no_mark = n_bytes_no_mark;  
  int tag_end_codepoints    = n_codepoints;  
  int tag_end_width         = width;  

  // scan the tokens
  SKIP_SPACES();
  while (*cstring != 0x00) {
    const char* token_start = cstring;

    // save the token start
    start[stride*TOK_BYTES_SKIP_MARK_FROM_FIRST] = n_bytes_no_mark - tag_end_bytes_no_mark;
    start[stride*TOK_BYTES_WITH_MARK_FROM_FIRST] = n_bytes - tag_end_bytes;
    start[stride*TOK_CODEPOINT_COUNT_FROM_FIRST] = n_codepoints - tag_end_codepoints;
    start[stride*TOK_CHAR_FONT_WIDTH_FROM_FIRST] = width - tag_end_width;    
    start[stride*TOK_BYTES_SKIP_MARK_FROM_START] = n_bytes_no_mark;
    start[stride*TOK_BYTES_WITH_MARK_FROM_START] = n_bytes;
    start[stride*TOK_CODEPOINT_COUNT_FROM_START] = n_codepoints;
    start[stride*TOK_CHAR_FONT_WIDTH_FROM_START] = width;

    // scan the token
    SCAN_TOKEN();

    // save the token end
    end[stride*TOK_BYTES_SKIP_MARK_FROM_START] = n_bytes_no_mark;
    end[stride*TOK_BYTES_WITH_MARK_FROM_START] = n_bytes;
    end[stride*TOK_CODEPOINT_COUNT_FROM_START] = n_codepoints;
    end[stride*TOK_CHAR_FONT_WIDTH_FROM_START] = width;
    end[stride*TOK_BYTES_SKIP_MARK_FROM_FIRST] = n_bytes_no_mark - tag_end_bytes_no_mark;
    end[stride*TOK_BYTES_WITH_MARK_FROM_FIRST] = n_bytes - tag_end_bytes;
    end[stride*TOK_CODEPOINT_COUNT_FROM_FIRST] = n_codepoints - tag_end_codepoints;
    end[stride*TOK_CHAR_FONT_WIDTH_FROM_FIRST] = width - tag_end_width;

    // save the token string
    *(string++) = (str_t) { .ptr = token_start, .len = cstring - token_start };

    // advance the token
    start++;
    end++;
    SKIP_SPACES();
  }
}

#undef SKIP_SPACES
#undef SCAN_TOKEN


#define SKIP_SPACES()                                                                   \
  while (*cstring != 0x00 && utf8_is_whitespace(next_char)) {                           \
    cstring += next_char.n_bytes;                                                       \
    next_char = utf8_scan(cstring);                                                     \
  }                                                                                     


#define SCAN_TOKEN()                                                                    \
  while (*cstring != 0x00 && !utf8_is_whitespace(next_char)) {                          \
    cstring += next_char.n_bytes;                                                       \
    next_char = utf8_scan(cstring);                                                     \
  }                                                                                     

str_t extract_line_payload(const char* cstring) {
  utf8_info_t next_char = utf8_scan(cstring);

  // skip the tag
  SKIP_SPACES();
  if (*cstring == '\\') { 
    SCAN_TOKEN();
    SKIP_SPACES();
  }

  // scan the payload
  const char* start = cstring;
  const char* end   = cstring;

  while (*cstring != 0x00) {
    SCAN_TOKEN();
    end = cstring;

    SKIP_SPACES();
  }

  return (str_t) { .len = end - start, .ptr = start };
}



// Standaline tokenizer for testing and diagnostic
static int count_tokens(const char* cstring) {
  // skip the tag
  while (*cstring == 0x20) cstring++;
  while (*cstring != 0x00 && *cstring != 0x20) cstring++;
  while (*cstring == 0x20) cstring++;

  int n_tokens = 0;
  while (*cstring != 0x00) {
    while (*cstring != 0x00 && *cstring != 0x20) cstring++;
    n_tokens++;
    while (*cstring == 0x20) cstring++;
  }

  return n_tokens;
}

static SEXP get_strategy_strings(void) {
  static SEXP strings = NULL;

  if (strings == NULL) {
    // allocate singleton character vector
    strings = PROTECT(Rf_allocVector(STRSXP, N_TOKENIZER_STRATEGIES));
    R_PreserveObject(strings);
    UNPROTECT(1);

    // add the strings
    SET_STRING_ELT(strings, TOK_BYTES_SKIP_MARK_FROM_START, Rf_mkChar("bytes_skip_mark_start"));
    SET_STRING_ELT(strings, TOK_BYTES_WITH_MARK_FROM_START, Rf_mkChar("bytes_start"));
    SET_STRING_ELT(strings, TOK_CODEPOINT_COUNT_FROM_START, Rf_mkChar("chars_start"));
    SET_STRING_ELT(strings, TOK_CHAR_FONT_WIDTH_FROM_START, Rf_mkChar("width_start"));
    SET_STRING_ELT(strings, TOK_BYTES_SKIP_MARK_FROM_FIRST, Rf_mkChar("bytes_skip_mark_first"));
    SET_STRING_ELT(strings, TOK_BYTES_WITH_MARK_FROM_FIRST, Rf_mkChar("bytes_first"));
    SET_STRING_ELT(strings, TOK_CODEPOINT_COUNT_FROM_FIRST, Rf_mkChar("chars_first"));
    SET_STRING_ELT(strings, TOK_CHAR_FONT_WIDTH_FROM_FIRST, Rf_mkChar("width_first"));
  } 

  return strings;
}

SEXP alloc_token_span_vector(int n_tokens, int* span_data) {
  SEXP out = PROTECT(Rf_allocMatrix(INTSXP, n_tokens, N_TOKENIZER_STRATEGIES));
  SEXP dimnames = Rf_allocVector(VECSXP, 2);
  Rf_setAttrib(out, R_DimNamesSymbol, dimnames);
  SET_VECTOR_ELT(dimnames, 1, get_strategy_strings());

  // copy the span data, if provided
  if (span_data != NULL) {
    memcpy(INTEGER(out), span_data, sizeof(int)*n_tokens*N_TOKENIZER_STRATEGIES);
  }

  UNPROTECT(1);
  return out;
}


R_FFI SEXP ffi_tokenize_toolbox_lines(SEXP lines) {
  // count the tokens
  int  n_lines = LENGTH(lines);
  int* n_tokens_per_line = R_ALLOC(int, n_lines);
  int  n_tokens = 0;

  for (int i = 0; i < n_lines; i++) {
    int n = count_tokens(CHAR(STRING_ELT(lines, i)));
    n_tokens_per_line[i] = n;
    n_tokens += n;
  }

  // allocate the output
  SEXP out = PROTECT(tbl_make_with_cols(n_tokens, 
    "token", STRSXP,
    "start", NILSXP,
    "end",  NILSXP,
    NULL
  ));

  set_named_elt(out, "start", alloc_token_span_vector(n_tokens, NULL));
  set_named_elt(out, "end", alloc_token_span_vector(n_tokens, NULL));

  // storage for tokenization
  str_t* strings = R_ALLOC(str_t, n_tokens);
  int*   starts  = INTEGER(get_named_elt(out, "start"));
  int*   ends    = INTEGER(get_named_elt(out, "end"));

  for (int i = 0; i != n_lines; i++) {
    tokenize_line(CHAR(STRING_ELT(lines, i)), n_tokens, starts, ends, strings);

    starts += n_tokens_per_line[i];
    ends += n_tokens_per_line[i];
    strings += n_tokens_per_line[i];
  }

  strings -= n_tokens;

  // copy the strings
  SEXP token_strings = get_named_elt(out, "token");
  for (int i = 0; i < n_tokens; i++) {
    SET_STRING_ELT(token_strings,  i, str_into_charsxp(strings[i]));
  }

  UNPROTECT(1);
  return out;
}


