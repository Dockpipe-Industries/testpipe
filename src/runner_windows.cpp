#include "results.hpp"
#include <windows.h>
#include <algorithm>
#include <memory>
#include <system_error>

namespace dashboard {
namespace {
struct Close {
    void operator()(HANDLE handle) const {
        if (handle != INVALID_HANDLE_VALUE)
            CloseHandle(handle);
    }
};
using Handle = std::unique_ptr<void, Close>;

[[noreturn]] void fail(const char* operation) {
    throw std::system_error(GetLastError(), std::system_category(), operation);
}

// Quote for the Windows C runtime. Backslashes before quotes and the closing
// delimiter must be doubled. No command interpreter participates.
std::wstring quote(const std::wstring& argument) {
    if (!argument.empty() && argument.find_first_of(L" \t\n\v\"") == std::wstring::npos)
        return argument;

    std::wstring result = L"\"";
    size_t slashes = 0;
    for (wchar_t ch : argument) {
        if (ch == L'\\') {
            ++slashes;
            continue;
        }
        if (ch == L'"')
            result.append(slashes + 1, L'\\');
        result.append(slashes, L'\\');
        slashes = 0;
        result += ch;
    }
    result.append(slashes * 2, L'\\');
    result += L'"';
    return result;
}

void drain(HANDLE pipe, std::string& output, bool& truncated) {
    char buffer[8192];
    for (int batch = 0; batch < 32; ++batch) {
        DWORD available = 0;
        if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr)) {
            if (GetLastError() == ERROR_BROKEN_PIPE)
                return;
            fail("Read test pipe status");
        }
        if (!available)
            return;
        DWORD count = 0;
        if (!ReadFile(pipe, buffer, std::min<DWORD>(available, sizeof(buffer)), &count, nullptr))
            fail("Read test output");
        auto keep = std::min<size_t>(count, 65536 - output.size());
        output.append(buffer, keep);
        if (count > keep)
            truncated = true;
    }
}
}

Result execute(const fs::path& root, const Test& test) {
    const auto executable = fs::u8path(test.argv.front());
    std::wstring command;
    for (const auto& arg : test.argv) {
        if (!command.empty())
            command += L' ';
        command += quote(fs::u8path(arg).native());
    }

    Handle job(CreateJobObjectW(nullptr, nullptr));
    if (!job)
        fail("Create test job");
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
        fail("Configure test job");

    SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE reader = nullptr;
    HANDLE writer = nullptr;
    if (!CreatePipe(&reader, &writer, &attributes, 0))
        fail("Create test pipe");
    Handle inputPipe(reader);
    Handle outputPipe(writer);
    if (!SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0))
        fail("Configure test pipe");
    Handle input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             &attributes, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (input.get() == INVALID_HANDLE_VALUE)
        fail("Open null input");

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = input.get();
    startup.hStdOutput = writer;
    startup.hStdError = writer;
    PROCESS_INFORMATION info{};
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE,
                        CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, root.c_str(), &startup, &info))
        fail("Create test process");
    Handle process(info.hProcess);
    Handle thread(info.hThread);
    outputPipe.reset();
    if (!AssignProcessToJobObject(job.get(), process.get())) {
        auto error = GetLastError();
        TerminateProcess(process.get(), 1);
        throw std::system_error(error, std::system_category(), "Assign test job");
    }
    const auto deadline = GetTickCount64() + test.seconds * 1000;
    if (ResumeThread(thread.get()) == static_cast<DWORD>(-1))
        fail("Resume test process");

    bool expired = false;
    bool truncated = false;
    std::string log;
    for (;;) {
        drain(reader, log, truncated);
        auto state = WaitForSingleObject(process.get(), 5);
        if (state == WAIT_OBJECT_0)
            break;
        if (state == WAIT_FAILED)
            fail("Wait for test");
        if (GetTickCount64() >= deadline) {
            expired = true;
            break;
        }
    }
    job.reset();
    drain(reader, log, truncated);
    if (truncated)
        log += "\n[output truncated]";
    DWORD code = 0;
    if (!GetExitCodeProcess(process.get(), &code))
        fail("Get test exit code");
    auto outcome = code == 0 ? Outcome::passed : Outcome::failed;
    std::string detail = "Exit " + std::to_string(code);
    if (expired) {
        outcome = Outcome::timeout;
        detail = "Exceeded " + std::to_string(test.seconds) + " seconds";
    }
    return {"local", test.id, outcome, detail, {{"Combined output", log}}};
}
}
