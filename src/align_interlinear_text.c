#include "align_interlinear_text.h"
#include "common.h"
#include "arena.h"

#include <assert.h>
#include <stdint.h>

#include "interlinear_layout.h"
#include "vendor/crumsort/crumsort.h"


// We use 64-bit keys to sort the tokens with the following layout
//
//  64 ......  32 ..... 16 ......... 0
//  |  level   |  start  |   index   |
//
// This allows us to sort by level, and then by start and index within levels
static inline uint64_t PACK_KEY(int level, int start, int index) {
  return (((uint64_t) level) << 32u) | (((uint64_t) start) << 16u) | ((uint64_t) index);
}

#define UNPACK_LEVEL(key) ((int) (key >> 32u))
#define UNPACK_START(key) ((int) ((key >> 16u) & 0xFFFF))
#define UNPACK_INDEX(key) ((int) (key & 0xFFFF))

struct level_info_t;
typedef struct level_info_t level_info_t;

struct level_info_t {
  uint64_t* next_key;
  uint64_t* key_end;
  int       n_tokens_per_column;
  int       index;
  struct    level_info_t* first_child;
  struct    level_info_t* next_sibling;  
};


static level_info_t* build_level_info(interlinear_layout_t* layout, uint64_t* keys, uint64_t* keys_end) {
  level_info_t* levels = arena_alloc(sizeof(level_info_t)*layout->n_levels);
  for (int i = 0; i < layout->n_levels; i++) {
    int first_child = layout->levels[i].first_child;
    int next_sibling = layout->levels[i].next_sibling;

    levels[i] = (level_info_t) {
      .next_key = keys_end,
      .key_end  = keys_end,
      .n_tokens_per_column = -1,
      .first_child = (first_child != -1) ? levels + first_child : NULL,
      .next_sibling = (next_sibling != -1) ? levels + next_sibling : NULL,
      .index = i
    };
  }

  // detect per-level key spans
  int top_level  = UNPACK_LEVEL(keys[0]);
  levels[top_level].next_key = keys;

  int prev_level = top_level;
  
  for (uint64_t* key = keys + 1; key != keys_end; key++) {
    int level = UNPACK_LEVEL(*key);
    if (level != prev_level) {
      assert(level > prev_level);

      // Rprintf("L%d -> L%d, key %d\n", prev_level, level, UNPACK_INDEX(*key));

      levels[level].next_key = key;
      levels[prev_level].key_end = key;

      prev_level = level;
    }
  }  

  return levels + top_level;
}


static alignment_result_t align_subtree(
  level_info_t*        level,
  aligned_text_node_t* next_node, 
  int*                 tokens_end,
  int*                 tokens_tier_id,
  int                  parent_column_start, 
  int                  parent_column_end, 
  int                  parent_next_column_start
) {
  uint64_t* next_key = level->next_key;

  // the first emited token is the first node in the subtree
  // it's tag will contain the number of sibling nodes
  aligned_text_node_t* first_sibling_node = next_node;

  // ragged alignment detection
  int next_column_start = parent_column_start;

  // gap detection by counting tokens in column (-1 means first column)
  int n_tokens_per_column = level->n_tokens_per_column;

  // result status (-1: error)
  int status = 0;
 
  // process all columns
  while (next_key != level->key_end && UNPACK_START(*next_key) < parent_next_column_start) {
    // save the next token for rollback
    aligned_text_node_t* first_column_node = next_node;

    // scan the next column at level
    int token_index = UNPACK_INDEX(*next_key);
    int token_start = UNPACK_START(*next_key);
    int token_end   = tokens_end[token_index];

    // column span
    int column_start = token_start;
    int column_end   = token_end;

    int overlap_start = max(parent_column_start, column_start);
    int overlap_end = column_end;

    // ragged alignment detection
    status |= (column_start != next_column_start) ? ALIGNMENT_RESULT_RAGGED : 0;

    // emit the first aligned token
    *(next_node++) = (aligned_text_node_t) {
      .tag = 0, // next child tag
      .level = level->index,
      .token = token_index,
      .tier  = tokens_tier_id[token_index]
    };  

    // scan the rest of the column
    while ((++next_key) != level->key_end) {
      // check that the next token is part of the column
      int token_start = UNPACK_START(*next_key);
      if (token_start > column_end) break;

      int token_index = UNPACK_INDEX(*next_key);
      int token_end   = tokens_end[token_index];

      column_end = max(column_end, token_end);

      overlap_start = max(overlap_start, token_start);
      overlap_end = min(overlap_end, token_end);

      // emit the token
      *(next_node++) = (aligned_text_node_t) {
        .tag   = 1,
        .level = level->index,
        .token = token_index,
        .tier  = tokens_tier_id[token_index]
      };   
    } 

    // validate the column
    if (column_end < parent_column_start) {
      // parent is missing
      //
      //           parent
      //   token
      return (alignment_result_t) { next_node, -1 };
    }

    if (column_end >= parent_next_column_start) {
      if (column_start <= parent_column_end) {
        // parent overlap
        // 
        // parent parent     
        //     token
        return (alignment_result_t) { next_node, -1 };
      }

      // this token belongs to the next parent
      //
      //  parent     parent
      //          token
      //
      // rollback to the start of the column and return to parent
      next_node = first_column_node;
      break;
    }

    if (overlap_start > overlap_end) {
      // bad overlap!
      return (alignment_result_t) { next_node, -1 };
    }

    // ragged alignment detection
    status |= (column_start != overlap_start) ? ALIGNMENT_RESULT_RAGGED : 0;

    // gap detection
    int n_tokens = (int) (next_node - first_column_node);
    n_tokens_per_column = (n_tokens_per_column == -1) ? n_tokens : n_tokens_per_column;
    status |= (n_tokens_per_column != n_tokens) ? ALIGNMENT_RESULT_GAPS : 0;

    // commit the next key
    level->next_key = next_key;

    // increment the column count
    first_sibling_node->tag++;

    // next_key is the next column
    next_column_start = (next_key != level->key_end) ? UNPACK_START(*next_key) : INT_MAX;  
    next_column_start = min(next_column_start, parent_next_column_start);  

    // process the children
    for (level_info_t* child_level = level->first_child; child_level != NULL; child_level = child_level->next_sibling) {
      // Rprintf("checking next child at %d\n", child_level->index);

      alignment_result_t result = align_subtree( 
        child_level, 
        next_node,
        tokens_end,
        tokens_tier_id,
        column_start, 
        column_end, 
        next_column_start
      );

      // error!
      if (result.status < 0) return result;

      next_node = result.nodes;
      status   |= result.status;
    }
  }

  // update the expected token count
  level->n_tokens_per_column = n_tokens_per_column;

  // zero nodes have been commited, there are no tokens at this level
  if (next_node == first_sibling_node) {
    status |= (ALIGNMENT_RESULT_GAPS | ALIGNMENT_RESULT_EMPTY_LEVEL);
  }

  return (alignment_result_t) { next_node, status };
}


alignment_result_t align_interlinear_text(
  interlinear_layout_t* layout,
  int*                  tokens_start,
  int*                  tokens_end,
  int*                  tokens_tier_id,
  int                   base,
  int                   count
) {
  // no data to align
  if (count == 0) return (alignment_result_t) { .nodes = NULL, .status = -1 };

  // step 1: order the tokens by level, then start and index
  uint64_t* keys = arena_alloc(sizeof(uint64_t)*count);
  uint64_t* keys_end = keys + count;

  for (int i = 0; i < count; ++i) {
    int index = base + i;
    // Rprintf("   token %d at tier %d and %d..%d\n", index, tokens_tier_id[index], tokens_start[index], tokens_end[index]);
    // max_level = max(max_level, fmt->tiers[tokens_tier_id[index]].level);
    keys[i] = PACK_KEY(layout->tiers[tokens_tier_id[index]].level, tokens_start[index], index);
  }

  crumsort_uint64(keys, count, NULL);

  // step 2: emit the nodes for the aligned interlinear text tree
  aligned_text_node_t* nodes = arena_alloc(sizeof(aligned_text_node_t)*count);
  alignment_result_t result = align_subtree(
    build_level_info(layout, keys, keys_end), 
    nodes, 
    tokens_end,
    tokens_tier_id,
    // virtual unbounded root column starting at the first token
    UNPACK_START(keys[0]), 
    INT_MAX, 
    INT_MAX
  );  

  // alignment failure — return NULL
  if ((result.status < 0) || (result.nodes != nodes + count)) {
    result.nodes = NULL;
  } else {
    result.nodes = nodes;
  }

  return result;
}
