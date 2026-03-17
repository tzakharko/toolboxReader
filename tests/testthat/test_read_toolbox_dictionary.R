test_that("read_toolbox_dictionary() works", {
  out <- read_toolbox_dictionary(I(r"{
    \_sh v3.0  864  Dictionary

    \lex a
    \id JOS126
    \alt ũʔ
    \alt ũ
    \alt u
    \mis ũu
    \ps interj
    \mtyp stem
    \ge nah
    \gn अ
    \lg C
    \ed JOS
    \dt 06/Jan/2015
    \qst

    \lex a
    \id 2545
    \ps n
    \mtyp stem
    \ge a.letter
    \seme the vowel [a]
    \gn आ
    \lg N
    \ed SES/ROS
    \dt 07/Nov/2008
    \qst
  }"), list(lex = character(), id = character(), alt = list(), mis = character()))

  expect_equal(out, tibble::tibble(
    lex = c("a", "a"),
    id = c("JOS126", "2545"),
    alt = list(c("ũʔ", "ũ", "u"), character()),
    mis = c("ũu", NA_character_),
    ps = list("interj", "n"),
    mtyp = list("stem", "stem"),
    ge = list("nah", "a.letter"),
    gn = list("अ", "आ"),
    lg = list("C", "N"),
    ed = list("JOS", "SES/ROS"),
    dt = list("06/Jan/2015", "07/Nov/2008"),
    qst = list(character(), character()),
    seme = list(character(), "the vowel [a]")
  ))

})
