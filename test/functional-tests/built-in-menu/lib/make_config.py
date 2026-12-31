#!/usr/bin/env python3
"""Create a test dunstrc with KEY=VALUE overrides applied to [global].

Usage: make_config.py BASE_CONFIG OUT_CONFIG [KEY=VALUE ...]
"""

import re
import sys
from pathlib import Path


def apply_override(text, item):
    if "=" not in item:
        raise ValueError(f"override must be KEY=VALUE, got {item!r}")
    key, value = (part.strip() for part in item.split("=", 1))
    if not key:
        raise ValueError(f"empty key in override {item!r}")
    pattern = re.compile(r"^(\s*)" + re.escape(key) + r"\s*=.*$", re.MULTILINE)
    if pattern.search(text):
        return pattern.sub(lambda match: f"{match.group(1)}{key} = {value}", text, count=1)

    global_start = text.find("[global]")
    if global_start == -1:
        return text.rstrip() + f"\n{key} = {value}\n"
    next_section = text.find("\n[", global_start)
    if next_section == -1:
        return text.rstrip() + f"\n{key} = {value}\n"
    return text[:next_section] + f"\n{key} = {value}" + text[next_section:]


def main():
    if len(sys.argv) < 3:
        print(
            "usage: make_config.py BASE_CONFIG OUT_CONFIG [KEY=VALUE ...]",
            file=sys.stderr,
        )
        return 2
    base_path = Path(sys.argv[1])
    out_path = Path(sys.argv[2])
    try:
        text = base_path.read_text(encoding="utf-8")
        for item in sys.argv[3:]:
            text = apply_override(text, item)
        out_path.write_text(text, encoding="utf-8")
    except (OSError, ValueError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
