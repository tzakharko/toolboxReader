test_layout <- list(
  ref = character(),
  ELANBegin = character(),
  ELANEnd = character(),
  ELANParticipant = character(),
  tx = character(),
  words = list(
    gw = character(),
    morphemes = list(
      mph = character(),
      mgl = character()
    )
  ),
  eng = character()
)

test_that("read_toolbox0() can read simple records", {
  expect_no_condition(out <- read_toolbox0(I(r"{
  \_sh v3.0  400  Test
  \_DateStampHasFourDigitYear

  \ref test.1
  \ELANBegin 00:02:25.703
  \ELANEnd 00:02:28.885
  \ELANParticipant X
  \tx aaa bbbb
  \gw  AAA  BBB   BB
  \mph aaa  b     bb
  \mgl xxx  yy    zz
  \eng this is a test
  }"), test_layout))


  expect_equal(out$record_data, tibble::tibble(
    ref = "test.1",
    ELANBegin = "00:02:25.703",
    ELANEnd = "00:02:28.885",
    ELANParticipant = "X",
    tx = "aaa bbbb",
    words = vctrs::list_of(
      tibble::tibble(
        gw = c("AAA", "BBB", "BB"),
        morphemes = vctrs::list_of(
          tibble::tibble(
            mph = "aaa",
            mgl = "xxx"
          ),
          tibble::tibble(
            mph = "b",
            mgl = "yy"
          ),
          tibble::tibble(
            mph = "bb",
            mgl = "zz"
          )
        )
      )
    ),
    eng = "this is a test"
  ))
})

test_that("read_toolbox0() can read multiple records", {
  expect_no_condition(out <- read_toolbox0(I(r"{
  \_sh v3.0  400  Test
  \_DateStampHasFourDigitYear

  \ref test.1
  \ELANBegin 00:02:25.703
  \ELANEnd 00:02:28.885
  \ELANParticipant X
  \tx aaa bbbb
  \gw  AAA  BBB   BB
  \mph aaa  b     bb
  \mgl xxx  yy    zz
  \eng this is a test

  \ref test.2
  \ELANBegin 00:05:25.703
  \ELANEnd 00:010:28.885
  \ELANParticipant Y
  \tx aaa bbb
  \gw  AAA  BBB
  \mph aaa  b
  \mgl xxx  yy
  \eng this is another test
  }"), test_layout))


  expect_equal(out$record_data, tibble::tibble(
    ref = c("test.1", "test.2"),
    ELANBegin = c("00:02:25.703", "00:05:25.703"),
    ELANEnd = c("00:02:28.885", "00:010:28.885"),
    ELANParticipant = c("X", "Y"),
    tx = c("aaa bbbb", "aaa bbb"),
    words = vctrs::list_of(
      tibble::tibble(
        gw = c("AAA", "BBB", "BB"),
        morphemes = vctrs::list_of(
          tibble::tibble(
            mph = "aaa",
            mgl = "xxx"
          ),
          tibble::tibble(
            mph = "b",
            mgl = "yy"
          ),
          tibble::tibble(
            mph = "bb",
            mgl = "zz"
          )
        )
      ),
      tibble::tibble(
        gw = c("AAA", "BBB"),
        morphemes = vctrs::list_of(
          tibble::tibble(
            mph = "aaa",
            mgl = "xxx"
          ),
          tibble::tibble(
            mph = "b",
            mgl = "yy"
          )
        )
      )
    ),
    eng = c("this is a test", "this is another test")
  ))

})


test_that("read_toolbox0() can detect records with missing word level", {
  expect_no_condition(out <- read_toolbox0(I(r"{
  \_sh v3.0  400  Test
  \_DateStampHasFourDigitYear

  \ref test.1
  \ELANBegin 00:02:25.703
  \ELANEnd 00:02:28.885
  \ELANParticipant X
  \tx aaa bbbb
  \gw
  \mph aaa  b     bb
  \mgl xxx  yy    zz
  \eng this is a test
  }"), test_layout))

  expect_equal(out$record_data, tibble::tibble(
    ref = "test.1",
    ELANBegin = "00:02:25.703",
    ELANEnd = "00:02:28.885",
    ELANParticipant = "X",
    tx = "aaa bbbb",
    words = vctrs::list_of(NULL, .ptype = tibble::tibble(
      gw = character(),
      morphemes = vctrs::list_of(.ptype = tibble::tibble(
        mph = character(),
        mgl = character()
      ))
    )),
    eng = "this is a test"
  ))

  expect_true(out$record_info$invalid[[1]])
  expect_true(out$record_info$invalid_tiers[[1]])
})
