/*
 * Intelinear text alignment
 *
 * The token aligner consumes a list of tokens and produces a tree structure,
 * where each node represents a token such that the child tokens are aligned
 * with their parent tokens. Furthermore, sibling nodes are ordered with respect
 * to their spatial occurence (first child represents the left-most token in the
 * alighment hierarchy, last child represents the right-most one etc.).
 *
 * -- Example interlinear text input (index indicates the annotation level)
 *
 *    aaaaaaa.0                                  aaaaaaa.0
 *    bbbbbbb.0                                      │
 *    A.1      C.1  D.1      ----->              bbbbbbb.0
 *    B.1           E.1                    /         |         \     
 *    a.2 c.2  e.2                      A.1         C.1        D.1
 *    b.2 d.2  f.2                       │           │          │
 *                                      B.1          │         E.1
 *                                       │  ╲        │
 *                                      a.2  c.2    e.2
 *                                       │    |      │
 *                                      b.2  d.2    f.2
 *
 *
 * -- Tree encoding
 *
 * The tree is stored as a linear sequence of nodes in depth-first order.
 * The relationship between the nodes is stored implicitly via the annotation
 * tier ids and their relationship (e.g. we know that C.1 cannot be under A.1
 * because they are at the same tier level). The full structure can be easily
 * recovered by walking the linear sequence and tracking the last seen token
 * for each annotation level and tier. This is how the above example is
 * encoded linearly:
 *
 *   aaaaaaa.0  bbbbbbb.0  A.1  B.1  a.2  b.2  c.2  d.2  C.1  e.2  f.2
 *   D.1  E.1
 *
 * The tree itself can be trivially constructed by sorting the tokens by
 * start offset (left-most token first), breaking tie by the annotation
 * level (top to bottom) and line of occurence (first to last). Most of the
 * routine logic therefore deals with alignment error detection and reporting.
 * We use a scanline algorithm here, moving from top to bottom and left to right
 * and checkign for alignment violations.
 *
 * While the linear encoding is sufficient to completely describe the alignment
 * structure, some useful operations (like determining the number of children
 * for a node, which we need to allocate data frames of correct size) require
 * multiple traversals. We can improve the cost of these operations by tagging
 * each node with cardinality information. There are three tags:
 *
 *  FIRST_CHILD(int n_sibings) — this node is a first child in a subtree
 *  NEXT_CHILD                 - this node is the next child in a subtree
 *  ONLY_CHILD                 - this node is the single child
 *
 * FIRST_CHILD/NEXT_CHILD are relevant for efficient tree traversal; the parent
 * will be a token from a higher annotation level.
 *
 * The cardinality tag itself can be efficiently encoded as a single int, here
 * (int) 0 represents NEXT_CHILD and positive number represents FIRST_CHILD(n_siblings)
 * and ONLY_CHILD. We do not need to distinguish betwen ONLY_CHILD and FIRST_CHILD(1),
 * therefore both are represented simply as (int) 1.
 *
 * With cardinality tag, the above example is encoded in the following manner:
 *
 *   1:aaaaaaa.0  1:bbbbbbb.0  3:A.1  1:B.1  2:a.2  1:b.2  0:c.2 1:d.2
 *   0:C.1 1:e.2  1:f.2 0:D.1  1:E.1
 *
 */
#ifndef ALIGN_INTERLINEAR_TEXT_H
#define ALIGN_INTERLINEAR_TEXT_H

#include "common.h"
#include "interlinear_layout.h"
#include <assert.h>
#include <limits.h>

typedef struct {
  int tag;
  int level;
  int token;
  int tier;
} aligned_text_node_t;


typedef struct {
  aligned_text_node_t* nodes;
  int                  status;
} alignment_result_t; 



#define ALIGNMENT_RESULT_GAPS        1 // at least one gap that spans an entire level
#define ALIGNMENT_RESULT_EMPTY_LEVEL 2 // at least one gap that spans an entire level
#define ALIGNMENT_RESULT_RAGGED      4 // tokens are not left-aligned



// it is assumed that we don't have overlapping tokens in the same tier!
alignment_result_t align_interlinear_text(
  interlinear_layout_t* layout,
  int*                  tokens_start,
  int*                  tokens_end,
  int*                  tokens_tier_id,
  int                   base,
  int                   count
);


#endif 