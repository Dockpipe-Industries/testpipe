import { isAbsolute } from "node:path";
import koffi from "koffi";

export type Outcome = "passed" | "failed" | "skipped" | "blocked" | "timeout" | "unknown";

export enum ErrorCode {
    Invalid = 1,
    State = 2,
    Duplicate = 3,
    Capacity = 4,
    Internal = 5
}

export class TestPipeError extends Error {
    constructor(readonly code: ErrorCode) {
        super(`TestPipe operation failed (${ErrorCode[code] ?? code})`);
        this.name = "TestPipeError";
    }
}

function loadSdk() {
    const path = process.env.TESTPIPE_SDK_LIBRARY;
    if (!path || !isAbsolute(path))
        throw new Error("Set TESTPIPE_SDK_LIBRARY to the absolute path of the native library.");

    const library = koffi.load(path);
    const version = library.func("tp_v1_version", "uint32_t", []);
    if (version() !== 1)
        throw new Error("TestPipe requires SDK ABI v1.");

    const report = koffi.pointer(koffi.opaque());
    const reportOut = koffi.out(koffi.pointer(report));
    const jsonOut = koffi.out(koffi.pointer("str"));

    return {
        create: library.func("tp_v1_create", "int32_t", ["str", reportOut]),
        context: library.func("tp_v1_context", "int32_t", [report, "str", "str"]),
        campaign: library.func("tp_v1_campaign", "int32_t", [report, "str", "str"]),
        result: library.func("tp_v1_result", "int32_t", [report, "str", "str", "str", "str"]),
        evidence: library.func("tp_v1_evidence", "int32_t", [report, "str", "str"]),
        assertEqual: library.func("tp_v1_assert_equal", "int32_t", [report, "str", "str", "str"]),
        assertTrue: library.func("tp_v1_assert_true", "int32_t", [report, "str", "int32_t"]),
        finish: library.func("tp_v1_finish", "int32_t", [report, jsonOut]),
        destroy: library.func("tp_v1_destroy", "void", [report])
    };
}

const native = loadSdk();

function check(status: number): void {
    if (status !== 0)
        throw new TestPipeError(status);
}

function text(value: string): string {
    if (typeof value !== "string" || value.includes("\0") || !value.isWellFormed())
        throw new TypeError("TestPipe requires a valid Unicode string without NUL.");

    return value;
}

/** Owns one native report. Use a TypeScript using declaration or call close in finally. */
export class Report implements Disposable {
    #handle: bigint | null;

    constructor(project: string) {
        const output: [bigint | null] = [null];
        check(native.create(text(project), output));
        if (!output[0])
            throw new TestPipeError(ErrorCode.Internal);

        this.#handle = output[0];
    }

    #requireHandle(): bigint {
        if (this.#handle === null)
            throw new Error("Report is closed.");

        return this.#handle;
    }

    context(key: string, value: string): void {
        check(native.context(this.#requireHandle(), text(key), text(value)));
    }

    campaign(name: string, revision: string): void {
        check(native.campaign(this.#requireHandle(), text(name), text(revision)));
    }

    result(target: string, test: string, outcome: Outcome, detail = ""): void {
        check(native.result(this.#requireHandle(), text(target), text(test), text(outcome), text(detail)));
    }

    evidence(label: string, value: string): void {
        check(native.evidence(this.#requireHandle(), text(label), text(value)));
    }

    assertEqual(label: string, expected: string, actual: string): void {
        check(native.assertEqual(this.#requireHandle(), text(label), text(expected), text(actual)));
    }

    assertTrue(label: string, condition: boolean): void {
        if (typeof condition !== "boolean")
            throw new TypeError("TestPipe requires a boolean condition.");

        check(native.assertTrue(this.#requireHandle(), text(label), condition ? 1 : 0));
    }

    finish(): string {
        // The output type asks Koffi to copy the borrowed UTF-8 string into JS.
        const output: [string | null] = [null];
        check(native.finish(this.#requireHandle(), output));
        if (output[0] === null)
            throw new TestPipeError(ErrorCode.Internal);

        return output[0];
    }

    close(): void {
        if (this.#handle !== null) {
            native.destroy(this.#handle);
            this.#handle = null;
        }
    }

    [Symbol.dispose](): void {
        this.close();
    }
}
