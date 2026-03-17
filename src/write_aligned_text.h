#ifndef WRITE_ALIGNED_TEXT_H
#define WRITE_ALIGNED_TEXT_H

#include "align_interlinear_text.h"
#include "interlinear_layout.h"

aligned_text_node_t* write_aligned_text_at_tbl_row(
  interlinear_layout_t* layout,
  SEXP                       tbl,
  int                        next_row,
  aligned_text_node_t*       next_node,
  aligned_text_node_t*       end,
  str_t*                     strings
);

#endif