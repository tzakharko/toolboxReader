// Toolbox tokenizer
//
//
// A practical chalenge with Toolbox files is that depending on the project workflow
// an OS setting, we can find subtle differences in alignment
// 
// TODO

#ifndef TOOLBOX_TOKENIZER_H
#define TOOLBOX_TOKENIZER_H

#include "common.h"
#include "str.h"

// toolbox tokenizer strategies
enum TOOLBOX_TOKENIZER_STRATEGIES {
  // count bytes (skipping zero-width unicode marks), starting from the tag end
  TOK_BYTES_SKIP_MARK_FROM_FIRST = 0,
  // count bytes (including zero-width unicode marks), starting from the tag end
  TOK_BYTES_WITH_MARK_FROM_FIRST,
  // count unicode codepoints, starting from the tag end
  TOK_CODEPOINT_COUNT_FROM_FIRST,
  // count console display width, starting from the tag end
  TOK_CHAR_FONT_WIDTH_FROM_FIRST,  
  // count bytes (skipping zero-width unicode marks), starting from the line start
  TOK_BYTES_SKIP_MARK_FROM_START,
  // count bytes (including zero-width unicode marks), starting from the line start
  TOK_BYTES_WITH_MARK_FROM_START,
  // count unicode codepoints, starting from the line start
  TOK_CODEPOINT_COUNT_FROM_START,
  // count console display width, starting from the line start
  TOK_CHAR_FONT_WIDTH_FROM_START,
  // number of strategies
  N_TOKENIZER_STRATEGIES
}; 


void tokenize_line(const char* cstring, int stride, int* start, int* end, str_t* string);
str_t extract_line_payload(const char* cstring);
SEXP alloc_token_span_vector(int n_tokens, int* span_data);





#endif