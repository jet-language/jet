"""Supply stdout and stderr from the requested side of the leader's exit."""
import os
import signal
import sys
import time
from pathlib import Path

state, who, ending = sys.argv[1:]
parent, leader = os.getppid(), os.getpid()
Path("pid").write_text(str(leader))


def wait_for(name):
    for _ in range(500):
        if Path(name).exists():
            return
        time.sleep(.002)
    Path("blocked").touch()
    os._exit(2)


if who == "two":
    wait_for("first")
    wait_for("second")
os.write(1, b"out")
os.write(2, b"err")
if state != "alive":
    r, w = os.pipe()
    if os.fork():
        os.close(w)
        os._exit(0 if os.read(r, 1) == b"x" else 2)
    os.setsid()
    os.write(w, b"x")
    for _ in range(500):
        if not Path("/proc", str(leader)).exists():
            break
        time.sleep(.002)
    else:
        os._exit(3)

try:
    if state == "queued":
        for fd in [1, 2]:
            os.write(fd, b"q" * 32768)
    if state == "trickle":
        os.write(1, b"t")
        os.write(2, b"t")
    Path("ready").touch()
    if who == "root" and ending == "cancel":
        os.kill(parent, signal.SIGUSR1)
    if state == "trickle":
        for _ in range(20):
            time.sleep(.006)
            os.write(1, b"t")
            os.write(2, b"t")
    if ending in ("eof", "untimed") or (who == "two" and ending in ("scope", "cancel")):
        if ending not in ("eof", "untimed"):
            wait_for("continue")
        time.sleep(.20 if ending == "untimed" else .10)
        os.write(1, b"!")
        os.write(2, b"?")
    else:
        # A late EOF would let a broken collector finish. Flag it instead
        # of hanging the suite when the collector waits for the writer.
        wait_for("release")
except BrokenPipeError:
    pass
os._exit(0)
