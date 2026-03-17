# Output:
#
# tibble(
#   # the original line number, empty lines are skipped
#   line = integer(),
#   # line type: 0 means tagged, 1 means untagged, 2 means system (tags starting with _)
#   type = integer(),
#   # record marker id, -1 marks the preamble before the first record marker
#   record_id = integer(),
#   # tag string as factor, levels in the order of tag occurence, record tag is always included first
#   tag = factor(),
#   # number of space-separated tokens in the payload
#   n_tokens = integer(),
#   # text validation flags (bit 1 is set for invalid unicode, bit 2 is set for invalid spacing)
#   n_bad_chars = integer(),
#   # text string
#   text = character()
# )
scan_toolbox_lines <- function(text, record_tag) {
  .Call(ffi_scan_toolbox_lines, text, record_tag)
}


# Tests for scan_toolbox_lines
test_that("scan_toolbox_lines works for a typical correct input", {
  input <- c(
    "\\_a system tag",
    "",
    "\\ref record01",
    "\\data1 aa bb cc",
    "\\data2 xx",
    "",
    "\\ref record02",
    "\\data2 xx"
  )

  expected_output <- tibble::tibble(
    line = c(1, 3, 4, 5, 7, 8),
    type = c(-2, 0, 0, 0, 0, 0),
    record_id = c(-1, 0, 0, 0, 1, 1),
    tag = factor(c(NA, "ref", "data1", "data2", "ref", "data2"), levels = c("ref", "data1", "data2")),
    n_tokens = c(2, 1, 3, 1, 1, 1),
    flags = c(0, 0, 0, 0, 0, 0),
    text = input[nzchar(input)]
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})

test_that("scan_toolbox_lines handles empty input", {
  input <- character(0)

  expected_output <- tibble::tibble(
    line = integer(),
    type = integer(),
    record_id = integer(),
    tag = factor(character(), levels = "ref"),
    n_tokens = integer(),
    flags = integer(),
    text = input[nzchar(input)]
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})

test_that("scan_toolbox_lines handles lines with invalid characters", {
  input <- c(
    "\\data1 aa\tbb cc",  # TAB character in payload
    "\\data2 aa\x80bb cc" # Invalid UTF-8 byte
  )

  expected_output <- tibble::tibble(
    line = c(1, 2),
    type = c(0, 0),
    record_id = c(-1, -1),
    tag = factor(c("data1", "data2"), levels = c("ref", "data1", "data2")),
    n_tokens = c(3, 2),
    flags = c(2, 1),
    text = input[nzchar(input)]
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})

test_that("scan_toolbox_lines handles lines with multiple spaces", {
  input <- c(
    "\\data1  aa  bb   cc",  # Multiple spaces in payload
    "\\data2  xx"
  )

  expected_output <- tibble::tibble(
    line = c(1, 2),
    type = c(0, 0),
    record_id = c(-1, -1),
    tag = factor(c("data1", "data2"), levels = c("ref", "data1", "data2")),
    n_tokens = c(3, 1),
    flags = c(0, 0),
    text = input
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})

test_that("scan_toolbox_lines handles lines with no tags", {
  input <- c(
    "this is just some text",
    "another line without tag"
  )

  expected_output <- tibble::tibble(
    line = c(1, 2),
    type = c(-1, -1),
    record_id = c(-1, -1),
    tag = factor(c(NA, NA), levels = "ref"),
    n_tokens = c(5, 4),
    flags = c(0, 0),
    text = input
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})

test_that("scan_toolbox_lines handles special system tags", {
  input <- c(
    "\\_system special tag",
    "\\data valid data"
  )

  expected_output <- tibble::tibble(
    line = c(1, 2),
    type = c(-2, 0),
    record_id = c(-1, -1),
    tag = factor(c(NA, "data"), levels = c("ref", "data")),
    n_tokens = c(2, 2),
    flags = c(0, 0),
    text = input
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})

test_that("scan_toolbox_lines handles record markers correctly", {
  input <- c(
    "\\ref record01",
    "\\data1 data for record01",
    "\\ref record02",
    "\\data2 data for record02"
  )

  expected_output <- tibble::tibble(
    line = c(1, 2, 3, 4),
    type = c(0, 0, 0, 0),
    record_id = c(0, 0, 1, 1),
    tag = factor(c("ref", "data1", "ref", "data2"), levels = c("ref", "data1", "data2")),
    n_tokens = c(1, 3, 1, 3),
    flags = c(0, 0, 0, 0),
    text = input
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})

test_that("scan_toolbox_lines handles tags with leading spaces", {
  input <- c(
    " \\data1 leading space",
    "\\data2 no leading space"
  )

  expected_output <- tibble::tibble(
    line = c(1, 2),
    type = c(0, 0),
    record_id = c(-1, -1),
    tag = factor(c("data1", "data2"), levels = c("ref", "data1", "data2")),
    n_tokens = c(2, 3),
    flags = c(0, 0),
    text = input
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})


test_that("scan_toolbox_lines handles lines with only whitespace", {
  input <- c(
    "    ",   # Line with spaces only
    "\t\t",  # Line with tabs only
    "\\data1 valid data"
  )

  expected_output <- tibble::tibble(
    line = c(3),
    type = c(0),
    record_id = c(-1),
    tag = factor("data1", levels = c("ref", "data1")),
    n_tokens = c(2),
    flags = c(0),
    text = input[3]
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})

test_that("scan_toolbox_lines handles mixture of valid and invalid UTF-8 characters", {
  input <- c(
    "\\data1 valid data",
    "\\data2 invalid data \x80\x80"  # Invalid UTF-8 bytes
  )

  expected_output <- tibble::tibble(
    line = c(1, 2),
    type = c(0, 0),
    record_id = c(-1, -1),
    tag = factor(c("data1", "data2"), levels = c("ref", "data1", "data2")),
    n_tokens = c(2, 3),
    flags = c(0, 1),
    text = input
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})


test_that("scan_toolbox_lines handles non-standard whitespace characters", {
  input <- c(
    "\\data1 data with non-standard whitespace\u00A0",  # Non-breaking space (U+00A0)
    "\\data2 data with normal space"
  )

  expected_output <- tibble::tibble(
    line = c(1, 2),
    type = c(0, 0),
    record_id = c(-1, -1),
    tag = factor(c("data1", "data2"), levels = c("ref", "data1", "data2")),
    n_tokens = c(4, 4),
    flags = c(2, 0),
    text = input
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})


test_that("scan_toolbox_lines handles multiple record tags in a row", {
  input <- c(
    "\\ref record01",
    "\\ref record02",
    "\\data2 data for record02"
  )

  expected_output <- tibble::tibble(
    line = c(1, 2, 3),
    type = c(0, 0, 0),
    record_id = c(0, 1, 1),
    tag = factor(c("ref", "ref", "data2"), levels = c("ref", "data2")),
    n_tokens = c(1, 1, 3),
    flags = c(0, 0, 0),
    text = input
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})


test_that("scan_toolbox_lines handles empty tags", {
  input <- c(
    "\\  record01",
    "\\  data with empty tag"
  )

  expected_output <- tibble::tibble(
    line = c(1, 2),
    type = c(0, 0),
    record_id = c(-1, -1),
    tag = factor(c("", ""), levels = c("ref", "")),
    n_tokens = c(1, 4),
    flags = c(0, 0),
    text = input
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})

test_that("scan_toolbox_lines correctly detects lines with both non-standard spaces and invalud utf-8", {
  input <- c(
    "\\data1 data with \x80\x80non-standard\twhitespace",
    "\\data2 data with normal space"
  )

  expected_output <- tibble::tibble(
    line = c(1, 2),
    type = c(0, 0),
    record_id = c(-1, -1),
    tag = factor(c("data1", "data2"), levels = c("ref", "data1", "data2")),
    n_tokens = c(4, 4),
    flags = c(3, 0),
    text = input
  )

  expect_equal(scan_toolbox_lines(input, "ref"), expected_output)
})
