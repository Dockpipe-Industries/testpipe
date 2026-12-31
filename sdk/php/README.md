# TestPipe for PHP

Use PHP CLI 8.1 or later with the FFI extension. Point
`TESTPIPE_SDK_LIBRARY` to the absolute path of a trusted TestPipe ABI v1
shared library matching the PHP architecture. For example, from the repository
root on Linux, with `prefix` set to the SDK installation directory, run

```sh
export TESTPIPE_SDK_LIBRARY="$prefix/lib/libtestpipe_sdk.so"
php -d ffi.enable=true sdk/php/example.php
php -d ffi.enable=true sdk/php/test.php
```

The CLI flag enables FFI only for that invocation. Use trusted scripts and
library paths. Load `Report.php` next to `TestPipeException.php` and create
a `TestPipe\Report` as in [the example](example.php). Each report owns one
native handle. Call `close()` in a `finally` block to release it promptly.

Use `declare(strict_types=1)` to enforce the parameter types at the call site.
Pass UTF-8 strings without embedded NULs. `assertTrue` takes a boolean and
`assertEqual` compares strings. Each assertion adds evidence to the latest
result. A mismatch marks that result failed and leaves the report open.
The example deliberately exercises that path.

`finish()` freezes the report and returns a PHP-owned JSON string. You may
repeat it until closing, then keep the copied string. Catch
`TestPipe\TestPipeException` and read `getCode()` for invalid input (1),
invalid state (2), duplicates (3), capacity (4) or an internal error (5).
Discard the report after an internal error.
