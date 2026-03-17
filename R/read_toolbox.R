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

    print(result)

    stop()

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
