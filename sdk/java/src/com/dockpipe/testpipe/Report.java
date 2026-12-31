package com.dockpipe.testpipe;

import java.lang.foreign.Arena;
import java.lang.foreign.MemorySegment;
import java.nio.charset.StandardCharsets;
import java.util.Locale;
import java.util.Objects;

import static java.lang.foreign.ValueLayout.ADDRESS;

/** Owns a single report. Use try-with-resources to release its native storage. */
public final class Report implements AutoCloseable {
    private static final long MAX_JSON_BYTES = 32L * 1024 * 1024;
    private MemorySegment handle;

    public Report(String project) {
        try (var arena = Arena.ofConfined()) {
            var output = arena.allocate(ADDRESS);
            Native.check(Native.CREATE, text(arena, project), output);
            handle = pointer(output);
        }
    }

    public synchronized void context(String key, String value) {
        try (var arena = Arena.ofConfined()) {
            Native.check(Native.CONTEXT, requireHandle(), text(arena, key), text(arena, value));
        }
    }

    public synchronized void campaign(String name, String revision) {
        try (var arena = Arena.ofConfined()) {
            Native.check(Native.CAMPAIGN, requireHandle(), text(arena, name), text(arena, revision));
        }
    }

    public void result(String target, String test, Outcome outcome) {
        result(target, test, outcome, "");
    }

    public synchronized void result(String target, String test, Outcome outcome, String detail) {
        try (var arena = Arena.ofConfined()) {
            var status = outcome.name().toLowerCase(Locale.ROOT);
            Native.check(Native.RESULT, requireHandle(), text(arena, target), text(arena, test),
                text(arena, status), text(arena, detail));
        }
    }

    public synchronized void evidence(String label, String value) {
        try (var arena = Arena.ofConfined()) {
            Native.check(Native.EVIDENCE, requireHandle(), text(arena, label), text(arena, value));
        }
    }

    public synchronized void assertEqual(String label, String expected, String actual) {
        try (var arena = Arena.ofConfined()) {
            Native.check(Native.ASSERT_EQUAL, requireHandle(), text(arena, label),
                text(arena, expected), text(arena, actual));
        }
    }

    public synchronized void assertTrue(String label, boolean condition) {
        try (var arena = Arena.ofConfined()) {
            Native.check(Native.ASSERT_TRUE, requireHandle(), text(arena, label), condition ? 1 : 0);
        }
    }

    public synchronized String finish() {
        try (var arena = Arena.ofConfined()) {
            var output = arena.allocate(ADDRESS);
            Native.check(Native.FINISH, requireHandle(), output);
            // Copy the borrowed C string while the report is still open.
            return pointer(output).reinterpret(MAX_JSON_BYTES).getString(0, StandardCharsets.UTF_8);
        }
    }

    @Override
    public synchronized void close() {
        if (handle != null) {
            Native.invoke(Native.DESTROY, handle);
            handle = null;
        }
    }

    private MemorySegment requireHandle() {
        if (handle == null)
            throw new IllegalStateException("Report is closed");

        return handle;
    }

    private static MemorySegment pointer(MemorySegment output) {
        var pointer = output.get(ADDRESS, 0);
        if (pointer.equals(MemorySegment.NULL))
            throw new TestPipeException(TestPipeException.INTERNAL);

        return pointer;
    }

    private static MemorySegment text(Arena arena, String value) {
        Objects.requireNonNull(value);
        if (value.indexOf('\0') >= 0 || !StandardCharsets.UTF_8.newEncoder().canEncode(value))
            throw new IllegalArgumentException("TestPipe strings require valid Unicode without NUL");

        return arena.allocateFrom(value, StandardCharsets.UTF_8);
    }
}
