/*
 * String slice implementation
 * 
 */ 
#ifndef UTF8_H
#define UTF8_H

#include "common.h"

typedef struct {
  int     n_bytes;
  int32_t codepoint;
  int     category;
  int     width;
} utf8_info_t;

// from utf8proc.h
#define UNICODE_CATEGORY_CN  0  /**< Other, not assigned */
#define UNICODE_CATEGORY_LU  1  /**< Letter, uppercase */
#define UNICODE_CATEGORY_LL  2  /**< Letter, lowercase */
#define UNICODE_CATEGORY_LT  3  /**< Letter, titlecase */
#define UNICODE_CATEGORY_LM  4  /**< Letter, modifier */
#define UNICODE_CATEGORY_LO  5  /**< Letter, other */
#define UNICODE_CATEGORY_MN  6  /**< Mark, nonspacing */
#define UNICODE_CATEGORY_MC  7  /**< Mark, spacing combining */
#define UNICODE_CATEGORY_ME  8  /**< Mark, enclosing */
#define UNICODE_CATEGORY_ND  9  /**< Number, decimal digit */
#define UNICODE_CATEGORY_NL  10 /**< Number, letter */
#define UNICODE_CATEGORY_NO  11 /**< Number, other */
#define UNICODE_CATEGORY_PC  12 /**< Punctuation, connector */
#define UNICODE_CATEGORY_PD  13 /**< Punctuation, dash */
#define UNICODE_CATEGORY_PS  14 /**< Punctuation, open */
#define UNICODE_CATEGORY_PE  15 /**< Punctuation, close */
#define UNICODE_CATEGORY_PI  16 /**< Punctuation, initial quote */
#define UNICODE_CATEGORY_PF  17 /**< Punctuation, final quote */
#define UNICODE_CATEGORY_PO  18 /**< Punctuation, other */
#define UNICODE_CATEGORY_SM  19 /**< Symbol, math */
#define UNICODE_CATEGORY_SC  20 /**< Symbol, currency */
#define UNICODE_CATEGORY_SK  21 /**< Symbol, modifier */
#define UNICODE_CATEGORY_SO  22 /**< Symbol, other */
#define UNICODE_CATEGORY_ZS  23 /**< Separator, space */
#define UNICODE_CATEGORY_ZL  24 /**< Separator, line */
#define UNICODE_CATEGORY_ZP  25 /**< Separator, paragraph */
#define UNICODE_CATEGORY_CC  26 /**< Other, control */
#define UNICODE_CATEGORY_CF  27 /**< Other, format */
#define UNICODE_CATEGORY_CS  28 /**< Other, surrogate */
#define UNICODE_CATEGORY_CO  29 /**< Other, private use */

utf8_info_t utf8_scan(const char* cstring);

static inline bool utf8_is_whitespace(utf8_info_t info) {
  return info.codepoint == 0x20 || 
         info.codepoint == 0x09  || 
         info.category == UNICODE_CATEGORY_ZS ||
         info.category == UNICODE_CATEGORY_ZL ||
         info.category == UNICODE_CATEGORY_ZP;
}

static inline bool utf8_is_control(utf8_info_t info) {
  return info.category == UNICODE_CATEGORY_CC;
}

static inline bool utf8_is_mark(utf8_info_t info) {
  return info.category == UNICODE_CATEGORY_MN ||
         info.category == UNICODE_CATEGORY_MC ||
         info.category == UNICODE_CATEGORY_ME;
}




#endif