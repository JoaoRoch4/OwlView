// SPDX-License-Identifier: BSD-3-Clause
//
// The class diagram page's parsing (class-diagram.js), with no browser:
//   node --test docs/diagram/class-diagram.test.mjs

import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import test from "node:test";

import {
  blocksOf,
  graphOf,
  nameFromNodeId,
  neighboursOf,
  pagesOf,
  relationsOf,
} from "./class-diagram.js";

const md = [
  "# Diagrama",
  "## Desenho",
  "```mermaid",
  "classDiagram",
  "    QObject <|-- Draw",
  "    Draw <|-- Lamp",
  "    class Lamp {",
  "        <<abstract>>",
  "        +corner() QPointF",
  "    }",
  "    Draw ..> Render : as somas",
  "    Colors <.. Render : as cores",
  "    TileLayout o-- TileRow",
  "```",
  "## Listas",
  "```mermaid",
  "classDiagram",
  "    PlayerSession --> PlayQueue : toca",
  "```",
].join("\n");

test("the blocks under their headings", () => {
  const blocks = blocksOf(md);
  assert.equal(blocks.length, 2);
  assert.equal(blocks[0].title, "Desenho");
  assert.equal(blocks[1].title, "Listas");
  assert.match(blocks[1].source, /PlayerSession --> PlayQueue/);
});

test("an inheritance reads child to parent, the rest as drawn", () => {
  const { classes, annotations, relations } = relationsOf(blocksOf(md)[0].source);
  assert.ok(classes.has("Lamp") && classes.has("Render") && classes.has("TileRow"));
  assert.equal(annotations.get("Lamp"), "abstract");
  assert.deepEqual(relations[0], { from: "Draw", to: "QObject", kind: "inherits", label: "" });
  assert.deepEqual(relations[2], { from: "Draw", to: "Render", kind: "depends", label: "as somas" });
  assert.deepEqual(relations[3], { from: "Render", to: "Colors", kind: "depends", label: "as cores" });
  assert.equal(relations[4].kind, "has");
});

test("the graph merges the blocks and finds neighbours", () => {
  const graph = graphOf(blocksOf(md));
  assert.deepEqual([...graph.get("Lamp").parents], ["Draw"]);
  assert.deepEqual([...graph.get("Draw").children], ["Lamp"]);
  assert.equal(graph.get("PlayQueue").in[0].name, "PlayerSession");
  const near = neighboursOf(graph, "Draw");
  assert.ok(near.has("QObject") && near.has("Lamp") && near.has("Render"));
  assert.ok(!near.has("PlayQueue"));
});

test("Doxygen's tag file names each class's page", () => {
  const tag = `<?xml version='1.0'?><tagfile>
  <compound kind="class"><name>Lamp</name><filename>classLamp.html</filename></compound>
  <compound kind="struct"><name>GlassStep</name><filename>structGlassStep</filename></compound>
  <compound kind="class"><name>media::Thing</name><filename>classmedia_1_1Thing.html</filename></compound>
  <compound kind="file"><name>lamp.h</name><filename>lamp_8h.html</filename></compound>
  </tagfile>`;
  const pages = pagesOf(tag);
  assert.equal(pages.get("Lamp"), "classLamp.html");
  assert.equal(pages.get("GlassStep"), "structGlassStep.html");
  assert.equal(pages.get("Thing"), "classmedia_1_1Thing.html");
  assert.ok(!pages.has("lamp.h"));
});

test("a Mermaid node's id names its class", () => {
  assert.equal(nameFromNodeId("classId-DrawWindows-3"), "DrawWindows");
  assert.equal(nameFromNodeId("flowchart-x"), null);
});

test("the real diagram parses", () => {
  const text = readFileSync(new URL("../class-diagram.md", import.meta.url), "utf8");
  const blocks = blocksOf(text);
  assert.ok(blocks.length >= 6);
  const graph = graphOf(blocks);
  assert.ok(graph.get("Shadow").children.has("ShadowRail"));
  assert.ok(graph.get("DrawWindows").parents.has("Draw"));
  // The roots (0.0.93): QtObj is a QObject and an AppBase; Draw descends
  // from QtObj, a plain class from AppBase, a list model from neither.
  assert.deepEqual([...graph.get("QtObj").parents].sort(), ["AppBase", "QObject"]);
  assert.ok(graph.get("Draw").parents.has("QtObj"));
  assert.ok(!graph.get("Draw").parents.has("QObject"));
  assert.ok(graph.get("Render").parents.has("AppBase"));
  assert.deepEqual([...graph.get("MediaList").parents], ["QAbstractListModel"]);
  // The texts (0.0.3): every kind under DrawText.
  assert.ok(graph.get("DrawText").parents.has("Draw"));
  assert.ok(graph.get("DrawText").children.has("ClockText"));
  assert.equal(graph.get("DrawText").children.size, 36);
});
