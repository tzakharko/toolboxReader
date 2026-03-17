#include "arena.h"
#include "common.h"
#include "interlinear_layout.h"
#include "str.h"
#include "align_interlinear_text.h"
#include "write_aligned_text.h"
#include "tbl.h"

#include "time.h"
#include "hashtable.h"
#include "toolbox.h"


R_FFI SEXP ffi_test_hashtable(SEXP keys, SEXP vals) {
  // SEXP a = STRING_ELT(keys, 0);
  // Rprintf("len(a) = %d\n", LENGTH(a));
  // arena_init();



  SEXP out = PROTECT(Rf_allocVector(INTSXP, XLENGTH(vals)));
  int* lens = INTEGER(out);
  hashtable_t* tbl = hashtable_new();


  for (size_t i = 0; i < XLENGTH(keys); i++) {
    hashtable_get_or_set(tbl, str_from_charsxp(STRING_ELT(keys, i)), (int) i);
  }


  size_t len = XLENGTH(vals);

  for (size_t i = 0; i < len; i++) {
    int loc = hashtable_locate(tbl, str_from_charsxp(STRING_ELT(vals, i)));
    lens[i] = loc < 0 ? NA_INTEGER : (tbl->values[loc] + 1);

    // int val = hashtable_get(tbl, str_from_charsxp(STRING_ELT(vals, i)));
    // lens[i] = (val == HASHTABLE_MISS) ? NA_INTEGER : (val + 1);


    //lens[i] = str_hash(str_from_charsxp(STRING_ELT(vals, i))); //str_hash(str_from_charsxp(STRING_ELT(vals, i)));
  }

  UNPROTECT(1);
  arena_teardown();
  return out;
}

// static SEXP aligned_tokens_write(interlinear_format_t* fmt, aligned_text_node_t* tokens, int n_tokens, str_t* strings) {
//   SEXP token_tbl = PROTECT(tbl_make_from_ptype(fmt->levels[0].tbl_ptype, tokens->tag, NULL));
//   write_aligned_tokens(token_tbl, 0, fmt, tokens, tokens + n_tokens, strings);

//   return token_tbl;
// }

// static SEXP aligned_tokens_to_tbl(aligned_text_node_t* tokens, aligned_text_node_t* end) {
//   SEXP out = PROTECT(tbl_make_with_cols(end - tokens,
//     "index", INTSXP,
//     "level", INTSXP,
//     "tier", INTSXP,
//     "tag", INTSXP,
//     NULL
//   ));

//   int* token_index = INTEGER(get_named_elt(out, "index"));
//   int* token_level = INTEGER(get_named_elt(out, "level"));
//   int* token_tier = INTEGER(get_named_elt(out, "tier"));
//   int* token_tag = INTEGER(get_named_elt(out, "tag"));

//   for (int i = 0; i < end - tokens; i++) {
//     token_index[i]  = tokens[i].token;
//     token_level[i] = tokens[i].level;
//     token_tier[i]  = tokens[i].tier;
//     token_tag[i] = tokens[i].tag;
//   }

//   return out;
// }

// static bool check_same_result(aligned_text_node_t* first, aligned_text_node_t* second, int n) {
//   for (int i = 0; i < n; i++) {
//     bool is_same =  (first[i].token == second[i].token)
//                  && (first[i].level == second[i].level)
//                  && (first[i].tier == second[i].tier)
//                  && (first[i].tag == second[i].tag);

//     if (!is_same) {


//       Rprintf("difference in entry %d (out of %d)\n", i, n);
//       Rprintf(" - first[%d] = { index = %d, level = %d, tier = %d, subtree_tag = %d }\n",
//         i, first[i].token, first[i].level, first[i].tier, first[i].tag);
//       Rprintf(" - second[%d] = { index = %d, level = %d, tier = %d, subtree_tag = %d } \n",
//         i, second[i].token, second[i].level, second[i].tier, second[i].tag);

//       Rf_error("we are here");


//       return false;
//     }
//   }


//   return true;
// }


static SEXP write_aligned_text_tbl(
  interlinear_layout_t* layout,
  aligned_text_node_t*  node,
  aligned_text_node_t*  end,
  str_t*                strings
) {
  if (node == end) return R_NilValue;

  // output tibble
  SEXP tbl = PROTECT(tbl_make_from_ptype(
    layout->levels[node->level].tbl_ptype,
    node->tag,
    NULL
  ));

  // write level data, this should consume all the nodes
  node = write_aligned_text_at_tbl_row(layout, tbl, 0, node, end, strings);
  assert(node == end);

  UNPROTECT(1);
  return tbl;
}


R_FFI SEXP ffi_align_tokens(SEXP tokens, SEXP fmt_ptype) {
  arena_init();

  interlinear_layout_t* layout = parse_interlinear_text_layout(fmt_ptype);

  int n_tokens = tbl_nrow(tokens);

  str_t* strings = arena_alloc(sizeof(str_t)*n_tokens);
  SEXP token_strings = get_named_elt(tokens, "token");
  for (int i = 0; i < n_tokens; ++i) {
    strings[i] = str_from_charsxp(STRING_ELT(token_strings, i));
  }


  alignment_result_t result = align_interlinear_text(
    layout,
    INTEGER(get_named_elt(tokens, "start")),
    INTEGER(get_named_elt(tokens, "end")),
    INTEGER(get_named_elt(tokens, "tier_id")),
    0,
    n_tokens
  );

  if (result.status < 0) {
    Rf_error("alignment error");
  }

  if (result.status & ALIGNMENT_RESULT_GAPS) {
    Rf_warning("gaps in interlinear text");
  }
  if (result.status & ALIGNMENT_RESULT_EMPTY_LEVEL) {
    Rf_warning("empty levels in interlinear text");
  }
  if (result.status & ALIGNMENT_RESULT_RAGGED) {
    Rf_warning("ragged alignment in interlinear text");
  }


  SEXP token_tbl = write_aligned_text_tbl(layout, result.nodes, result.nodes + n_tokens, strings);

  arena_teardown();
  return token_tbl;
}

// R_FFI SEXP ffi_align_tokens1(SEXP descriptor_ptype, SEXP tokens) {
//   arena_init();

//   alignment_descriptor_t* desc = make_alignment_descriptor_from_ptype(descriptor_ptype);

//   int n_tokens = tbl_get_nrows(tokens);

//   str_t* strings = R_ALLOC(str_t, n_tokens);
//   SEXP token_strings = get_named_elt(tokens, "token");
//   for (int i = 0; i < n_tokens; ++i) {
//     strings[i] = str_from_charsxp(STRING_ELT(token_strings, i));
//   }
//   int* token_starts = INTEGER(get_named_elt(tokens, "start"));
//   int* token_ends   = INTEGER(get_named_elt(tokens, "end"));
//   int* token_tiers  = INTEGER(get_named_elt(tokens, "tier_id"));

//   aligned_token_t* alignment_result;
//   aligned_token_t* r1;
//   aligned_token_t* r2;

//   // r2 = align_tokens(
//   //     desc,
//   //     n_tokens,
//   //     token_starts,
//   //     token_ends,
//   //     token_tiers,
//   //     strings
//   //   );
//   // Rf_PrintValue(aligned_tokens_write(desc, r2, n_tokens, strings));
//   // UNPROTECT(1);

//   // Rf_error("we are here");

//   // check that we have the same result!
//   // if(!check_same_result(
//   //   r1 = align_tokens1(
//   //     desc,
//   //     n_tokens,
//   //     token_starts,
//   //     token_ends,
//   //     token_tiers,
//   //     strings
//   //   ),
//   //   r2 = align_tokens_final1(
//   //     desc,
//   //     n_tokens,
//   //     token_starts,
//   //     token_ends,
//   //     token_tiers,
//   //     strings
//   //   ),
//   //   n_tokens
//   // )) {
//   //   return aligned_tokens_to_tbl(r2, r2 + n_tokens);


//   //   Rf_PrintValue(aligned_tokens_write(desc, r1, n_tokens, strings));
//   //   Rf_PrintValue(aligned_tokens_write(desc, r2, n_tokens, strings));

//   //   Rf_error("failed!");
//   // }


//   const int N = 10000;
//   SEXP timings = PROTECT(Rf_allocVector(REALSXP, N));

//     // warmup the sort
//     alignment_result = align_tokens(
//       desc,
//       n_tokens,
//       token_starts,
//       token_ends,
//       token_tiers
//     );

//   // for (int i = 0; i < N; i++) {
//   //   uint64_t t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
//   //   alignment_result = align_tokens(
//   //     desc,
//   //     n_tokens,
//   //     token_starts,
//   //     token_ends,
//   //     token_tiers,
//   //     strings
//   //   );
//   //   uint64_t t1 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
//   //   arena_reset();
//   //   REAL(timings)[i] = (double) (t1 - t0);
//   //   // Rprintf("align_tokens() completed in %d nanoseconds\n", (int) (t1 - t0));
//   // }

//  for (int i = 0; i < N; i++) {
//     uint64_t t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
//     alignment_result = align_tokens(
//       desc,
//       n_tokens,
//       token_starts,
//       token_ends,
//       token_tiers
//     );
//     arena_reset();
//     uint64_t t1 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);

//     REAL(timings)[i] = (double) (t1 - t0);
//     // Rprintf("align_tokens() completed in %d nanoseconds\n", (int) (t1 - t0));
//   }


// //   for (int i = 0; i < N; i++) {
// //     uint64_t t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
// //     alignment_result = align_tokens1(
// //       desc,
// //       n_tokens,
// //       token_starts,
// //       token_ends,
// //       token_tiers,
// //       strings
// //     );
// //     arena_reset();
// //     uint64_t t1 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);

// //     REAL(timings)[N + i] = (double) (t1 - t0);
// //     // Rprintf("align_tokens() completed in %d nanoseconds\n", (int) (t1 - t0));
// //   }

// // for (int i = 0; i < N; i++) {
// //     uint64_t t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
// //     alignment_result = align_tokens_final1(
// //       desc,
// //       n_tokens,
// //       token_starts,
// //       token_ends,
// //       token_tiers,
// //       strings
// //     );
// //     arena_reset();
// //     uint64_t t1 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);

// //     REAL(timings)[2*N + i] = (double) (t1 - t0);
// //     // Rprintf("align_tokens() completed in %d nanoseconds\n", (int) (t1 - t0));
// //   }

//   // for (int i = 0; i < N; i++) {
//   //   uint64_t t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
//   //   alignment_result = align_tokens2(
//   //     desc,
//   //     n_tokens,
//   //     token_starts,
//   //     token_ends,
//   //     token_tiers,
//   //     strings
//   //   );
//   //   arena_reset();
//   //   uint64_t t1 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);

//   //   REAL(timings)[2*N + i] = (double) (t1 - t0);
//   //   // Rprintf("align_tokens() completed in %d nanoseconds\n", (int) (t1 - t0));
//   // }

//   // for (int i = 0; i < N; i++) {
//   //   uint64_t t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
//   //   alignment_result = align_tokens3(
//   //     desc,
//   //     n_tokens,
//   //     token_starts,
//   //     token_ends,
//   //     token_tiers,
//   //     strings
//   //   );
//   //   arena_reset();
//   //   uint64_t t1 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);

//   //   REAL(timings)[3*N + i] = (double) (t1 - t0);
//   //   // Rprintf("align_tokens() completed in %d nanoseconds\n", (int) (t1 - t0));
//   // }



//   UNPROTECT(1);
//   return timings;




//   //return R_NilValue;
//   if (alignment_result == NULL) Rf_error("there was an error!");



//   // let's also build a thing
//   // SEXP token_tbl = PROTECT(tbl_make_from_ptype(desc->levels.tbl_ptype[0], alignment_result->subtree_tag, NULL));
//   // write_aligned_tokens(token_tbl, 0, desc, alignment_result, alignment_result + n_tokens, strings);

//   UNPROTECT(2);
//   arena_teardown();
//   //return token_tbl;
// }


R_FFI SEXP ffi_parse_interlinear_format(SEXP ptype) {
  interlinear_layout_t* layout = parse_interlinear_text_layout(ptype);

  // print the thing
  Rprintf("# Annotation descriptor with %d levels and %d tiers\n", layout->n_levels, layout->n_tiers);

  Rprintf("# Levels \n");
  for (int i = 0; i < layout->n_levels; i++) {
    str_t name = layout->levels[i].name;
    str_t parent_name = layout->levels[layout->levels[i].parent].name;
    int offset = layout->levels[i].tbl_column;

    Rprintf(" - [%d] %.*s in %.*s:%d (first child: %d, next sibling:%d)\n", i, (int)name.len, name.ptr, (int)parent_name.len, parent_name.ptr, offset, layout->levels[i].first_child, layout->levels[i].next_sibling);
  }

  Rprintf("# Tiers \n");
  for (int i = 0; i < layout->n_tiers; i++) {
    str_t name = layout->tiers[i].name;
    str_t parent_name = layout->levels[layout->tiers[i].level].name;
    int offset = layout->tiers[i].tbl_column;

    Rprintf(" - [%d] %.*s in %.*s:%d\n", i, (int)name.len, name.ptr, (int)parent_name.len, parent_name.ptr, offset);
  }


  return R_NilValue;
}



// // // FFI API
// // R_FFI SEXP ffi_parse_toolbox(SEXP lines, SEXP descriptor_ptype);
// // R_FFI SEXP ffi_scan_toolbox_lines(SEXP lines, SEXP record_tag);
// // R_FFI SEXP ffi_tokenize_toolbox_line(SEXP text);
// // R_FFI SEXP ffi_align_interlinear_tokens(SEXP tokens, SEXP descriptor_ptype, SEXP tier_order_at_levels);
// // R_FFI SEXP ffi_calc_text_width(SEXP tokens);
// // R_FFI SEXP ffi_reduce_aligned_token_strings(SEXP list);
//R_FFI SEXP ffi_reduce_aligned_token_strings_by_runs(SEXP strings, SEXP runs, SEXP method);

// // // R_FFI SEXP make_safe_utf8(SEXP text);
// // // R_FFI SEXP ffi_utf8_enumerate(SEXP text);

// // R_FFI SEXP ffi_utf8_enumerate(SEXP);

// R_FFI SEXP ffi_hash_strings(SEXP x, SEXP r_len, SEXP type) {
//   size_t n = XLENGTH(x);
//   SEXP out = PROTECT(Rf_allocVector(INTSXP, n));
//   int* hash = INTEGER(out);
//   int* len  = INTEGER(r_len);

//   switch(INTEGER(type)[0]) {
//   case 0: {
//     for(size_t i = 0; i < n; i++, hash++) {
//       str_t str = make_str(CHAR(STRING_ELT(x, i)), len[i]);
//       *hash = str_hash(str);
//     }
//     break;
//   }
//   case 1: {
//     for(size_t i = 0; i < n; i++, hash++) {
//       str_t str = make_str(CHAR(STRING_ELT(x, i)), len[i]);
//       *hash = str_hash1(str);
//     }
//     break;
//   }
//   case 2: {
//     for(size_t i = 0; i < n; i++, hash++) {
//       str_t str = make_str(CHAR(STRING_ELT(x, i)), len[i]);
//       *hash = str_hash2(str);
//     }
//     break;
//   }
//   case 3: {
//     for(size_t i = 0; i < n; i++, hash++) {
//       str_t str = make_str(CHAR(STRING_ELT(x, i)), len[i]);
//       *hash = str_hash3(str);
//     }
//     break;
//   }
//   case 4: {
//     for(size_t i = 0; i < n; i++, hash++) {
//       str_t str = make_str(CHAR(STRING_ELT(x, i)), len[i]);
//       *hash = str_hash4(str);
//     }
//     break;
//   }

//   }

//   UNPROTECT(1);
//   return out;
// }


// utf8.c
R_FFI SEXP ffi_utf8_enumerate(SEXP strings);


#include "utf8.h"

R_FFI SEXP unicode_test(void) {
  char x = 0;
  utf8_info_t info = utf8_scan(&x);
  Rprintf("bytes = %d, codepoint = %d, prop = %d, width = %d\n", info.n_bytes, info.codepoint, info.category, info.width);


  return R_NilValue;
}

// R_FFI SEXP ffi_tokenize_line1(SEXP line, SEXP n_tokens);
// R_FFI SEXP ffi_tokenize_line2(SEXP line, SEXP n_tokens);
// R_FFI SEXP ffi_tokenize_line3(SEXP line, SEXP n_tokens);

R_FFI SEXP ffi_tokenize_toolbox_lines(SEXP lines);


R_FFI SEXP make_stuff_dup(SEXP layout_tbl, SEXP count);
R_FFI SEXP make_stuff_scratch(SEXP layout_tbl, SEXP count);

// Register FFI routines
void R_init_toolboxReader(DllInfo *info)
{
  const R_CallMethodDef call_ffi_funcs[] = {
    {"unicode_test", (DL_FUNC) &unicode_test, 0},
    {"ffi_utf8_enumerate", (DL_FUNC) &ffi_utf8_enumerate, 1},
    // {"ffi_parse_interlinear_format", (DL_FUNC) &ffi_parse_interlinear_format, 1},
    {"ffi_align_tokens", (DL_FUNC) &ffi_align_tokens, 2},
    {"ffi_enumerate_interlinear_text_tiers", (DL_FUNC) &ffi_enumerate_interlinear_text_tiers, 1},
    {"ffi_test_hashtable", (DL_FUNC) &ffi_test_hashtable, 2},
    {"ffi_tokenize_toolbox_lines", (DL_FUNC) &ffi_tokenize_toolbox_lines, 1},


    // {"ffi_tokenize_line1", (DL_FUNC) &ffi_tokenize_line1, 2},
    // {"ffi_tokenize_line2", (DL_FUNC) &ffi_tokenize_line2, 2},
    // {"ffi_tokenize_line3", (DL_FUNC) &ffi_tokenize_line3, 2},


    {"ffi_parse_toolbox",  (DL_FUNC) &ffi_parse_toolbox, 3},
    {"ffi_scan_toolbox_lines",  (DL_FUNC) &ffi_scan_toolbox_lines, 2},



    // {"ffi_tokenize_toolbox_line",  (DL_FUNC) &ffi_tokenize_toolbox_line, 1},
    // {"ffi_align_interlinear_tokens",  (DL_FUNC) &ffi_align_interlinear_tokens, 3},
    // {"ffi_calc_text_width",  (DL_FUNC) &ffi_calc_text_width, 1},
    // {"ffi_reduce_aligned_token_strings",  (DL_FUNC) &ffi_reduce_aligned_token_strings, 1},
   // {"ffi_reduce_aligned_token_strings_by_runs",  (DL_FUNC) &ffi_reduce_aligned_token_strings_by_runs, 3},


    {NULL, NULL, 0}
  };


  // register the FFI routines
  R_registerRoutines(info, NULL, call_ffi_funcs, NULL, NULL);
  R_useDynamicSymbols(info, FALSE);
  R_forceSymbols(info, TRUE);
}
