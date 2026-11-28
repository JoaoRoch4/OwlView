// SPDX-License-Identifier: BSD-3-Clause
//
// The class diagram (docs/class-diagram.md), interactive and tied to the
// Doxygen pages (the user's request of 2026-11-28: "crie um script js que
// deixa o diagrama do agente interativo junto com o doxygen").
//
// What it does, in the page class-diagram.html:
// - reads class-diagram.md and draws each of its Mermaid blocks (one per
//   area, under its ## heading) with Mermaid;
// - a click on a class opens a side panel: its parents, children and what
//   it uses or is used by (read from the diagram's own lines, each a link
//   to that class), and its Doxygen page, shown in the panel and a link to
//   open it whole;
// - hovering a class lights it and its neighbours and dims the rest;
// - the search box (or "/") finds a class in every block; Enter goes to the
//   first, Esc closes the panel; #Name in the URL opens one;
// - each block zooms with the wheel or a pinch and pans with a drag;
//   a double click puts it back.
//
// Where the files are: the page sits in docs/diagram/ (the diagram one
// folder up) or, copied by the Doxyfile's HTML_EXTRA_FILES, beside the
// Doxygen pages in <build>/doc/html/ (all three files in one folder). The
// Doxygen pages are found through Doxygen's tag file (qtmediaplayer.tag,
// GENERATE_TAGFILE), looked for beside the page, then in ?doc=<folder>,
// then in ../../build/doc/html/. Without one, the classes stay clickable
// for their relations, with no Doxygen link. fetch() needs the page served
// over http (python3 -m http.server from the project's root, then
// /docs/diagram/class-diagram.html), not opened as a file.
//
// The parsing below has no browser in it, so node:test checks it
// (class-diagram.test.mjs).

// Mermaid as an ES module, a fixed version (no "latest").
const MERMAID_URL =
  "https://cdn.jsdelivr.net/npm/mermaid@11.4.1/dist/mermaid.esm.min.mjs";

// --- Parsing (no DOM) ------------------------------------------------------

// A Mermaid class diagram relation: from, arrow, to, an optional label.
const RELATION =
  /^\s*([A-Za-z_][\w.:]*)\s*(?:"[^"]*"\s*)?(<\|--|--\|>|<\|\.\.|\.\.\|>|\*--|--\*|o--|--o|-->|<--|\.\.>|<\.\.|--|\.\.)\s*(?:"[^"]*"\s*)?([A-Za-z_][\w.:]*)\s*(?::\s*(.*))?$/;
// A class declared on its own (class X, class X { … }, class X~T~).
const CLASS_LINE = /^\s*class\s+([A-Za-z_][\w.:]*)/;
// A class's annotation inside its block (<<abstract>>).
const ANNOTATION = /^\s*<<\s*([^>]+?)\s*>>\s*$/;

// The ## sections of the Markdown and their Mermaid blocks, in order:
// [{title, source}].
export function blocksOf(markdown) {
  const blocks = [];
  let title = "";
  let inside = false;
  let lines = [];
  for (const line of markdown.split(/\r?\n/)) {
    if (!inside) {
      const heading = /^##\s+(.*)$/.exec(line);
      if (heading) title = heading[1].trim();
      if (/^```mermaid\s*$/.test(line)) {
        inside = true;
        lines = [];
      }
    } else if (/^```\s*$/.test(line)) {
      inside = false;
      blocks.push({ title, source: lines.join("\n") });
    } else {
      lines.push(line);
    }
  }
  return blocks;
}

// What one block says about its classes: the names, each one's annotation,
// and the relations, each as {from, to, kind, label} where an inheritance
// always reads child → parent ("inherits") and the rest from → to as drawn
// ("uses", "has", "depends").
export function relationsOf(source) {
  const classes = new Set();
  const annotations = new Map();
  const relations = [];
  let open = null;
  for (const line of source.split("\n")) {
    if (open) {
      if (/^\s*}\s*$/.test(line)) {
        open = null;
      } else {
        const note = ANNOTATION.exec(line);
        if (note) annotations.set(open, note[1]);
      }
      continue;
    }
    const declared = CLASS_LINE.exec(line);
    if (declared) {
      classes.add(declared[1]);
      if (/\{\s*$/.test(line)) open = declared[1];
      continue;
    }
    const match = RELATION.exec(line);
    if (!match) continue;
    const [, left, arrow, right, label] = match;
    classes.add(left);
    classes.add(right);
    relations.push(relation(left, arrow, right, (label || "").trim()));
  }
  return { classes, annotations, relations };
}

function relation(left, arrow, right, label) {
  switch (arrow) {
    case "<|--":
    case "<|..":
      return { from: right, to: left, kind: "inherits", label };
    case "--|>":
    case "..|>":
      return { from: left, to: right, kind: "inherits", label };
    case "*--":
    case "o--":
      return { from: left, to: right, kind: "has", label };
    case "--*":
    case "--o":
      return { from: right, to: left, kind: "has", label };
    case "<--":
      return { from: right, to: left, kind: "uses", label };
    case "<..":
      return { from: right, to: left, kind: "depends", label };
    case "..>":
    case "..":
      return { from: left, to: right, kind: "depends", label };
    default:
      return { from: left, to: right, kind: "uses", label };
  }
}

// Every block's classes and relations merged: name → {parents, children,
// out, in, annotation, blocks}, out and in as [{name, kind, label}].
export function graphOf(blocks) {
  const graph = new Map();
  const node = (name) => {
    if (!graph.has(name)) {
      graph.set(name, {
        parents: new Set(),
        children: new Set(),
        out: [],
        in: [],
        annotation: "",
        blocks: new Set(),
      });
    }
    return graph.get(name);
  };
  blocks.forEach((block, index) => {
    const { classes, annotations, relations } = relationsOf(block.source);
    for (const name of classes) node(name).blocks.add(index);
    for (const [name, note] of annotations) node(name).annotation = note;
    for (const { from, to, kind, label } of relations) {
      if (kind === "inherits") {
        node(from).parents.add(to);
        node(to).children.add(from);
      } else {
        node(from).out.push({ name: to, kind, label });
        node(to).in.push({ name: from, kind, label });
      }
    }
  });
  return graph;
}

// The classes next to name: its parents, children and both ends of what
// it uses.
export function neighboursOf(graph, name) {
  const entry = graph.get(name);
  const near = new Set([name]);
  if (!entry) return near;
  for (const other of entry.parents) near.add(other);
  for (const other of entry.children) near.add(other);
  for (const { name: other } of entry.out) near.add(other);
  for (const { name: other } of entry.in) near.add(other);
  return near;
}

// Doxygen's tag file: class or struct name → its page (a path relative to
// the HTML folder). Newer Doxygens write the file without ".html".
export function pagesOf(tagXml) {
  const pages = new Map();
  const compound =
    /<compound kind="(class|struct|union|interface)"[^>]*>([\s\S]*?)<\/compound>/g;
  for (const [, , body] of tagXml.matchAll(compound)) {
    const name = /<name>([^<]+)<\/name>/.exec(body);
    const file = /<filename>([^<]+)<\/filename>/.exec(body);
    if (!name || !file) continue;
    const page = file[1].endsWith(".html") ? file[1] : `${file[1]}.html`;
    // The diagram names classes without their namespace.
    const short = name[1].split("::").pop();
    pages.set(name[1], page);
    if (!pages.has(short)) pages.set(short, page);
  }
  return pages;
}

// A Mermaid node's class name, from its id (classId-<Name>-<n>) or its
// first label.
export function nameFromNodeId(id) {
  const match = /^classId-(.+)-\d+$/.exec(id || "");
  return match ? match[1] : null;
}

// --- The page ----------------------------------------------------------------

async function firstText(urls) {
  for (const url of urls) {
    try {
      const response = await fetch(url, { cache: "no-cache" });
      if (response.ok) return { url, text: await response.text() };
    } catch {
      // The next one.
    }
  }
  return null;
}

function docFolders() {
  const asked = new URLSearchParams(location.search).get("doc");
  const folders = ["./"];
  if (asked) folders.push(asked.endsWith("/") ? asked : `${asked}/`);
  folders.push("../../build/doc/html/");
  return folders;
}

function element(tag, attributes = {}, text = "") {
  const made = document.createElement(tag);
  for (const [key, value] of Object.entries(attributes)) {
    made.setAttribute(key, value);
  }
  if (text) made.textContent = text;
  return made;
}

// Wheel or pinch zoom, drag pan, double click back, on one block's SVG.
function zoomable(frame, svg) {
  let scale = 1;
  let x = 0;
  let y = 0;
  const apply = () => {
    svg.style.transform = `translate(${x}px, ${y}px) scale(${scale})`;
  };
  svg.style.transformOrigin = "0 0";
  frame.addEventListener(
    "wheel",
    (event) => {
      event.preventDefault();
      const box = frame.getBoundingClientRect();
      const px = event.clientX - box.left;
      const py = event.clientY - box.top;
      const next = Math.min(6, Math.max(0.3, scale * Math.exp(-event.deltaY / 400)));
      x = px - ((px - x) * next) / scale;
      y = py - ((py - y) * next) / scale;
      scale = next;
      apply();
    },
    { passive: false },
  );
  const pointers = new Map();
  let pinchFrom = 0;
  frame.addEventListener("pointerdown", (event) => {
    if (event.target.closest && event.target.closest("g.node")) return;
    frame.setPointerCapture(event.pointerId);
    pointers.set(event.pointerId, { x: event.clientX, y: event.clientY });
    if (pointers.size === 2) {
      const [a, b] = [...pointers.values()];
      pinchFrom = Math.hypot(a.x - b.x, a.y - b.y) / scale;
    }
  });
  frame.addEventListener("pointermove", (event) => {
    const last = pointers.get(event.pointerId);
    if (!last) return;
    const now = { x: event.clientX, y: event.clientY };
    pointers.set(event.pointerId, now);
    if (pointers.size === 1) {
      x += now.x - last.x;
      y += now.y - last.y;
    } else if (pointers.size === 2 && pinchFrom > 0) {
      const [a, b] = [...pointers.values()];
      scale = Math.min(6, Math.max(0.3, Math.hypot(a.x - b.x, a.y - b.y) / pinchFrom));
    }
    apply();
  });
  const release = (event) => {
    pointers.delete(event.pointerId);
    if (pointers.size < 2) pinchFrom = 0;
  };
  frame.addEventListener("pointerup", release);
  frame.addEventListener("pointercancel", release);
  frame.addEventListener("dblclick", (event) => {
    if (event.target.closest && event.target.closest("g.node")) return;
    scale = 1;
    x = 0;
    y = 0;
    apply();
  });
}

async function start() {
  const status = document.getElementById("status");
  const diagram = await firstText(["class-diagram.md", "../class-diagram.md"]);
  if (!diagram) {
    status.textContent =
      "class-diagram.md não encontrado: sirva a página por http " +
      "(python3 -m http.server na raiz do projeto).";
    return;
  }
  const blocks = blocksOf(diagram.text);
  const graph = graphOf(blocks);

  let docBase = null;
  let pages = new Map();
  for (const folder of docFolders()) {
    const tag = await firstText([`${folder}qtmediaplayer.tag`]);
    if (tag) {
      docBase = folder;
      pages = pagesOf(tag.text);
      break;
    }
  }
  status.textContent = docBase
    ? `${graph.size} classes, ${blocks.length} áreas; Doxygen em ${docBase} ` +
      `(${pages.size} páginas).`
    : `${graph.size} classes, ${blocks.length} áreas; sem a página do ` +
      "Doxygen (rode ./buildApk.py --doc, ou passe ?doc=<pasta html>).";

  const { default: mermaid } = await import(MERMAID_URL);
  const dark = matchMedia("(prefers-color-scheme: dark)").matches;
  mermaid.initialize({
    startOnLoad: false,
    securityLevel: "strict",
    theme: dark ? "dark" : "default",
    class: { hideEmptyMembersBox: true },
  });

  const toc = document.getElementById("toc");
  const sections = document.getElementById("sections");
  // name → the nodes drawn for it, in every block.
  const drawn = new Map();

  for (const [index, block] of blocks.entries()) {
    const anchor = `area-${index}`;
    const link = element("a", { href: `#${anchor}` }, block.title || `Área ${index + 1}`);
    toc.append(link);
    const section = element("section", { id: anchor });
    section.append(element("h2", {}, block.title || `Área ${index + 1}`));
    const frame = element("div", { class: "frame" });
    section.append(frame);
    sections.append(section);
    try {
      const { svg } = await mermaid.render(`diagram-${index}`, block.source);
      frame.innerHTML = svg;
    } catch (error) {
      frame.textContent = `Mermaid não desenhou este bloco: ${error.message}`;
      continue;
    }
    const svgElement = frame.querySelector("svg");
    svgElement.removeAttribute("height");
    svgElement.style.maxWidth = "none";
    zoomable(frame, svgElement);
    for (const node of svgElement.querySelectorAll("g.node")) {
      const name = nameFromNodeId(node.id) ||
        (node.textContent || "").trim().split(/\s+/)[0];
      if (!graph.has(name)) continue;
      node.dataset.cls = name;
      node.classList.add("cls");
      if (!drawn.has(name)) drawn.set(name, []);
      drawn.get(name).push(node);
      node.addEventListener("mouseenter", () => light(name));
      node.addEventListener("mouseleave", () => light(null));
      node.addEventListener("click", (event) => {
        event.stopPropagation();
        select(name);
      });
    }
  }

  function light(name) {
    const near = name ? neighboursOf(graph, name) : null;
    for (const [cls, nodes] of drawn) {
      for (const node of nodes) {
        node.classList.toggle("dim", near !== null && !near.has(cls));
        node.classList.toggle("near", near !== null && near.has(cls) && cls !== name);
        node.classList.toggle("lit", cls === name);
      }
    }
  }

  const panel = document.getElementById("panel");
  const title = document.getElementById("panel-title");
  const facts = document.getElementById("panel-facts");
  const docLink = document.getElementById("panel-doc");
  const docFrame = document.getElementById("panel-frame");

  function chips(label, names) {
    if (names.length === 0) return;
    const row = element("div", { class: "row" });
    row.append(element("span", { class: "key" }, label));
    for (const { name, note, href } of names) {
      const chip = element("a", { href: href || `#${encodeURIComponent(name)}`, class: "chip" }, name);
      if (note) chip.title = note;
      row.append(chip);
    }
    facts.append(row);
  }

  function select(name) {
    const entry = graph.get(name);
    if (!entry) return;
    if (decodeURIComponent(location.hash.slice(1)) !== name) {
      history.replaceState(null, "", `#${encodeURIComponent(name)}`);
    }
    for (const nodes of drawn.values()) {
      for (const node of nodes) node.classList.remove("chosen");
    }
    for (const node of drawn.get(name) || []) node.classList.add("chosen");
    const first = (drawn.get(name) || [])[0];
    if (first) first.scrollIntoView({ block: "center", inline: "center", behavior: "smooth" });

    title.textContent = name;
    facts.replaceChildren();
    if (entry.annotation) facts.append(element("div", { class: "note" }, `«${entry.annotation}»`));
    chips("Herda de", [...entry.parents].map((n) => ({ name: n })));
    chips("Filhas", [...entry.children].map((n) => ({ name: n })));
    chips("Usa", entry.out.map(({ name: n, kind, label }) => ({ name: n, note: [kind, label].filter(Boolean).join(": ") })));
    chips("Usada por", entry.in.map(({ name: n, kind, label }) => ({ name: n, note: [kind, label].filter(Boolean).join(": ") })));
    chips("Áreas", [...entry.blocks].map((i) => ({ name: blocks[i].title, href: `#area-${i}` })));

    const page = pages.get(name);
    if (docBase && page) {
      const url = docBase + page;
      docLink.href = url;
      docLink.hidden = false;
      docFrame.src = url;
      docFrame.hidden = false;
    } else {
      docLink.hidden = true;
      docFrame.hidden = true;
      docFrame.removeAttribute("src");
    }
    panel.hidden = false;
  }

  function closePanel() {
    panel.hidden = true;
    for (const nodes of drawn.values()) {
      for (const node of nodes) node.classList.remove("chosen");
    }
    history.replaceState(null, "", location.pathname + location.search);
  }
  document.getElementById("panel-close").addEventListener("click", closePanel);

  const search = document.getElementById("search");
  const names = [...graph.keys()].sort();
  const list = document.getElementById("names");
  for (const name of names) list.append(element("option", { value: name }));
  search.addEventListener("input", () => {
    const text = search.value.trim().toLowerCase();
    for (const [cls, nodes] of drawn) {
      for (const node of nodes) {
        node.classList.toggle("dim", text !== "" && !cls.toLowerCase().includes(text));
        node.classList.toggle("found", text !== "" && cls.toLowerCase().includes(text));
      }
    }
  });
  search.addEventListener("keydown", (event) => {
    if (event.key !== "Enter") return;
    const text = search.value.trim().toLowerCase();
    const hit = names.find((n) => n.toLowerCase() === text) ||
      names.find((n) => n.toLowerCase().includes(text));
    if (hit) select(hit);
  });
  document.addEventListener("keydown", (event) => {
    if (event.key === "/" && document.activeElement !== search) {
      event.preventDefault();
      search.focus();
    } else if (event.key === "Escape") {
      closePanel();
      search.blur();
    }
  });

  const fromHash = () => {
    const name = decodeURIComponent(location.hash.slice(1));
    if (graph.has(name)) select(name);
  };
  addEventListener("hashchange", fromHash);
  fromHash();
}

if (typeof document !== "undefined") {
  start();
}
