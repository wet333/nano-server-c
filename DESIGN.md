# Design Document: Nano Server C demo site

> Source of truth for the visual and structural design of the demo site in `bin/`.
> Read this fully before making a design change, and update it after every change.

## 1. Brief

- **Subject:** The demo site served by Nano Server C, a static file server written in C.
- **Concept:** "Reference docs". The site is the server's documentation, in the plain, modern style of good developer docs: a sidebar, one readable column, numbered figures and tables. Nothing is decoration; every graphic explains the code.
- **Audience:** Developers who build the server, open `http://localhost:8080/index.html` and want to see how it is built and what it does.
- **Primary goal:** Make the architecture easy to understand. Diagrams are drawn by a library (Mermaid) from text, in standard notations: a context diagram, a layered dependency graph, a sequence diagram and a flowchart. The six HTTP features each keep their own page, with a diagram of the code path and a demo that sends a real request.
- **Voice:** Plain, modern English. Short sentences, exact facts.
- **Originality level:** 2, Detailed. Conventional docs structure, made good by type, spacing and clear diagrams. The user asked for something "more serious and modern" after rejecting two original (level 4) directions.

## 2. Hard constraints from the server

| Constraint | Consequence |
| --- | --- |
| Only `.html`, `.htm`, `.css`, `.json` and `.png` get a real `Content-Type`. Everything else is `text/plain`, and no `nosniff` header is sent. | Classic `<script src>` files still run, so `assets/site.js` and `vendor/mermaid.min.js` work. ES modules don't (browsers check their type), so Mermaid add-ons that ship only as modules, such as the ELK layout, can't be used. No `.svg`, web font or `.ico` files: the favicon is an SVG `data:` URI and fonts are local. |
| `GET /` returns 404, and query strings become part of the file name. | Link to `index.html` explicitly. No `?v=` cache busting: a reload with the cache off is the way to see a new file. |
| Paths resolve against the folder where the server was started. | Every link is **relative**, so the site works from `bin/` and from the project root (`/bin/index.html`). Scripts build request paths with `new URL(…, location.href)`. |
| One client at a time, one request per connection. | Each page loads 4 files: the HTML, `styles.css`, `vendor/mermaid.min.js` (3.6 MB) and `assets/site.js`. Demos send requests one after another, never in parallel. |
| A client that leaves mid-transfer makes the server log an error. | Scripts read every response body completely and never cancel a fetch. |
| Every byte should come from the C server. | No CDNs. Mermaid is vendored, pinned to 11.17.2, with its MIT license in `bin/vendor/`. No framework and no build step. |

Tokens are CSS custom properties in `bin/styles.css`. Components are plain CSS classes (BEM-like: `.block__part--variant`).

## 3. Color tokens

Light and dark schemes, from `prefers-color-scheme`. Neutral zinc grays and one blue accent.

| Token | Light | Dark | Role |
| --- | --- | --- | --- |
| `--bg` | `#ffffff` | `#09090b` | Page background, diagram nodes |
| `--bg-subtle` | `#fafafa` | `#0f0f12` | Figure bars, table heads, demo controls, diagram groups |
| `--bg-muted` | `#f4f4f5` | `#18181b` | Inline code, hover, sequence actors |
| `--border`, `--border-strong` | `#e4e4e7`, `#d4d4d8` | `#27272a`, `#3f3f46` | Hairlines, inputs, diagram group frames |
| `--fg` | `#18181b` | `#fafafa` | Text |
| `--fg-muted` | `#52525b` | `#a1a1aa` | Secondary text, captions |
| `--fg-subtle` | `#71717a` | `#8f8f99` | Labels, diagram lines |
| `--accent`, `--accent-fg` | `#2563eb`, `#1d4ed8` | `#3b82f6`, `#60a5fa` | Focus, selection, "calls" lines; `-fg` for links and accent text |
| `--accent-subtle`, `--accent-border` | `#eff6ff`, `#bfdbfe` | `#0d1b33`, `#1e3a8a` | Active nav item, notes in sequence diagrams |
| `--accent-solid` | `#2563eb` | same | Primary button fill (white text, 5.2:1) |
| `--ok`, `--ok-subtle` | `#15803d`, `#f0fdf4` | `#4ade80`, `#06200f` | 2xx results, the 200 node |
| `--err`, `--err-subtle` | `#b91c1c`, `#fef2f2` | `#f87171`, `#2a0c0c` | 4xx results, the 404 node, terminal errors |
| `--l-program` | `#52525b` | `#a1a1aa` | Layer 4, Program |
| `--l-handlers` | `#1d4ed8` | `#60a5fa` | Layer 3, Handlers |
| `--l-http` | `#0f766e` | `#2dd4bf` | Layer 2, HTTP |
| `--l-network` | `#6d28d9` | `#a78bfa` | Layer 1, Network |
| `--term-bg`, `--term-fg` | `#18181b`, `#e4e4e7` | `#000000`, same | The server terminal, dark in both schemes |

Each layer color has a `-subtle` partner. The classes `.l-program`, `.l-handlers`, `.l-http` and `.l-network` set `--layer` and `--layer-subtle`, so tags and legends take a layer's colors.

**The rule:** layer colors mark where code lives, and only that. They are the same in tags, tables, legends and diagram nodes, so a reader learns them once.

Contrast (WCAG AA, 4.5:1): every text pair passes in both schemes. The lowest are `--fg-subtle` on `--bg-subtle` (4.6:1, light) and `--ok` on `--ok-subtle` (4.8:1, light).

## 4. Typography

| Role | Family | Usage |
| --- | --- | --- |
| Sans | `--font-sans`: Inter, then system-ui, Segoe UI, Roboto | Headings (weight 650, tracking −0.015em to −0.025em) and running text (16px, line height 1.7) |
| Mono | `--font-mono`: JetBrains Mono, then ui-monospace, SF Mono, Cascadia Code, DejaVu Sans Mono | Code, file names, functions, the terminal, the response viewer |

Both are local fonts (installed on the target machine) with long fallbacks, because a web font would be sent as `text/plain`. Diagrams use the sans stack too.

Scale: `--text-xs` 0.75rem, `--text-sm` 0.875rem, `--text-base` 1rem, `--text-lg` 1.125rem (ledes, `h3`), `--text-xl` 1.375rem (stats), `--text-2xl` up to 1.875rem (`h2`), `--text-3xl` up to 2.75rem (`h1`).

## 5. Spacing and layout

- Spacing: `--space-1` to `--space-8` (0.25rem to 4rem). Radius `--radius` 10px, `--radius-sm` 6px.
- Sticky `.topbar` (3.5rem): brand, version, three links.
- `.layout`: from 64rem up, a sticky 15rem `.sidebar` and the `.doc` column. Below 64rem the sidebar is a `<details data-menu>` "Menu" above the content; `site.js` opens it on wide screens and hides its summary.
- `.doc` is up to `--content-w` (64rem) wide, for figures, tables and demos. Paragraphs, lists and callouts stop at `--prose-w` (44rem, about 75 characters).
- `h2` sections have a top rule. A `#` anchor link appears on hover.
- Mobile first. Tables with more than two columns use `.table--stack`: below 48rem each row becomes a card, and each cell shows its `data-label`.
- Touch targets: `--tap` (44px) for the menu; buttons are at least 36px tall.

## 6. Signature element

**What:** Figure 2 on the home page, the module dependency graph. Four layer groups stacked top to bottom (Program, Handlers, HTTP, Network), each `.c` file a box in its layer color with a one-line job, and an arrow for every "calls a function of". Hover or select a module: its outgoing calls turn blue, its callers' lines turn dashed and dark, every other module fades, and a panel under the figure shows its path, job, functions, calls and callers (each a button that selects that module).

**Why:** The user found the hand-drawn diagram ugly and hard to understand, and asked for a library. A layered graph in a standard notation reads at a glance; the highlight answers "what does this file touch?" without redrawing.

**How it works:**

- Mermaid draws the graph from the text in the page (`flowchart TB` with one `subgraph` per layer). Three invisible links (`~~~`) keep the layers stacked in order.
- `site.js` fires `diagram:render` on the figure with the SVG. The page script finds nodes by id (`…-flowchart-<module>-N`) and edges by id (`…-L_<from>_<to>_N`), and adds classes. Highlighted lines get copies of the arrow marker in their color.
- The module data comes from Table 1 (`tr[data-module]`), so there is one source for each module's job and functions.
- Without JavaScript, the figure shows the Mermaid source text.

## 7. Diagrams

Every diagram is a `figure.diagram[data-diagram]` with a bar (title, **Expand**, **Source**), a `.diagram__body` holding `<pre class="mermaid">`, and a `figcaption`. Write the source as plain text in the `<pre>`; `site.js` decodes its HTML so labels can use `<br/>`, `<b>` and `<small>`.

- **Theme:** Mermaid's `base` theme, filled from the CSS tokens at render time (`themeVariables()` in `site.js`). The diagrams are drawn again when the color scheme changes.
- **Layer colors:** give nodes the classes `program`, `handlers`, `http` or `network` (`class a,b http` plus a minimal `classDef`). CSS colors them with `!important`, because Mermaid scopes its own styles to the SVG id. `ok`, `err` and `external` (dashed) work the same way.
- **Size:** a diagram scales down to the column. Keep it under about 1,000px wide so its text stays readable at desktop widths; `data-min` with `--min` sets the width under which it scrolls sideways on phones instead of shrinking. **Expand** opens it at full size in a `<dialog>`.
- **Sequence diagrams:** actor width 100, margin 16, 13px text. Only messages between neighboring participants widen the gaps, so keep those labels short, and use notes over two participants for longer text.
- Avoid Mermaid keywords as node ids (`end`, `class`, `style`, `default` and similar).

| Page | Figures |
| --- | --- |
| `index.html` | 1 System context (`flowchart LR`), 2 Module dependencies (interactive), 3 One request from connect to close (`sequenceDiagram`), 4 From start to shutdown (`flowchart TB`) |
| `pages/request.html` | Request text → method and path → file |
| `pages/methods.html` | Eight method names → `http_method_parse()` → `router_handle()` → the file, 405 or 501 |
| `pages/status.html` | The route table decides 405 or 501, then `fopen()` decides 200 or 404 |
| `pages/headers.html` | The calls that build and send a 200 head |
| `pages/mime.html` | Extension → `Content-Type` |
| `pages/streaming.html` | The 4 KB loop (sequence); a client that leaves early (sequence) |

## 8. Pages and components

| Page | Demo |
| --- | --- |
| `index.html` | "Trace a real request": `GET /index.html` or `/missing.html`, with the server's log lines and the real response head |
| `pages/request.html` | Path field and presets, response viewer |
| `pages/methods.html` | Sends all eight methods one after another, and shows the `Allow` header of a 405 |
| `pages/status.html` | `GET index.html`, `GET missing.html`, `POST index.html` and `BREW index.html` |
| `pages/headers.html` | Head of this page and of a 404 |
| `pages/mime.html` | Requests six files and shows each `Content-Type` |
| `pages/streaming.html` | Streams the 2 MB PNG into a 503-square meter, then shows it |

The six feature pages share one shell: top bar, sidebar (the current page marked `aria-current="page"`), footer and scripts. To add one, copy an existing page and change its `<main>`, then add it to the sidebar of every page and to the cards on `index.html`.

| Class | What it is |
| --- | --- |
| `.topbar`, `.brand`, `.version`, `.topnav` | Top bar |
| `.layout`, `.sidebar`, `.sidebar__group`, `.doc` | Page frame |
| `.page-head`, `.eyebrow`, `.lede`, `.meta`, `.involved` | Page heading and the modules a page is about |
| `.stats` | Key numbers |
| `.diagram`, `.diagram__bar/__body/__source/__error`, `.legend`, `.inspector`, `.lightbox` | Figures |
| `.steps`, `.code`, `.terminal`, `.callout` | Content blocks |
| `.table`, `.table--stack`, `.result.is-ok/.is-err`, `.num`, `.nowrap` | Tables |
| `.tag`, `.tag--mono`, `.pill--ok/--err`, `.chip-link` | Small labels |
| `.button`, `.button--primary/--ghost/--sm`, `.actions` | Buttons |
| `.demo`, `.demo__controls/__status/__output`, `.response`, `.field` | Try-it panels |
| `.anatomy`, `.message`, `.crlf`, `.codes-grid`, `.code-card`, `.meter`, `.payload` | Feature-page blocks |
| `.cards`, `.card`, `.pager` | Navigation blocks |

`assets/site.js` exposes `window.Site`: `summon()` reads the whole body, `showResponse()` fills a demo panel, `headLines()` rebuilds the head in the server's header order, `serverLog()` gives the log lines of a `GET`, in the server's format (time, level, message). Elements that need JavaScript start `hidden` with `data-needs-script`, and a `<noscript>` note says what to do instead.

## 9. Copy voice

Plain English. Name the feature, not a theme ("Status codes"). Facts stay exact: real header names, real byte counts, real function and file names in `<code>`. Buttons say what they do. Figures and tables are numbered per page and captioned with a bold first sentence. No exclamation marks.

## 10. Decision log

| Date | Decision | Rationale |
| --- | --- | --- |
| 2026-10-08 | First redesign: "the page is the response", level 4. | Replaced a generic beige retro template with a design built from HTTP message anatomy. |
| 2026-10-08 | Probe tour, `bin/samples/`, relative links. | Visitors can test each MIME type and the 404 from the page itself. |
| 2026-10-08 | **Redesign** to "Ye Olde Webbe Server". | The user wanted an old-school 1980s–1990s web style with a medieval theme, and one simple page per HTTP feature. |
| 2026-12-17 | Added Chamber 7, Architecture. | The user asked for a simple page that explains how the server is built. |
| 2026-12-17 | **Redesign** to "Datasheet", level 4. The medieval direction is archived below. Architecture moves to the home page as an interactive block diagram; Chamber 7 is removed; the six feature pages are rebuilt as 6.1–6.6 with a minimap of the layers. | The user found the medieval site hard to read and asked for something modern that explains the architecture graphically. They chose: original (level 4), English copy, architecture on the home page. |
| 2026-12-17 | Orange is reserved for the request; four muted layer colors mark where code lives. | One meaning per color keeps the diagram readable: you can always find the request. |
| 2026-12-17 | Removed `images/parchment.png` and `images/stone.png`; added `samples/chip.png` (64 × 64, 217 bytes) for the PNG row in 6.5. | The textures belonged to the old theme. The content-type demo still needs a small PNG. |
| 2026-12-17 | **Redesign** to "Reference docs", level 2. The Datasheet direction is archived below. | The user found the Datasheet site unappealing and its hand-drawn diagram ugly and hard to understand, and asked for something more serious and modern, with a library to draw the architecture. |
| 2026-12-17 | Diagrams are drawn by Mermaid 11.17.2, vendored in `bin/vendor/` (the IIFE build, MIT). | Diagrams as text, in standard notations, already used in `Docs.md`. 11.x rather than 13.0.0, which came out the day before with a rewritten API. A classic script runs even though the server sends it as `text/plain`. |
| 2026-12-17 | One shared `assets/site.js`; the six feature pages share one shell. | One copy of the helpers and of the diagram setup instead of seven. |
| 2026-12-17 | Figures may be wider (64rem) than prose (44rem), and every figure has Expand. | Diagrams stay close to full size on desktop while lines of text stay short. Phones scroll a diagram sideways or open it full size. |
| 2026-12-17 | Motion is limited to 0.15 s fades when a module is highlighted, and the 4 s "Replay slowly" on the streaming page. Both respect reduced motion. | Docs should be calm; movement only where it shows something. |
| 2026-12-18 | `server/connection.c` and the new `server/router.c` are tagged Program, not Handlers. Still four layers and four colors. | The code moved: `src/server/` drives each client, `src/handlers/` only decides answers. Keeping four layers avoids a fifth color for a folder that belongs with the accept loop. |
| 2026-12-18 | `util/log.c` is drawn below the four layers in a group of its own, "Shared", with neutral colors and a tag without a layer color. | It isn't a layer: anything may call it. Drawn at the bottom, its arrows point down like all the others, and no fifth color is needed. |

<details>
<summary>Previous direction: "Datasheet" (archived 2026-12-17)</summary>

The server documented as electronic part NSC-8080: white paper with a dot grid behind figures, Fira Sans Condensed headings, mono uppercase labels, numbered sections 1–7 and feature pages 6.1–6.6. Orange `#ff4f00` meant "the request is here"; four muted layer colors marked where code lives. Signature: a hand-built SVG block diagram on the home page, with an orange packet that traveled the call path step by step and a timing rail under it; feature pages had a minimap of the layers. Rejected as ugly and hard to understand.

</details>

<details>
<summary>Previous direction: "Ye Olde Webbe Server" (archived 2026-12-17)</summary>

A medieval castle's homepage on the 1990s web, with 1980s BBS-style ASCII art. One light scheme on tiled parchment (`#f1e5c5`) and stone textures; blackletter headings falling back to Times; Courier for code. Rubric red `#9a1c14` headings, 1990s blue `#1c3f94` links, gold `#b8860b` ornaments. Signature: HTTP messages written on scrolls, with the status code pressed into a wax seal (red for 2xx, black for 4xx). Furniture: ASCII banner and castle, marquee, hit counter, "under construction" box, 88 × 31 badges, a webring of "chambers". Pages were "Chambers" 1–7, in plain English.

</details>

<details>
<summary>Older direction: "The page is the response" (archived 2026-10-08)</summary>

Cool gray paper with the T568B Ethernet pair colors, system monospace for protocol and labels, system sans for prose, light and dark schemes. Signature: each page opened with the anatomy of the HTTP response that delivered it (request line, giant status line, headers with `\r\n`, a double rule for the empty line). Tokens:

| Token | Light | Dark |
| --- | --- | --- |
| `--paper` | `#eef0f2` | `#0e1014` |
| `--surface` | `#ffffff` | `#161920` |
| `--sunk` | `#e2e5e9` | `#1d2129` |
| `--ink` | `#111317` | `#e7e9ec` |
| `--muted` | `#555b64` | `#9ba2ad` |
| `--accent` | `#a63909` | `#ff8a4c` |
| `--link` | `#1a4fd6` | `#8ab0ff` |
| `--ok` | `#1d6a2e` | `#6bd07f` |
| `--error` | `#c0262d` | `#ff7b7b` |

</details>
