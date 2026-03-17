#ifndef COMMON_H
#define COMMON_H

#undef  NDEBUG
#define DEBUG 1

#define R_NO_REMAP
#include <R.h>
#include <Rinternals.h>
#include <R_ext/Visibility.h>

#include <stdbool.h>
#include <stdint.h>
#include <limits.h>
#include <assert.h>
#include <stdalign.h>



#define R_FFI    attribute_visible

#if defined(__GNUC__) || defined(__clang__) 
#  define NOINLINE  __attribute__((noinline))
#  define likely(x)   __builtin_expect(!!(x),1)
#  define unlikely(x) __builtin_expect(!!(x),0)
#else
#  define NOINLINE
#  define likely(x) x
#  define unlikely(x) x
#endif

#define R_ALLOC(type, n) ((type*) R_alloc(sizeof(type), n))

#define min(x, y) (((x) < (y)) ? (x) : (y))
#define max(x, y) (((x) > (y)) ? (x) : (y))


// List element getters and setters
SEXP get_named_elt(SEXP alist, const char* name);
SEXP get_named_elt_default(SEXP alist, const char *name, SEXP default_value);
SEXP set_named_elt(SEXP alist, const char* name, SEXP value);


// Current environment getter
SEXP get_current_env(void);


#endif
