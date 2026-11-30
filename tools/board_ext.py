import json
import os
from pathlib import Path
import subprocess
import sys


def load_preset_env(preset_name: str, project_dir: str) -> dict:
    presets_file = Path(project_dir) / "CMakePresets.json"
    if not presets_file.exists():
        raise FileNotFoundError(f"{presets_file} not found.")

    with presets_file.open("r", encoding="utf-8") as f:
        doc = json.load(f)

    for preset in doc.get("configurePresets", []):
        if isinstance(preset, dict) and preset.get("name") == preset_name:
            return preset.get("environment") or {}

    raise KeyError(f"Preset '{preset_name}' not found in {presets_file}.")


def action_extensions(base_actions, project_path):
    def set_board_callback(target_name, ctx, args, **kwargs):
        preset_name = getattr(args, "preset", None)
        if preset_name:
            env = load_preset_env(preset_name, args.project_dir)
            board = str(env.get("BSP_BOARD", "")).strip()
            amend = str(env.get("BSP_AMEND", "")).strip()
        else:
            board = os.environ.get("BSP_BOARD", "").strip()
            amend = os.environ.get("BSP_AMEND", "").strip()

        if not board:
            print(
                "Error: BSP_BOARD is not set. Pass --preset <name> or select a CMake preset.",
                file=sys.stderr,
            )
            sys.exit(1)

        idf_py = str(Path(os.environ["IDF_PATH"]) / "tools" / "idf.py")
        cmd = [sys.executable, idf_py, "-C", args.project_dir, "bmgr", "-b", board]
        if amend:
            cmd.extend(["-a", amend])

        print("Running:", " ".join(cmd), flush=True)
        res = subprocess.call(cmd)
        if res != 0:
            sys.exit(res)

    return {
        "actions": {
            "set-board": {
                "callback": set_board_callback,
                "aliases": ["board"],
                "dependencies": [],
                "help": "Set the board to build using BSP_BOARD and BSP_AMEND from the active or given --preset.",
            }
        }
    }
