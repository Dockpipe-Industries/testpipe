<?php

declare(strict_types=1);

namespace TestPipe;

use FFI;
use FFI\CData;
use LogicException;
use RuntimeException;

require_once __DIR__ . '/TestPipeException.php';

final class Report
{
    private const ABI = <<<'C'
        typedef struct tp_report tp_report;
        uint32_t tp_v1_version(void);
        int32_t tp_v1_create(const char *, tp_report **);
        void tp_v1_destroy(tp_report *);
        int32_t tp_v1_context(tp_report *, const char *, const char *);
        int32_t tp_v1_campaign(tp_report *, const char *, const char *);
        int32_t tp_v1_result(tp_report *, const char *, const char *, const char *, const char *);
        int32_t tp_v1_evidence(tp_report *, const char *, const char *);
        int32_t tp_v1_assert_equal(tp_report *, const char *, const char *, const char *);
        int32_t tp_v1_assert_true(tp_report *, const char *, int32_t);
        int32_t tp_v1_finish(tp_report *, const char **);
        C;

    private readonly FFI $native;
    private ?CData $handle = null;

    public function __construct(string $project)
    {
        $path = getenv('TESTPIPE_SDK_LIBRARY');
        if ($path === false || !self::absolutePath($path)) {
            throw new RuntimeException('Set TESTPIPE_SDK_LIBRARY to an absolute library path');
        }

        $this->native = FFI::cdef(self::ABI, $path);
        if ($this->native->tp_v1_version() !== 1) {
            throw new RuntimeException('Expected TestPipe ABI version 1');
        }

        $out = $this->native->new('tp_report *');
        self::check($this->native->tp_v1_create(self::text($project), FFI::addr($out)));
        $this->handle = $out;
    }

    private function __clone()
    {
    }

    public function __serialize(): array
    {
        throw new LogicException('A TestPipe report owns a native handle. Save the JSON from finish() instead.');
    }

    public function __unserialize(array $data): void
    {
        throw new LogicException('A TestPipe report cannot be unserialized');
    }

    public function __destruct()
    {
        $this->close();
    }

    public function close(): void
    {
        if ($this->handle !== null) {
            $this->native->tp_v1_destroy($this->handle);
            $this->handle = null;
        }
    }

    public function context(string $key, string $value): void
    {
        self::check($this->native->tp_v1_context($this->handle(), self::text($key), self::text($value)));
    }

    public function campaign(string $name, string $revision): void
    {
        self::check($this->native->tp_v1_campaign($this->handle(), self::text($name), self::text($revision)));
    }

    public function result(string $target, string $test, string $outcome, string $detail = ''): void
    {
        self::check($this->native->tp_v1_result(
            $this->handle(),
            self::text($target),
            self::text($test),
            self::text($outcome),
            self::text($detail)
        ));
    }

    public function evidence(string $label, string $text): void
    {
        self::check($this->native->tp_v1_evidence($this->handle(), self::text($label), self::text($text)));
    }

    public function assertEqual(string $label, string $expected, string $actual): void
    {
        self::check($this->native->tp_v1_assert_equal(
            $this->handle(),
            self::text($label),
            self::text($expected),
            self::text($actual)
        ));
    }

    public function assertTrue(string $label, bool $condition): void
    {
        self::check($this->native->tp_v1_assert_true($this->handle(), self::text($label), (int) $condition));
    }

    public function finish(): string
    {
        $out = $this->native->new('const char *');
        self::check($this->native->tp_v1_finish($this->handle(), FFI::addr($out)));
        return FFI::string($out);
    }

    private function handle(): CData
    {
        if ($this->handle === null) {
            throw new TestPipeException(2);
        }
        return $this->handle;
    }

    private static function absolutePath(string $path): bool
    {
        if (PHP_OS_FAMILY === 'Windows') {
            $normalized = str_replace('\\', '/', $path);
            return str_starts_with($normalized, '//') || preg_match('~^[A-Za-z]:/~', $normalized) === 1;
        }
        return str_starts_with($path, '/');
    }

    private static function text(string $value): string
    {
        if (str_contains($value, "\0")) {
            throw new TestPipeException(1);
        }
        return $value;
    }

    private static function check(int $status): void
    {
        if ($status !== 0) {
            throw new TestPipeException($status);
        }
    }
}
