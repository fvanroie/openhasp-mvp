#!/usr/bin/env python3
"""
Wrapper around `idf.py bmgr` that resolves BSP_BOARD and optional BSP_AMEND
either from `--preset <name>` in CMakePresets.json or from environment variables.
"""

import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys


def load_preset_env(preset_name: str, presets_file: Path) -> dict:
    if not presets_file.exists():
        raise FileNotFoundError(f"{presets_file} not found.")

    with presets_file.open("r", encoding="utf-8") as f:
        doc = json.load(f)

    for preset in doc.get("configurePresets", []):
        if isinstance(preset, dict) and preset.get("name") == preset_name:
            return preset.get("environment") or {}

    raise KeyError(f"Preset '{preset_name}' not found in {presets_file}.")


def main() -> int:
    parser = argparse.ArgumentParser(description="Run idf.py bmgr using a CMake preset or BSP_* environment variables.")
    parser.add_argument("-p", "--preset", type=str, default=None,
                        help="Preset name in CMakePresets.json (e.g. jc8048w550)")
    parser.add_argument("--presets-file", type=Path, default=Path("CMakePresets.json"),
                        help="Path to CMakePresets.json (default: CMakePresets.json)")
    args = parser.parse_args()

    if args.preset:
        try:
            env = load_preset_env(args.preset, args.presets_file)
        except (FileNotFoundError, KeyError, json.JSONDecodeError) as err:
            print(f"Error: {err}", file=sys.stderr)
            return 1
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
        return 1

    cmd = ["idf.py", "bmgr", "-b", board]
    if amend:
        cmd.extend(["-a", amend])

    print(f"Running: {shlex.join(cmd)}", flush=True)
    return subprocess.call(cmd)


if __name__ == "__main__":
    sys.exit(main())
