"""Обновить встроенный резервный профиль из файла игрового клиента."""
import json
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
source = root / "assets/weapons/gunplay.cfg"
output = root / "src/Game/gunplay.inc"
expected = "".join(json.dumps(line) + "\n" for line in source.read_text(encoding="utf-8").splitlines(True))
if "--check" in sys.argv:
    if output.read_text(encoding="utf-8") != expected:
        raise SystemExit("Обновите встроенный профиль командой python3 tools/embed_gunplay.py")
else:
    output.write_text(expected, encoding="utf-8")
