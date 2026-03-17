/*
 * String slice implementation
 * 
 */ 
#ifndef STR_H
#define STR_H

#include "common.h"

// A string slice 
typedef struct {
  const char* ptr;
  size_t      len;
} str_t;



// string comparison
static inline bool str_equal(str_t str0, str_t str1) {
  return str0.len == str1.len && (str0.ptr == str1.ptr || (strncmp(str0.ptr, str1.ptr, str0.len) == 0));
}

// String slice constructors
static inline str_t make_str(const char* ptr, size_t len) {
  return (str_t) { .ptr = ptr, .len = len };
}


static inline str_t str_from_cstring(const char* c_string) {
  return (str_t) { .ptr = c_string, .len = strlen(c_string) }; 
}

static inline str_t str_from_charsxp(SEXP charsxp) {
  return (str_t) { .ptr = CHAR(charsxp), .len = XLENGTH(charsxp) }; 
}


str_t str_clone_leaking(str_t str);

// String slice to R string conversion
SEXP str_into_charsxp(str_t str);
SEXP str_into_strsxp(str_t str);

// string hashing
uint32_t str_hash(str_t str);
uint32_t str_hash1(str_t str);
uint32_t str_hash2(str_t str);
uint32_t str_hash3(str_t str);
uint32_t str_hash4(str_t str);

#endif // STR_H


