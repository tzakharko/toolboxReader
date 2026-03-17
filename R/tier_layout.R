as_tier_layout <- function(
  x,
  ...,
  .arg = rlang::caller_arg(x),
  .env = parent.frame(),
  .call = rlang::frame_call(.env)
) {
  # forward the error reporting to the calling frame
  layout_error <- function(...) {
    msg <- cli::format_error(c(
      "invalid tier layout descriptor",
      ...,
      if (rlang::is_call_simple(.call)) c(
        "",
        "see {.code ?{rlang::call_name(.call)}} for more information on tier layout"
      )
    ), .envir = parent.frame())

    # we inject the abort() call into the parent function exit handler
    # this creates a clean error trace
    rlang::inject(on.exit({
      msg <- !!msg
      rlang::abort(msg)
    }), .env)
    rlang::return_from(.env)
  }

  # actual parser
  as_tier_layout <- function(x, path, tiers) {
    rlang::is_bare_list(x) || layout_error(
      "!" = "named list expected, got {.code {(path)} = {rlang::as_label(x)}}"
    )

    length(x) > 0L || layout_error(
      "!" = "empty tier list {.code {(path)} = list()}"
    )

    # obtain the names and make them syntactically valid symbol names
    nms <- rlang::names2(x)
    nms <- ifelse(nms == "" | nms == make.names(nms), nms, paste0("`", nms, "`"))

    # validate all enries
    for (i in seq_along(x)) {
      (tier <- nms[[i]]) != "" || layout_error(
        "!" = "missing tier name at {.code {.path}$..{i}}"
      )

      tiers <- vctrs::vec_rbind(tiers, vctrs::data_frame(tier = tier, path = path))
      !vctrs::vec_duplicate_any(tiers$tier) || layout_error(
        "!" = {
          dups <- unique(paste0(tiers$path, "$", tiers$tier)[vctrs::vec_duplicate_detect(tiers$tier)])
          "duplicate tier name at {.code {dups}}"
        }
      )

      val <- x[[i]]
      x[[i]] <- if (rlang::is_bare_list(val)) {
        vctrs::list_of(as_tier_layout(val, paste0(path, "$", tier), tiers))
      } else
      if (rlang::is_bare_character(val, 0L) || identical(val, "")) {
        character()
      } else {
        path <- paste0(path, "$", tier)
        layout_error(
          "!" = "unknown tier kind at {.code {path} = {rlang::as_label(val)}}",
          "i" = "use {.code {path} = character()} to specify an annotation tiers",
          "i" = "use {.code {path} = list(...)} to specify a nested annotation levels"
        )
      }
    }

    tibble::new_tibble(x, 0L)
  }

  layout <- as_tier_layout(x, .arg, vctrs::data_frame(tier = character(), path = character()))
  length(layout) >= 1L && rlang::is_bare_character(layout[[1]]) || layout_error(
    "record marker expected"
  )

  layout
}

enumerate_layout_tiers  <- function(layout) {
  .Call(ffi_enumerate_interlinear_text_tiers, layout)
}

add_top_level_tiers <- function(layout, tiers) {
  vctrs::data_frame(
    layout,
    !!!rlang::rep_named(tiers, list(character()))
  )
}
