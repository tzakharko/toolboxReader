/*
 * A simple str_t->int hashtable with quadratic probing
 *
 */ 
#ifndef HASHTABLE_H
#define HASHTABLE_H

#include "common.h"
#include "str.h"


typedef struct {
  size_t count;
  str_t* keys;
  int*   values;  
} hashtable_t;


hashtable_t* hashtable_new(void);
int          hashtable_locate(hashtable_t* table, str_t key);
int          hashtable_get_or_set(hashtable_t* table, str_t key, int value);
int          hashtable_set(hashtable_t* table, str_t key, int value);

#endif 