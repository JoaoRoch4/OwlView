#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""The emoji that stand for a file's name (emojinames.cpp), as TrueType curves.

The app's text is drawn from its fonts' curves (the user, 2026-12-26: "o texto
do app tem que ser true type, ta? Vetorizado"), and Android's own emoji are
bitmaps. Google makes the same drawings as curves too (Noto Color Emoji,
COLRv1), but Qt 6.12.1 draws none of that format. It does draw the older one,
COLRv0: outlines one over the other, each of one colour. This turns the emoji
of emojinames.cpp from one into the other: every layer an outline of its own,
a gradient the mean of its colours.

    pip install fonttools
    make_emoji.py <Noto-COLRv1.ttf> owl-emoji.ttf

Noto-COLRv1.ttf: https://github.com/googlefonts/noto-emoji, v2.047, fonts/.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

from fontTools.colorLib.builder import buildCOLR, buildCPAL
from fontTools.fontBuilder import FontBuilder
from fontTools.misc.transform import Identity, Transform
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables import otTables

FAMILY = "Owl Emoji"
NAMES = Path(__file__).resolve().parents[1] / "emojinames.cpp"

Colour = tuple[float, float, float, float]
Layer = tuple[str, Transform, Colour]
Format = otTables.PaintFormat


class Flattener:
    """The layers of a COLRv1 emoji, bottom first."""

    def __init__(self, font: TTFont) -> None:
        self.colr = font["COLR"].table
        self.palette = font["CPAL"].palettes[0]
        self.bases = {
            record.BaseGlyph: record.Paint for record in self.colr.BaseGlyphList.BaseGlyphPaintRecord
        }

    def colour(self, index: int, alpha: float) -> Colour:
        entry = self.palette[index]
        return entry.red / 255, entry.green / 255, entry.blue / 255, entry.alpha / 255 * alpha

    def fill(self, paint: otTables.Paint) -> Colour:
        """A layer's one colour: its own, or its gradient's mean."""
        if paint.Format == Format.PaintSolid:
            return self.colour(paint.PaletteIndex, paint.Alpha)
        if hasattr(paint, "ColorLine"):
            stops = sorted(paint.ColorLine.ColorStop, key=lambda stop: stop.StopOffset)
            colours = [self.colour(stop.PaletteIndex, stop.Alpha) for stop in stops]
            at = [min(1.0, max(0.0, stop.StopOffset)) for stop in stops]
            # Each colour for as much of the line as is nearer to it.
            edges = [0.0, *((a + b) / 2 for a, b in zip(at, at[1:])), 1.0]
            wide = [b - a for a, b in zip(edges, edges[1:])]
            return tuple(sum(c[i] * w for c, w in zip(colours, wide)) for i in range(4))  # type: ignore[return-value]
        # A gradient may be moved under its outline: the colours are the same.
        return self.fill(paint.Paint)

    def layers(self, paint: otTables.Paint, moved: Transform = Identity) -> list[Layer]:
        if paint.Format == Format.PaintColrLayers:
            first = paint.FirstLayerIndex
            held = self.colr.LayerList.Paint[first:first + paint.NumLayers]
            return [layer for each in held for layer in self.layers(each, moved)]
        if paint.Format == Format.PaintGlyph:
            return [(paint.Glyph, moved, self.fill(paint.Paint))]
        if paint.Format == Format.PaintColrGlyph:
            return self.layers(self.bases[paint.Glyph], moved)
        if paint.Format == Format.PaintComposite:
            raise ValueError("a composite has no flat layers")
        return self.layers(paint.Paint, moved.transform(paint.getTransform()))


def main() -> None:
    source, target = TTFont(sys.argv[1]), sys.argv[2]
    emoji = re.findall(r"U'(.)'", NAMES.read_text(encoding="utf8"))
    cmap, glyphs, flat = source.getBestCmap(), source.getGlyphSet(), Flattener(source)
    drawn = {".notdef": TTGlyphPen(None).glyph()}
    advances = {".notdef": (0, 0)}
    layered: dict[str, list[tuple[str, int]]] = {}
    colours: list[Colour] = []
    for one in emoji:
        base = f"u{ord(one):X}"
        drawn[base] = TTGlyphPen(None).glyph()
        advances[base] = (source["hmtx"][cmap[ord(one)]][0], 0)
        layered[base] = []
        for number, (outline, moved, colour) in enumerate(flat.layers(flat.bases[cmap[ord(one)]])):
            pen = TTGlyphPen(None)
            glyphs[outline].draw(TransformPen(pen, moved))
            name = f"{base}.{number}"
            drawn[name] = pen.glyph()
            advances[name] = advances[base]
            if colour not in colours:
                colours.append(colour)
            layered[base].append((name, colours.index(colour)))

    made = FontBuilder(source["head"].unitsPerEm, isTTF=True)
    made.setupGlyphOrder(list(drawn))
    made.setupCharacterMap({ord(one): f"u{ord(one):X}" for one in emoji})
    made.setupGlyf(drawn)
    # Each outline's own left edge, as the glyph table has it.
    table = made.font["glyf"]
    made.setupHorizontalMetrics(
        {name: (wide, getattr(table[name], "xMin", 0)) for name, (wide, _) in advances.items()}
    )
    lines = source["hhea"]
    made.setupHorizontalHeader(ascent=lines.ascent, descent=lines.descent)
    made.setupNameTable(
        {
            "copyright": source["name"].getDebugName(0) or "",
            "familyName": FAMILY,
            "styleName": "Regular",
            "uniqueFontIdentifier": f"{FAMILY}, from {source['name'].getDebugName(3)}",
            "fullName": FAMILY,
            "psName": FAMILY.replace(" ", ""),
            "version": source["name"].getDebugName(5) or "",
            "licenseDescription": "SIL Open Font License, Version 1.1",
            "licenseInfoURL": "https://openfontlicense.org",
        }
    )
    made.setupOS2(sTypoAscender=lines.ascent, sTypoDescender=lines.descent,
                  usWinAscent=lines.ascent, usWinDescent=-lines.descent)
    made.setupPost()
    made.font["COLR"] = buildCOLR(layered, version=0)
    made.font["CPAL"] = buildCPAL([colours])
    # The same file from the same source.
    made.font["head"].created = made.font["head"].modified = source["head"].modified
    made.font.recalcTimestamp = False
    made.save(target)
    print(f"{len(emoji)} emoji, {len(drawn)} outlines, {len(colours)} colours")


if __name__ == "__main__":
    main()
