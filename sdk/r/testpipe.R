testpipe_report <- function(project) {
  lines <- character()
  encode <- function(value) {
    stopifnot(is.character(value), length(value) == 1L, !is.na(value))
    paste(as.character(charToRaw(enc2utf8(value))), collapse = "")
  }
  add <- function(operation, ...) {
    if (is.null(lines)) stop("Report already closed")
    fields <- vapply(list(...), encode, character(1))
    lines <<- c(lines, paste(c(operation, fields), collapse = "\t"))
    invisible(NULL)
  }
  add("create", project)
  list(
    context = function(key, value) add("context", key, value),
    campaign = function(name, revision) add("campaign", name, revision),
    result = function(target, test, outcome, detail = "") add("result", target, test, outcome, detail),
    evidence = function(label, text) add("evidence", label, text),
    assert_equal = function(label, expected, actual) add("assert_equal", label, expected, actual),
    assert_true = function(label, condition) {
      stopifnot(is.logical(condition), length(condition) == 1L, !is.na(condition))
      add("assert_true", label, if (condition) "true" else "false")
    },
    finish = function() {
      add("finish")
      python <- if (.Platform$OS.type == "windows") "python" else "python3"
      # R prepends its own library paths. Let the caller restore the Python
      # runtime's search path for this child without changing the R session.
      environment <- character()
      libraries <- Sys.getenv("TESTPIPE_PYTHON_LIBRARY_PATH")
      if (nzchar(libraries) && .Platform$OS.type != "windows") {
        environment <- paste0("LD_LIBRARY_PATH=", shQuote(libraries))
      }
      result <- system2(python, c("-m", "testpipe_native"), env = environment,
                        input = lines, stdout = TRUE)
      lines <<- NULL
      status <- attr(result, "status")
      if (!is.null(status)) stop("TestPipe status ", status)
      report <- paste(result, collapse = "")
      Encoding(report) <- "UTF-8"
      report
    }
  )
}
