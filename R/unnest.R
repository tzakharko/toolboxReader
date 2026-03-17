unnest0 <- function(data, ..., .ids = FALSE) {
  # add global ids
  ids  <- tibble::tibble(.record = seq_len(nrow(data)))

  # list columns to unnest
  to_unnest <- which(sapply(data, is.list))
  stopifnot(nrow(data) > 0L)

  # TODO: use record in record, recursive unnesting, name resolution? 
  level_names <- rep("", ncol(data)) 

  # unnest all columns
  while (length(to_unnest) > 0L) {
    # column to unnest
    i   <- to_unnest[[1L]]
    col_name <- names(data)[i]

    # split the data into (..i), i, (i...)
    head <- seq_len(i - 1L)
    col <- data[[i]]
    tail <- seq_len(ncol(data) - i) + i

    # unnest the column (empty entries are replaced by NAs)
    col_sizes <- vctrs::list_sizes(col)
    col[col_sizes == 0L] <- list(NA)
    col_sizes[col_sizes == 0L] <- 1L

    col <- tibble::as_tibble(vctrs::list_unchop(col))


    # update the level names
    level_names <- c(level_names[head], rep(names(data)[i], ncol(col)), level_names[tail])    

    # replicate the data frame rows to match the unnested column
    ii <- rep(seq_along(col_sizes), col_sizes)
    data_head <- vctrs::vec_slice(data[head], ii)
    data_tail <- vctrs::vec_slice(data[tail], ii)

    
    # rebuilt the data frame
    data <- vctrs::vec_cbind(data_head, col, data_tail, .name_repair = "minimal")

    # update the nested column list
    to_unnest <- c(ncol(data_head) + which(sapply(col, is.list)), to_unnest[-1L] + ncol(col) - 1L)

    # add the id
    idname <- paste0(".", col_name)
    ids <- vctrs::vec_cbind(vctrs::vec_slice(ids, ii), tibble::tibble("{idname}" := seq_len(nrow(col))))
  }

  # if there are any duplicates, resolve them using level names
  if (any(duplicated(names(data))))  {
    i <- which(level_names != "")
    names(data)[i] <- paste0(level_names[i], ".", names(data)[i])
  }

  if (.ids) vctrs::vec_cbind(ids, data) else data
}