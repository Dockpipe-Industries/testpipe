"""Owned ctypes client and bounded stdin transport for languages without FFI."""
from ctypes import CDLL, POINTER, byref, c_char_p, c_int32, c_uint32, c_void_p
import os
from pathlib import Path
import sys
from threading import RLock


class ReportError(Exception):
    def __init__(self, status):
        self.status = status
        super().__init__(f"TestPipe status {status}")


def check(status):
    if status:
        raise ReportError(status)


def encoded(value):
    if not isinstance(value, str) or "\0" in value:
        raise ReportError(1)
    return value.encode("utf-8")


def load(path):
    library = Path(path or os.environ["TESTPIPE_SDK_LIBRARY"])
    if not library.is_absolute():
        raise ValueError("An absolute TestPipe library path is required")
    api = CDLL(str(library))
    api.tp_v1_version.restype = c_uint32
    api.tp_v1_version.argtypes = []
    if api.tp_v1_version() != 1:
        raise RuntimeError("Incompatible TestPipe SDK")
    api.tp_v1_create.argtypes = [c_char_p, POINTER(c_void_p)]
    api.tp_v1_create.restype = c_int32
    for name, count in [("context", 2), ("campaign", 2), ("result", 4),
                        ("assert_equal", 3), ("evidence", 2)]:
        function = getattr(api, "tp_v1_" + name)
        function.argtypes = [c_void_p] + [c_char_p] * count
        function.restype = c_int32
    api.tp_v1_assert_true.argtypes = [c_void_p, c_char_p, c_int32]
    api.tp_v1_assert_true.restype = c_int32
    api.tp_v1_finish.argtypes = [c_void_p, POINTER(c_char_p)]
    api.tp_v1_finish.restype = c_int32
    api.tp_v1_destroy.argtypes = [c_void_p]
    api.tp_v1_destroy.restype = None
    return api


class Report:
    """Use as a context manager. finish returns an independent UTF-8 string."""

    def __init__(self, project, library=None):
        self._api = load(library)
        self._lock = RLock()
        self._handle = c_void_p()
        check(self._api.tp_v1_create(encoded(project), byref(self._handle)))

    def __enter__(self):
        return self

    def __exit__(self, *error):
        self.close()

    def close(self):
        with self._lock:
            if self._handle:
                self._api.tp_v1_destroy(self._handle)
                self._handle = c_void_p()

    def _invoke(self, function, *args):
        with self._lock:
            if not self._handle:
                raise ReportError(2)
            check(function(self._handle, *args))
            return self

    def context(self, key, value):
        return self._invoke(self._api.tp_v1_context, encoded(key), encoded(value))

    def campaign(self, name, revision):
        return self._invoke(self._api.tp_v1_campaign, encoded(name), encoded(revision))

    def result(self, target, test, outcome, detail=""):
        return self._invoke(self._api.tp_v1_result, encoded(target), encoded(test),
                            encoded(outcome), encoded(detail))

    def evidence(self, label, text):
        return self._invoke(self._api.tp_v1_evidence, encoded(label), encoded(text))

    def assert_equal(self, label, expected, actual):
        return self._invoke(self._api.tp_v1_assert_equal, encoded(label),
                            encoded(expected), encoded(actual))

    def assert_true(self, label, condition):
        if type(condition) is not bool:
            raise ReportError(1)
        return self._invoke(self._api.tp_v1_assert_true, encoded(label), int(condition))

    def finish(self):
        with self._lock:
            output = c_char_p()
            self._invoke(self._api.tp_v1_finish, byref(output))
            return output.value.decode("utf-8")


def stream(source):
    """One operation per line, followed by tab-separated hex UTF-8 arguments."""
    operations = {
        "context": (Report.context, 2),
        "campaign": (Report.campaign, 2),
        "result": (Report.result, 4),
        "evidence": (Report.evidence, 2),
        "assert_equal": (Report.assert_equal, 3),
        "assert_true": (Report.assert_true, 2),
    }
    report = None
    try:
        while True:
            line = source.readline(524352)
            if not line.endswith(b"\n"):
                raise ReportError(1)
            command, *fields = line.rstrip(b"\r\n").decode("ascii").split("\t")
            args = [bytes.fromhex(field).decode("utf-8") for field in fields]
            if report is None:
                if command != "create" or len(args) != 1:
                    raise ReportError(1)
                report = Report(args[0])
            elif command == "finish" and not args:
                if source.read(1):
                    raise ReportError(1)
                return report.finish()
            else:
                function, count = operations.get(command, (None, -1))
                if len(args) != count:
                    raise ReportError(1)
                if command == "assert_true":
                    if args[1] not in ("true", "false"):
                        raise ReportError(1)
                    args[1] = args[1] == "true"
                function(report, *args)
    finally:
        if report is not None:
            report.close()


if __name__ == "__main__":
    try:
        sys.stdout.buffer.write(stream(sys.stdin.buffer).encode("utf-8") + b"\n")
    except ReportError as error:
        sys.exit(error.status)
    except ValueError:
        sys.exit(1)
