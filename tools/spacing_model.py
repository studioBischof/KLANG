#!/usr/bin/env python3
"""Reference implementation of the KLANG alignment logic.

This is the executable version of DESIGN-SPACING-BRIEFING.md §4. It is not a
second source of truth for values: it demonstrates that one set of rules
produces every section, row and gap in the 1220x696 editor.

Rules
-----
R1  Every container is either a STACK (1D) or a GRID (2D, equal columns).
R2  Every container has padding and gap, both from the token scale.
R3  Children have a natural size. Leftover space (slack) is assigned by an
    explicit flex weight; without one it is split equally. Default alignment
    is start: slack stays at the end of the container.
R4  A section is a box with three bands: title (fixed), content (stack),
    bottom (fixed). Every section shares the bands, so first rows align.
R5  Sizes never come from free y values; they are sums of bands and rows.
R6  Exceptions are named and local (canvas, envelope fill), never global.

Run:
    python tools/spacing_model.py
    python tools/spacing_model.py --json
"""

from __future__ import annotations

import argparse
import json
import sys
from dataclasses import dataclass, field

# --------------------------------------------------------------------------
# Tokens (mirror of shared/DesignTokens.h)
# --------------------------------------------------------------------------

EDITOR_W, EDITOR_H = 1220, 696
EDGE_X = 18
HEADER_H = 64
COL_W, COL_GAP = 224, 16
COLUMN_BOTTOM = EDITOR_H - EDGE_X          # 678
SECTION_GAP = 16

INSET_X = 12
CONTENT_TOP = 32
CONTENT_BOTTOM = 14

ROW_TOGGLE = 28
ROW_CHOICE = 28
ROW_SLIDER = 42
ROW_KNOBS = 64
ROW_TITLE = 18

GAP_S = 8
GAP_M = 12
GAP_L = 24

ENV_SLIDER_MIN = 180

# --------------------------------------------------------------------------
# Content model (what the JSON describes; no frame heights)
# --------------------------------------------------------------------------


@dataclass
class Node:
    kind: str
    height: int
    gap: int = 0
    flex: int = 0                 # 1 = absorbs inner slack
    min_height: int | None = None

    def natural(self) -> int:
        return self.height


@dataclass
class Section:
    id: str
    nodes: list[Node] = field(default_factory=list)
    kind: str = "content"         # content | canvas | fixed
    flex: int = 0                 # 1 = absorbs column slack
    fixed_height: int = 0
    min_height: int = 0
    content_top: int = CONTENT_TOP
    content_bottom: int = CONTENT_BOTTOM

    def natural(self) -> int:
        if self.kind == "fixed":
            return self.fixed_height
        if self.kind == "canvas":
            return self.min_height
        return self.content_top + self.stack() + self.content_bottom

    def stack(self) -> int:
        return sum(n.gap + n.height for n in self.nodes)


def knob_row(gap: int = 0) -> Node:
    return Node("knobRow", ROW_KNOBS, gap)


SECTIONS: dict[str, Section] = {
    "macroOsc": Section("macroOsc", kind="fixed", fixed_height=436,
                        content_top=CONTENT_TOP),
    "scope": Section("scope", kind="canvas", min_height=100, flex=1,
                     content_top=0),
    "filter": Section("filter", [
        Node("choice", ROW_CHOICE),
        Node("slider", ROW_SLIDER, GAP_S),
        Node("slider", ROW_SLIDER, GAP_M),
        Node("slider", ROW_SLIDER, GAP_M),
        Node("component", 46, GAP_M),
    ]),
    "filterMods": Section("filterMods", [
        Node("toggle", ROW_TOGGLE),
        knob_row(GAP_L),
        knob_row(GAP_M),
    ], flex=1),
    "filterEnv": Section("filterEnv", [
        Node("vSliderRow", 234, 0, flex=1, min_height=ENV_SLIDER_MIN),
        Node("choice", 46, GAP_S),
    ]),
    "ampEnv": Section("ampEnv", [
        Node("vSliderRow", 234, 0, flex=1, min_height=ENV_SLIDER_MIN),
        Node("choice", 46, GAP_S),
    ]),
    "lfo": Section("lfo", [
        Node("choice", 46),
        Node("curveSwitch", 28, 6),
        Node("componentRow", 28, 10),
        knob_row(14),
        knob_row(10),
    ]),
    "modMatrix": Section("modMatrix", kind="canvas", min_height=200, flex=1),
    "voices": Section("voices", [
        knob_row(),
        knob_row(),
        Node("title", ROW_TITLE, 18),
        Node("toggle", ROW_TOGGLE),
        Node("title", ROW_TITLE, 6),
        Node("toggle", ROW_TOGGLE),
    ]),
    "voiceHold": Section("voiceHold", [Node("componentRow", 28)]),
    "glide": Section("glide", [Node("custom", 40)]),
    "amp": Section("amp", [knob_row()], flex=1),
}

COLUMNS = [
    (18, ["macroOsc", "scope"]),
    (258, ["filter", "filterMods"]),
    (498, ["filterEnv", "ampEnv"]),
    (738, ["lfo", "modMatrix"]),
    (978, ["voices", "voiceHold", "glide", "amp"]),
]

# --------------------------------------------------------------------------
# Layout engine
# --------------------------------------------------------------------------


def distribute(total: int, weights: list[int]) -> list[int]:
    """Integer distribution with deterministic remainder (largest weight first)."""
    if not weights:
        return []
    positive = [max(0, w) for w in weights]
    if sum(positive) == 0:
        positive = [1] * len(weights)
    weight_sum = sum(positive)
    shares = [total * w // weight_sum for w in positive]
    remainder = total - sum(shares)
    order = sorted(range(len(weights)), key=lambda i: (-weights[i], i))
    for i in order[: abs(remainder)]:
        shares[i] += 1 if remainder > 0 else -1
    return shares


def layout_column(x: int, ids: list[str]) -> list[dict]:
    sections = [SECTIONS[i] for i in ids]
    available = COLUMN_BOTTOM - HEADER_H - SECTION_GAP * (len(sections) - 1)
    naturals = [s.natural() for s in sections]
    free = available - sum(naturals)

    weights = [s.flex for s in sections]
    if free > 0 and sum(weights) == 0:
        weights = [1] * len(sections)
    shares = distribute(free, weights) if free != 0 else [0] * len(sections)

    result = []
    y = HEADER_H
    for section, natural, share in zip(sections, naturals, shares):
        height = natural + share
        if height <= 0:
            raise SystemExit(f"{section.id}: invalid height {height}")
        inner = height - section.content_top - section.content_bottom
        base = section.stack()
        delta = inner - base
        fills = [n for n in section.nodes if n.flex]
        heights = [n.height for n in section.nodes]

        if delta != 0:
            if not fills:
                if delta < 0:
                    raise SystemExit(
                        f"{section.id}: overflows by {-delta} px without a fill node")
            else:
                fill_weights = [n.flex if n.flex else 0 for n in section.nodes]
                add = distribute(delta, fill_weights)
                for i, node in enumerate(section.nodes):
                    heights[i] = node.height + add[i]
                    if node.min_height is not None:
                        heights[i] = max(node.min_height, heights[i])

        stack = sum(n.gap + h for n, h in zip(section.nodes, heights))
        slack = inner - stack
        if slack < 0:
            raise SystemExit(f"{section.id}: content overflow {slack} px")

        node_rects = []
        ny = y + section.content_top
        for node, h in zip(section.nodes, heights):
            ny += node.gap
            node_rects.append({"type": node.kind, "y": ny, "h": h})
            ny += h

        # Canvas/fixed sections draw their own content: the frame is the content.
        if section.kind in ("canvas", "fixed"):
            content_end = y + height
            slack = 0
        else:
            content_end = y + section.content_top + stack

        result.append({
            "id": section.id,
            "x": x,
            "y": y,
            "w": COL_W,
            "h": height,
            "natural": natural,
            "contentTop": section.content_top,
            "contentEnd": content_end,
            "slack": slack,
            "flex": section.flex,
            "nodes": node_rects,
        })
        y += height + SECTION_GAP

    if y - SECTION_GAP != COLUMN_BOTTOM:
        raise SystemExit(
            f"column {x}: bottom {y - SECTION_GAP}, expected {COLUMN_BOTTOM}")
    return result


def layout_all() -> dict:
    columns = []
    for x, ids in COLUMNS:
        columns.append({"x": x, "sections": layout_column(x, ids)})
    return {"editor": [EDITOR_W, EDITOR_H], "columns": columns}


# --------------------------------------------------------------------------
# Checks
# --------------------------------------------------------------------------


def checks(model: dict) -> list[str]:
    errors: list[str] = []

    for column in model["columns"]:
        sections = column["sections"]
        if sum(1 for s in sections if s["flex"]) > 1:
            errors.append(f"column {column['x']}: more than one flex section")
        for a, b in zip(sections, sections[1:]):
            if b["y"] - (a["y"] + a["h"]) != SECTION_GAP:
                errors.append(f"{a['id']}->{b['id']}: gap != {SECTION_GAP}")

        for section in sections:
            if section["slack"] < 0:
                errors.append(f"{section['id']}: negative slack")
            if section["id"] != "scope" and section["contentTop"] != CONTENT_TOP:
                errors.append(
                    f"{section['id']}: contentTop {section['contentTop']} != {CONTENT_TOP}")
            if section["nodes"]:
                first = section["nodes"][0]
                expected = section["y"] + section["contentTop"]
                if first["y"] != expected:
                    errors.append(
                        f"{section['id']}: first row at {first['y']}, expected {expected}")

    # bottom alignment
    bottoms = {c["sections"][-1]["y"] + c["sections"][-1]["h"]
               for c in model["columns"]}
    if bottoms != {COLUMN_BOTTOM}:
        errors.append(f"bottoms {sorted(bottoms)}, expected {COLUMN_BOTTOM}")

    # Invariant: the filterMods section carries the decided 84 px of air
    # (design-system §5.4/§12 "84 px Luft = 70 Slack + 14 Fußband"). That split
    # is a decision, not a coincidence, so fail hard when it drifts.
    for column in model["columns"]:
        for section in column["sections"]:
            if section["id"] != "filterMods":
                continue
            if section["slack"] != 70 or section["h"] != 308:
                raise SystemExit(
                    f"filterMods: invariant broken - slack {section['slack']} "
                    f"(expected 70), height {section['h']} (expected 308): "
                    "design-system §5.4/§12 fixes 84 px air = 70 slack + 14 bottom band")
    return errors


def print_table(model: dict) -> None:
    print(f"Editor {EDITOR_W}x{EDITOR_H}   content {HEADER_H}..{COLUMN_BOTTOM}   "
          f"columns {COL_W} + gap {COL_GAP}   section gap {SECTION_GAP}\n")
    print(f"{'Sektion':<12} {'x':>4} {'y':>4} {'h':>4} {'nat':>4} "
          f"{'cTop':>4} {'end':>4} {'slack':>5} {'flex':>4}")
    for column in model["columns"]:
        for s in column["sections"]:
            print(f"{s['id']:<12} {s['x']:>4} {s['y']:>4} {s['h']:>4} "
                  f"{s['natural']:>4} {s['contentTop']:>4} {s['contentEnd']:>4} "
                  f"{s['slack']:>5} {s['flex']:>4}")
        print()

    changed = [
        (s["id"], n)
        for column in model["columns"]
        for s in column["sections"]
        for n in s["nodes"]
        if n["h"] != next(x.height for x in SECTIONS[s["id"]].nodes
                          if x.kind == n["type"])
    ]
    if changed:
        print("Elastische Nodes (Regel R3):")
        for section_id, node in changed:
            base = next(x.height for x in SECTIONS[section_id].nodes
                        if x.kind == node["type"])
            print(f"  {section_id}.{node['type']}: {base} -> {node['h']} px")
        print()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()

    model = layout_all()
    errors = checks(model)

    if args.json:
        print(json.dumps(model, indent=2))
    else:
        print_table(model)

    if errors:
        print("Regelverstoesse:", file=sys.stderr if args.json else sys.stdout)
        for error in errors:
            print(f"  - {error}", file=sys.stderr if args.json else sys.stdout)
        return 1

    if not args.json:
        print("Alle Regeln erfuellt: gemeinsame Oberkante 96, gemeinsame "
              f"Unterkante {COLUMN_BOTTOM}, Gap {SECTION_GAP}.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
