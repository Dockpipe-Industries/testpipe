# TestPipe for Ruby

Use Ruby 3.0 or later with Fiddle and JSON. Point `TESTPIPE_SDK_LIBRARY` to
the absolute path of a trusted TestPipe ABI v1 shared library for your platform
and Ruby architecture. For example, from the repository root on Linux, with
`prefix` set to the SDK installation directory, run

```sh
export TESTPIPE_SDK_LIBRARY="$prefix/lib/libtestpipe_sdk.so"
ruby sdk/ruby/example.rb
ruby sdk/ruby/test.rb
```

Require `testpipe.rb` and use `TestPipe::Report.open(project)` with a block
as in [the example](example.rb). The block always releases the native handle,
including when an exception escapes. If you use `Report.new`, call `close` in
an `ensure` clause. Keep a separate report per producer.

Use strings for names, outcomes, evidence and equality comparisons. The wrapper
encodes them as UTF-8 and rejects embedded NULs. Pass a Ruby boolean to
`assert_true`. Assertions append evidence to the most recent result. The
example deliberately compares unequal values so the second result fails.
A failed assertion still lets you record more evidence.

`finish` freezes the report and returns a Ruby-owned JSON string that remains
valid after closing. Repeated calls before close return the same content.
Rescue `TestPipe::Error` and read `status` for invalid input (1), invalid state
(2), duplicates (3), capacity (4) or an internal error (5). Discard the
report after an internal error.
