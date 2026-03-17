#include "interlinear_layout.h"
#include "tbl.h"


// Retrieve the prototype of a vctrs homogenous list
static SEXP get_list_of_elt_ptype(SEXP alist) {
  assert(Rf_inherits(alist, "vctrs_list_of"));
  SEXP ptype = Rf_getAttrib(alist, Rf_install("ptype"));
  assert(ptype != R_NilValue);

  return ptype;
}

interlinear_layout_t* parse_interlinear_text_layout(SEXP layout_tbl) {
  // count the number of decriptor levels and tiers
  int n_tiers = 0;
  int n_levels = 0;
  for (SEXP head = PROTECT(Rf_cons(layout_tbl, R_NilValue)), tail = head; head != R_NilValue; head = CDR(head)) {
    SEXP level_ptype = CAR(head);
    assert(TYPEOF(level_ptype) == VECSXP && Rf_inherits(level_ptype, "data.frame"));
    n_levels++;

    // check all entries
    for (int idx = 0; idx < LENGTH(level_ptype); idx++) {
      SEXP elt = VECTOR_ELT(level_ptype, idx);
      SEXPTYPE type = TYPEOF(elt);

      if (type == VECSXP) {
        // push the level
        tail = (SETCDR(tail, Rf_cons(get_list_of_elt_ptype(elt), R_NilValue)), CDR(tail));
      } else {
        n_tiers++;
      }
    }
  }

  if (n_tiers > MAX_INTERLINEAR_TIERS)  {
    Rf_error("maximal supported number of interlinear text tiers is %lu", MAX_INTERLINEAR_TIERS);
  }
  if (n_levels > MAX_INTERLINEAR_LEVELS) {
    Rf_error("maximal supported number of interlinear text levels is %lu", MAX_INTERLINEAR_LEVELS);
  }

  // allocate the descriptor structure
  interlinear_layout_t* layout = R_ALLOC(interlinear_layout_t, 1);
  (*layout) = (interlinear_layout_t) {
    .n_tiers  = n_tiers,
    .n_levels = n_levels,
    .tiers    = R_ALLOC(interlinear_layout_tier_t, n_tiers),
    .levels   = R_ALLOC(interlinear_layout_level_t, n_levels)
  };

  // tier and level counters
  //
  // since we are traversing the levels breadth-first, the next_level counter
  // will always match the value of next_child_level when the level data was
  // initally pushed onto the queue
  int next_level = 0;
  int next_tier = 0;
  int next_child_level = 1;

  // root level descriptor
  layout->levels[0] = (interlinear_layout_level_t) {
    .parent = -1,
    .tbl_column = -1,
    .next_sibling = -1,
    .first_child = -1,
    .name = (str_t) { 0 },
    .transitive_level_mask = LAYOUT_MASK_BIT(n_levels) - 1 ,
    .transitive_tier_mask = LAYOUT_MASK_BIT(n_tiers) - 1
  };

  for (SEXP head = PROTECT(Rf_cons(layout_tbl, R_NilValue)), tail = head; head != R_NilValue; head = CDR(head)) {
    SEXP level_ptype = CAR(head);
    assert(TYPEOF(level_ptype) == VECSXP && Rf_inherits(level_ptype, "data.frame"));
    SEXP names = Rf_getAttrib(level_ptype, R_NamesSymbol);

    // init the level data
    // note: parent, next_sibling, name, and tbl_column are already set
    int level = next_level++;

    layout->levels[level].tbl_ptype = level_ptype;
    layout->levels[level].first_child = -1;

    int n_children = 0;
    interlinear_layout_mask_t tier_mask = 0;

    // check all entries
    for (int idx = 0; idx < LENGTH(level_ptype); idx++) {
      SEXP elt = VECTOR_ELT(level_ptype, idx);
      SEXPTYPE type = TYPEOF(elt);
      str_t elt_name = str_from_charsxp(STRING_ELT(names, idx));

      if (type == VECSXP) {
        // push the child level
        tail = (SETCDR(tail, Rf_cons(get_list_of_elt_ptype(elt), R_NilValue)), CDR(tail));

        // init the child level descriptor
        int child_level = next_child_level++;

        layout->levels[child_level] = (interlinear_layout_level_t) {
          .parent = level,
          .tbl_column = idx,
          .next_sibling = -1,
          .first_child = -1,
          .name = elt_name
        };

        // update the child hierarchy information
        if (n_children == 0) {
          layout->levels[level].first_child = child_level;
        } else {
          // child levels of the same parent are numbered consecutively
          layout->levels[child_level-1].next_sibling = child_level;
        }
        n_children++;
      } else {
        // update the tier mask
        tier_mask |= LAYOUT_MASK_BIT(next_tier);

        // set the tier descriptor
        layout->tiers[next_tier++] = (interlinear_layout_tier_t) {
          .level = level,
          .tbl_column = idx,
          .name = elt_name
        };
      }

      layout->levels[level].transitive_tier_mask = tier_mask;
    }
  }
  UNPROTECT(2);

  // build transitive hierarchy masks containing all child levels
  // we traverse the levels backwards to ensure it is done in topological order
  for (int level = n_levels - 1; level >= 0; level--) {
    interlinear_layout_mask_t level_mask = LAYOUT_MASK_BIT(level);
    interlinear_layout_mask_t tier_mask  = layout->levels[level].transitive_tier_mask;

    // traverse all child levels and accumulate their masks
    for (int child = layout->levels[level].first_child; child != -1; child = layout->levels[child].next_sibling) {
      level_mask |= layout->levels[child].transitive_level_mask;
      tier_mask |= layout->levels[child].transitive_tier_mask;
    }

    // update the mask
    layout->levels[level].transitive_level_mask = level_mask;
    layout->levels[level].transitive_tier_mask  = tier_mask;
  }

  return layout;
}

R_FFI SEXP ffi_enumerate_interlinear_text_tiers(SEXP layout_tbl) {
  interlinear_layout_t* layout = parse_interlinear_text_layout(layout_tbl);

  SEXP out = PROTECT(tbl_make_with_cols(layout->n_tiers,
    "tier", STRSXP,
    "level", STRSXP,
    NULL
  ));

  struct {
    SEXP tiers;
    SEXP levels;
  } out_cols = {
    .tiers   = get_named_elt(out, "tier"),
    .levels  = get_named_elt(out, "level")
  };

  for (int i = 0; i < layout->n_tiers; i++) {
    str_t tier_name  = layout->tiers[i].name;
    str_t level_name = layout->levels[layout->tiers[i].level].name;

    SET_STRING_ELT(out_cols.tiers, i, str_into_charsxp(tier_name));
    SET_STRING_ELT(out_cols.levels, i, str_into_charsxp(level_name));
  }

  UNPROTECT(1);
  return out;
}
