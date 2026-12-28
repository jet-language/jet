"""Run with a packed jet and an absolute scratch directory on Linux.

Each row names a registered command or action, its expected exit, and optional
arguments. Use local files or a refusal before network, device or key access.
"""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

REGISTRY = Path(__file__).resolve().parents[2] / "Compiler/JetFoundation/Source/Registry/CLICommands.jet"

CASES = """
registry 0
registry publish 1 --no-sign
registry login 1
registry yank 1
registry keygen 2 --registry
registry key 1
registry vendor 1
db 2
db migrate 2
inspect 0
inspect types 0 main.jet
inspect rights 0 main.jet
inspect claims 0 main.jet
inspect shapes 0 main.jet
inspect decisions 0 main.jet
inspect structure 0 main.jet
inspect build 0 main.jet
inspect gates 0 main.jet
inspect guarantees 0 main.jet
inspect memory 0 main.jet
inspect choices 0 main.jet
inspect exports 0 main.jet
inspect notes 0 main.jet
inspect live 2
inspect target 0
inspect events 0 --schema
inspect code 1 main.jet
inspect graph 0 main.jet
inspect query 0 build main.jet
inspect explain-build 0 missing main.jet
inspect compiler 0 lex main.jet
inspect facts 1
inspect impact 1 main.jet missing
inspect footprint 0 main.jet:1
inspect provenance 1
inspect digest 0 --list-topics
inspect env 1
inspect semindex 0 main.jet
inspect output 1 main.jet
inspect expand 0 main.jet
inspect schema 1 status
inspect codemod 1 missing.json --dry-run
inspect audit 0 copies main.jet
inspect sbom 1
inspect bind 0 json data.json
inspect logs 2 missing
inspect info 2
inspect outdated 2
inspect reserved 0
bind 0 json data.json
project 0
project parts 0
self 0
self toolchain 1
self update 2 --endpoint
self doctor 0,1
self completions 0 bash
self man 0
self devtools 2
self lsp 1
self exec 2
diff 0 --structural main.jet other.jet
merge 0 --structural main.jet other.jet main.jet --out merged.jet
review 0 main.jet other.jet
run 0 -O0 main.jet
jobs 2
generate 2
check 0 main.jet
fill 0 main.jet
test 0 checks.jet
test-compare 1 missing.json
prove 0 main.jet
status 0 main.jet
build 0 main.jet
package 2
flash 2
cc 0 --version
c++ 0 --version
dev 1 missing.jet
try 1 missing.json
debug 1 missing.jet
crash 1
repl 0
notebook 0 --protocol
import 2 missing missing --dry-run
new 0 sample
fmt 0 main.jet
fix 0 main.jet
audit 1
audit retention 0 main.jet
lint 0 main.jet
doc 0 --check main.jet
explain 0 E2105
env 2
env test 2
env hook 0 bash
env sync 2
env info 2
env fetch-toolchain 0 --offline
env vars 0
remote 0
trust 2
image 2
services 2
bridge 2
config 0 trust list
add 1
remove 1
fetch 1 --offline
search 2
find 0 hello main.jet
update 1 --offline
init 0
split 2
fold 2
clean 0
emit 0 --ast main.jet
eval 0 42
budget 2
perf 0
perf run 1 missing.jet
perf test 1 missing.jet
perf attach 2
perf view 2 missing.jettrace
perf compare 2 missing.jettrace other.jettrace
perf export 2 missing.jettrace
version 0
help 0 input
primer 0 --list-sections
"""


def cases():
    table = REGISTRY.read_text().split("JET_CLI_COMMANDS:", 1)[1].split("JET_CLI_FORMS:", 1)[0]
    names = set()
    for match in re.finditer(r'^ *(\{?)name: "([^"]+)"', table, re.M):
        action, name = match.groups()
        if not action:
            command = name
        names.add(f"{command} {name}" if action else name)
    rows = {}
    for row in CASES.strip().splitlines():
        name, exits, args = re.fullmatch(r"(.+?) ([0-9,]+)(?: (.+))?", row).groups()
        if name in rows:
            raise ValueError(f"duplicate case for {name}")
        rows[name] = ([*name.split(), *(args or "").split()], set(map(int, exits.split(","))))
    if not names or names != rows.keys():
        raise ValueError(f"registry and test disagree on {names ^ rows.keys()}")
    return rows


def check_layout(root, xdg):
    home = root / "home"
    allowed = {"home", "work", "tmp"}
    if xdg:
        allowed.update(("config", "cache"))
    if set(os.listdir(root)) - allowed or home.is_symlink():
        return False
    if set(os.listdir(home)) - (set() if xdg else {".config", ".cache"}):
        return False
    for name in ("config", "cache"):
        base = root / name if xdg else home / ("." + name)
        if base.is_symlink():
            return False
        if base.exists():
            jet = base / "jet"
            if set(os.listdir(base)) != {"jet"} or jet.is_symlink() or not jet.is_dir():
                return False
    return True


def run(jet, root, args, xdg):
    for name in ("home", "work", "tmp"):
        (root / name).mkdir(mode=0o700)
    work = root / "work"
    for file in ("main.jet", "other.jet"):
        (work / file).write_text('print("hello")\n')
    (work / "checks.jet").write_text('#Test("home") { assert(true) }\n')
    (work / "data.json").write_text('{"value": 1}\n')
    env = dict(PATH=os.environ["PATH"], HOME=str(root / "home"), TMPDIR=str(root / "tmp"),
               JET_SCRATCH_ROOT=str(root / "tmp"), JET_SCHEDULER_THREADS="1",
               JET_BUILD_THREADS="1", NO_COLOR="1",
               JET_REGISTRY_URL=(work / "absent-registry").as_uri())
    if xdg:
        for area in ("cache", "config", "data", "state"):
            env[f"XDG_{area.upper()}_HOME"] = str(root / area)
    result = subprocess.run([jet, *args], cwd=work, env=env, timeout=45,
                            stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL)
    return result.returncode, check_layout(root, xdg)


def main(jet, scratch):
    rows = cases()
    failed = 0
    for name, (args, exits) in rows.items():
        for xdg in (False, True):
            with tempfile.TemporaryDirectory(dir=scratch) as folder:
                try:
                    code, clean = run(jet, Path(folder), args, xdg)
                except subprocess.TimeoutExpired:
                    code, clean = "timeout", False
                if code not in exits or not clean:
                    print(f"{name} xdg={xdg} exit={code} clean={clean}", flush=True)
                    failed += 1
    print(f"{len(rows) * 2} runs, {failed} failures")
    return int(failed != 0)


if __name__ == "__main__":
    sys.exit(main(*(Path(arg).resolve(strict=True) for arg in sys.argv[1:])))
