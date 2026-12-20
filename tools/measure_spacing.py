#!/usr/bin/env python3
"""Measure KLANG section geometry from a 1220x696 UI snapshot.

The tool detects the 1 px section frames, groups them into columns and reports
the values the spacing spec talks about: column x/width, outer margins,
section heights, vertical gaps and the bottom edge of every column.

It is theme-agnostic: the frame colour is discovered from the image, so Dark,
Terminal and optional Video snapshots can be measured with the same command.

Usage:
    python tools/measure_spacing.py snapshot.png
    python tools/measure_spacing.py snapshot.png --json
    python tools/measure_spacing.py snapshot.png --expect spec.json
    python tools/measure_spacing.py snapshot.png --overlay docs/assets/grid.png

Expected-spec JSON (all keys optional):
    {
      "editor": [1220, 696],
      "sectionGap": 16,
      "outerMargin": 18,
      "contentTop": 64,
      "columnBottom": 678,
      "columns": [
        {"x": 18, "width": 224, "sections": ["macroOsc", "scope"],
         "heights": [436, 162], "bottom": 678}
      ]
    }

Exit code 0 = all expectations met, 1 = mismatch, 2 = measurement error.
"""

from __future__ import annotations

import argparse
import json
import sys
from dataclasses import dataclass, asdict
from pathlib import Path

try:
    from PIL import Image, ImageDraw
except ImportError:  # pragma: no cover - environment hint
    sys.exit("Pillow fehlt: python -m pip install pillow")


FRAME_WIDTHS = (223, 224)  # inclusive border distance / exclusive width


@dataclass
class Frame:
    x: int
    y: int
    w: int
    h: int

    @property
    def bottom(self) -> int:
        return self.y + self.h


def _runs(values: list[int]) -> list[tuple[int, int]]:
    out: list[tuple[int, int]] = []
    if not values:
        return out
    start = prev = values[0]
    for v in values[1:]:
        if v != prev + 1:
            out.append((start, prev))
            start = v
        prev = v
    out.append((start, prev))
    return out


def _close(a: tuple[int, int, int], b: tuple[int, int, int], tol: int = 4) -> bool:
    return all(abs(x - y) <= tol for x, y in zip(a, b))


def detect_frames(image: Image.Image, min_height: int = 40) -> list[Frame]:
    """Find hollow rectangles made of a 1 px line in a single colour."""
    rgb = image.convert("RGB")
    px = rgb.load()
    w, h = rgb.size
    bg = px[0, 0]

    # Vertical line segments that are not background fill.
    by_x: dict[int, list[tuple[int, int, tuple[int, int, int]]]] = {}
    for x in range(1, w - 1):
        y = 0
        while y < h:
            colour = px[x, y]
            y2 = y
            while y2 + 1 < h and px[x, y2 + 1] == colour:
                y2 += 1
            length = y2 - y + 1
            if length >= min_height and not _close(colour, bg, 2):
                differing = sum(
                    1
                    for yy in range(y, y2 + 1)
                    if not _close(px[x - 1, yy], colour, 2)
                    or not _close(px[x + 1, yy], colour, 2)
                )
                if differing >= length * 0.8:
                    by_x.setdefault(x, []).append((y, y2, colour))
            y = y2 + 1

    # Pair left/right edges that share the same vertical extent.
    frames: list[Frame] = []
    seen: set[tuple[int, int, int, int]] = set()
    for x in sorted(by_x):
        for right in (x + dw for dw in FRAME_WIDTHS):
            for y0, y1, colour in by_x[x]:
                for z0, z1, other in by_x.get(right, []):
                    if not _close(colour, other, 3):
                        continue
                    if abs(y0 - z0) > 1 or abs(y1 - z1) > 1:
                        continue
                    top, bottom = min(y0, z0), max(y1, z1)
                    key = (x, right, top, bottom)
                    if key in seen:
                        continue
                    seen.add(key)
                    frames.append(Frame(x, top, right - x + 1, bottom - top + 1))
    return sorted(frames, key=lambda f: (f.x, f.y))


def group_columns(frames: list[Frame], max_gap: int = 24) -> list[dict]:
    """Group frames that share an x position into columns."""
    columns: list[dict] = []
    for frame in sorted(frames, key=lambda f: (f.x, f.y)):
        if columns and frame.x == columns[-1]["x"] and frame.w == columns[-1]["width"]:
            columns[-1]["frames"].append(frame)
        else:
            columns.append({"x": frame.x, "width": frame.w, "frames": [frame]})

    for col in columns:
        col["frames"].sort(key=lambda f: f.y)
        col["bottom"] = col["frames"][-1].bottom
        col["heights"] = [f.h for f in col["frames"]]
        col["gaps"] = [
            b.y - a.bottom for a, b in zip(col["frames"], col["frames"][1:])
        ]
    return columns


def measure(image: Image.Image) -> dict:
    frames = detect_frames(image)
    columns = group_columns(frames)
    width, height = image.size
    result = {
        "editor": [width, height],
        "columns": [],
        "outerMargin": {
            "left": columns[0]["x"] if columns else None,
            "right": width - (columns[-1]["x"] + columns[-1]["width"]) if columns else None,
        },
        "contentTop": min((f.y for f in frames), default=None),
        "columnBottom": max((c["bottom"] for c in columns), default=None),
    }
    for col in columns:
        result["columns"].append(
            {
                "x": col["x"],
                "width": col["width"],
                "bottom": col["bottom"],
                "sections": len(col["frames"]),
                "heights": col["heights"],
                "gaps": col["gaps"],
                "frames": [asdict(f) for f in col["frames"]],
            }
        )
    return result


def check(result: dict, expected: dict) -> list[str]:
    errors: list[str] = []

    def want(path: str, actual, target) -> None:
        if target is None:
            return
        if actual != target:
            errors.append(f"{path}: ist {actual}, soll {target}")

    want("editor", result["editor"], expected.get("editor"))
    want("contentTop", result["contentTop"], expected.get("contentTop"))
    want("columnBottom", result["columnBottom"], expected.get("columnBottom"))

    margin = expected.get("outerMargin")
    if isinstance(margin, dict):
        for side in ("left", "right"):
            want(f"outerMargin.{side}", result["outerMargin"][side], margin.get(side))
    elif margin is not None:
        for side in ("left", "right"):
            want(f"outerMargin.{side}", result["outerMargin"][side], margin)

    want_gap = expected.get("sectionGap")
    expected_columns = expected.get("columns", [])
    if expected_columns and len(expected_columns) != len(result["columns"]):
        errors.append(
            f"Spalten: ist {len(result['columns'])}, soll {len(expected_columns)}"
        )

    for index, (actual, target) in enumerate(
        zip(result["columns"], expected_columns), start=1
    ):
        prefix = f"Spalte {index}"
        want(f"{prefix}.x", actual["x"], target.get("x"))
        want(f"{prefix}.width", actual["width"], target.get("width"))
        want(f"{prefix}.bottom", actual["bottom"], target.get("bottom"))
        if want_gap is not None:
            for gap_index, gap in enumerate(actual["gaps"], start=1):
                want(f"{prefix}.gap{gap_index}", gap, want_gap)
        if "heights" in target:
            want(f"{prefix}.heights", actual["heights"], target["heights"])
    return errors


def render_overlay(image: Image.Image, result: dict, grid: int, path: Path) -> None:
    out = image.convert("RGB").copy()
    draw = ImageDraw.Draw(out)
    width, height = out.size

    if grid > 0:
        for x in range(0, width, grid):
            draw.line([(x, 0), (x, height)], fill=(90, 90, 110), width=1)
        for y in range(0, height, grid):
            draw.line([(0, y), (width, y)], fill=(90, 90, 110), width=1)

    for index, col in enumerate(result["columns"], start=1):
        for sec_index, frame in enumerate(col["frames"], start=1):
            draw.rectangle(
                [frame["x"], frame["y"], frame["x"] + frame["w"] - 1,
                 frame["y"] + frame["h"] - 1],
                outline=(255, 96, 96),
                width=2,
            )
            label = f"C{index}.{sec_index} {frame['h']}px"
            draw.text((frame["x"] + 6, frame["y"] + 2), label, fill=(255, 210, 120))
        if col["gaps"]:
            text = " / ".join(str(g) for g in col["gaps"])
            draw.text((col["x"] + 6, col["bottom"] + 2), f"gaps {text}", fill=(120, 220, 255))

    draw.text((4, 4), f"contentTop {result['contentTop']}  "
                      f"bottom {result['columnBottom']}  "
                      f"margin {result['outerMargin']}",
              fill=(180, 255, 180))
    path.parent.mkdir(parents=True, exist_ok=True)
    out.save(path)


def print_table(result: dict) -> None:
    print(f"Editor      {result['editor'][0]}x{result['editor'][1]}")
    print(f"Content-Top {result['contentTop']}   "
          f"Column-Bottom {result['columnBottom']}   "
          f"Margin L/R {result['outerMargin']['left']}/{result['outerMargin']['right']}")
    print()
    print(f"{'Col':>3} {'x':>5} {'w':>4} {'sec':>3}  {'heights':<28} "
          f"{'gaps':<12} {'bottom':>6}")
    for index, col in enumerate(result["columns"], start=1):
        heights = ", ".join(str(h) for h in col["heights"])
        gaps = ", ".join(str(g) for g in col["gaps"]) or "-"
        print(f"{index:>3} {col['x']:>5} {col['width']:>4} {col['sections']:>3}  "
              f"{heights:<28} {gaps:<12} {col['bottom']:>6}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("snapshot", type=Path, help="PNG snapshot of the editor")
    parser.add_argument("--json", action="store_true", help="print JSON instead of a table")
    parser.add_argument("--expect", type=Path, help="JSON with expected geometry")
    parser.add_argument("--overlay", type=Path, help="write an annotated PNG")
    parser.add_argument("--grid", type=int, default=0, help="grid spacing for the overlay")
    args = parser.parse_args()

    if not args.snapshot.exists():
        sys.exit(f"Snapshot nicht gefunden: {args.snapshot}")

    image = Image.open(args.snapshot)
    result = measure(image)

    if not result["columns"]:
        print("Keine Sektionsrahmen erkannt.", file=sys.stderr)
        return 2

    if args.json:
        print(json.dumps(result, indent=2))
    else:
        print_table(result)

    if args.overlay:
        render_overlay(image, result, args.grid, args.overlay)
        print(f"\nOverlay: {args.overlay}")

    if args.expect:
        expected = json.loads(args.expect.read_text(encoding="utf-8"))
        errors = check(result, expected)
        if errors:
            print("\nAbweichungen:")
            for error in errors:
                print(f"  - {error}")
            return 1
        print("\nAlle Erwartungen erfuellt.")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
