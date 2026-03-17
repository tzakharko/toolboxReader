#ifndef INTERLINEAR_FORMAT_H
#define INTERLINEAR_FORMAT_H

#include "common.h"
#include "str.h"
#include <stdint.h>


typedef uint64_t interlinear_layout_mask_t;
#define LAYOUT_MASK_BIT(n) ((interlinear_layout_mask_t)(((interlinear_layout_mask_t) 1) << n))
#define LAYOUT_MASK_CHECK(mask, n) ((mask & LAYOUT_MASK_BIT(n)) != 0)

#define MAX_INTERLINEAR_LEVELS (sizeof(interlinear_layout_mask_t)*8)
#define MAX_INTERLINEAR_TIERS  (sizeof(interlinear_layout_mask_t)*8)


// interlinear text format
typedef struct {
  int   level;
  int   tbl_column;
  str_t name;
} interlinear_layout_tier_t;

typedef struct {
  int      parent;
  int      next_sibling;
  int      first_child;
  int      tbl_column;
  SEXP     tbl_ptype;
  str_t    name;
  // mask of all transitively contained levels (including current level)
  interlinear_layout_mask_t transitive_level_mask;
  // mask of all tiers contained in the current level
  interlinear_layout_mask_t transitive_tier_mask;
} interlinear_layout_level_t;

typedef struct {
  int n_tiers;
  int n_levels;
  interlinear_layout_tier_t*  tiers;
  interlinear_layout_level_t* levels;
} interlinear_layout_t;


// Parse the R representation of the alignment format descriptor
interlinear_layout_t* parse_interlinear_text_layout(SEXP layout_tbl);
R_FFI SEXP ffi_enumerate_interlinear_text_tiers(SEXP layout_tbl);



#endif
