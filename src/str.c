#include <string.h>

#include "str.h"

// Various constructors
SEXP str_into_charsxp(str_t str) {
  if (str.len == 0) return str.ptr == NULL ? R_NaString : R_BlankString;

  assert(str.ptr != NULL);
  return Rf_mkCharLenCE(str.ptr, str.len, CE_UTF8);
}

SEXP str_into_strsxp(str_t str) {
  SEXP out = PROTECT(Rf_allocVector(STRSXP, 1));
  SET_STRING_ELT(out, 0, str_into_charsxp(str));
  UNPROTECT(1);

  return out;
}

str_t str_clone_leaking(str_t str) {
  if (str.len == 0) return (str_t) { .ptr = NULL, .len = 0 };

  char* ptr = R_ALLOC(char, str.len); 
  memcpy(ptr, str.ptr, sizeof(char)*str.len);

  return make_str(ptr, str.len);
}

// Hashing (we use a simple dbj2 hash implementation)
uint32_t str_hash(str_t str) {
  uint32_t hash = 5381;

  const unsigned char* ptr = (unsigned char*) str.ptr;

  for (size_t len = str.len; len > 0; len--, ptr++) {
      hash = ((hash << 5) + hash) + *ptr;
  }

  return hash;
}


// murmurhash2 (64 bit)
uint32_t str_hash1(str_t str) {
  const uint64_t m = 0xc6a4a7935bd1e995LLU;
  const int r = 47;

  uint64_t h = str.len * m;

  const uint64_t * data = (const uint64_t *) str.ptr;
  const uint64_t * end = data + (str.len/8);

  while(data != end)
  {
    uint64_t k = *data++;

    k *= m; 
    k ^= k >> r; 
    k *= m; 
    
    h ^= k;
    h *= m; 
  }

  const unsigned char * data2 = (const unsigned char*)data;

  switch(str.len & 7)
  {
  case 7: h ^= ((uint64_t) data2[6]) << 48;
  case 6: h ^= ((uint64_t) data2[5]) << 40;
  case 5: h ^= ((uint64_t) data2[4]) << 32;
  case 4: h ^= ((uint64_t) data2[3]) << 24;
  case 3: h ^= ((uint64_t) data2[2]) << 16;
  case 2: h ^= ((uint64_t) data2[1]) << 8;
  case 1: h ^= ((uint64_t) data2[0]);
          h *= m;
  };
 
  h ^= h >> r;
  h *= m;
  h ^= h >> r;

  //return ((uint32_t) h) ^ ((uint32_t) (h >> 32u));
  return (uint32_t) h;
}

// murmurhash2 (32 bit)
uint32_t str_hash2(str_t str) {
  const uint32_t m = 0x5bd1e995;
  const int r = 24;

  uint32_t h = str.len;

  /* Mix 4 bytes at a time into the hash */

  const uint32_t * data = (const uint32_t *) str.ptr;
  const uint32_t * end = data + (str.len/4);

  while(data != end)
  {
    uint32_t k = *data++;

    k *= m;
    k ^= k >> r;
    k *= m;

    h *= m;
    h ^= k;    
  }


  /* Handle the last few bytes of the input array  */
  const unsigned char * data2 = (const unsigned char*)data;

  switch(str.len & 3)
  {
  case 3: h ^= data2[2] << 16;
  case 2: h ^= data2[1] << 8;
  case 1: h ^= data2[0];
  };

  /* Do a few final mixes of the hash to ensure the last few
  // bytes are well-incorporated.  */
  h *= m;
  h ^= h >> r; //13;
  h *= m;
  h ^= h >> r; // 15;



  return h;
}


// murmurhash3 (32 bit)
static inline uint32_t rotl32 ( uint32_t x, int8_t r )
{
  return (x << r) | (x >> (32 - r));
}

static inline uint32_t fmix32 ( uint32_t h )
{
  h ^= h >> 16;
  h *= 0x85ebca6b;
  h ^= h >> 13;
  h *= 0xc2b2ae35;
  h ^= h >> 16;

  return h;
}

uint32_t str_hash3(str_t str) {
  const uint8_t * data = (const uint8_t*) str.ptr;
  const size_t nblocks = str.len / 4;

  uint32_t h1 = 0;

  const uint32_t c1 = 0xcc9e2d51;
  const uint32_t c2 = 0x1b873593;

  //----------
  // body

  const uint32_t * blocks = (const uint32_t *)(data + nblocks*4);

  for(int i = -nblocks; i; i++)
  {
    uint32_t k1 = blocks[i];

    k1 *= c1;
    k1 = rotl32(k1,15);
    k1 *= c2;
    
    h1 ^= k1;
    h1 = rotl32(h1,13); 
    h1 = h1*5+0xe6546b64;
  }

  //----------
  // tail

  const uint8_t * tail = (const uint8_t*)(data + nblocks*4);

  uint32_t k1 = 0;

  switch(str.len & 3)
  {
  case 3: k1 ^= tail[2] << 16;
  case 2: k1 ^= tail[1] << 8;
  case 1: k1 ^= tail[0];
          k1 *= c1; k1 = rotl32(k1,15); k1 *= c2; h1 ^= k1;
  };

  //----------
  // finalization

  h1 ^= str.len;
  h1 = fmix32(h1);

  return h1;
}


// murmurhash2 (32 bit)
uint32_t str_hash4(str_t str) {
  const uint32_t m = 0x5bd1e995;
  const int r = 24;

  uint32_t h = str.len;

  /* Mix 4 bytes at a time into the hash */

  const uint32_t * data = (const uint32_t *) str.ptr;
  const uint32_t * end = data + (str.len/4);

  while(data != end)
  {
    uint32_t k = *data++;

    k *= m;
    k ^= k >> r;
    k *= m;

    h *= m;
    h ^= k;    
  }

  /* Handle the last few bytes of the input array  */
  const unsigned char * data2 = (const unsigned char*)data;

  uint32_t k = data2[0];
  switch(str.len & 3)
  {
  case 3: k |= data2[2] << 16;
  case 2: k |= data2[1] << 8;
          k *= m;
          k ^= k >> r;
          k *= m;
  };

  h *= m;
  h ^= k;    

  // final mix
  h *= m;
  h ^= h >> r; 

  return h;
}
