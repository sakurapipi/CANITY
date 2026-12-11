"""Inventory actual keyboard routes after the DispatchKey refactor.

Checks static wiring only. Runtime modal ownership, rebind conflicts and held
input across transitions must be verified with the native regression suites.
"""
from pathlib import Path
import re

from c_source import functions, mask_comments


ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "src" / "loop_desktop_input.c").read_text(encoding="utf-8")
HEADER = mask_comments((ROOT / "include" / "common.h").read_text(encoding="utf-8"))
FUNCS = {func.name: mask_comments(func.body) for func in functions(SOURCE)}
EXPECTED = {
    "STATE_MAIN_MENU", "STATE_PAUSED", "STATE_SETTINGS", "STATE_GAMEOVER",
    "STATE_HELP", "STATE_SKILL_PICK", "STATE_SAFEHOUSE", "STATE_HUB",
    "STATE_BANK", "STATE_BESTIARY", "STATE_ACHIEVEMENTS", "STATE_PLAYING",
}
MENU_ACTIONS = {
    "menuUp": "ACT_MENU_UP", "menuDown": "ACT_MENU_DOWN",
    "menuLeft": "ACT_MENU_LEFT", "menuRight": "ACT_MENU_RIGHT",
    "menuConfirm": "ACT_MENU_CONFIRM", "menuCancel": "ACT_MENU_CANCEL",
}
ERRORS = []


def need(value, message):
    if not value:
        ERRORS.append(message)


dispatch = FUNCS.get("DispatchKey", "")
read = FUNCS.get("MenuKeyRead", "")
win = FUNCS.get("WindowProc", "")
routes = re.findall(r"\bcase\s+(STATE_\w+)\s*:\s*(KeyHandle\w+)\(&key\)", dispatch)
state_names = [state for state, _ in routes]
need(EXPECTED <= set(state_names), "missing state routes: " + ", ".join(sorted(EXPECTED - set(state_names))))
need(len(state_names) == len(set(state_names)), "duplicate state routes")
need(re.search(r"\breturn\s+DispatchKey\(vk,\s*repeat,\s*-1\)", FUNCS.get("CanityKeyDown", "")),
     "CanityKeyDown does not reach DispatchKey")
need(re.search(r"\bcase\s+WM_KEYDOWN\s*:", win) and "CanityKeyDown(" in win, "WM_KEYDOWN adapter missing")
need(re.search(r"\bcase\s+WM_KEYUP\s*:", win) and "CanityKeyUp(" in win, "WM_KEYUP adapter missing")
for name, action in MENU_ACTIONS.items():
    need(re.search(rf"\bint\s+{name}\s*=[^;]*\bg_bindings\[\s*{action}\s*\]", read),
         f"{name} does not read {action}")
need(re.search(r"\bint\s+menuConfirm\s*=\s*!keyRepeat", read), "menu confirm no longer filters repeats")
need(re.search(r"\bint\s+menuCancel\s*=\s*!keyRepeat", read), "menu cancel no longer filters repeats")

defaults_block = re.search(r"#define\s+BINDINGS_DEFAULT\s*\{([^}]+)\}", HEADER)
defaults = dict(re.findall(r"\[(ACT_\w+)\]\s*=\s*([^,]+)", defaults_block[1])) if defaults_block else {}
print("Static hotkey inventory (not runtime verification)")
for state, handler in routes:
    need(handler in FUNCS, f"{state}: {handler} not defined")
    body = FUNCS.get(handler, "")
    literals = sorted(set(re.findall(r"\bvk\s*==\s*(VK_\w+|'[^']')", body)))
    print(f"  {state:20} {handler:24} {' '.join(literals) or '(shared actions)'}")
for action in (*MENU_ACTIONS.values(), "ACT_MOVE_FWD", "ACT_MOVE_BACK", "ACT_MOVE_LEFT",
               "ACT_MOVE_RIGHT", "ACT_PAUSE", "ACT_MAP", "ACT_THROW",
               "ACT_CANCEL_CHARGE", "ACT_SWING"):
    need(action in defaults, f"{action}: missing default binding")
    if action in defaults:
        print(f"  {action:22} {defaults[action].strip()}")
print(f"{len(routes)} state routes, {len(defaults)} default bindings; {len(ERRORS)} wiring errors.")
for error in ERRORS:
    print("ERROR:", error)
raise SystemExit(1 if ERRORS else 0)
