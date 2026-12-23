# Design Document: Nano Server C demo site

> Source of truth for the design of the demo site in `bin/`.
> Read this fully before making a design change, and update it after every change.

## 1. Brief

- **Subject:** The demo site served by Nano Server C, a static file server written in C.
- **Concept:** "Pick, and it answers". A short list of requests. You press one, and the real answer of the server is there, whole, beside the list or under the row. Nothing on the page is only decoration.
- **Audience:** Developers who build the server, open `http://localhost:8080/index.html` and want to see it work.
- **Primary goal:** Usability. The user's words: usability is the most important thing in a website, and it has to be a 10. When a prettier idea costs a tap, a scroll or a doubt, the idea loses.
- **Voice:** Plain, short English. No Japanese words or characters.
- **Originality level:** 2, Detailed: familiar patterns, made with care. The calm comes from few elements, one grid, thin lines and flat color.

**What "usable" means here, in numbers.** Checked on a phone of 390 × 664 and 360 × 640, which is what the browser's bars leave of a real one:

1. One press shows the whole answer: its row, the status, the headers and the body, with no scrolling by hand.
2. What comes next in the list is in sight below the answer, so the next request is one press away.
3. The row you press doesn't jump when its answer opens, even when another answer closes above it. If the answer doesn't fit below, the page then scrolls smoothly, just enough to show all of it.
4. The answer shows as soon as it is in. No animation makes anyone wait.
5. Everything you can press is at least 44px high and looks like it can be pressed. No text is under 14px.

## 2. Constraints

- **Every byte comes from the C server.** No CDN, no web fonts, no library. The server sends only `.html`, `.htm`, `.css`, `.json` and `.png` with their real type. Anything else, `.js` included, goes out as `text/plain`, so the script is inline in `index.html`.
- **Two files of code:** `index.html` (markup and the inline script) and `styles.css`. No SVG drawing and no canvas.
- **Fonts are the visitor's own:** Inter and JetBrains Mono when installed, else the fonts of the system, which every visitor already reads all day.
- **Demo files:** `samples/info.json`, `samples/chip.png` (64 × 64, 330 bytes, in the palette), `samples/notes.txt` and `samples/garden.png` (1400 × 875, 2,011,220 bytes, for the chunked sending). Don't delete them: the buttons ask for them. `image_0001.png` stays in `bin/` for `Docs.md`; the page doesn't use it.
- **Start the server in `bin/`.** The buttons ask for absolute paths such as `/samples/info.json`.
- **One client at a time.** The page sends one request per press and aborts the previous one, never two in parallel. On a wide screen it sends one request when it opens (`GET /index.html`). On a phone it sends none until a press.
- **The favicon is inline:** a coral disc as a `data:` SVG, so the browser asks the server for nothing the visitor didn't ask for.

## 3. Color tokens

The palette the user chose. The page is dark only (`color-scheme: dark`). Each color has one job:

- **Green** is where you ask: the page, the list, the form.
- **Coral** is "it sends": the result band of a 2xx, its status on the row, the disc of its group, Send.
- **Scarlet** is "it refuses": the same places for a 4xx or 5xx.
- **Olive** is what came over the wire: headers and body.

| Token | Value | Use |
| --- | --- | --- |
| `--green` | `#002e29` | Page and list |
| `--green-2` | `#0b3f39` | The row under the pointer or the finger, the row on show, "No answer" |
| `--rule` | `#1d4540` | The lines between rows (decoration only) |
| `--edge` | `#6b7a6c` | The border of a form field |
| `--olive` | `#1c201b` | Headers and body; text on coral |
| `--coral` | `#ff786b` | See above |
| `--scarlet` | `#df0a0b` | See above |
| `--light` | `#eef0ea` | Text; the focus ring |
| `--muted` | `#a9b3a5` | The request under each name, small headings, header names, footer |

Contrast, checked with the WCAG formula:

| Pair | Ratio |
| --- | --- |
| `--light` on `--green` / on `--olive` / on `--green-2` | 12.9:1 / 14.4:1 / 10.3:1 |
| `--muted` on `--green` / on `--olive` / on `--green-2` | 6.8:1 / 7.6:1 / 5.4:1 |
| `--olive` on coral | 6.4:1 |
| White on scarlet | 5.0:1 |
| `--edge` on `--green` | 3.3:1 (controls need 3:1) |

**Scarlet is never text.** On green and olive it reaches only 2.9:1 and 3.3:1. It is a band or a badge, always with white text. Color never says anything alone: the status number is always beside it.

## 4. Typography and spacing

- **Two weights of one voice:** the title (32px) and the status (28px; on a wide screen up to 72px, as large as its pane lets "405 Method Not Allowed" be on one line) are light, 300. Everything else is regular; only Send is semibold.
- **Sizes:** 16px for names and sentences, 14px for requests, headers, bodies, small headings and the footer. Form fields are 16px, because an iPhone zooms in on smaller ones.
- **Mono** is for what goes over the wire: requests, statuses on the rows, numbers, headers, bodies, form fields.
- **One left margin** (`--pad`: 20px, 40px on a wide screen) for the title, the rows, the result, the headers and the body.
- **Rows** are 60px high with two lines on a phone, 44px with one line on a wide screen. They run from edge to edge, with a hairline between them.
- **Two columns from 60rem:** the list (`minmax(33rem, 2fr)`) and the answer (`3fr`), sticky and as tall as the window. Inside the answer, headers and body sit side by side when it is 44rem wide or more.

## 5. The page

```
PHONE                                    WIDE (60rem and more)
┌──────────────────────────────┐         ┌──────── green ─────────────┬──────── coral or scarlet ────────┐
│ Nano Server C                │         │ Nano Server C              │ ✓ 200 OK                         │
│ A tiny web server in C. ...  │         │ A tiny web server in C ... │ It knows .json, so ...           │
│ ● Files it sends             │         │ ● Files it sends           │ 658 bytes · 3 ms                 │
│ This page                  ⌄ │         │ This page   GET /index 200 ›├──────── olive ───────────────────┤
│ GET /index.html              │         │ A JSON file GET /sam...   ›│ Headers          Body            │
│ A JSON file           200  ⌃ │         │ ...                        │ Content-Type:... { "name": ...   │
│ GET /samples/info.json       │         │ ● Requests it refuses      │ ...              First 14 of 20  │
│┌ coral ─────────────────────┐│         │ ...                        │                  Open the file   │
││ ✓ 200 OK                   ││         │ Your own request           │                                  │
││ It knows .json, so ...     ││         │ [GET ▾][/path      ][Send] │                                  │
││ 658 bytes · 3 ms           ││         └────────────────────────────┴──────────────────────────────────┘
│├ olive ─────────────────────┤│
││ Headers ...  Body ...      ││
│└────────────────────────────┘│
│ A tiny image               ⌄ │
└──────────────────────────────┘
```

- **A list and its answer.** On a phone it is an accordion: press a row and the answer opens under it, press it again and it closes, press another and the first one closes by itself. The arrow says which. On a wide screen the answer has a pane of its own that never leaves the window, and it opens on a real one, `GET /index.html`.
- **The name first, the request second.** A person looks for "A JSON file"; a developer checks `GET /samples/info.json`. Both are on every row.
- **The answer reads like HTTP:** the status, one sentence on why, the size and the time; then the headers in the server's order; then the body. Where no row stands right above it (the pane, the form), it starts with its request.
- **A tick or a cross** stands before the status. Coral and scarlet are both reddish, and a first-time user may read coral as an error.
- **The status stays on the row** after the answer closes, so you can see what you have already tried.
- **The body is a start, not the whole file:** the image, or the first lines of the text (5 on a phone, 14 on a wide screen), one line for each line. It says how many there are, and "Open the file" opens the whole thing in a new tab; the image is part of that link. An error body is short, and is shown whole.
- **The row holds its place.** `hold()` measures where the pressed row is, changes the page, and scrolls by the difference, so closing an answer above it doesn't move it. Then `reveal()` scrolls only as far as it takes to see the whole answer and what comes next, never pushing the row off the top. The browser's own scroll anchoring is off, because not every browser has it and two corrections would add up.
- **A row stays in sight** (`position: sticky`) while a long answer is under it, so you can always close it. Not in a window under 22rem high, such as a phone with text at 200%, where it would take half of it.
- **Your own request.** The path is wide enough to show `/samples/garden.png`, on a line of its own when it has to be. The page adds a missing `/`, and never replaces what you typed. The answer opens under the form and has "Close"; sent again, it keeps its height until the new body is in, so the page doesn't jump. On a wide screen the form stays at the bottom of the list, in sight in any window at least 34rem high.
- **Waiting.** The row shows `...`, and Send says "Sending" after 0.2 s. A new press aborts the last one.
- **No answer:** the band turns green and says "No answer. Is the server still running?".

| Group | Name | Request | Expected | Shows |
| --- | --- | --- | --- | --- |
| Files it sends | This page | `GET /index.html` | 200 | `text/html`; the answer a wide screen opens on |
| Files it sends | A JSON file | `GET /samples/info.json` | 200 | `application/json` |
| Files it sends | A tiny image | `GET /samples/chip.png` | 200 | `image/png` |
| Files it sends | A 2 MB image | `GET /samples/garden.png` | 200 | 2 MB sent in 492 pieces of 4 KB, and the time |
| Files it sends | Only the headers | `HEAD /samples/garden.png` | 200 | The same head as the row above, no body |
| Files it sends | A type it doesn't know | `GET /samples/notes.txt` | 200 | The `text/plain` fallback |
| Requests it refuses | A missing file | `GET /missing.html` | 404 | 404 and its JSON body |
| Requests it refuses | A file outside its folder | `GET //etc/passwd` | 404 | A path outside the folder is blocked |
| Requests it refuses | A method it doesn't allow | `POST /index.html` | 405 | 405 and `Allow: GET, HEAD` |
| Requests it refuses | A method it doesn't know | `BREW /index.html` | 501 | 501 for an unknown method |

**The script.** `send(from, method, path)` aborts the previous request and calls `fetch(location.origin + path)`, so `//etc/passwd` stays a path and doesn't become another host. When the headers are in, it writes the status, the reason and the headers, and `place()` puts the one `#answer` element in the pane (wide), under its row, or under the form. The body is read as a stream, so the size counts up when it takes a while. `mark()` sets `aria-expanded` on a phone and `aria-current` on a wide screen. The reason is the button's `data-why` only when the status equals `data-expect`; otherwise it is the line for that status in `WHY`.

**Accessibility.** Rows are real buttons with `aria-expanded`. The answer comes right after its button in reading order. `#meta` (`role="status"`) says the result in one sentence, for example "GET /samples/info.json: 200 OK. It knows .json, so it says application/json. 658 bytes · 3 ms." The focus ring is light, 2px, inside the row, and `scroll-padding` keeps the focus out from under the open row and the form. With a finger, sending your own request closes the keyboard; with a real keyboard the focus stays in the path, so you can correct it and send again. "Close" gives the focus to Send. With reduced motion nothing scrolls smoothly and nothing pulses. Without JavaScript, the list and the form are hidden, and two plain links remain.

**To add a demo,** add one `<li><button type="button" data-method data-path data-expect data-why>` to a list, with a name in `.what`, the request in `<code>` and an empty `<span class="got">`. Keep the reason to one sentence that fits on two lines of a phone. Add a line to `WHY` only for a status the page has never shown.

## 6. Copy voice

Plain English, with no Japanese. Facts stay exact and come from the code in `src/`. A row names a thing in two to four words. The answer says in one short sentence why the server answered so. No exclamation marks, no metaphors. No explanation that belongs in `README.md` or `Docs.md`.

## 7. Decision log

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
| 2026-12-18 | **Readability pass for dyslexia**, same direction and level. Body text 16 → 18px and no text under 14px; line length 44rem → 36em (about 65 characters); no negative letter spacing; paragraphs further apart; no italics and no ligatures; Inter's `ss04` so I, l and 1 differ. | The user asked to improve the site and to make it better for readers with dyslexia. These are the British Dyslexia Association's style guide points that fit a docs site; they help every reader. |
| 2026-12-18 | Paper white `#fbfaf6` and charcoal `#18181a` instead of `#ffffff` and `#09090b`; warm grays instead of zinc. Text contrast is about 15:1 instead of 18–19:1. `--ok` and `--l-http` darkened to pass on every tint. | Pure white and near-black glare for readers with visual stress. 15:1 is still far above AAA (7:1). |
| 2026-12-18 | Tokens became `light-dark()` pairs, so the reader can force Light or Dark with `color-scheme`. | One line per token instead of two blocks, and no duplicated dark block for the forced theme. |
| 2026-12-18 | The Reading panel: text size, font, spacing, colors, page tint, reading ruler, read aloud. Saved in `localStorage`, applied by an inline `<head>` script. | Dyslexia is different for each reader: some need bigger text, others more spacing, a tint or a voice. An inline script avoids a flash of the default look and costs no request on a one-client server. |
| 2026-12-18 | Extra fonts (Atkinson Hyperlegible, Lexend, OpenDyslexic, Comic Sans) are offered only when installed; none is shipped. | The server would send a font file as `text/plain`, and every byte should come from the C server. Shipping a font is possible later (see Known options). |
| 2026-12-18 | Read aloud uses only local voices and marks each word with the CSS Custom Highlight API. | Following the words as they are said helps decoding. Local voices keep the text on the machine and work offline. |
| 2026-12-18 | Diagrams never shrink below 80% of their size; a wide one scrolls sideways with a hint. `data-min` removed. Methods and Status codes redrawn top to bottom, Content types with one box less (from 1,367, 1,466 and 982px wide to 728, 1,001 and 778px). | At a 1,000px window, four diagrams were drawn at 44–54% of their size: 6–7px text. Legible labels matter more than seeing a whole wide figure at once, and Expand shows it whole. |
| 2026-12-18 | "In short" lists on the six feature pages; "Words used on this site" (16 words) on the home page; the sidebar lists the sections of the current feature page; striped table rows. | Structure before detail, words explained in place, and a row the eye can follow are standard aids for readers with dyslexia. |
| 2026-12-18 | **Plain-language rewrite** of all seven pages, with the writing rules of section 10. Sequences became numbered lists before their diagrams (request lifecycle, process lifecycle, and the first section of each feature page). Headings say what the section is about. "Piece" became "chunk" everywhere. The home page got "In short" and "Where to start". | The user asked to make the content itself easier to read and to follow. Compared with the last commit, the longest sentence went from 41 to 25 words, and sentences over 20 words from 27 to 1. |
| 2026-12-18 | The word list grew from 16 to 33 words, each with an id (`w-<word>`). Each feature page has a "Words used" row that links to its words, and the word in the address is highlighted. | Learning the key words before reading helps readers with dyslexia. Links keep the definitions in one place. |
| 2026-12-18 | Facts fixed while rewriting: the server reads up to 4,096 bytes, not 4,095; `socket_set_timeout()` added to Table 1 and Figure 3; `check_document_root()` added to Figure 4; `make test` runs 9 test programs, not one per module. | Every fact was checked against `src/` during the rewrite. |
| 2026-12-19 | **Redesign** to "One page, real requests", level 1. The "Reference docs" direction is archived below. Six feature pages, the four Mermaid diagrams, `assets/site.js`, the Reading panel and `vendor/` (Mermaid, 3.5 MB) are removed. One page of nine request buttons and an answer panel remains: about 11 KB of code instead of about 250 KB plus Mermaid. `samples/info.json` now lists the four status codes and the two methods served. | The user found the site too long and wanted something much simpler and shorter that really demonstrates what the server does today, with the demo code cut to the minimum. The architecture and the HTTP details stay in `README.md` and `Docs.md`. |
| 2026-12-19 | New palette from the user: 千歳茶 Deep Slate Olive `#1c201b` (page), 海松藍 Dusky Green `#002e29` (buttons and answer panel), 珊瑚珠色 Coral Red `#ff786b` (accent), 紅 Scarlet `#df0a0b` (error label). The page is dark only; text and lines are olive tints. The status line became a label (`#status`): light for 2xx, scarlet with white text for an error. `--ok` and `--err` removed. | The user asked for this palette. Scarlet is under 3.3:1 as text on both backgrounds, so it is used only as a fill. A label shows the result at a glance without a second red text color. |
| 2026-12-19 | **Redesign** to "問答 mondō", level 4. The "One page, real requests" direction is archived below. Same nine questions, same two files, same palette. The page becomes a diptych: the questions on the olive, the answer on a green field set like a hanging scroll, with an ensō drawn by the bytes, the inscription 一期一会 and a seal per status. | The user found the minimal page ugly and asked for an artistic, sophisticated, technological redesign with a Japanese, Zen touch, in their palette, with ten review rounds by three experts: design, UI/UX and Japanese art. Scores went from 5.5 / 6 / 5.5 in round 1 to 9.5 / 10 / 9.5 in round 10. |
| 2026-12-19 | The ensō is the progress indicator: one tapered brush path revealed by a mask whose length follows the bytes received. Wet coral while bytes arrive, dry `--fg` when done. | A drawing that is the real progress of the real download is both the art and the technology. It also shows 四 streaming without a progress bar. |
| 2026-12-19 | Tried and removed: ghost circles of earlier answers; printers' trim marks (トンボ) round the scroll; an 8% watermark of the circle at rest. | The ghosts and the watermark turn a single, unrepeatable stroke into a copy or a tracing (なぞり書き), against 一期一会 written beside it. The trim marks added a third metaphor, printing, to brush and seal. |
| 2026-12-19 | Every answer draws a different circle: a random lean between −16° and −4° and a new noise seed. | 一期一会 made literal: no two answers look the same. The range keeps the gap at the lower left. |
| 2026-12-19 | At rest there is no ring at all. The haiku stands beside 一期一会 as one inscription, with `← Waiting for a question` under it (`↑` on a phone). The poem fades out as the brush begins, in the same place. | An empty ring box read as an image that failed to load. The answer panel speaks as the server, which waits; the arrow points to where questions are, without turning the server's words into an order. |
| 2026-12-19 | The seal appears 800 ms after the ink dries, as an impression: a 150 ms fade, no bounce. One kanji per status: 済, 無, 否, 未, 答, and 断 when there is no answer. | You never see the seal stone, only what it leaves, and an impression doesn't change size. The pause after drying gives the verdict weight (間 ma). |
| 2026-12-19 | The two groups are headed 是 It says yes / 非 It says no, in the numeral column, in `--fg`. | 是非 is the everyday Japanese pair for yes and no. "It refuses" was untrue for a missing file. Brighter than the numerals, they read as headings, not as items. |
| 2026-12-19 | The caption hangs beside the ring from 80rem wide (a fixed 8.5rem column; the ring gives way), under it below. It adds `503 × 4 KB` for a file sent in more than one chunk; `#meta` says "503 writes of 4 KB". | A museum label, low on the right, keeps the scroll diagonal: inscription high on the left. The chunk count proves 四's claim with the server's own number (one `fread()` and one `send()` per 4,096 bytes), not the browser's. |
| 2026-12-19 | `samples/chip.png` recolored to the palette: olive body, coral dot (330 bytes, was 217). | It was the only color outside the palette, next to coral. |
| 2026-12-19 | Brush and seal filters use `type="turbulence"` with the R and G channels. | With `fractalNoise` through the alpha channel, Firefox drew the brush and seals as clean vectors. Found in a Firefox 162 check; both engines now show the same ragged ink. |
| 2026-12-19 | Checked by a scripted test in Chrome against the real server: the nine questions, the form, a race of two clicks, a refused connection, keyboard order, reduced motion, no JavaScript, and no sideways scroll from 320 to 1440px wide. Also checked in Firefox 162, and with fallback fonts. | The page is a demo of the server, so every answer it shows must be the real one, in every state. Not checked here: Safari, VoiceOver, NVDA, 200% text zoom. |
| 2026-12-19 | **Redesign** to "The raked garden", level 4. The "問答 mondō" direction is archived below. Every Japanese character is gone from the page; the palette and the nine requests stay. | The user found the Japanese characters hard to understand, didn't like the page in general, and asked for a new design. The Zen touch stays in forms that need no reading: a raked dry garden, a stone, empty space. |
| 2026-12-19 | The answer is a circle in the garden: coral when the server sends the file, scarlet when it refuses, sized by `Content-Length` on a log scale, and somewhere new every time. The header says so in one sentence. | Color and size give the result at a glance, before a word is read. One sentence is the whole legend. |
| 2026-12-19 | The rake is the progress. It never runs ahead of the bytes, and takes 0.7–2 s so that a local answer (2 MB in about 15 ms) can still be seen. The old garden stays right of the rake, dimmed, and is erased as the rake passes. | Raking again is what a garden keeper does: each answer replaces the last. The readout keeps the real numbers. |
| 2026-12-19 | The garden spans the window and sticks to the top when the window is at least 34rem high. The written answer opens under the row that asked; the two columns of requests replace the diptych. | The stone appears without any scrolling, and the written answer sits next to its question, on a phone as on a desktop. No second panel and no "back" link. |
| 2026-12-19 | At rest, a dark olive stone waits in the garden. | Straight lines alone read as an empty stripe. The waiting stone composes the first screen and shows where answers will appear. |
| 2026-12-19 | `samples/garden.png` (1400 × 875, 2,011,220 bytes) replaces `image_0001.png` as the big file. It was drawn by a Python script with no libraries; the grain keeps it near 2 MB on purpose. `image_0001.png` stays in `bin/`, unchanged and unused by the page. | The dark-fantasy knight didn't fit the palette or the page. The new picture is the page's own garden. The user agreed to it. |
| 2026-12-19 | Inter Display for the title, Inter for text, JetBrains Mono for data; no serif. | A clean, technical voice in place of brush and serif. All three fall back to system fonts. |
| 2026-12-19 | Checked by a scripted test in Chrome against the real server (85 checks): the nine requests, the stone and readout of each, the form, a race of two clicks, a refused connection, keyboard, reduced motion, no JavaScript, the answer's place on a phone, no sideways scroll from 320 to 1920px wide, a short window, and no Japanese characters. The nine requests also checked in Firefox 162. | The page is a demo of the server, so every answer it shows must be the real one, in every state. Not checked here: Safari, VoiceOver, NVDA, 200% text zoom. |
| 2026-12-19 | **Redesign** to "Color fields", level 4. "The raked garden" is archived below. The four colors get one job each and a surface big enough to see: green where you ask, coral for "it sends", scarlet for "it refuses", olive for the raw data. | The user didn't like the garden page in general and asked to use the colors better. In the garden the page was nearly all olive, and coral and scarlet were small accents. |
| 2026-12-19 | The answer is a field of color with a large status number; on a wide screen it has a sticky column of its own, as tall as the window. On a phone it opens under its row, from edge to edge, and the row takes the same color. | Color gives the result before a word is read. A column keeps the answer in view while the requests scroll; under the row, the question and its answer read as one block. |
| 2026-12-19 | One square for each 4 KB piece the server sends, filled as the bytes arrive, never ahead of them, over 0.3–1.6 s. HEAD shows the file's squares empty. | The squares are the server's real behavior (one `fread()` and one `send()` per 4,096 bytes), so the picture is the technology. Empty squares explain HEAD without words. |
| 2026-12-19 | On a wide screen the page opens on a real answer: `GET /index.html`, a new first row, "This page". `HEAD` now asks for `garden.png` instead of `index.html`. | The first screen shows what the page does, in color, instead of an empty panel. `HEAD` on the 2 MB file shows 492 empty squares: the same headers, no body. |
| 2026-12-19 | The intro has a three-line legend (coral, red, one square) and four facts as numbers in coral. The brand mark and the favicon are a coral square. | The legend is the whole key to the page. The square is the one shape of the design. |
| 2026-12-19 | Checked by a scripted test in Chrome against the real server (95 checks): the page's opening answer, the ten requests (color, status, squares, badge), the form, a race of two clicks, a refused connection, keyboard, reduced motion, no JavaScript, the sticky column, the answer's place on a phone and when the window crosses 60rem, and no sideways scroll from 320 to 1920px wide. The ten requests also checked in Firefox. | The page is a demo of the server, so every answer it shows must be the real one, in every state. Not checked here: Safari, VoiceOver, NVDA, 200% text zoom. |
| 2026-12-22 | The script and the CSS are shorter, with the same look and behavior. The colors of an answer are two custom properties, `--paint` and `--on-paint`, set once per kind of answer. `data-state` is gone: nothing used it. The squares are also laid again when only the height of the window changes. | Less code to read. Checked in Chrome against the previous version, state by state, from 320 to 1920px wide: the same computed styles, boxes, text and pixels. Not checked: Firefox and Safari. |
| 2026-12-22 | Tried and rejected: "One petal for each 4 KB", level 4, archived below. Five reviews by an agent in the role of a Japanese art director. | The user had asked for a Zen, minimal, artistic refinement. The answer: strange, too much for what the page is, ugly on a phone, and very bad to use. The five reviews scored beauty, empty space, typography, color, craft and concept, and never usability. On a phone of 390 × 664 an answer was 1,043px high, its headers were never in sight, and the next request was 515px away. |
| 2026-12-22 | **Redesign** to "Pick, and it answers", level 2. "Color fields" is archived below. An accordion on a phone, a list and a pane on a wide screen. No squares, legend, facts, animation or big number on a phone. The four colors keep their jobs. | The user: usability is the most important thing in a website, and it has to be a 10. On the same phone an answer is now 326–503px high and fits with its row and what comes next, and 6 of 10 requests are on the first screen (it was 0 of 10). |
| 2026-12-22 | Every row says what it is first ("A JSON file"), then its request. `HEAD` comes right after the `GET` of the same file. | People look for a thing, not for a path; and the two answers are there to be compared. |
| 2026-12-22 | A person without context, played by an agent, did eight tasks on a phone and on a laptop, and scored 7 and 8. Fixed after it: the path was cut, an own answer didn't say its request, a slow Send said nothing, the form was out of sight on a laptop, Enter lost the focus, the image wasn't a link, the open row took half of a window with large text, a row replaced what you had typed, an own answer couldn't be closed. Asked again, the same agent scored 9 and 9 and left three details: a jump of 76px when the same own request was sent again, the focus lost in a narrow window with a keyboard, and the form over a focused row at 1024px. All three are fixed and have a check; the agent didn't score the page again after that. | The list was right and the form was not. A test by tasks found it; looking at pictures of the page had not. |
| 2026-12-22 | Checked by a scripted test in Chrome against the real server (154 checks): the ten requests by touch at 390, 360 and 320px and with a mouse at 1366px, what is in sight after each, the row that must not move, the form, a slow answer, a refused connection, two quick presses, turning the window, the keyboard, no JavaScript, text at 200%, and no sideways scroll from 320 to 2560px. The accordion also checked in Firefox. | The numbers in section 1 are the definition of usable, so they are the test. Not checked: Safari, a real phone, a screen reader, real users. |

<details>
<summary>Previous direction: "One petal for each 4 KB" (rejected 2026-12-22, never committed)</summary>

Level 4. Every answer was a flower with one petal for each 4 KB piece: a fallen petal for a short JSON, a blossom of five for the page, a chrysanthemum of 492 for the 2 MB image. The headers pressed it into the paper and the body inked it; HEAD was a flower without ink. It stood on a coral or scarlet field with wood grain, drawn on a canvas by `flower.js`, with three fonts served by the server and a number of 128px. Rejected by the user: strange, too much for what the page is, ugly on a phone, very bad to use.

</details>

<details>
<summary>Previous direction: "Color fields" (archived 2026-12-22)</summary>

Level 4. Four colors, four jobs, each on a surface big enough to see: green where you ask, coral for "it sends", scarlet for "it refuses", olive for the raw data. The answer was a field of color with a large light number (up to 11rem) and one square for each 4 KB piece, which filled over 0.3–1.6 s as the bytes arrived; HEAD showed 492 empty squares. The intro had a three-line legend and four facts as numbers in coral; the current row took the color of its answer. The colors, their jobs and the two columns live on in the present design. Changed because on a phone the first screen showed no request at all, and an answer was up to 969px high.

</details>

<details>
<summary>Previous direction: "The raked garden" (archived 2026-12-19)</summary>

Level 4. A raked gravel garden in Dusky Green across the whole window, sticky at the top, between the header and the requests. Each answer was set in it as a circle (a stone with three rings): coral when the server sent the file, scarlet when it refused, sized by `Content-Length` on a log scale and placed somewhere new every time; a coral rake crossed the garden as the bytes arrived and erased the previous one. A dark olive stone waited at rest. The written answer opened under its row; the requests sat in two columns ("It sends" | "It refuses") on the olive page. Rejected: the user didn't like it in general and asked for better use of the colors: the page was almost all olive.

</details>

<details>
<summary>Previous direction: "問答 mondō" (archived 2026-12-19)</summary>

Level 4. A diptych: the questions on the olive at left, numbered 一–九 and headed 是 "It says yes" / 非 "It says no"; the answer on a sticky green field set like a hanging scroll. A brush circle (ensō) was drawn by the bytes (a tapered path revealed by a mask, roughened by an SVG turbulence filter), with a different lean and texture for every answer; the inscription 一期一会 ran down the spine, a haiku stood beside it at rest, and a red seal gave the verdict with one kanji per status (済 200, 無 404, 否 405, 未 501, 答 other, 断 no answer). Serif type (Noto Serif CJK JP) for the title and the kanji. Reviewed ten times by three expert agents (design, UI/UX, Japanese art). Rejected: the user found the Japanese characters hard to understand and didn't like the page in general.

</details>

<details>
<summary>Previous direction: "One page, real requests" (archived 2026-12-19)</summary>

Level 1, Standard. One page: nine request buttons and a form on the left, and an answer panel on the right with the status line as a label (light for 2xx, scarlet with white text for an error), the headers in the server's order and the body. Inter for text, a system monospace for code, the same palette as a flat dark theme. Rejected as ugly: the user asked for something artistic, sophisticated and technological, with a Japanese, Zen touch.

</details>

<details>
<summary>Previous direction: "Reference docs" (archived 2026-12-19)</summary>

Plain, modern developer documentation, level 2: a sidebar, one column of 36em, numbered figures and tables. The home page explained the architecture with four Mermaid diagrams (system context, module dependencies with a clickable inspector, one request, the main loop), a module table, the settings and a word list of 33 terms. Six feature pages (request line, methods, status codes, headers, content types, streaming) each had an "In short" list, a diagram of the code path and a demo. Built for readers with dyslexia: 18px text, paper colors, no italics, and a Reading panel (text size, font, spacing, theme, tint, reading ruler, read aloud). The text followed plain-language rules: main point first, short sentences, numbered steps. Rejected as too long and too much code for a demo. A copy of the last version is in the git stash "Demo site before the minimal rewrite (2026-12-19)".

</details>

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
