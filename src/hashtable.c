#include "hashtable.h"
#include "common.h"
#include "assert.h"
#include "str.h"
#include <stdint.h>


// Hashtable implementation, only the items are visible to the user
//
// The size of the slots array is a power of two, and the capacity of the 
// item arrays is half of that size. Instead of storing the size directly,
// we store the corresponding slot index bitmask (mask = size - 1)
typedef struct {
  int       index;
  uint32_t  hash;
} slot_t;


typedef struct {
  hashtable_t items;
  size_t      mask;
  slot_t*     slots; 
} hashtable_impl_t;


static slot_t* locate_slot_for_key(slot_t* slots, str_t* keys, uint32_t mask, str_t key, uint32_t hash) {
  // locate the slot occupied by key or the first slot where the key can be inserted
  // this assumes that such a slot exists (this is insured by maintaining item count < table size)
  size_t loc = hash & mask;
  for (size_t step = 1; ; loc = (loc + step) & mask, step++) {
    slot_t slot = slots[loc];

    // empty or occupied by key
    if (slot.index < 0 || (slot.hash == hash && str_equal(key, keys[slot.index]))) break;
  } 

  return slots + loc;
}

static void resize_table(hashtable_impl_t* table, size_t size) {
  assert((size & (size - 1)) == 0);
  assert(size < SIZE_T_MAX);

  // allocate new items arrays and copy the data
  str_t* keys   = R_ALLOC(str_t, size/2);
  int*   values = R_ALLOC(int, size/2);
  for (size_t i = 0; i < table->items.count; i++) {
    keys[i]   = table->items.keys[i];
    values[i] = table->items.values[i];
  }

  // allocate and init new slots array
  size_t  mask  = size - 1;
  slot_t* slots = R_ALLOC(slot_t, size);
  for (size_t i = 0; i < size; i++) {
    slots[i] = (slot_t) { .index = -1 };
  }

  // rehash the table
  for (size_t i = 0; i < table->items.count; i++) {
    uint32_t hash = str_hash(keys[i]);
    slot_t*  slot = locate_slot_for_key(slots, keys, mask, keys[i], hash);

    // slot contains the combination of index and hash
    *slot = (slot_t) { .index = (int) i, .hash = hash };
  }

  // set the new table data
  table->items.keys   = keys;
  table->items.values = values;
  table->mask         = mask;
  table->slots        = slots;  
}

hashtable_t* hashtable_new(void) {
  // init empty table storage
  hashtable_impl_t* table = R_ALLOC(hashtable_impl_t, 1);
  (*table) = (hashtable_impl_t) {0};

  // allocate initial storage
  resize_table(table, 256u);

  return (hashtable_t*) table;
}

int hashtable_locate(hashtable_t* table, str_t key) {
  hashtable_impl_t* table0 = (hashtable_impl_t*) table;
  slot_t* slot = locate_slot_for_key(table0->slots, table0->items.keys, table0->mask, key, str_hash(key));

  return slot->index;
}

int hashtable_get_or_set(hashtable_t* table, str_t key, int default_value) {
  hashtable_impl_t* table0 = (hashtable_impl_t*) table;
  uint32_t  hash = str_hash(key);
  slot_t*   slot = locate_slot_for_key(table0->slots, table0->items.keys, table0->mask, key, hash);

  // key exists in table, return the current value
  if (slot->index >= 0) return table0->items.values[slot->index];

  // need to insert the key
  int index = table0->items.count++;
  *slot = (slot_t) {index, hash};
  table0->items.keys[index] = key;
  table0->items.values[index] = default_value;

  // rehash if needed
  if (unlikely(table0->items.count >= (table0->mask + 1)/2)) {
    resize_table(table0, (table0->mask + 1)*2);
  }

  return default_value;
}


int hashtable_set(hashtable_t* table, str_t key, int value) {
  hashtable_impl_t* table0 = (hashtable_impl_t*) table;
  uint32_t  hash = str_hash(key);
  slot_t*   slot = locate_slot_for_key(table0->slots, table0->items.keys, table0->mask, key, hash);

  // need to insert the key
  int index = slot->index;
  if (index < 0) {
    index = table0->items.count++;
    *slot = (slot_t) {index, hash};

    table0->items.keys[index] = key;
    
    // rehash if needed
    if (unlikely(table0->items.count >= (table0->mask + 1)/2)) {
      resize_table(table0, (table0->mask + 1)*2);
    }
  } 

  // set the value
  table0->items.values[index] = value;
  return value;
}

