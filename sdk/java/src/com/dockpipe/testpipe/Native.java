package com.dockpipe.testpipe;

import java.lang.foreign.Arena;
import java.lang.foreign.FunctionDescriptor;
import java.lang.foreign.Linker;
import java.lang.foreign.MemoryLayout;
import java.lang.foreign.SymbolLookup;
import java.lang.invoke.MethodHandle;
import java.nio.file.Path;

import static java.lang.foreign.ValueLayout.ADDRESS;
import static java.lang.foreign.ValueLayout.JAVA_INT;

final class Native {
    private static final Linker LINKER = Linker.nativeLinker();
    private static final SymbolLookup LIBRARY = loadLibrary();

    static {
        if ((int) invoke(operation("version")) != 1)
            throw new UnsatisfiedLinkError("TestPipe requires SDK ABI v1");
    }

    static final MethodHandle CREATE = operation("create", ADDRESS, ADDRESS);
    static final MethodHandle CONTEXT = operation("context", ADDRESS, ADDRESS, ADDRESS);
    static final MethodHandle CAMPAIGN = operation("campaign", ADDRESS, ADDRESS, ADDRESS);
    static final MethodHandle RESULT = operation("result", ADDRESS, ADDRESS, ADDRESS, ADDRESS, ADDRESS);
    static final MethodHandle EVIDENCE = operation("evidence", ADDRESS, ADDRESS, ADDRESS);
    static final MethodHandle ASSERT_EQUAL = operation("assert_equal", ADDRESS, ADDRESS, ADDRESS, ADDRESS);
    static final MethodHandle ASSERT_TRUE = operation("assert_true", ADDRESS, ADDRESS, JAVA_INT);
    static final MethodHandle FINISH = operation("finish", ADDRESS, ADDRESS);
    static final MethodHandle DESTROY = bind("destroy", FunctionDescriptor.ofVoid(ADDRESS));

    private Native() { }

    private static SymbolLookup loadLibrary() {
        String path = System.getenv("TESTPIPE_SDK_LIBRARY");
        if (path == null || path.isEmpty()) {
            System.loadLibrary("testpipe_sdk");
            return SymbolLookup.loaderLookup();
        }

        Path library = Path.of(path);
        if (!library.isAbsolute())
            throw new IllegalArgumentException("TESTPIPE_SDK_LIBRARY requires an absolute path");

        return SymbolLookup.libraryLookup(library, Arena.global());
    }

    private static MethodHandle operation(String name, MemoryLayout... parameters) {
        return bind(name, FunctionDescriptor.of(JAVA_INT, parameters));
    }

    private static MethodHandle bind(String name, FunctionDescriptor descriptor) {
        String symbol = "tp_v1_" + name;
        var address = LIBRARY.find(symbol).orElseThrow(() -> new UnsatisfiedLinkError(symbol));
        return LINKER.downcallHandle(address, descriptor);
    }

    static void check(MethodHandle operation, Object... arguments) {
        int status = (int) invoke(operation, arguments);
        if (status != 0)
            throw new TestPipeException(status);
    }

    static Object invoke(MethodHandle operation, Object... arguments) {
        try {
            return operation.invokeWithArguments(arguments);
        } catch (RuntimeException | Error error) {
            throw error;
        } catch (Throwable error) {
            throw new IllegalStateException("Native TestPipe call failed", error);
        }
    }
}
