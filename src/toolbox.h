#ifndef TOOLBOX_H
#define TOOLBOX_H

#include "common.h"

// toolbox tag markers
enum TOOLBOX_LINE_TYPE {
  LINE_TAGGED   = 0,
  LINE_UNTAGGED = -1,
  LINE_SYSTEM   = -2
};

// text validation flags
#define TEXT_CONTAINS_INVALID_UNICODE 1
#define TEXT_CONTAINS_INVALID_SPACING 2

R_FFI SEXP ffi_scan_toolbox_lines(SEXP text, SEXP record_tag);
R_FFI SEXP ffi_tokenize_toolbox_lines(SEXP lines);
R_FFI SEXP ffi_parse_toolbox(SEXP lines_tbl, SEXP fmt_ptype, SEXP text);


#endif // TOOLBOX_H
