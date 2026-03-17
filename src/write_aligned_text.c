#include "write_aligned_text.h"
#include "tbl.h"


aligned_text_node_t* write_aligned_text_at_tbl_row(
  interlinear_layout_t* layout,
  SEXP                       tbl,
  int                        next_row,
  aligned_text_node_t*       next_node,
  aligned_text_node_t*       end,
  str_t*                     strings
) {
  assert(next_node != end);
  int level = next_node->level;

  // aligned text columns are transposed to rows
  int tbl_row = next_row;

  // write all transposed aligned columns
  do {
    // write tokens in this column
    do {
      int tbl_col = layout->tiers[next_node->tier].tbl_column;
      SET_STRING_ELT(VECTOR_ELT(tbl, tbl_col), tbl_row, str_into_charsxp(strings[next_node->token]));

      next_node++;
    } while (next_node != end && next_node->level == level && next_node->tag != 0);

    // write child level data
    while (next_node != end && layout->levels[next_node->level].parent == level) {
      interlinear_layout_level_t* child = layout->levels + next_node->level;
      SEXP child_tbl = tbl_make_from_ptype(child->tbl_ptype, next_node->tag, NULL);
      SET_VECTOR_ELT(VECTOR_ELT(tbl, child->tbl_column), tbl_row, child_tbl);
      next_node = write_aligned_text_at_tbl_row(layout, child_tbl, 0, next_node, end, strings);
    }

    // next row
    tbl_row++;
  } while (next_node != end && next_node->level == level && (assert(next_node->tag == 0), 1));

  return next_node;
}
