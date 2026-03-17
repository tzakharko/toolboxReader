#include "common.h"

// List element getters and setters
SEXP get_named_elt(SEXP alist, const char *name) {
  SEXP names = Rf_getAttrib(alist, R_NamesSymbol);

  for  (size_t i = 0; i < XLENGTH(alist); i++) {
    if (strcmp(CHAR(STRING_ELT(names, i)), name) == 0) {
        return VECTOR_ELT(alist, i);
    }
  }

  
  Rf_error("no element with name '%s'", name);
}

SEXP get_named_elt_default(SEXP alist, const char *name, SEXP default_value) {
  SEXP names = Rf_getAttrib(alist, R_NamesSymbol);

  for  (size_t i = 0; i < XLENGTH(alist); i++) {
    if (strcmp(CHAR(STRING_ELT(names, i)), name) == 0) {
        return VECTOR_ELT(alist, i);
    }
  }

  return default_value;
}


SEXP set_named_elt(SEXP alist, const char *name, SEXP value) {
  SEXP names = Rf_getAttrib(alist, R_NamesSymbol);

  for (int i = 0; i < LENGTH(alist); i++) {
    if (strcmp(CHAR(STRING_ELT(names, i)), name) == 0) {
      SET_VECTOR_ELT(alist, i, value);
      return value;
    }
  }

  Rf_error("no element with name '%s'", name);
}


// adopted from purrr/src/conditions.c (copyright by purrr authors, MIT license)
SEXP get_current_env(void) {
  static SEXP call = NULL;

  if (!call) {
    // `sys.frame(sys.nframe())` doesn't work because `sys.nframe()`
    // returns the number of the frame in which evaluation occurs. It
    // doesn't return the number of frames on the stack. So we'd need
    // to evaluate it in the last frame on the stack which is what we
    // are looking for to begin with. We use instead this workaround:
    // Call `sys.frame()` from a closure to push a new frame on the
    // stack, and use negative indexing to get the previous frame.
    SEXP body = PROTECT(Rf_lang2(Rf_install("sys.frame"), PROTECT(Rf_ScalarInteger(-1))));

    SEXP fn = PROTECT(Rf_allocSExp(CLOSXP));
    SET_FORMALS(fn, R_NilValue);
    SET_BODY(fn, body);
    SET_CLOENV(fn, R_BaseEnv);

    call = PROTECT(Rf_lang1(fn));
    R_PreserveObject(call);

    UNPROTECT(4);
  }

  return Rf_eval(call, R_BaseEnv);
}
