"""Compare the Windows entry points exposed by the two builds without a desktop."""
from pathlib import Path
import json
import os
import re

root = Path(__file__).resolve().parents[2]


def read(name):
    return (root / name).read_text(encoding="utf-8-sig")


rust = read("src-tauri/src/main.rs")
tray = read("native/windows/tray.h")
shell = read("native/windows/shell.h")
bridge = read("native/bridge.ts")
ui = read("artifacts/candidate/next/ui/index.html" if os.getenv("QH_CANDIDATE") == "1" else "artifacts/next/ui/index.html")
version = json.loads(read("package.json"))["version"]
assert f"Blood v{version}" in ui and "Blood Preview" not in ui

# Match the actual Rust menu declaration and its append order. Display names
# are generated at runtime, so compare their common prefix here.
labels = dict(re.findall(r'let (\w+) =\s*(?:Check)?MenuItem::with_id\(\s*app,\s*"[^"]+",\s*"([^"]+)"', rust))
items = re.search(r'let menu = Menu::with_items\(app, &\[(.*?)\]', rust)[1]
order = re.findall(r'&(\w+)', items)
expected = [labels[k] for k in order] + ["Widget to display ", labels["exit"]]
assert 'format!("Widget to display {}", i + 1)' in rust
assert len(re.findall(r'menu\.append\(', rust)) == 2
decl = tray.split("items = {", 1)[1].split("if (dark)", 1)[0]
actual = re.findall(r'L"([^"]+)"', decl)
assert actual == expected, (actual, expected)
assert "case ResetWidget:" in tray and "case ToggleThrough:" in tray
assert "place(int(id-DisplayBase),false)" in tray

# Every Rust invoke handler must also have a Blood route.
commands = rust.split("tauri::generate_handler![", 1)[1].split("]", 1)[0]
handlers = {name.strip().split("::")[-1] for name in commands.split(",") if name.strip()}
frontend = "\n".join(p.read_text(encoding="utf8") for p in (root/"src").glob("*") if p.suffix in (".svelte",".ts"))
used = set(re.findall(r'invoke(?:<[^>]*>)?\("([^"]+)"', frontend))
assert handlers == used, (handlers-used, used-handlers)
store = read("native/engine/store.blood")
for name in handlers:
    assert f'cmd=="{name}"' in store or f'cmd === "{name}"' in bridge, name
for action in set(re.findall(r'win\("([^"]+)"', frontend)):
    assert '"!' + action.split(":")[0] in shell, action
print("PASS Windows menu labels and order, shared command routes and Blood version")
