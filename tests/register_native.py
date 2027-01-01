"""Register the exported application's native qualification suites in a separate CTest directory."""
import argparse
from pathlib import Path
import sys


def argument(path: Path) -> str:
    """Use CMake bracket arguments so paths remain literal on every host."""
    value = path.resolve(strict=True).as_posix()
    separator = "="
    while f"]{separator}]" in value:
        separator += "="
    return f"[{separator}[{value}]{separator}]"


def register(binary: Path, destination: Path) -> None:
    tests = Path(__file__).resolve().parent
    destination.mkdir(parents=True, exist_ok=True)
    suites = ("test", "package", "report", "native_command", "native_widgets", "adapter_text", "explorer")
    commands = []
    for suite in suites:
        arguments = (Path(sys.executable), tests / f"{suite}.py", binary)
        command = " ".join(argument(path) for path in arguments)
        commands.append(f"add_test({suite} {command})")
        commands.append(f"set_tests_properties({suite} PROPERTIES TIMEOUT 300)")
    (destination / "CTestTestfile.cmake").write_text("\n".join(commands) + "\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("destination", type=Path)
    options = parser.parse_args()
    register(options.binary, options.destination)
