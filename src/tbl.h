/*
 * Tibble utilities
 * 
 */ 
#ifndef TBL_H
#define TBL_H

#include "common.h"


// Construct a tibble from a list (similar to tibble::make_tibble)
SEXP tbl_make_from_list_unsafe(SEXP alist, int nrows);

// Constuct a tibble using a tibble prototype (out_coldata pointer will contain column data)
SEXP tbl_make_from_ptype(SEXP ptype, int nrows, SEXP* out_coldata);

// Construct a tibble from column descriptions using format NAME, TYPE, ..., NULL
SEXP tbl_make_with_cols(int nrows, ...);


// Get and set number of table rows
size_t tbl_nrow(SEXP tbl);


#endif // TBL_IMPL

