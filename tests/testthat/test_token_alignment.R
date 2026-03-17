# utility that calls the C routine
make_token_aligner <- function(format) {
  tiers <- .Call(ffi_enumerate_interlinear_text_tiers, format)

  # the aligner function
  function(...) {
    # tokenize the lines
    text   <- rlang::list2(...)
    tokens <- purrr::imap(text, function(text, tier) {
      matches <- gregexpr("\\<[a-zA-Z0-9]+\\>", text)[[1L]]
      start <- as.integer(matches)
      end   <- start + attr(matches, "match.length")

      tibble::tibble(
        tier = tier,
        start = start,
        end = end,
        token = purrr::map2_chr(start, end - 1L, function(s, e) substr(text, s, e))
      )
    })

    tokens <- vctrs::vec_rbind(!!!tokens)

    # map the tiers to the tier ids
    tokens$tier_id <- match(tokens$tier, tiers$tier, nomatch = NA_integer_) - 1L
    stopifnot(!anyNA(tokens$tier_id))

    # align the tokens and return the unnested table
    out <- .Call(ffi_align_tokens, tokens, format)
    unnest0(out)
  }
}


align_tokens <- make_token_aligner(
  tibble::tibble(
    A = character(),
    L2 = vctrs::list_of(tibble::tibble(
      a = character(),
      b = character()
    )),
    B = character()
  )
)



test_that("Interlinear text is aligned correctly", {
  expect_no_warning(out <- align_tokens(
    A = "AAAAA   BBBB",
    B = "XXXX    YY",
    a = "a1 a2   a3 a4 a5",
    b = "b1 b2   b3 b4 b5"
  ))

  expect_equal(out, tibble::tribble(
    ~ A,       ~ a,    ~ b,     ~ B,
      "AAAAA",   "a1",   "b1",    "XXXX",
      "AAAAA",   "a2",   "b2",    "XXXX",
      "BBBB",    "a3",   "b3",    "YY",
      "BBBB",    "a4",   "b4",    "YY",
      "BBBB",    "a5",   "b5",    "YY"
    )
  )
})


test_that("Gaps in the interlinear text are detected correctly", {
  expect_warning(out <- align_tokens(
    A = "AAAAA   BBBB",
    B = "XXXX    YY",
    a = "a1      a3 a4 a5",
    b = "b1 b2   b3    b5"
  ), "gaps in interlinear text")

  expect_equal(out, tibble::tribble(
    ~ A,       ~ a,    ~ b,     ~ B,
      "AAAAA",   "a1",   "b1",    "XXXX",
      "AAAAA",    NA ,   "b2",    "XXXX",
      "BBBB",    "a3",   "b3",    "YY",
      "BBBB",    "a4",    NA ,    "YY",
      "BBBB",    "a5",   "b5",    "YY"
    )
  )
})


test_that("Partially aligned interlinear text is processed correctly", {
  expect_warning(out <- align_tokens(
    A = "AAAAA     BBBB",
    B = "XXXX      YY",
    a = " a1 a2     a3 a4   a5",
    b = "b1   b2   b3   b4 b5"
  ), "ragged alignment in interlinear text")

  expect_equal(out, tibble::tribble(
    ~ A,       ~ a,    ~ b,     ~ B,
      "AAAAA",   "a1",   "b1",    "XXXX",
      "AAAAA",   "a2" ,  "b2",    "XXXX",
      "BBBB",    "a3",   "b3",    "YY",
      "BBBB",    "a4",   "b4",    "YY",
      "BBBB",    "a5",   "b5",    "YY"
    )
  )
})


test_that("Partially aligned interlinear text with gaps is processed correctly", {
  expect_warning(expect_warning(out <- align_tokens(
    A = "AAAAA     BBBB",
    B = "XXXX      YY",
    a = " a1 a2        a4   a5",
    b = "b1   b2   b3   b4 b5"
  ), "gaps in interlinear text"), "ragged alignment in interlinear text")

  expect_equal(out, tibble::tribble(
    ~ A,       ~ a,    ~ b,     ~ B,
      "AAAAA",   "a1",   "b1",    "XXXX",
      "AAAAA",   "a2",   "b2",    "XXXX",
      "BBBB",     NA ,   "b3",    "YY",
      "BBBB",    "a4",   "b4",    "YY",
      "BBBB",    "a5",   "b5",    "YY"
    )
  )
})


test_that("Gaps in levels are recognized correctly", {
  expect_warning(expect_warning(out <- align_tokens(
    A = "AAAAA     BBBB",
    B = "XXXX      YY",
    a = "a1 a2       ",
    b = "b1 b2       "
  ), "gaps in interlinear text"), "empty levels in interlinear text")

  expect_equal(out, tibble::tribble(
    ~ A,       ~ a,    ~ b,     ~ B,
      "AAAAA",   "a1",   "b1",    "XXXX",
      "AAAAA",   "a2",   "b2",    "XXXX",
      "BBBB",     NA ,    NA ,    "YY"
    )
  )
})
