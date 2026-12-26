"""Reap escaped writers and report all failed cells, including hung waits."""
import ctypes
import os
import subprocess
import sys
import tempfile
from pathlib import Path

executable = Path(sys.argv[1]).resolve()
writer = Path("writer.py").resolve()
if ctypes.CDLL(None).prctl(36, 1, 0, 0, 0) != 0:  # PR_SET_CHILD_SUBREAPER
    raise RuntimeError("cannot adopt the escaped writers")


def expected(state, who, ending):
    data = {"alive": "", "open": "", "queued": "q" * 32768, "trickle": "t" * 21}[state]
    complete = f"complete out{data}! err{data}?"
    first = {"eof": complete, "timeout": f"timeout out{data} err{data}",
             "untimed": complete, "cancel": "canceled", "scope": "deadline"}[ending]
    if who == "two":
        return first + " / " + (complete if ending in ("cancel", "scope") else first)
    return first


def check(state, who, ending, folder):
    try:
        result = subprocess.run([executable, state, who, ending, writer], cwd=folder,
                                capture_output=True, text=True, timeout=5)
    finally:
        (folder / "release").touch()
        statuses = []
        while True:
            try:
                statuses.append(os.waitpid(-1, 0)[1])
            except ChildProcessError:
                break
    if result.returncode or result.stderr:
        return f"exit {result.returncode} {result.stderr[:120]}"
    if not (folder / "ready").exists():
        return "requested state not reached"
    if (folder / "blocked").exists():
        return "writer had to break the wait"
    if statuses != ([] if state == "alive" else [0]):
        return f"unreaped leader or writer failure {statuses}"
    if ending == "timeout" and state == "trickle":
        # The scheduler may deliver only a prefix by the deadline. Both
        # aliases must see the same bytes and neither may see a late suffix.
        parts = result.stdout.removesuffix("\n").split(" / ")
        if len(parts) != (2 if who == "two" else 1) or len(set(parts)) != 1:
            return "timeout receipts disagree"
        tokens = parts[0].split()
        if (len(tokens) == 3 and tokens[0] == "timeout" and
                all(text.startswith(head) and (head + "t" * 21).startswith(text)
                    for text, head in zip(tokens[1:], ("out", "err")))):
            return
    if result.stdout != expected(state, who, ending) + "\n":
        return f"unexpected result {result.stdout[:50]!r} ({len(result.stdout)} bytes)"


tested = 0
failed = 0
for state in ("alive", "open", "queued", "trickle"):
    for who in ("one", "two", "root"):
        for ending in ("eof", "timeout", "untimed", "cancel", "scope"):
            if (state == "alive" and ending == "untimed") or (who == "root" and ending == "scope"):
                continue
            tested += 1
            with tempfile.TemporaryDirectory(dir=".") as scratch:
                try:
                    problem = check(state, who, ending, Path(scratch))
                except subprocess.TimeoutExpired:
                    problem = "wait hung"
                if problem:
                    failed += 1
                    print(state, who, ending, problem, flush=True)
print(f"{tested} waits, {failed} failures")
sys.exit(int(failed != 0))
