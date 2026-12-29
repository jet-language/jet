"""Run each provider boundary in a fresh private directory per tier."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def snapshot(path):
    info = path.lstat()
    return info.st_ino, info.st_mode, info.st_mtime_ns, info.st_ctime_ns, path.read_bytes()


def check(program, tier):
    work = Path(tempfile.mkdtemp(dir=".")).resolve()
    (work / "main.jet").write_bytes(Path(program + ".jet").read_bytes())
    if program == "otlp":
        planted = work / "planted.jsonl"
        planted.write_bytes(b"unchanged\n")
        before = snapshot(planted)
    result = subprocess.run(
        ["jet", "run", "-O" + str(tier), "main.jet"], cwd=work,
        env=dict(os.environ, HOME=str(work), NO_COLOR="1"),
        text=True, capture_output=True, timeout=240,
    )
    assert result.returncode == 0, result
    if program == "otlp":
        assert result.stdout == "exporter refused once\n", result
        assert snapshot(planted) == before, result
        assert not (work / "  planted.jsonl  ").exists(), result
        rows = [json.loads(line) for line in (work / "active.jsonl").read_text().splitlines()]
        assert [(row["level"], row["body"]) for row in rows] == [
            ("info", "before"),
            ("error", "log.otlp_file: `planted.jsonl` is unsupported by this file stand-in; use BufferLogger"),
            ("info", "after"),
        ], rows
    else:
        assert result.stdout == "deferred open refused once\n", result
        assert (work / "orders.db").is_file(), result
    print(program, tier, "verified")


if not __debug__ or sys.argv[1:] not in (["otlp"], ["pool"]):
    raise SystemExit("expected otlp or pool with assertions enabled")
for tier in range(3):
    check(sys.argv[1], tier)
