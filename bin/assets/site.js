// Nano Server C · documentation site · shared script
//
// Loaded by every page after vendor/mermaid.min.js. The C server sends .js
// files as text/plain; a classic <script> still runs, because browsers only
// insist on a JavaScript type when the server sends "nosniff".
//
// 1. Shows the parts of the page that need JavaScript.
// 2. Opens the sidebar menu on wide screens, and marks the current section.
// 3. Draws every <figure data-diagram> with Mermaid, in the site's colors,
//    and draws it again when the color scheme changes.
// 4. Exposes small helpers for the demos as window.Site.

(() => {
    "use strict";

    const root = document.documentElement;
    const darkScheme = window.matchMedia("(prefers-color-scheme: dark)");
    const wideScreen = window.matchMedia("(min-width: 64rem)");
    const number = new Intl.NumberFormat("en");

    for (const el of document.querySelectorAll("[data-needs-script]")) {
        el.hidden = false;
    }

    // ------------------------------------------------------------- navigation

    const menu = document.querySelector("[data-menu]");
    if (menu) {
        const sync = () => {
            menu.open = wideScreen.matches;
        };
        sync();
        wideScreen.addEventListener("change", sync);
        // On phones, close the menu after a jump to a section of this page
        menu.addEventListener("click", (event) => {
            if (!wideScreen.matches && event.target.closest("a[href^='#']")) {
                menu.open = false;
            }
        });
    }

    // Mark the sidebar link of the section being read
    const sectionLinks = [...document.querySelectorAll(".sidebar a[href^='#']")];
    const sections = sectionLinks
        .map((link) => document.getElementById(link.getAttribute("href").slice(1)))
        .filter(Boolean);
    if (sections.length > 0 && "IntersectionObserver" in window) {
        const visible = new Set();
        const mark = () => {
            const current = sections.find((section) => visible.has(section)) ?? null;
            for (const link of sectionLinks) {
                if (current && link.getAttribute("href") === `#${current.id}`) {
                    link.setAttribute("aria-current", "location");
                } else {
                    link.removeAttribute("aria-current");
                }
            }
        };
        const observer = new IntersectionObserver((entries) => {
            for (const entry of entries) {
                if (entry.isIntersecting) {
                    visible.add(entry.target);
                } else {
                    visible.delete(entry.target);
                }
            }
            mark();
        }, { rootMargin: "-56px 0px -55% 0px" });
        for (const section of sections) {
            observer.observe(section);
        }
    }

    // --------------------------------------------------------------- diagrams

    const css = (name) => getComputedStyle(root).getPropertyValue(name).trim();

    // Mermaid's "base" theme, filled with the site's tokens
    function themeVariables() {
        return {
            darkMode: darkScheme.matches,
            fontFamily: "Inter, ui-sans-serif, system-ui, sans-serif",
            fontSize: "14px",
            background: css("--bg"),
            primaryColor: css("--bg"),
            primaryTextColor: css("--fg"),
            primaryBorderColor: css("--border-strong"),
            secondaryColor: css("--bg-muted"),
            tertiaryColor: css("--bg-subtle"),
            mainBkg: css("--bg"),
            nodeBorder: css("--border-strong"),
            lineColor: css("--fg-subtle"),
            textColor: css("--fg"),
            titleColor: css("--fg"),
            clusterBkg: css("--bg-subtle"),
            clusterBorder: css("--border-strong"),
            edgeLabelBackground: css("--bg"),
            actorBkg: css("--bg-muted"),
            actorBorder: css("--border-strong"),
            actorTextColor: css("--fg"),
            actorLineColor: css("--border-strong"),
            signalColor: css("--fg-muted"),
            signalTextColor: css("--fg"),
            labelBoxBkgColor: css("--bg-muted"),
            labelBoxBorderColor: css("--border-strong"),
            labelTextColor: css("--fg"),
            loopTextColor: css("--fg-muted"),
            noteBkgColor: css("--accent-subtle"),
            noteBorderColor: css("--accent-border"),
            noteTextColor: css("--fg"),
            activationBkgColor: css("--bg-muted"),
            activationBorderColor: css("--border-strong"),
            sequenceNumberColor: css("--bg"),
        };
    }

    const figures = [...document.querySelectorAll("[data-diagram]")].map((figure, index) => {
        const pre = figure.querySelector("pre.mermaid");
        const body = figure.querySelector(".diagram__body");
        // innerHTML, decoded, keeps the <br/> and <b> tags of labels that textContent would drop
        const decoder = document.createElement("textarea");
        decoder.innerHTML = pre ? pre.innerHTML : "";
        const source = decoder.value.replace(/^\n+|\s+$/g, "");

        // "Source" shows the text the diagram is drawn from
        const toggle = figure.querySelector("[data-source-toggle]");
        const sourceView = document.createElement("pre");
        sourceView.className = "diagram__source";
        sourceView.hidden = true;
        const code = document.createElement("code");
        code.textContent = source;
        sourceView.append(code);
        body.after(sourceView);
        if (toggle) {
            toggle.addEventListener("click", () => {
                const show = sourceView.hidden;
                sourceView.hidden = !show;
                toggle.setAttribute("aria-pressed", String(show));
            });
        }

        // "Expand" shows the drawing at its full size, in a dialog
        const tools = figure.querySelector(".diagram__tools");
        if (tools && typeof HTMLDialogElement === "function") {
            const expand = document.createElement("button");
            expand.className = "button button--ghost button--sm";
            expand.type = "button";
            expand.textContent = "Expand";
            expand.disabled = true;
            expand.addEventListener("click", () => openLightbox(figure));
            tools.prepend(expand);
        }

        return { figure, body, source, index };
    });

    let lightbox = null;

    function openLightbox(figure) {
        const svg = figure.querySelector(".diagram__body svg");
        if (!svg) {
            return;
        }
        if (!lightbox) {
            const title = make("p", "lightbox__title");
            const close = make("button", "button button--sm", "Close");
            close.type = "button";
            const body = make("div", "lightbox__body");
            lightbox = make("dialog", "lightbox", make("div", "lightbox__bar", title, close), body);
            close.addEventListener("click", () => lightbox.close());
            // A click on the dark backdrop closes it too
            lightbox.addEventListener("click", (event) => {
                if (event.target === lightbox) {
                    lightbox.close();
                }
            });
            lightbox.addEventListener("close", () => body.replaceChildren());
            document.body.append(lightbox);
        }
        const copy = svg.cloneNode(true);
        const width = svg.viewBox.baseVal?.width;
        if (width) {
            copy.style.width = `${Math.round(width)}px`;
        }
        lightbox.querySelector(".lightbox__title").textContent =
            figure.querySelector(".diagram__title")?.textContent ?? "Diagram";
        lightbox.querySelector(".lightbox__body").replaceChildren(copy);
        lightbox.setAttribute("aria-label", lightbox.querySelector(".lightbox__title").textContent);
        lightbox.showModal();
    }

    let generation = 0;

    async function drawAll() {
        if (!window.mermaid || figures.length === 0) {
            return;
        }
        generation += 1;
        const run = generation;

        window.mermaid.initialize({
            startOnLoad: false,
            securityLevel: "strict",
            theme: "base",
            themeVariables: themeVariables(),
            fontFamily: "Inter, ui-sans-serif, system-ui, sans-serif",
            flowchart: {
                curve: "basis",
                htmlLabels: true,
                nodeSpacing: 30,
                rankSpacing: 46,
                padding: 12,
                diagramPadding: 6,
                useMaxWidth: true,
            },
            sequence: {
                useMaxWidth: true,
                mirrorActors: false,
                diagramMarginX: 8,
                diagramMarginY: 8,
                actorMargin: 16,
                width: 100,
                actorFontSize: 13,
                messageFontSize: 13,
                noteFontSize: 13,
                height: 42,
                boxMargin: 8,
                boxTextMargin: 4,
                noteMargin: 8,
                messageMargin: 30,
                bottomMarginAdj: 4,
            },
        });

        for (const item of figures) {
            if (run !== generation) {
                return; // a newer drawing started, for example after a scheme change
            }
            try {
                const { svg, bindFunctions } = await window.mermaid.render(`diagram-${item.index}-${run}`, item.source);
                if (run !== generation) {
                    return;
                }
                const holder = document.createElement("div");
                holder.className = "diagram__svg";
                holder.innerHTML = svg;
                item.body.replaceChildren(holder);
                bindFunctions?.(holder);
                const expand = item.figure.querySelector(".diagram__tools button:first-child");
                if (expand) {
                    expand.disabled = false;
                }
                item.figure.dispatchEvent(new CustomEvent("diagram:render", {
                    bubbles: true,
                    detail: { svg: holder.querySelector("svg") },
                }));
            } catch (error) {
                const message = document.createElement("p");
                message.className = "diagram__error";
                message.textContent = `Mermaid could not draw this diagram: ${error.message ?? error}`;
                item.body.before(message);
                console.error(error);
            }
        }
    }

    if (figures.length > 0) {
        if (window.mermaid) {
            // Wait for the fonts, so Mermaid measures labels with Inter
            (document.fonts?.ready ?? Promise.resolve()).then(drawAll);
            darkScheme.addEventListener("change", drawAll);
        } else {
            for (const item of figures) {
                const message = document.createElement("p");
                message.className = "diagram__error";
                message.textContent = "vendor/mermaid.min.js did not load, so this is the diagram's source text.";
                item.body.before(message);
            }
        }
    }

    // ------------------------------------------------------------ demo helpers

    const HEADER_NAMES = {
        "content-type": "Content-Type",
        "content-length": "Content-Length",
        "connection": "Connection",
        "server": "Server",
        "server-token": "Server-Token",
    };
    const HEADER_ORDER = Object.keys(HEADER_NAMES);

    function make(tag, className, ...children) {
        const el = document.createElement(tag);
        if (className) {
            el.className = className;
        }
        el.append(...children);
        return el;
    }

    // Sends one request and reads the whole response. Reading every byte keeps
    // the server from logging a client that left halfway.
    async function summon(path, options = {}) {
        const started = performance.now();
        const res = await fetch(path, { cache: "no-store", ...options });
        const body = await res.arrayBuffer();
        return { res, body, ms: performance.now() - started };
    }

    // The response head, in the order the server writes it
    function headLines(res) {
        const rank = (name) => (HEADER_ORDER.includes(name) ? HEADER_ORDER.indexOf(name) : HEADER_ORDER.length);
        const names = [...res.headers.keys()].sort((a, b) => rank(a) - rank(b));
        const out = [make("span", "h-status", `HTTP/1.1 ${res.status} ${res.statusText}`)];
        for (const name of names) {
            out.push("\n", make("span", "h-name", `${HEADER_NAMES[name] ?? name}:`), ` ${res.headers.get(name)}`);
        }
        return out;
    }

    function setPill(el, res) {
        if (!res) {
            el.className = "pill pill--err";
            el.textContent = "No response";
            return;
        }
        el.className = `pill ${res.ok ? "pill--ok" : "pill--err"}`;
        el.textContent = `${res.status} ${res.statusText}`;
    }

    // What the server logs for one GET (see util/log.c, connection.c and
    // static_files.c): the time, the level, the message. `path` is the URL
    // path, with its first "/". A line that starts with "!" goes to stderr.
    function serverLog(method, path, found) {
        const time = new Date().toTimeString().slice(0, 8); // "HH:MM:SS"
        const lines = [];
        if (!found) {
            lines.push(`${time} INFO  Can't open ${path}: No such file or directory`);
        }
        lines.push(`${time} INFO  ${method} ${path} -> ${found ? "200 OK" : "404 Not Found"}`);
        return lines;
    }

    function renderLog(pre, lines) {
        pre.replaceChildren(...lines.flatMap((line, i) => {
            const node = line.startsWith("!") ? make("span", "err", line.slice(1)) : line;
            return i === 0 ? [node] : ["\n", node];
        }));
    }

    // Fills a demo panel: [data-pill], [data-meta] and [data-head] inside `view`
    function showResponse(view, { res, meta, note }) {
        setPill(view.querySelector("[data-pill]"), res);
        const head = view.querySelector("[data-head]");
        if (!res) {
            view.querySelector("[data-meta]").textContent = "The server did not answer. Is it still running?";
            head.textContent = "";
            return;
        }
        view.querySelector("[data-meta]").textContent = meta;
        head.replaceChildren(...headLines(res), ...(note ? ["\n\n", note] : []));
    }

    window.Site = { make, summon, headLines, setPill, showResponse, serverLog, renderLog, number };
})();
