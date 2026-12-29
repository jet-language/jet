"""Each case owns its planting, including its HOME and temporary directory."""
import json
import os
from pathlib import Path
import stat
import struct
import subprocess
import sys
import tempfile


def snapshot(root):
    entries = {}
    for child in sorted(root.rglob("*")):
        info = child.lstat()
        if child.is_symlink():
            value = os.readlink(child)
        elif stat.S_ISREG(info.st_mode):
            value = child.read_bytes()
        else:
            value = None
        entries[str(child.relative_to(root))] = (
            info.st_ino, info.st_mode, info.st_nlink, info.st_size,
            info.st_mtime_ns, info.st_ctime_ns, value)
    return entries


def check(program, tier):
    work = Path(tempfile.mkdtemp(dir=".")).resolve()
    tree = work / "T"
    (tree / "tree").mkdir(parents=True)
    (tree / "empty").mkdir()
    (tree / "tree/f").write_bytes(b"original")
    (tree / "old.txt").write_bytes(b"old")
    (tree / "new.txt").write_bytes(b"new")
    if program != "devices":
        (tree / "link").symlink_to("old.txt")
    target = "main.jet"
    if program == "names":
        target = "sample"
        sample = work / target
        sample.mkdir()
        (sample / "package.jet").write_text('name: "core.effects"\nversion: "0.0.1"\nedition: "2026"\noutputs: { app: .Executable{ entry: run } }\n')
        (sample / "run.jet").write_bytes(Path("names.jet").read_bytes())
        (sample / "other.jet").write_bytes(Path("other.jet").read_bytes())
    else:
        (work / target).write_bytes(Path(program + ".jet").read_bytes())
    env = dict(os.environ, HOME=str(work), NO_COLOR="1")
    if program == "devices":
        env["XDG_DATA_HOME"] = str(tree)
        data = tree / "provider_storage"
        data.mkdir()
        (data / "app.notices").write_bytes(b"4:kept1:0")
        (data / "ui-saved").write_text(json.dumps({"screen:draft": json.dumps("on disk")}))
    if program == "component":
        (tree / "bad.wasm").write_bytes(b"malformed")
    if program == "zone":
        # TZif v1 with one fixed offset and no transitions.
        zone = tree / "Planted"
        zone.write_bytes(b"TZif" + bytes(16) + struct.pack(">6IiBB", 0, 0, 0, 0, 1, 4, 3600, 0, 0) + b"ONE\0")
        env.update(JET_TZDB_DIR=str(tree), TZ=str(zone))
    before = snapshot(tree)
    result = subprocess.run(["jet", "run", "-O" + str(tier), target], cwd=work,
                            text=True, capture_output=True, timeout=240,
                            env=env)
    assert snapshot(tree) == before, (program, tier, result, snapshot(tree))
    if program == "database":
        assert result.returncode != 0, result
        assert all(text in result.stderr for text in ("db.open", "T/file.db", "MemoryDatabase")), result
    elif program == "fake":
        assert result.returncode != 0, result
        assert result.stdout.strip() == "remove_all said ok", result
        assert "T/new.txt" in result.stderr, result
    else:
        assert result.returncode == 0, result
        if program in ("handlers", "deferred", "names"):
            expected = {"handlers": 6, "deferred": 1, "names": 2}
            rejects = [row for row in result.stderr.splitlines()
                       if "log.set_sink" in row and "T/old.txt" in row and "BufferLogger" in row]
            assert len(rejects) == expected[program], result
        if program == "handlers":
            for name, bodies in {"before": ["first", "second", "third"], "host": ["explicit"],
                                 "borrowed": ["borrowed host"], "faulting": ["host driver"]}.items():
                rows = (work / name).read_text().splitlines()
                assert [json.loads(row)["body"] for row in rows] == bodies, rows
        if program == "stores":
            assert not (work / ".jet/state").exists()
            assert result.stdout.count("Store(:memory:") == 2, result
        if program == "files":
            assert (work / "explicit").read_bytes() == b"explicit stream"
        assert result.stdout.strip(), result
    print(program, tier, "preserved")


for program in sys.argv[1:]:
    for tier in range(3):
        check(program, tier)
# Co-Authored-By: Codex <noreply@openai.com>
