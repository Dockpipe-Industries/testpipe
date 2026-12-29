"""TestPipe schema 1 reporting. The caller owns the output stream."""
from dataclasses import asdict, dataclass, field
from typing import List, Literal

Outcome = Literal["passed", "failed", "skipped", "blocked", "timeout", "unknown"]


@dataclass
class Evidence:
    label: str
    text: str


@dataclass
class Result:
    target: str
    test: str
    outcome: Outcome
    evidence: List[Evidence] = field(default_factory=list)


def report(project: str, results: List[Result]) -> dict:
    return {"schema": 1, "project": project, "results": [asdict(row) for row in results]}
