#!/usr/bin/env python3
"""変更ファイルからCIでビルドするexampleを選ぶ。標準ライブラリのみ使用する。"""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys


COMMON_FILES = {
    "CMakeLists.txt", "CMakePresets.json", "examples/CMakeLists.txt",
    ".github/workflows/build.yml", ".github/scripts/ci_examples.py", "tests/test_ci_examples.py",
}


def discover_examples(root):
    examples = sorted(path.parent.name for path in (root / "examples").glob("*/CMakeLists.txt"))
    for name in examples:
        if not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_-]*", name):
            raise ValueError(f"Unsupported example directory name: {name!r}")
    return examples


def select_examples(root, paths):
    examples = discover_examples(root)
    if paths is None:
        return examples
    selected = set()
    for path in paths:
        if path in COMMON_FILES or path.startswith(("src/", "include/", "cmake/")):
            return examples
        if path.startswith("examples/"):
            parts = path.split("/")
            if len(parts) < 3 or parts[1] not in examples:
                # examples直下の共通ファイルや削除・移動も、残っている全例を確認する。
                return examples
            selected.add(parts[1])
    return sorted(selected)


def changed_files(root, event_name, event):
    if event_name == "pull_request":
        base = event["pull_request"]["base"]["sha"]
        head = event["pull_request"]["head"]["sha"]
        comparison = f"{base}...{head}"
    elif event_name == "push":
        base, head = event["before"], event["after"]
        if base == "0" * 40:
            return None
        comparison = f"{base}..{head}"
    else:
        # 手動実行は全例を検証する。
        return None
    for sha in (base, head):
        if not re.fullmatch(r"[0-9a-fA-F]{40}", sha):
            raise ValueError("Invalid commit SHA in event payload")
        exists = subprocess.run(
            ["git", "cat-file", "-e", f"{sha}^{{commit}}"], cwd=root,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False,
        )
        if exists.returncode:
            print(f"Commit {sha} unavailable; building all examples", file=sys.stderr)
            return None
    # 移動元の共通ファイルも検知するためrenameを削除+追加として扱う。
    result = subprocess.run(
        ["git", "diff", "--name-only", "--no-renames", "-z", comparison, "--"],
        cwd=root, check=True, stdout=subprocess.PIPE,
    )
    return [os.fsdecode(path) for path in result.stdout.split(b"\0") if path]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--event-name", default=os.environ.get("GITHUB_EVENT_NAME", "workflow_dispatch"))
    parser.add_argument("--event-path", type=Path, default=os.environ.get("GITHUB_EVENT_PATH"))
    args = parser.parse_args()
    event = json.loads(args.event_path.read_text()) if args.event_path else {}
    examples = select_examples(args.root, changed_files(args.root, args.event_name, event))
    encoded = json.dumps(examples, separators=(",", ":"))
    print(f"Selected examples: {encoded}")
    if output_path := os.environ.get("GITHUB_OUTPUT"):
        with open(output_path, "a") as output:
            output.write(f"examples={encoded}\nhas_examples={'true' if examples else 'false'}\n")


if __name__ == "__main__":
    main()
