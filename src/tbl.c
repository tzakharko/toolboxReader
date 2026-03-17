#include "tbl.h"


SEXP tbl_make_from_list_unsafe(SEXP alist, int nrows) {
  //tibble class strings
  static SEXP tbl_class = NULL;

  if (tbl_class == NULL) {
    tbl_class = PROTECT(Rf_allocVector(STRSXP, 3));
    R_PreserveObject(tbl_class);

    SET_STRING_ELT(tbl_class, 0, Rf_mkChar("tbl_df"));
    SET_STRING_ELT(tbl_class, 1, Rf_mkChar("tbl"));
    SET_STRING_ELT(tbl_class, 2, Rf_mkChar("data.frame"));
    UNPROTECT(1);
  }


  // set the class
  Rf_setAttrib(alist, R_ClassSymbol, tbl_class);

  // set row.names
  SEXP rownames = Rf_allocVector(INTSXP, 2);
  INTEGER(rownames)[0] = NA_INTEGER;
  INTEGER(rownames)[1] = nrows;
  Rf_setAttrib(alist, R_RowNamesSymbol, rownames);

  return alist;
}


static void init_column(SEXP coldata, SEXPTYPE type, int nrows) {
  switch (type) {
    case STRSXP: {
      for(int i = 0; i < nrows; i++) SET_STRING_ELT(coldata, i, NA_STRING);
      break;
    }
    case INTSXP: {
      int* data = INTEGER(coldata);
      for(int i = 0; i < nrows; i++) data[i] = NA_INTEGER; 
      break;
    }
    case LGLSXP: {
      int* data = LOGICAL(coldata);
      for(int i = 0; i < nrows; i++) data[i] = NA_LOGICAL; 
      break;
    }
    case REALSXP: {
      double* data = REAL(coldata);
      for(int i = 0; i < nrows; i++) data[i] = NA_REAL; 
      break;
    }
  }
}

SEXP tbl_make_from_ptype(SEXP ptype, int nrows, SEXP* out_coldata) {
  size_t ncol = XLENGTH(ptype);

  // allocate the table data
  SEXP tbl = PROTECT(Rf_allocVector(VECSXP, ncol));

  for (int col = 0; col < ncol; col++) {
    SEXPTYPE type = TYPEOF(VECTOR_ELT(ptype, col));

    SEXP coldata = Rf_allocVector(type, nrows);
    SET_VECTOR_ELT(tbl, col, coldata);

    // init the column data with NAs
    init_column(coldata, type, nrows);

    // ensure that list-based class is set correctly
    if (type == VECSXP) SHALLOW_DUPLICATE_ATTRIB(coldata, VECTOR_ELT(ptype, col));

    // store the column pointer
    if (out_coldata != NULL) out_coldata[col] = coldata;
  }

  // make it a tibble
  Rf_setAttrib(tbl, R_NamesSymbol, Rf_getAttrib(ptype, R_NamesSymbol));
  tbl_make_from_list_unsafe(tbl, nrows);

  UNPROTECT(1);
  return tbl;
}

SEXP tbl_make_with_cols(int nrows, ...) {
  va_list args;

  // count the number of columns
  size_t ncol = 0;
  va_start(args, nrows);

  while (va_arg(args, const char*) != NULL) {
    va_arg(args, SEXPTYPE);
    ncol++;
  };
  va_end(args);

  // allocate the table data
  SEXP tbl = PROTECT(Rf_allocVector(VECSXP, ncol));
  SEXP names = PROTECT(Rf_allocVector(STRSXP, ncol));

  va_start(args, nrows);
  for (int col = 0; col < ncol; col++) {
    const char* name = va_arg(args, const char*);
    SEXPTYPE    type = va_arg(args, SEXPTYPE);

    if (type != NILSXP) {
      SEXP coldata = Rf_allocVector(type, nrows);
      SET_VECTOR_ELT(tbl, col, coldata);  

      // init the column data with NAs
      init_column(coldata, type, nrows);
    } else {
      SET_VECTOR_ELT(tbl, col, R_NilValue);  
    }
    
    SET_STRING_ELT(names, col, Rf_mkCharCE(name, CE_UTF8));
  }
  va_end(args);

  // make it a tibble
  Rf_setAttrib(tbl, R_NamesSymbol, names);
  tbl_make_from_list_unsafe(tbl, nrows);

  UNPROTECT(2);
  return tbl;
}


size_t tbl_nrow(SEXP tbl) {
  return XLENGTH(VECTOR_ELT(tbl, 0));
}

