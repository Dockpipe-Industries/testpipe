"""Emit versioned native bindings and installed examples from the ABI description."""
import json
from pathlib import Path


SDK = Path(__file__).resolve().parents[1]
ABI = json.loads((SDK / "abi-v1.json").read_text())
PREFIX = ABI["prefix"]
HANDLE = ABI["handle"]
OPERATIONS = ABI["operations"]
EXAMPLE = json.loads((SDK / "examples/thermal.json").read_text())


def parameters(op):
    fields = []
    if op != "create":
        fields.append(f"{HANDLE} *self")
    for field in OPERATIONS[op]:
        kind = "int32_t " if field == "condition" else "const char *"
        fields.append(kind + field)
    if op == "create":
        fields.append(f"{HANDLE} **output")
    if op == "finish":
        fields.append("const char **output")
    return ", ".join(fields)


def c_header():
    yield "#pragma once"
    yield "#include <stdint.h>"
    yield "#if defined(_WIN32) && defined(TP_BUILD)"
    yield "#define TP_API __declspec(dllexport)"
    yield "#elif defined(_WIN32)"
    yield "#define TP_API __declspec(dllimport)"
    yield "#else"
    yield '#define TP_API __attribute__((visibility("default")))'
    yield "#endif"
    yield "#ifdef __cplusplus"
    yield 'extern "C" {'
    yield "#endif"
    yield f"typedef struct {HANDLE} {HANDLE};"
    for number, error in enumerate(ABI["errors"]):
        yield f"#define TP_{error.upper()} {number}"
    yield f"TP_API uint32_t {PREFIX}version(void);"
    for op in OPERATIONS:
        yield f"TP_API int32_t {PREFIX}{op}({parameters(op)});"
    yield f"TP_API void {PREFIX}destroy({HANDLE} *self);"
    yield "#ifdef __cplusplus"
    yield "}"
    yield "#endif"


def owner():
    yield "#if defined(_WIN32)"
    yield "#include <windows.h>"
    yield "#define TP_OWNER GetCurrentThreadId()"
    yield "#elif defined(__APPLE__)"
    yield "#include <pthread.h>"
    yield "#define TP_OWNER reinterpret_cast<unsigned long>(pthread_self())"
    yield "#else"
    yield "#include <pthread.h>"
    yield "#define TP_OWNER pthread_self()"
    yield "#endif"


def native_abi():
    """Marshal C parameters into an arena. PipeLang owns all state transitions."""
    yield '#include "testpipe.h"'
    yield '#include <pipelang/native_document.hpp>'
    yield '#include <memory>'
    yield from owner()
    yield 'using Arena = pipelang::native::JsonDocument;'
    yield 'extern "C" int tp_apply(unsigned long, Arena*, int, int) noexcept;'
    yield f"struct {HANDLE} final : Arena {{"
    yield "    int state = Object();"
    yield "    bool poisoned = false;"
    yield "    std::string snapshot;"
    yield "    using Arena::values;"
    yield "};"
    yield f'uint32_t {PREFIX}version(void) {{ return {ABI["version"]}; }}'
    yield f"void {PREFIX}destroy({HANDLE} *self) {{ delete self; }}"
    for op, fields in OPERATIONS.items():
        yield f"int32_t {PREFIX}{op}({parameters(op)}) {{"
        if op in ("create", "finish"):
            yield "    if (!output) return TP_INVALID;"
            yield "    *output = nullptr;"
        if op != "create":
            yield "    if (!self) return TP_INVALID;"
            yield "    if (self->poisoned) return TP_INTERNAL;"
        if op == "finish":
            yield "    if (!self->snapshot.empty()) {"
            yield "        *output = self->snapshot.c_str();"
            yield "        return TP_OK;"
            yield "    }"
        elif op != "create":
            yield "    if (!self->snapshot.empty()) return TP_STATE;"
        yield "    try {"
        for field in fields:
            if field == "condition":
                yield "        if (condition != 0 && condition != 1) return TP_INVALID;"
            else:
                yield f"        if (!{field}) return TP_INVALID;"
                yield f"        size_t {field}Size = 0;"
                yield f"        while ({field}[{field}Size])"
                yield f"            if (++{field}Size > 65536) return TP_CAPACITY;"
        if op == "create":
            yield f"        auto storage = std::make_unique<{HANDLE}>();"
            yield "        auto self = storage.get();"
        parts = op.split("_")
        operation = parts[0] + "".join(word.title() for word in parts[1:])
        yield f'        nlohmann::json input = {{{{"op", "{operation}"}}}};'
        for key, field in zip("abcd", fields, strict=False):
            value = 'condition ? "true" : "false"' if field == "condition" else field
            yield f'        input["{key}"] = {value};'
        yield "        (void)input.dump(); // Strict UTF-8 validation before mutation."
        yield "        const auto size = self->values.size();"
        yield "        const int request = self->put(std::move(input));"
        yield "        const int status = tp_apply(TP_OWNER, self, self->state, request);"
        yield "        if (status < 0) {"
        yield "            self->poisoned = true;"
        yield "            return TP_INTERNAL;"
        yield "        }"
        yield "        if (status != TP_OK) {"
        yield "            self->values.resize(size);"
        yield "            return status;"
        yield "        }"
        if op == "create":
            yield "        *output = storage.release();"
        if op == "finish":
            key = ABI["stateOutput"]
            yield f'        self->snapshot = self->values.at(self->state).at("{key}").dump();'
            yield "        *output = self->snapshot.c_str();"
        yield "        return TP_OK;"
        yield "    } catch (const nlohmann::json::type_error&) {"
        yield "        return TP_INVALID;"
        yield "    } catch (...) {"
        if op != "create":
            yield "        self->poisoned = true;"
        yield "        return TP_INTERNAL;"
        yield "    }"
        yield "}"


def cpp_header():
    yield "#pragma once"
    yield '#include "testpipe.h"'
    for header in ("memory", "stdexcept", "string", "string_view"):
        yield f"#include <{header}>"
    yield "namespace testpipe {"
    yield "struct Error final : std::runtime_error {"
    yield "    int status;"
    yield '    explicit Error(int value) : std::runtime_error("TestPipe error " + std::to_string(value)), status(value) {}'
    yield "};"
    name = ABI["class"]
    yield f"class {name} final {{"
    yield f"    std::unique_ptr<{HANDLE}, decltype(&{PREFIX}destroy)> handle{{nullptr, &{PREFIX}destroy}};"
    yield "    static void check(int status) {"
    yield "        if (status != TP_OK) throw Error(status);"
    yield "    }"
    yield "    static std::string checked_text(std::string_view value) {"
    yield "        if (value.find(char(0)) != value.npos) throw Error(TP_INVALID);"
    yield "        return std::string(value);"
    yield "    }"
    yield "public:"
    for op, fields in OPERATIONS.items():
        args = []
        params = []
        for field in fields:
            kind = "bool" if field == "condition" else "std::string_view"
            params.append(f"{kind} {field}")
            args.append(field if kind == "bool" else f"checked_text({field}).c_str()")
        if op == "create":
            method = f"explicit {name}"
            args.append("&out")
        elif op == "finish":
            method = "std::string finish"
            args = ["handle.get()", "&out"]
        else:
            method = f"{name}& {op}"
            args.insert(0, "handle.get()")
        yield f"    {method}({', '.join(params)}) {{"
        if op == "create":
            yield f"        if ({PREFIX}version() != {ABI['version']}) throw Error(TP_INTERNAL);"
            yield f"        {HANDLE} *out = nullptr;"
        if op == "finish":
            yield "        const char *out = nullptr;"
        yield f"        check({PREFIX}{op}({', '.join(args)}));"
        if op == "create":
            yield "        handle.reset(out);"
        elif op == "finish":
            yield "        return std::string(out);"
        else:
            yield "        return *this;"
        yield "    }"
    yield "};"
    yield "}"


def example(language):
    cpp = language == "cpp"
    yield '#include "testpipe.hpp"' if cpp else '#include "testpipe.h"'
    yield "#include <stdio.h>"
    if language == "pipe":
        yield from owner()
        yield 'extern "C" int tp_thermal(unsigned long, tp_report*) noexcept;'
    yield "int main(void) {"
    if not cpp:
        yield f"    {HANDLE} *report = NULL;"
        yield "    const char *result = NULL;"
        yield "    int status = TP_OK;"
    for op, *fields in EXAMPLE:
        args = [json.dumps(value, ensure_ascii=False) for value in fields]
        if cpp:
            if op == "create":
                yield f"    testpipe::{ABI['class']} report({args[0]});"
            elif op == "finish":
                yield "    puts(report.finish().c_str());"
            else:
                yield f"    report.{op}({', '.join(args)});"
            continue
        if op == "create":
            args.append("&report")
        elif op == "finish":
            args = ["report", "&result"]
        elif language == "pipe":
            continue
        else:
            args.insert(0, "report")
        yield f"    if (!status) status = {PREFIX}{op}({', '.join(args)});"
        if op == "create" and language == "pipe":
            yield "    if (!status) status = tp_thermal(TP_OWNER, report);"
    if cpp:
        yield "    return 0;"
    else:
        yield "    if (!status) puts(result);"
        yield f"    {PREFIX}destroy(report);"
        yield "    return status;"
    yield "}"


def generate(out):
    for file, lines in {
        "testpipe.h": c_header(),
        "testpipe.hpp": cpp_header(),
        "abi.cpp": native_abi(),
        "thermal.c": example("c"),
        "thermal.cpp": example("cpp"),
        "consumer.cpp": example("pipe"),
    }.items():
        (out / file).write_text("\n".join(lines) + "\n", encoding="utf-8")
