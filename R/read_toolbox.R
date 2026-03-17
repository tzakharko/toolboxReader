#' Low-level Toolbox import routine
#'
#' @param con A file connection containing the Toolbox records
#' @param layout A Toolbox file layout descriptor
#'
#' This function is intended for low-level parsing and validation. It attempts to load the
#' toolbox records using best-effort parsing and provides rich parsing status information.
#'
#' @return A named list with four components describing the parsed Toolbox records
#'   and their status:
#'
#'   \describe{
#'     \item{`lines`}{A [tibble][tibble::tibble] with one row per line in the
#'       Toolbox file (excluding blank lines), containing
#'       the following columns:
#'       \describe{
#'         \item{`line`}{(`integer`) The line number in the source file.}
#'         \item{`type`}{(`factor`) The line type, with levels `"system"`,
#'           `"untagged"`, and `"tagged"`.}
#'         \item{`record_id`}{(`integer`) The index of the record the line belongs
#'           to, or `-1` for header lines.}
#'         \item{`tag`}{(`factor`) The tier tag of the line, or `NA` for untagged
#'           and system lines.}
#'         \item{`n_tokens`}{(`integer`) The number of whitespace-delimited tokens
#'           on the line.}
#'         \item{`invalid_unicode`}{(`logical`) Whether the line contains invalid
#'           Unicode characters.}
#'         \item{`invalid_space`}{(`logical`) Whether the line contains invalid
#'           whitespace character.}
#'         \item{`is_unknown_tier`}{(`logical`) Whether the line's tag was not
#'           present in the supplied `layout`.}
#'       }
#'     }
#'     \item{`header`}{(`character`) A character vector containing the raw text
#'       of the Toolbox header lines (all lines up to and including the last
#'       header line).}
#'     \item{`record_info`}{A [tibble][tibble::tibble] with one row per parsed
#'       record, containing the following columns:
#'       \describe{
#'         \item{`id`}{(`character`) The record identifier, taken from the
#'           reference tier.}
#'         \item{`first_line`}{(`integer`) The line number of the first line of
#'           the record.}
#'         \item{`last_line`}{(`integer`) The line number of the last line of
#'           the record.}
#'         \item{`invalid`}{(`logical`) Whether the record is considered invalid
#'           for any reason and could not be parsed properly.}
#'         \item{`invalid_chars`}{(`logical`) Whether the record contains invalid
#'           characters.}
#'         \item{`invalid_tiers`}{(`logical`) Whether the record contains invalid
#'           tier structure.}
#'         \item{`invalid_gloss`}{(`logical`) Whether the record contains an
#'           invalid gloss.}
#'         \item{`missing_gloss`}{(`logical`) Whether the record is missing an
#'           expected gloss.}
#'         \item{`incomplete_gloss`}{(`logical`) Whether the gloss is incomplete
#'           in any respect.}
#'         \item{`incomplete_gloss_tiers`}{(`logical`) Whether the gloss is
#'           incomplete at the tier level.}
#'         \item{`incomplete_gloss_levels`}{(`logical`) Whether the gloss is
#'           incomplete at the level dimension.}
#'         \item{`ragged_gloss_alignment`}{(`logical`) Whether the gloss tokens
#'           are not properly aligned across tiers.}
#'         \item{`unknown_tier`}{(`logical`) Whether the record contains at least
#'           one tier that was not present in the supplied `layout`.}
#'       }
#'     }
#'     \item{`record_data`}{A [data.frame] containing the parsed record data,
#'       structured according to the tier layout provided by the `layout`
#'       parameter.}
#'   }
#'
#' @export
read_toolbox0 <- function(con, layout) {
    # TODO argument checking
    layout <- as_tier_layout(layout)
    text <- readr::read_lines(con)

    # scan and categorize the lines
    lines <- .Call(ffi_scan_toolbox_lines, text, names(layout)[[1L]])

    # extract the header
    header <- local({
      last_header_line <- lines$line[sum(lines$record_id == -1L)]
      text[seq_len(last_header_line)]
    })


  # handle unknown tiers
  tiers <- enumerate_layout_tiers(layout)
  unknown_tiers <- setdiff(levels(lines$tag), tiers$tier)
  if (length(unknown_tiers) > 0) {
    layout <- add_top_level_tiers(layout, unknown_tiers)
    tiers <- enumerate_layout_tiers(layout)
  }
  lines$is_unknown_tier <- as.character(lines$tag) %in% unknown_tiers
  records_with_unknown_tier <- unique(lines$record_id[lines$is_unknown_tier]) + 1L

  # assign the tier ids to each line
  lines$tier_id <- (match(levels(lines$tag), tiers$tier) - 1L)[unclass(lines$tag)]
  lines$is_top_level <- is.na(tiers$level[lines$tier_id + 1L])
  lines$tier_id[lines$type < 0] <- lines$type[lines$type < 0]

  # parse the lines
  result <- .Call(ffi_parse_toolbox, dplyr::filter(lines, is_top_level | n_tokens > 0L), layout, text)

  # process lines
  lines <- dplyr::mutate(lines,
    type = structure(
      1L - type,
      levels = c("system", "untagged", "tagged"),
      class = "factor"
    ),
    invalid_unicode = bitwAnd(flags, 1L) > 0L,
    invalid_space = bitwAnd(flags, 2L) > 0L,
    is_unknown_tier = as.character(tag) %in% unknown_tiers
  ) |>
  dplyr::select(
    line, type, record_id, tag, n_tokens, invalid_unicode, invalid_space, is_unknown_tier
  )

  list(
    lines = lines,
    header = header,
    record_info = dplyr::bind_cols(
      dplyr::select(result, id, first_line, last_line),
      result$status
    ) |>
    dplyr::mutate(
      unknown_tier = vctrs::vec_assign(logical(dplyr::n()), records_with_unknown_tier, TRUE)
    ),
    record_data = result$data
  )
}




#' Read a Toolbox dictionary file
#'
#' @param con A file connection containing the Toolbox dictionary records
#' @param layout A non-empty named list specifying the structure of the
#'   dictionary. Each element should be named after a Toolbox tier tag. The
#'   value of each element controls how the tier is parsed:
#'   \describe{
#'     \item{`character(0)`}{The tier is treated as a scalar field: at most one
#'       value per record is expected. Records with no value will be represented
#'       as `NA_character_`.}
#'     \item{`list()`}{The tier is treated as a vector field: multiple values
#'       per record are allowed. Each record's values are returned as a
#'       `character` vector.}
#'   }
#'   The first element of `layout` is treated as the record marker tier (e.g.
#'   `"lex"`). Any tiers present in the file but not listed in `layout` are
#'   appended to the result as list-columns.
#'
#' @return A [tibble][tibble::tibble] with one row per record and one column
#'   per tier. Columns specified with `character(0)` in `layout` are scalar
#'   `character` vectors; columns specified with `list()` (and any extra tiers
#'   found in the file) are list-columns of `character` vectors.
#'
#' @export
read_toolbox_dictionary <- function(con, layout) {
  text <- readr::read_lines(con)

  rlang::check_required(layout)
  rlang::is_bare_list(layout) && length(layout) > 0L && rlang::is_named(layout) || rlang::abort(
    "`layout` must be a non-empty named list of components"
  )
  for (idx in seq_along(layout)) {
    ptype <- layout[[idx]]

    rlang::is_bare_character(ptype, n = 0L) || (idx > 1L && rlang::is_bare_list(ptype, n = 0L)) || rlang::abort(
      sprintf("`layout$%s` is not a correct specification", names(layout)[[idx]])
    )
  }


  lines <- .Call(ffi_scan_toolbox_lines, text, "lex")

  lines <- vctrs::vec_slice(lines, lines$type == 0 & !is.na(lines$tag))
  all_tags <- levels(lines$tag)

  lines$payload <- sub("^\\s*\\\\\\S+\\s+(.*)\\s*$", "\\1", lines$text, perl = TRUE)
  n_records <- max(0L, lines$record_id[nrow(lines)] + 1L)

  # remove lines with empy payload
  lines <- vctrs::vec_slice(lines, lines$payload != lines$text)

  # we only care about few tags
  lines <- lines[c("record_id", "tag", "payload")]
  tag_values <- vctrs::vec_split(lines[c("record_id", "payload")], lines$tag)
  tag_values <- rlang::set_names(tag_values$val, tag_values$key)

  get_value_for_tag <- function(tag, unnest = FALSE) {
    values <- tag_values[[tag]]

    out <- if (!is.null(values)) {
      sizes <- tabulate(values$record_id + 1L, n_records)
      vctrs::vec_chop(values$payload, sizes = sizes)
    } else {
      sizes <- rep(0L, n_records)
      rep(list(character()), n_records)
    }

    if (isTRUE(unnest)) {
      all(sizes <= 1L) || {
        record_id <- which(sizes > 1L)[[1L]] - 1L
        id <- lines$payload[lines$tag == "lex" & lines$record_id == record_id]

        cli::cli_abort("More than one value for tier {tag} in '\\lex {id}'")
      }

      out[sizes == 0] <- list(NA_character_)
      out <- vctrs::list_unchop(out)
    }

    out
  }

  dict <- vector("list", length(layout)) |> rlang::set_names(names(layout))
  for (idx in seq_along(layout)) {
    ptype <- layout[[idx]]
    nm <- names(layout)[[idx]]

    dict[[idx]] <- get_value_for_tag(nm, unnest = !rlang::is_list(ptype))
  }
  # read all other tiers
  for (tag in setdiff(all_tags, names(dict))) {
    dict[[tag]] <- get_value_for_tag(tag)
  }

  tibble::new_tibble(dict)
}
