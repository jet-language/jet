"""Make an actual Core caller ask about an undeclared effect in this test tree."""
from pathlib import Path

path = Path("tree/Core/Effects/Providers.jet")
source = path.read_text()
call = "rt_files.read_text_os(path)!"
assert call in source
source = source.replace("use {", "use {\n    probe: jet_builtins", 1)
source = source.replace(call, '_: probe.machine_provider<HostFS>("FSS")\n            ' + call, 1)
path.write_text(source)
# Co-Authored-By: Codex <noreply@openai.com>
