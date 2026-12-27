#!/usr/bin/env python3
"""
Wrapper around idf.py bmgr and update-dependencies.

It cleans the old Board Manager configuration, tries the requested board,
updates dependencies only if necessary, and retries.

Resolves board configuration from a CMake configure preset:
- BSP_BOARD
- BSP_AMEND
- IDF_TARGET
- SDKCONFIG
- binaryDir

Can also use the current environment when no preset is specified.
"""

import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys


def load_preset(preset_name: str, presets_file: Path) -> dict:
    if not presets_file.exists():
        raise FileNotFoundError(f"{presets_file} not found.")

    with presets_file.open("r", encoding="utf-8") as f:
        doc = json.load(f)

    for preset in doc.get("configurePresets", []):
        if isinstance(preset, dict) and preset.get("name") == preset_name:
            return preset

    raise KeyError(
        f"Preset '{preset_name}' not found in {presets_file}."
    )


def cache_value(cache: dict, name: str):
    value = cache.get(name)

    if isinstance(value, dict):
        return value.get("value")

    return value


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Update ESP-IDF dependencies for the selected board preset."
    )

    parser.add_argument(
        "-p", "--preset",
        type=str,
        help="CMake configure preset name."
    )

    parser.add_argument(
        "-C", "--project-dir",
        type=Path,
        default=Path.cwd(),
        help="ESP-IDF project directory."
    )

    parser.add_argument(
        "--presets-file",
        type=Path,
        default=None,
        help="Path to CMakePresets.json."
    )

    args = parser.parse_args()

    project_dir = args.project_dir.resolve()
    presets_file = (
        args.presets_file.resolve()
        if args.presets_file
        else project_dir / "CMakePresets.json"
    )

    env = os.environ.copy()

    # Explicit argument takes priority over IDF_PRESET.
    preset = (
        args.preset.strip()
        if args.preset
        else env.get("IDF_PRESET", "").strip()
    )

    if preset:
        try:
            preset_obj = load_preset(preset, presets_file)
        except (FileNotFoundError, KeyError, json.JSONDecodeError) as err:
            print(f"Error: {err}", file=sys.stderr)
            return 1

        # Preset environment variables
        preset_env = preset_obj.get("environment") or {}
        env.update(preset_env)

        # Preset CMake cache variables
        cache = preset_obj.get("cacheVariables") or {}

        board = (
            str(env.get("BSP_BOARD") or cache_value(cache, "BSP_BOARD") or "")
            .strip()
        )

        amend = (
            str(env.get("BSP_AMEND") or cache_value(cache, "BSP_AMEND") or "")
            .strip()
        )

        vendor = (
            str(env.get("BSP_VENDOR") or cache_value(cache, "BSP_VENDOR") or "")
            .strip()
        )

        if vendor:
            env["BSP_VENDOR"] = vendor
            
        target = cache_value(cache, "IDF_TARGET")
        sdkconfig = cache_value(cache, "SDKCONFIG")
        binary_dir = preset_obj.get("binaryDir")

        if not binary_dir:
            print("Error: Preset does not define binaryDir.", file=sys.stderr)
            return 1

        if not target:
            print("Error: Preset does not define IDF_TARGET.", file=sys.stderr)
            return 1

        if not sdkconfig:
            print("Error: Preset does not define SDKCONFIG.", file=sys.stderr)
            return 1

        build_dir = Path(binary_dir)
        if not build_dir.is_absolute():
            build_dir = project_dir / build_dir

        sdkconfig_path = Path(sdkconfig)
        if not sdkconfig_path.is_absolute():
            sdkconfig_path = project_dir / sdkconfig_path

        env["IDF_TARGET"] = str(target)

    else:
        board = env.get("BSP_BOARD", "").strip()
        amend = env.get("BSP_AMEND", "").strip()

        build_dir = project_dir / "build"
        sdkconfig_path = None

    if not board:
        print(
            "Error: BSP_BOARD is not set. Pass --preset or set BSP_BOARD.",
            file=sys.stderr,
        )
        return 1

    idf_path = env.get("IDF_PATH")
    if not idf_path:
        print("Error: IDF_PATH is not set.", file=sys.stderr)
        return 1

    idf_py = Path(idf_path) / "tools" / "idf.py"

    if not idf_py.exists():
        print(f"Error: {idf_py} not found.", file=sys.stderr)
        return 1

    base_cmd = [
        sys.executable,
        str(idf_py),
    ]

    if preset:
        base_cmd.extend(["--preset", preset])

    base_cmd.extend([
        "-C", str(project_dir),
        "-B", str(build_dir),
    ])

    cmd = base_cmd + ["bmgr", "--clean"]
    result = subprocess.call(cmd, cwd=project_dir, env=env)
    if result != 0:
        print("❌ Failed!")
        return result

    board_defaults = project_dir / "components/gen_bmgr_codes/board_manager.defaults"
    board_defaults.parent.mkdir(parents=True, exist_ok=True)
    board_defaults.touch(exist_ok=True)

    print("BSP_VENDOR:", env.get("BSP_VENDOR"))
    print("BSP_BOARD:", board)
    print("IDF_TARGET:", env.get("IDF_TARGET"))
    print("SDKCONFIG:", sdkconfig_path)
    print("BUILD_DIR:", build_dir)

    print(f"Preset:      {preset or '(environment)'}")
    print(f"Board:       {board}")
    print(f"Amend:       {amend or '(none)'}")
    print(f"Build dir:   {build_dir}")
    print(f"SDKCONFIG:   {sdkconfig_path or '(default)'}")
    print(f"IDF_TARGET:  {env.get('IDF_TARGET', '(environment)')}")
    print(f"Running:     {shlex.join(cmd)}", flush=True)

    # Try first, fail fast
    cmd = base_cmd + [ "bmgr", "-b", str(board)]
    if amend:
        cmd = cmd + ["-a", str(amend)]
    result = subprocess.call(cmd, cwd=project_dir, env=env)
    if result == 0:
        print(f"👌 Preset {preset} ready!")
        return result

    # Only update depencies when board isn't found
    cmd = base_cmd + [ "update-dependencies" ]
    result = subprocess.call(cmd, cwd=project_dir, env=env)
    if result != 0:
        print("❌ Failed!")
        return result

    print("Dependencies updated, re-trying...")
    # Run board manager again, its version and boards could have been updated
    cmd = base_cmd + [ "bmgr", "-b", str(board)]
    if amend:
        cmd = cmd + ["-a", str(amend)]
    result = subprocess.call(cmd, cwd=project_dir, env=env)
    if result == 0:
        print(f"👌 Preset {preset} ready!")
    else:
        print("❌ Failed!")
    return result


if __name__ == "__main__":
    sys.exit(main())
