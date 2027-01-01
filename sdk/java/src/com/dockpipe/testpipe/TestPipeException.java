package com.dockpipe.testpipe;

public final class TestPipeException extends RuntimeException {
    private static final long serialVersionUID = 1L;

    public static final int INVALID = 1;
    public static final int STATE = 2;
    public static final int DUPLICATE = 3;
    public static final int CAPACITY = 4;
    public static final int INTERNAL = 5;

    private final int status;

    TestPipeException(int status) {
        super("Native TestPipe operation failed with status " + status);
        this.status = status;
    }

    public int status() {
        return status;
    }
}
