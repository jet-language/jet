"""An incremental rebuild sees a context added and removed in a sibling module."""
from pathlib import Path
import os
import subprocess
import tempfile

for tier in range(3):
    root = Path(tempfile.mkdtemp(dir=".")).resolve()
    env = dict(os.environ, JET_INCREMENTAL="1", JET_INCREMENTAL_DIR=str(root / "cache"),
               HOME=str(root / "home"), XDG_CACHE_HOME=str(root / "user-cache"), NO_COLOR="1")
    env.pop("JET_SCRATCH_ROOT", None)
    (root / "home").mkdir()
    (root / "main.jet").write_bytes(Path("cached.jet").read_bytes())
    for name, count in (("outside", 1), ("inside", 1), ("outside", 2)):
        (root / "scope.jet").write_bytes(Path(name + ".jet").read_bytes())
        built = subprocess.run(["jet", "build", "-O" + str(tier), "main.jet"],
                               cwd=root, text=True, capture_output=True, timeout=180, env=env)
        assert built.returncode == 0, built
        result = subprocess.run([str(root / ".jet/build/main")], cwd=root,
                                text=True, capture_output=True, timeout=120, env=env)
        assert result.returncode == 0, result
        assert len((root / "selected").read_text().splitlines()) == count, result
        assert ("BufferLogger" in result.stderr) == (name == "inside"), result
    assert any((root / "cache").rglob("*")), root
    print(tier, "scope changed twice")
# Co-Authored-By: Codex <noreply@openai.com>
