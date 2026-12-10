#!/usr/bin/env python3
"""Regenerate demo_data.json and the data block of index.html.

The numbers on the live page come from the compiled program, never from
hand-written values: this script runs `beam --json` for three load cases,
checks the results against the closed-form answers, and writes them into the
page. Run from the repository root after `make`:

    python3 tools/gen_demo.py --index index.html
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path

SPAN = 6.0
EI = 2000.0
SAMPLES = 241

CASES = [
    {"name": "point load at midspan", "args": ["--point", "12:3"],
     "M_expected": 18.0, "y_expected": -12 * SPAN**3 / (48 * EI)},
    {"name": "uniform load, full span", "args": ["--udl", "4:0:6"],
     "M_expected": 18.0, "y_expected": -5 * 4 * SPAN**4 / (384 * EI)},
    {"name": "point load at one third", "args": ["--point", "10:2"],
     "M_expected": 10 * 4 / SPAN * 2, "y_expected": None},
]


def run_case(cli: str, case: dict) -> dict:
    out = subprocess.run(
        [cli, "--span", str(SPAN), "--EI", str(EI), "--samples", str(SAMPLES), "--json", *case["args"]],
        check=True, capture_output=True, text=True,
    ).stdout
    d = json.loads(out)
    if abs(d["R_left"] + d["R_right"] - d["totalLoad"]) > 1e-6:
        raise SystemExit(f"equilibrium broken for {case['name']}: {d}")
    if abs(d["samples"][0]["M"]) > 1e-9 or abs(d["samples"][-1]["M"]) > 1e-6:
        raise SystemExit(f"moment not zero at a support for {case['name']}")
    if abs(d["M_max"] - case["M_expected"]) > 1e-3:
        raise SystemExit(f"M_max {d['M_max']} != expected {case['M_expected']} for {case['name']}")
    if case["y_expected"] is not None and abs(d["y_max"] - case["y_expected"]) > 1e-5:
        raise SystemExit(f"y_max {d['y_max']} != expected {case['y_expected']} for {case['name']}")
    d["name"] = case["name"]
    return d


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--cli", default="build/beam")
    ap.add_argument("--out", default="demo_data.json")
    ap.add_argument("--index", default=None)
    args = ap.parse_args()

    data = {
        "span": SPAN,
        "EI": EI,
        "cases": [run_case(args.cli, c) for c in CASES],
    }
    text = json.dumps(data, separators=(",", ":"))
    Path(args.out).write_text(text + "\n")
    print(f"wrote {args.out}: {len(data['cases'])} cases")

    if args.index:
        html = Path(args.index).read_text()
        start = html.index('<script id="data" type="application/json">')
        start = html.index(">", start) + 1
        end = html.index("</script>", start)
        Path(args.index).write_text(html[:start] + text + html[end:])
        print(f"rewrote data block in {args.index}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
