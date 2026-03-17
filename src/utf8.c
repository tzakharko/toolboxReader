#include "utf8.h"

#include "tbl.h"

#include "vendor/utf8proc/utf8proc.c"

utf8_info_t utf8_scan(const char* cstring) {
  const uint8_t* bytes = (const uint8_t*) cstring;
  utf8_info_t info;

  // one byte codepoint fast path
  if ( *bytes < 0x80 ) {
    info = (utf8_info_t) { .n_bytes = 1, .codepoint = *bytes };
  } else {
    // scan using utf8proc
    info.n_bytes = utf8proc_iterate(bytes, -1, &info.codepoint);    
  }

  // codepoint properties
  if (likely(info.n_bytes > 0)) {
    const utf8proc_property_t* props = utf8proc_get_property(info.codepoint);

    info.width = props->charwidth;
    info.category = props->category;
  } else {
    // invalid codepoint
    info = (utf8_info_t) { 
      .n_bytes = 1, 
      .codepoint = -1, 
      .category = UNICODE_CATEGORY_CN,  
      .width = 1
    };
  }
 
  return info;
}

static const char* get_unicode_category_string(int category) {
  switch(category) {
    case UNICODE_CATEGORY_CN: return "Cn";
    case UNICODE_CATEGORY_LU: return "Lu";
    case UNICODE_CATEGORY_LL: return "Ll";
    case UNICODE_CATEGORY_LT: return "Lt";
    case UNICODE_CATEGORY_LM: return "Lm";
    case UNICODE_CATEGORY_LO: return "Lo";
    case UNICODE_CATEGORY_MN: return "Mn";
    case UNICODE_CATEGORY_MC: return "Mc";
    case UNICODE_CATEGORY_ME: return "Me";
    case UNICODE_CATEGORY_ND: return "Nd";
    case UNICODE_CATEGORY_NL: return "Nl";
    case UNICODE_CATEGORY_NO: return "No";
    case UNICODE_CATEGORY_PC: return "Pc";
    case UNICODE_CATEGORY_PD: return "Pd";
    case UNICODE_CATEGORY_PS: return "Ps";
    case UNICODE_CATEGORY_PE: return "Pe";
    case UNICODE_CATEGORY_PI: return "Pi";
    case UNICODE_CATEGORY_PF: return "Pf";
    case UNICODE_CATEGORY_PO: return "Po";
    case UNICODE_CATEGORY_SM: return "Sm";
    case UNICODE_CATEGORY_SC: return "Sc";
    case UNICODE_CATEGORY_SK: return "Sk";
    case UNICODE_CATEGORY_SO: return "So";
    case UNICODE_CATEGORY_ZS: return "Zs";
    case UNICODE_CATEGORY_ZL: return "Zl";
    case UNICODE_CATEGORY_ZP: return "Zp";
    case UNICODE_CATEGORY_CC: return "Cc";
    case UNICODE_CATEGORY_CF: return "Cf";
    case UNICODE_CATEGORY_CS: return "Cs";
    case UNICODE_CATEGORY_CO: return "Co";
  };

  return NULL;
}


R_FFI SEXP ffi_utf8_enumerate(SEXP strings) {
  assert(TYPEOF(strings) == STRSXP);
  size_t len = XLENGTH(strings);

  static SEXP ptype = NULL;
  if (ptype == NULL) {
    ptype = tbl_make_with_cols(0, 
      "char", STRSXP, 
      "codepoint", INTSXP, 
      "category", STRSXP,
      "width", INTSXP,
      NULL
    );
    R_PreserveObject(ptype);
  }  

  SEXP out = PROTECT(Rf_allocVector(VECSXP, len));

  for (size_t elt = 0; elt < len; elt++) {
    const char* ptr = CHAR(STRING_ELT(strings, elt));

    // count the number of codepoints
    size_t n_codepoints = 0;
    for (const char* p = ptr; *p != 0x00; n_codepoints++) {
      utf8_info_t info = utf8_scan(p);
      p += info.n_bytes;
    }
    
    // build the output tibble
    SEXP tbl = tbl_make_from_ptype(ptype, n_codepoints, NULL);
    SET_VECTOR_ELT(out, elt, tbl);

    struct {
      SEXP chars;
      int* codepoints;
      SEXP categories;
      int* widths;
    } tbl_cols = {
      .chars         = get_named_elt(tbl, "char"),
      .codepoints    = INTEGER(get_named_elt(tbl, "codepoint")),
      .categories    = get_named_elt(tbl, "category"),
      .widths        = INTEGER(get_named_elt(tbl, "width"))
    };

    for (size_t i = 0; i < n_codepoints; i++) {
      utf8_info_t info = utf8_scan(ptr);
      
      // copy codepoint char
      SET_STRING_ELT(tbl_cols.chars, i, Rf_mkCharLen((const char*) ptr, info.n_bytes));

      // set codepoint properties
      if (info.codepoint >= 0) {
        tbl_cols.codepoints[i] = info.codepoint;
        SET_STRING_ELT(tbl_cols.categories, i, Rf_mkChar(get_unicode_category_string(info.category)));
        tbl_cols.widths[i] = info.width;
      } else {        
        // invalid codepoint
        tbl_cols.codepoints[i] = NA_INTEGER;
        SET_STRING_ELT(tbl_cols.categories, i, NA_STRING);
        tbl_cols.widths[i] = NA_INTEGER;
      } 

      ptr += info.n_bytes;
    }
  }

  UNPROTECT(1);
  return out;
}

