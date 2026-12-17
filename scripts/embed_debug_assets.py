#!/usr/bin/env python3
"""Generate a C++ header embedding the MSX memory-debug skill scripts."""

from __future__ import annotations

import argparse
from pathlib import Path

ASSETS = (
    ("tclMain", "msx-memory-capture.tcl"),
    ("tclProcs", "msx-memory-capture-procs.tcl"),
    ("xtestHelper", "xtest_key.py"),
)
DELIMITER = "MSXDEBUGASSET"


def raw_string(content: str) -> str:
    marker = f"){DELIMITER}\""
    if marker in content:
        raise ValueError(f"raw string delimiter collision in asset: {marker!r}")
    return f'R"{DELIMITER}({content}){DELIMITER}"'


def generate(source_dir: Path) -> str:
    lines = [
        "#ifndef EMBEDDED_DEBUG_ASSETS_H_INCLUDED",
        "#define EMBEDDED_DEBUG_ASSETS_H_INCLUDED",
        "",
        "namespace embedded_debug_assets {",
    ]
    for function, filename in ASSETS:
        path = source_dir / filename
        content = path.read_text(encoding="utf-8")
        lines.append(f"inline const char* {function}() {{")
        lines.append(f"  return {raw_string(content)};")
        lines.append("}")
        lines.append("")
    lines.extend([
        "}  // namespace embedded_debug_assets",
        "",
        "#endif  // EMBEDDED_DEBUG_ASSETS_H_INCLUDED",
        "",
    ])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--source-dir",
        type=Path,
        default=Path(".opencode/skills/msx-memory-debug-skill/scripts"),
    )
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    header = generate(args.source_dir)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(header, encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
