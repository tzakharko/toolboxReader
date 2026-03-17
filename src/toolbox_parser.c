
#include "interlinear_layout.h"
#include "toolbox.h"
#include "common.h"
#include "hashtable.h"
#include "arena.h"
#include "str.h"
#include "tbl.h"
#include "utf8.h"
#include "align_interlinear_text.h"
#include <stdint.h>
#include "toolbox_tokenizer.h"
#include "write_aligned_text.h"


// ██╗     ██╗███╗   ██╗███████    ██╗███╗   ██╗██████╗ ██╗   ██╗████████╗
// ██║     ██║████╗  ██║██╔════    ██║████╗  ██║██╔══██╗██║   ██║╚══██╔══╝
// ██║     ██║██╔██╗ ██║█████╗     ██║██╔██╗ ██║██████╔╝██║   ██║   ██║
// ██║     ██║██║╚██╗██║██╔══╝     ██║██║╚██╗██║██╔═══╝ ██║   ██║   ██║
// ███████╗██║██║ ╚████║███████    ██║██║ ╚████║██║     ╚██████╔╝   ██║
// ╚══════╝╚═╝╚═╝  ╚═══╝╚══════    ╚═╝╚═╝  ╚═══╝╚═╝      ╚═════╝    ╚═╝
//
// Pre-parsed Toolbox tagged lines
//
typedef struct {
  // number of lines
  size_t     count;
  // line text (STRSXP vector)
  SEXP       text;
  // actual line number
  const int* line;
  // line validation status
  const int* flags;
  // line tag (a tier id or an invalid tag marker)
  const int* tier_id;
  // record identifier
  const int* record_id;
  // number of tokens per line (this must be 0 to suppress tokenization!)
  const int* n_tokens;
} toolbox_lines_t;

static toolbox_lines_t init_toolbox_lines(SEXP lines_tbl) {
  return  (toolbox_lines_t) {
     .count      = LENGTH(VECTOR_ELT(lines_tbl, 0)),
     .text       = get_named_elt(lines_tbl, "text"),
     .line       = INTEGER(get_named_elt(lines_tbl, "line")),
     .flags      = INTEGER(get_named_elt(lines_tbl, "flags")),
     .tier_id    = INTEGER(get_named_elt(lines_tbl, "tier_id")),
     .record_id  = INTEGER(get_named_elt(lines_tbl, "record_id")),
     .n_tokens   = INTEGER(get_named_elt(lines_tbl, "n_tokens"))
  };
}

// ██████╗ ███████╗ ██████╗ ██████╗ ██████╗ ██████╗
// ██╔══██╗██╔════╝██╔════╝██╔═══██╗██╔══██╗██╔══██╗
// ██████╔╝█████╗  ██║     ██║   ██║██████╔╝██║  ██║
// ██╔══██╗██╔══╝  ██║     ██║   ██║██╔══██╗██║  ██║
// ██║  ██║███████╗╚██████╗╚██████╔╝██║  ██║██████╔╝
// ╚═╝  ╚═╝╚══════╝ ╚═════╝ ╚═════╝ ╚═╝  ╚═╝╚═════╝
//
// ███████╗ ██████╗ █████╗ ███╗   ██╗███╗   ██╗███████╗██████╗
// ██╔════╝██╔════╝██╔══██╗████╗  ██║████╗  ██║██╔════╝██╔══██╗
// ███████╗██║     ███████║██╔██╗ ██║██╔██╗ ██║█████╗  ██████╔╝
// ╚════██║██║     ██╔══██║██║╚██╗██║██║╚██╗██║██╔══╝  ██╔══██╗
// ███████║╚██████╗██║  ██║██║ ╚████║██║ ╚████║███████╗██║  ██║
// ╚══════╝ ╚═════╝╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝  ╚═══╝╚══════╝╚═╝  ╚═╝
//
// Toolbox record detection and pre-scanning
typedef struct {
  // record label
  str_t label;
  // record line extent
  int begin_idx;
  int end_idx;
  // number of gloss tokens in the record
  int n_gloss_tokens;
  // true if the record contains invalid UTF-8 sequences or non-standard spacing
  bool invalid_chars;
  // true if the record contains an invalid tier sequence
  bool invalid_tiers;
} record_info_t;


// Scan a toolbox record
static record_info_t scan_next_record(interlinear_layout_t* layout, toolbox_lines_t* lines, int begin_idx) {
  int  record_id = lines->record_id[begin_idx];

  int  n_gloss_tokens = 0;
  bool invalid_chars  = lines->flags[begin_idx] != 0;
  bool invalid_tiers  = false;

  // valid toolbox records must have the following structure
  //
  //  preamble (top level)
  //  interlinear text (gloss)
  //  postamble (top level)
  //
  // the following state tracks the number of interlinear text blocks
  // the record structure is invalid if there is more than one such block
  int prev_level = 0;
  int n_interlinear_blocks = 0;

  // scan all record lines
  int idx = begin_idx + 1;
  for ( ; idx < lines->count && lines->record_id[idx] == record_id; idx++) {
    // check for invalid characters
    invalid_chars = invalid_chars || (lines->flags[idx] != 0);

    // check the tier
    int tier_id = lines->tier_id[idx];
    assert(tier_id >= -2 && tier_id < layout->n_tiers);

    // untagged (-1) or system (-2) line
    // note: untagged lines are valid in top-level chunks
    if (tier_id < 0) {
      invalid_tiers = invalid_tiers || (tier_id == -2) || (prev_level != 0);
      continue;
    }

    // tokenization is only done for lines containing interlinear text
    int level = layout->tiers[tier_id].level;
    n_gloss_tokens += (level != 0) ? lines->n_tokens[idx] : 0;

    // update the number of interlinear text blocks
    n_interlinear_blocks += ((level != 0) && (prev_level == 0)) ? 1 : 0;
    prev_level = level;
  }

  // Rprintf("invalid_lines = %d, n_gloss_blocks = %d\n", invalid_lines, n_interlinear_blocks);

  // at most one gloss block is allowed
  invalid_tiers = invalid_tiers || (n_interlinear_blocks > 1);

  return (record_info_t) {
    .label           = extract_line_payload(CHAR(STRING_ELT(lines->text, begin_idx))),
    .begin_idx       = begin_idx,
    .end_idx         = idx,
    .n_gloss_tokens  = n_gloss_tokens,
    .invalid_chars   = invalid_chars,
    .invalid_tiers   = invalid_tiers
  };
}


//  ██████╗ ██╗      ██████╗ ███████╗███████╗    ████████╗ ██████╗ ██╗  ██╗███████╗███╗   ██╗███████╗
// ██╔════╝ ██║     ██╔═══██╗██╔════╝██╔════╝    ╚══██╔══╝██╔═══██╗██║ ██╔╝██╔════╝████╗  ██║██╔════╝
// ██║  ███╗██║     ██║   ██║███████╗███████╗       ██║   ██║   ██║█████╔╝ █████╗  ██╔██╗ ██║███████╗
// ██║   ██║██║     ██║   ██║╚════██║╚════██║       ██║   ██║   ██║██╔═██╗ ██╔══╝  ██║╚██╗██║╚════██║
// ╚██████╔╝███████╗╚██████╔╝███████║███████║       ██║   ╚██████╔╝██║  ██╗███████╗██║ ╚████║███████║
//  ╚═════╝ ╚══════╝ ╚═════╝ ╚══════╝╚══════╝       ╚═╝    ╚═════╝ ╚═╝  ╚═╝╚══════╝╚═╝  ╚═══╝╚══════╝
//
// Interlinear gloss tokens
typedef struct {
  int*   start;    // n_tokens*N_TOKENIZER_STRATEGIES
  int*   end;      // n_tokens*N_TOKENIZER_STRATEGIES
  int*   tier_id;
  str_t* string;
  int    n_tokens;
} gloss_tokens_t;


static gloss_tokens_t tokenize_record(interlinear_layout_t* layout, toolbox_lines_t* lines, record_info_t* record) {
  // guard agains unglossed records
  if (record->n_gloss_tokens == 0) {
    return (gloss_tokens_t) { 0 };
  }

  // allocate the structure
  gloss_tokens_t data = {
    .n_tokens = record->n_gloss_tokens,
    .start    = arena_alloc(sizeof(int)*record->n_gloss_tokens*N_TOKENIZER_STRATEGIES),
    .end      = arena_alloc(sizeof(int)*record->n_gloss_tokens*N_TOKENIZER_STRATEGIES),
    .tier_id  = arena_alloc(sizeof(int)*record->n_gloss_tokens),
    .string   = arena_alloc(sizeof(str_t)*record->n_gloss_tokens)
  };

  // pointers to token data for the next lines
  int* next_start    = data.start;
  int* next_end      = data.end;
  int* next_tier_id  = data.tier_id;
  str_t* next_string = data.string;

  // tokenize all relevant lines
  for (int idx = record->begin_idx + 1; idx < record->end_idx; idx++) {
    // skip lines that cannot be tokenized
    int tier_id = lines->tier_id[idx];
    if (tier_id < 0 || layout->tiers[tier_id].level == 0) continue;

    // invalid spacing immediately stops tokenization!
    if (lines->flags[idx] & TEXT_CONTAINS_INVALID_SPACING) {
      return (gloss_tokens_t) { 0 };
    }

    int n_tokens = lines->n_tokens[idx];

    // tokenize the line
    tokenize_line(
      CHAR(STRING_ELT(lines->text, idx)),
      // stride is the total number of tokens
      record->n_gloss_tokens,
      // offset data pointers
      next_start,
      next_end,
      next_string
    );

    // update the token data pointers
    next_start += n_tokens;
    next_end += n_tokens;
    next_string += n_tokens;

    // write the tier ids
    for (; n_tokens > 0; n_tokens--) *(next_tier_id++) = tier_id;
  }

  return data;
}

//  ██████╗██╗  ██╗██╗   ██╗███╗   ██╗██╗  ██╗███████╗
// ██╔════╝██║  ██║██║   ██║████╗  ██║██║ ██╔╝██╔════╝
// ██║     ███████║██║   ██║██╔██╗ ██║█████╔╝ ███████╗
// ██║     ██╔══██║██║   ██║██║╚██╗██║██╔═██╗ ╚════██║
// ╚██████╗██║  ██║╚██████╔╝██║ ╚████║██║  ██╗███████║
//  ╚═════╝╚═╝  ╚═╝ ╚═════╝ ╚═╝  ╚═══╝╚═╝  ╚═╝╚══════╝
//
// A chunk is a sequence of lines within a Toolbox record that contains either
// top-level annotations or interlinear text. There can be multiple interlinear
// text chunks for multiline glosses.

typedef struct {
  // begin and end of the chunk (indices into toolbox_lines_t)
  int begin_idx;
  int end_idx;
  // top annotation level (0 for top-level chunk, >0 for interlinear text chunks)
  int top_level;
  // number of tokens in the chunk (only relevant for interlinear text chunks)
  int n_tokens;
  // true if chunk structure is invalid, false otherwise
  bool invalid_tiers;
  // true if chunk contains non-standard spaces, false otherwise
  bool invalid_spacing;
  // true if there are tiers missing in chunk
  bool incomplete_tiers;
  // true if there are levels missing in chunk
  bool incomplete_levels;
} chunk_t;

static chunk_t scan_top_level_chunk(
  interlinear_layout_t* layout,
  toolbox_lines_t*      lines,
  int                   begin_idx,
  int                   end_idx
) {
  int idx = begin_idx + 1;

  for ( ; idx < end_idx; idx++) {
    // check that next line is still part of the chunk
    // break on non-top-level tiers
    // untagged lines are ok, they are treated as text continuations
    int tier_id = lines->tier_id[idx];
    if (tier_id == -2 || (tier_id >= 0 && layout->tiers[tier_id].level != 0)) break;
  }

  return (chunk_t) {
    .begin_idx = begin_idx,
    .end_idx = idx,
    .top_level = 0,
    .n_tokens = 0
  };
}

static chunk_t scan_interlinear_text_chunk(
  interlinear_layout_t* layout,
  toolbox_lines_t* lines,
  int begin_idx,
  int end_idx
) {
  int top_tier_id = lines->tier_id[begin_idx];
  int top_level = layout->tiers[top_tier_id].level;

  // transitive masks of levels and tiers belonging to the top level
  interlinear_layout_mask_t transitive_level_mask  = layout->levels[top_level].transitive_level_mask;
  interlinear_layout_mask_t transitive_tier_mask  = layout->levels[top_level].transitive_tier_mask;

  // track tiers and levels contained in this chunk
  interlinear_layout_mask_t tier_mask  = LAYOUT_MASK_BIT(top_tier_id);
  interlinear_layout_mask_t level_mask = LAYOUT_MASK_BIT(top_level);

  // mask tracking non-empty tiers
  interlinear_layout_mask_t non_empty_tier_mask = (lines->n_tokens[begin_idx] != 0) ? tier_mask : 0;

  // valid gloss chunk must start with a top gloss level
  bool invalid_tiers = (layout->levels[top_level].parent != 0);

  // check for valid spacing
  bool invalid_spacing = (lines->flags[begin_idx] & TEXT_CONTAINS_INVALID_SPACING);

  // used to check that the order of levels is correct
  int prev_level = top_level;

  // iterate chunk lines while performing validation
  int n_tokens = lines->n_tokens[begin_idx];
  int idx = begin_idx + 1;
  for (; idx < end_idx; idx++) {

    int tier_id = lines->tier_id[idx];
    if (tier_id < 0) break;


    // the chunk ends if the initial tier is repeated
    // or annotation outside of the hierarchy is encountered
    int level = layout->tiers[tier_id].level;
    if (tier_id == top_tier_id || !LAYOUT_MASK_CHECK(transitive_level_mask, level)) break;

    // check that the level sequence is valid
    if (level != prev_level) {
      // the level sequence must follow the hierarchy
      // note: reusing prev_level here is safe since we overwrite it anyway
      while (layout->levels[level].parent != prev_level && prev_level != 0) {
        prev_level = layout->levels[prev_level].parent;
      }
      invalid_tiers = invalid_tiers || (layout->levels[level].parent != prev_level);

      // a chunk cannot contain separate sequences of the same level
      invalid_tiers = invalid_tiers || LAYOUT_MASK_CHECK(level_mask, level);
      level_mask |= LAYOUT_MASK_BIT(level);

      prev_level = level;
    }

    // a chunk cannot contain duplicates of the same tier
    invalid_tiers = invalid_tiers || LAYOUT_MASK_CHECK(tier_mask, tier_id);
    tier_mask |= LAYOUT_MASK_BIT(tier_id);

    // track non-empty tiers
    non_empty_tier_mask |= (lines->n_tokens[idx] != 0) ? LAYOUT_MASK_BIT(tier_id) : 0;

    // update the token count
    n_tokens += lines->n_tokens[idx];

    // check spacing
    invalid_spacing = invalid_spacing || (lines->flags[idx] & TEXT_CONTAINS_INVALID_SPACING);
  }


  return (chunk_t) {
    .begin_idx         = begin_idx,
    .end_idx           = idx,
    .top_level         = top_level,
    .n_tokens          = n_tokens,
    .invalid_tiers     = invalid_tiers,
    .invalid_spacing   = invalid_spacing,
    .incomplete_tiers  = non_empty_tier_mask != transitive_tier_mask,
    .incomplete_levels = level_mask != transitive_level_mask
  };
}

static chunk_t scan_next_chunk(
  interlinear_layout_t* layout,
  toolbox_lines_t* lines,
  int begin_idx,
  int end_idx
) {
  assert(begin_idx < end_idx);
  int tier_id = lines->tier_id[begin_idx];

  // skip invalid lines (they are already detected when we scan the record)
  while (tier_id < 0) {
    tier_id = lines->tier_id[++begin_idx];
    if (begin_idx == end_idx) {
      return (chunk_t) {
        .begin_idx = end_idx,
        .end_idx = end_idx,
        .top_level = 0,
        .n_tokens = 0
      };
    }
  }

  // invoke the specialized scanner depending on the chunk type
  if (layout->tiers[tier_id].level == 0) {
    return scan_top_level_chunk(layout, lines, begin_idx, end_idx);
  } else {
    return scan_interlinear_text_chunk(layout, lines, begin_idx, end_idx);
  }
}

// ████████╗ ██████╗ ██████╗       ██╗     ███████╗██╗   ██╗███████╗██╗
// ╚══██╔══╝██╔═══██╗██╔══██╗      ██║     ██╔════╝██║   ██║██╔════╝██║
//    ██║   ██║   ██║██████╔╝█████╗██║     █████╗  ██║   ██║█████╗  ██║
//    ██║   ██║   ██║██╔═══╝ ╚════╝██║     ██╔══╝  ╚██╗ ██╔╝██╔══╝  ██║
//    ██║   ╚██████╔╝██║           ███████╗███████╗ ╚████╔╝ ███████╗███████╗
//    ╚═╝    ╚═════╝ ╚═╝           ╚══════╝╚══════╝  ╚═══╝  ╚══════╝╚══════╝
//
//  ██████╗██╗  ██╗██╗   ██╗███╗   ██╗██╗  ██╗███████╗
// ██╔════╝██║  ██║██║   ██║████╗  ██║██║ ██╔╝██╔════╝
// ██║     ███████║██║   ██║██╔██╗ ██║█████╔╝ ███████╗
// ██║     ██╔══██║██║   ██║██║╚██╗██║██╔═██╗ ╚════██║
// ╚██████╗██║  ██║╚██████╔╝██║ ╚████║██║  ██╗███████║
//  ╚═════╝╚═╝  ╚═╝ ╚═════╝ ╚═╝  ╚═══╝╚═╝  ╚═╝╚══════╝
//
// Processing record-level annotations
static SEXP paste_text_payload(SEXP current, str_t payload) {
  // edge cases
  if (payload.len == 0) return current;
  if (current == NA_STRING || current == R_BlankString) return str_into_charsxp(payload);

  // allocate and copy new strings
  size_t len0 = XLENGTH(current);
  size_t len  = len0 + payload.len + 1;
  char*  str  = arena_alloc(len);

  memcpy(str, CHAR(current), len0);
  str[len0] = ' '; // whitespace to separate the strings
  memcpy(str + len0 + 1, payload.ptr, payload.len);

  // convert to an R string
  return Rf_mkCharLenCE(str, len, CE_UTF8);
}

static void emit_top_level_chunk(interlinear_layout_t* layout, toolbox_lines_t* lines, chunk_t* chunk, SEXP records_tbl, int record_idx) {
  assert(chunk->top_level == 0);
  int prev_tier_id = -1;

  for (int idx = chunk->begin_idx; idx != chunk->end_idx; idx++) {
    SEXP line = STRING_ELT(lines->text, idx);
    str_t payload = extract_line_payload(CHAR(line));

    // get the tier id, taking continuations into account
    int tier_id = lines->tier_id[idx];
    tier_id = (tier_id == -1) ? prev_tier_id : tier_id;
    prev_tier_id = tier_id;

    // retrieve the relevant column and paste the payload
    SEXP tbl_col = VECTOR_ELT(records_tbl, layout->tiers[tier_id].tbl_column);
    SEXP text    = paste_text_payload(STRING_ELT(tbl_col, record_idx), payload);

    SET_STRING_ELT(tbl_col, record_idx, text);
  }
}



//  ██████╗ ██╗      ██████╗ ███████╗███████╗
// ██╔════╝ ██║     ██╔═══██╗██╔════╝██╔════╝
// ██║  ███╗██║     ██║   ██║███████╗███████╗
// ██║   ██║██║     ██║   ██║╚════██║╚════██║
// ╚██████╔╝███████╗╚██████╔╝███████║███████║
//  ╚═════╝ ╚══════╝ ╚═════╝ ╚══════╝╚══════╝
//
//  █████╗ ██╗     ██╗ ██████╗ ███╗   ██╗███╗   ███╗███████╗███╗   ██╗████████╗
// ██╔══██╗██║     ██║██╔════╝ ████╗  ██║████╗ ████║██╔════╝████╗  ██║╚══██╔══╝
// ███████║██║     ██║██║  ███╗██╔██╗ ██║██╔████╔██║█████╗  ██╔██╗ ██║   ██║
// ██╔══██║██║     ██║██║   ██║██║╚██╗██║██║╚██╔╝██║██╔══╝  ██║╚██╗██║   ██║
// ██║  ██║███████╗██║╚██████╔╝██║ ╚████║██║ ╚═╝ ██║███████╗██║ ╚████║   ██║
// ╚═╝  ╚═╝╚══════╝╚═╝ ╚═════╝ ╚═╝  ╚═══╝╚═╝     ╚═╝╚══════╝╚═╝  ╚═══╝   ╚═╝
//
// Alignment of interlinear text chunks

static alignment_result_t align_interlinear_text_chunk(interlinear_layout_t* layout, gloss_tokens_t* token_data, chunk_t* chunk, int token_offset) {
  // invalid content or empty chunk (invalid content results in failed alignment)
  if (chunk->invalid_tiers || chunk->invalid_spacing) {
    return (alignment_result_t) { .nodes  = NULL, .status = -1 };
  }
  if (chunk->n_tokens == 0) {
    return (alignment_result_t) { .nodes  = NULL, .status = 0 };
  }

  // track the best result
  alignment_result_t best_result = { .nodes = NULL, .status = -1 };

  // try to align the chunk using all tokenization methods and pick the best result
  size_t span_stride = token_data->n_tokens;
  size_t span_offset = 0;

  for (size_t i = 0; i < N_TOKENIZER_STRATEGIES; i++, span_offset += span_stride) {
    // align the segment tokens
    alignment_result_t result = align_interlinear_text(
      layout,
      token_data->start + span_offset,
      token_data->end + span_offset,
      token_data->tier_id,
      token_offset,
      chunk->n_tokens
    );

    // no errors, return immediately
    if (result.status == 0) return result;

    // update the best result
    if (best_result.status == -1 || result.status < best_result.status) {
      best_result = result;
    }
  }

  return best_result;
}


// ███╗   ███╗██╗   ██╗██╗  ████████╗██╗       ██████╗██╗  ██╗██╗   ██╗███╗   ██╗██╗  ██╗
// ████╗ ████║██║   ██║██║  ╚══██╔══╝██║      ██╔════╝██║  ██║██║   ██║████╗  ██║██║ ██╔╝
// ██╔████╔██║██║   ██║██║     ██║   ██║█████╗██║     ███████║██║   ██║██╔██╗ ██║█████╔╝
// ██║╚██╔╝██║██║   ██║██║     ██║   ██║╚════╝██║     ██╔══██║██║   ██║██║╚██╗██║██╔═██╗
// ██║ ╚═╝ ██║╚██████╔╝███████╗██║   ██║      ╚██████╗██║  ██║╚██████╔╝██║ ╚████║██║  ██╗
// ╚═╝     ╚═╝ ╚═════╝ ╚══════╝╚═╝   ╚═╝       ╚═════╝╚═╝  ╚═╝ ╚═════╝ ╚═╝  ╚═══╝╚═╝  ╚═╝
//
//  █████╗ ██╗     ██╗ ██████╗ ███╗   ██╗███╗   ███╗███████╗███╗   ██╗████████╗
// ██╔══██╗██║     ██║██╔════╝ ████╗  ██║████╗ ████║██╔════╝████╗  ██║╚══██╔══╝
// ███████║██║     ██║██║  ███╗██╔██╗ ██║██╔████╔██║█████╗  ██╔██╗ ██║   ██║
// ██╔══██║██║     ██║██║   ██║██║╚██╗██║██║╚██╔╝██║██╔══╝  ██║╚██╗██║   ██║
// ██║  ██║███████╗██║╚██████╔╝██║ ╚████║██║ ╚═╝ ██║███████╗██║ ╚████║   ██║
// ╚═╝  ╚═╝╚══════╝╚═╝ ╚═════╝ ╚═╝  ╚═══╝╚═╝     ╚═╝╚══════╝╚═╝  ╚═══╝   ╚═╝
//
// Aligned interlinear text across multiple chunks
//
// We implement this by aligning each chunk separately and storing the results
// in a linked list. The chunks are sorted by the top annotation level. Walking
// the list allows us to efficiently emit it to a tibble.

typedef struct aligned_text_chunk_t aligned_text_chunk_t;

struct aligned_text_chunk_t {
  aligned_text_node_t*  nodes;
  aligned_text_node_t*  end;
  aligned_text_chunk_t* next_chunk;
};

static aligned_text_chunk_t* combine_aligned_chunks(aligned_text_chunk_t* first, aligned_text_node_t* nodes, int count) {
  // no data
  if (nodes == NULL) return first;

  // init the new chunk
  aligned_text_chunk_t* chunk = arena_alloc(sizeof(aligned_text_chunk_t));
  *chunk = (aligned_text_chunk_t) { .nodes = nodes, .end = nodes + count, .next_chunk = NULL };

  // handle the first chunk
  if (first == NULL) return chunk;

  // find the first aligned chunk at this level
  int level = nodes->level;
  aligned_text_chunk_t* head = first;
  while (head->nodes->level != level && head->next_chunk != NULL) {
    head = head->next_chunk;
  }

  // find the last chunk at this level
  aligned_text_chunk_t* tail = head;
  while (tail->next_chunk != NULL && tail->next_chunk->nodes->level == level) {
    tail = tail->next_chunk;
  }

  // append the chunk
  chunk->next_chunk = tail->next_chunk;
  tail->next_chunk  = chunk;

  return first;
}


static void emit_aligned_text(interlinear_layout_t* layout, str_t* strings, aligned_text_chunk_t* aligned_data, SEXP records_tbl, int record_idx) {
  if (aligned_data == NULL) {
    return;
  }

  while (aligned_data != NULL) {
    // find the sequence of chunks at the same level and count the rows
    aligned_text_chunk_t* head = aligned_data;
    aligned_text_chunk_t* tail = head;

    int level = head->nodes->level;
    int nrows = head->nodes->tag;

    while (tail->next_chunk != NULL && tail->next_chunk->nodes->level == level) {
      tail   = tail->next_chunk;
      nrows += tail->nodes->tag;
    }

    // allocate the tibble of appropriate size
    SEXP tbl = tbl_make_from_ptype(layout->levels[level].tbl_ptype, nrows, NULL);
    SET_VECTOR_ELT(VECTOR_ELT(records_tbl, layout->levels[level].tbl_column), record_idx, tbl);

    // write out the chunks
    int next_row = 0;
    for (aligned_text_chunk_t* chunk = head; chunk != tail->next_chunk; chunk = chunk->next_chunk) {
      // write out the chunk data
      aligned_text_node_t* end = write_aligned_text_at_tbl_row(
        layout,
        tbl,
        next_row,
        chunk->nodes,
        chunk->end,
        strings
      );
      assert(end == chunk->end);

      next_row += chunk->nodes->tag;
    }

    // process the next level, if any
    aligned_data = tail->next_chunk;
  }
}

//  ██████╗ ██╗   ██╗████████╗██████╗ ██╗   ██╗████████╗
// ██╔═══██╗██║   ██║╚══██╔══╝██╔══██╗██║   ██║╚══██╔══╝
// ██║   ██║██║   ██║   ██║   ██████╔╝██║   ██║   ██║
// ██║   ██║██║   ██║   ██║   ██╔═══╝ ██║   ██║   ██║
// ╚██████╔╝╚██████╔╝   ██║   ██║     ╚██████╔╝   ██║
//  ╚═════╝  ╚═════╝    ╚═╝   ╚═╝      ╚═════╝    ╚═╝
//
// Parser output and status reporting
typedef struct {
  // parsed record data as a tibble
  SEXP data;
  // record id and extent
  SEXP id;
  int* first_line;
  int* last_line;
  // parse status
  struct {
    // record could not be parsed successfully
    int* invalid;
    // at least one invalid characted has been detected (bad UFT8 or invalid spacing)
    int* invalid_chars;
    // invalid tiers in the record (unglossed/bad tier/out of order tier)
    int* invalid_tiers;
    // gloss could not be parsed (invalid alignment etc)
    int* invalid_gloss;
    // no gloss (interlinear text) in record
    int* missing_gloss;
    // gloss is incomplete (NAs)
    int* incomplete_gloss;
    // at least one full tier is missing in the gloss
    int* incomplete_gloss_tiers;
    // at least one annotation level is missing in the gloss
    int* incomplete_gloss_levels;
    // glosses are not precisely left-aligned
    int* ragged_gloss_alignment;
  } status;
  // the combined result
  SEXP out_tbl;
} parser_output_t;

static parser_output_t alloc_parser_output(interlinear_layout_t* layout, int n_records) {
  // output tibble
  SEXP out_tbl = PROTECT(tbl_make_with_cols(n_records,
    "id"         , STRSXP,
    "first_line" , INTSXP,
    "last_line"  , INTSXP,
    "data"       , NILSXP,
    "status"     , NILSXP,
    NULL
  ));

  // data
  SEXP data = tbl_make_from_ptype(layout->levels[0].tbl_ptype, n_records, NULL);
  set_named_elt(out_tbl, "data", data);

  // status tibble
  SEXP status_tbl = tbl_make_with_cols(n_records,
    "invalid"                 , LGLSXP,  // TRUE if there was at least one critical issue
    "invalid_chars"           , LGLSXP,  // TRUE if at least one unicode or spacing error
    "invalid_tiers"           , LGLSXP,  // TRUE if there are invalid tiers (unglossed/bad/out of order tier)
    "invalid_gloss"           , LGLSXP,  // TRUE if gloss alignment failed or the gloss structure is invalid (NA if no gloss)
    "missing_gloss"           , LGLSXP,  // TRUE if there is no gloss data
    "incomplete_gloss"        , LGLSXP,  // TRUE if at least one NA has been produced when parsing the gloss (NA if no gloss)
    "incomplete_gloss_tiers"  , LGLSXP,  // TRUE if at least one gloss tier is missing (NA if no gloss)
    "incomplete_gloss_levels" , LGLSXP,  // TRUE if at least one gloss level entry is NULL (NA if no gloss)
    "ragged_gloss_alignment"  , LGLSXP,  // TRUE if gloss alignment is not perfect (NA if no gloss)
    NULL
  );
  set_named_elt(out_tbl, "status", status_tbl);

  return (parser_output_t) {
    .data       = data,
    .id         = get_named_elt(out_tbl, "id"),
    .first_line = INTEGER(get_named_elt(out_tbl, "first_line")),
    .last_line  = INTEGER(get_named_elt(out_tbl, "last_line")),
    .status     = {
      .invalid                 = LOGICAL(get_named_elt(status_tbl, "invalid")),
      .invalid_chars           = LOGICAL(get_named_elt(status_tbl, "invalid_chars")),
      .invalid_tiers           = LOGICAL(get_named_elt(status_tbl, "invalid_tiers")),
      .invalid_gloss           = LOGICAL(get_named_elt(status_tbl, "invalid_gloss")),
      .missing_gloss           = LOGICAL(get_named_elt(status_tbl, "missing_gloss")),
      .incomplete_gloss        = LOGICAL(get_named_elt(status_tbl, "incomplete_gloss")),
      .incomplete_gloss_tiers  = LOGICAL(get_named_elt(status_tbl, "incomplete_gloss_tiers")),
      .incomplete_gloss_levels = LOGICAL(get_named_elt(status_tbl, "incomplete_gloss_levels")),
      .ragged_gloss_alignment  = LOGICAL(get_named_elt(status_tbl, "ragged_gloss_alignment"))
    },
    .out_tbl    = out_tbl
  };
}

R_FFI SEXP ffi_parse_toolbox(SEXP lines_tbl, SEXP layout_tbl, SEXP text) {
  // process the arguments and init the state
  interlinear_layout_t* layout = parse_interlinear_text_layout(layout_tbl);
  toolbox_lines_t lines = init_toolbox_lines(lines_tbl);
  arena_init();

  // skip the toolbox prelude
  size_t next_idx = 0;
  while (next_idx < lines.count && lines.record_id[next_idx] < 0) {
    next_idx++;
  }

  // count the records
  int n_records = next_idx < lines.count ? 1 : 0;
  for (int idx = next_idx + 1; idx < lines.count; idx++) {
    if (lines.record_id[idx] != lines.record_id[idx - 1]) n_records++;
  }

  // allocate the parser output
  parser_output_t out = alloc_parser_output(layout, n_records);

  // parse the records
  for (int record_idx = 0; next_idx < lines.count; record_idx++) {
    // scan and tokenize the next record
    record_info_t  record = scan_next_record(layout, &lines, next_idx);
    gloss_tokens_t token_data = tokenize_record(layout, &lines, &record);

    // allocate the record data
    //SEXP record_data = alloc_record_data(&out, layout, record_idx);
    aligned_text_chunk_t* aligned_text = NULL;

    // record status
    bool invalid_chars = record.invalid_chars;
    bool invalid_tiers = record.invalid_tiers;


    // interlinear gloss status
    interlinear_layout_mask_t contained_levels_mask = LAYOUT_MASK_BIT(0);
    bool na_in_gloss = false;
    bool incomplete_gloss_tiers = false;
    bool incomplete_gloss_levels = false;
    bool ragged_gloss_alignment  = false;
    bool missing_gloss = record.n_gloss_tokens == 0;
    bool invalid_gloss = false;
    int  token_offset = 0;

    // parse the chunks
    while (next_idx != record.end_idx) {
      chunk_t chunk = scan_next_chunk(layout, &lines, next_idx, record.end_idx);
      next_idx = chunk.end_idx;


      // emit top-level chunks
      if (chunk.top_level == 0) {
        emit_top_level_chunk(layout, &lines, &chunk, out.data, record_idx);
        continue;
      }

      // Rprintf("chunk(.begin_idx = %d, .end_idx = %d, .top_level = %d, .n_tokens = %d)\n",
      //   chunk.begin_idx, chunk.end_idx, chunk.top_level, chunk.n_tokens);


      // // //if (chunk.incomplete_tiers) Rf_error("Incomplete tiers!");
      // // //
      // Rprintf("chunk.invalid_tiers = %d\n", chunk.invalid_tiers);
      // Rprintf("chunk.invalid_spacing = %d\n", chunk.invalid_spacing);
      // Rprintf("chunk.incomplete_levels = %d\n", chunk.incomplete_levels);
      // Rprintf("chunk.incomplete_tiers = %d\n", chunk.incomplete_tiers);
      // Rprintf("invalid_tiers = %d\n", invalid_tiers);
      // Rprintf("invalid_gloss = %d\n", invalid_gloss);

      // this is a chunk containing interlinear text, update status
      invalid_tiers = invalid_tiers || chunk.invalid_tiers;
      invalid_gloss = invalid_gloss || chunk.invalid_tiers || chunk.invalid_spacing;
      incomplete_gloss_levels = incomplete_gloss_levels || chunk.incomplete_levels;
      incomplete_gloss_tiers  = incomplete_gloss_tiers || chunk.incomplete_tiers;
      contained_levels_mask  |= layout->levels[chunk.top_level].transitive_level_mask;

      // only proceed with alignment if the structure is valid
      if (invalid_gloss) continue;

      // align the chunk
      alignment_result_t result = align_interlinear_text_chunk(layout, &token_data, &chunk, token_offset);
      aligned_text = combine_aligned_chunks(aligned_text, result.nodes, chunk.n_tokens);
      token_offset += chunk.n_tokens;

      // Rprintf(" - Aligned chunk with status %d\n", result.status);

      // update the record status
      if (result.status < 0) {
        invalid_gloss = true;
      } else {
        na_in_gloss = na_in_gloss || (result.status & ALIGNMENT_RESULT_GAPS);
        incomplete_gloss_levels = incomplete_gloss_levels || (result.status & ALIGNMENT_RESULT_EMPTY_LEVEL);
        ragged_gloss_alignment = ragged_gloss_alignment || (result.status & ALIGNMENT_RESULT_RAGGED);
      }
    }



    // check that all gloss levels are complete
    incomplete_gloss_levels = incomplete_gloss_levels || (contained_levels_mask != layout->levels[0].transitive_level_mask);
    na_in_gloss = na_in_gloss || incomplete_gloss_levels || incomplete_gloss_tiers;

    // write out the record data
    if (!invalid_gloss) {
      emit_aligned_text(layout, token_data.string, aligned_text, out.data, record_idx);
    }

    // write out the record info
    SET_STRING_ELT(out.id, record_idx, str_into_charsxp(record.label));
    int first_line = lines.line[record.begin_idx];
    int last_line  = lines.line[record.end_idx - 1];
    out.first_line[record_idx] = first_line;
    out.last_line[record_idx] = last_line;

    out.status.invalid[record_idx] = invalid_chars || invalid_tiers || invalid_gloss;
    out.status.invalid_chars[record_idx] = invalid_chars;
    out.status.invalid_tiers[record_idx] = invalid_tiers;
    out.status.missing_gloss[record_idx] = missing_gloss;

    // gloss status is NA if no gloss is present
    if (!missing_gloss) {
      out.status.invalid_gloss[record_idx] = invalid_gloss;

      // gloss completeness info is only written if the gloss is valid
      if (!invalid_gloss) {
        out.status.incomplete_gloss[record_idx] = na_in_gloss;
        out.status.incomplete_gloss_levels[record_idx] = incomplete_gloss_levels;
        out.status.incomplete_gloss_tiers[record_idx] = incomplete_gloss_tiers;
        out.status.ragged_gloss_alignment[record_idx] = ragged_gloss_alignment;
      }
    }

    // Rf_PrintValue(record_data);


    next_idx = record.end_idx;
    R_CheckUserInterrupt();
    arena_reset();
  }

  // finalization
  arena_teardown();
  UNPROTECT(1);

  return out.out_tbl;
}
