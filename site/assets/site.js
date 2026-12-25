// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Aurore's website (site/README.md): the code blocks' copy button, the
// documentation's table of contents and search, the home page's screen. The
// header is boreale-site's chrome.js; the language chosen in its menu, its
// lang.js.

// A copy button on each block of code (not on a diff: .no-copy).
(function () {
  const texts = document.querySelector("[data-copy]");   // the body: the page's language
  const label = texts ? texts.dataset.copy : "Copy";
  const done = texts ? texts.dataset.copied : "Copied";
  if (!navigator.clipboard) return;
  for (const pre of document.querySelectorAll("pre:not(.no-copy)")) {
    const wrap = document.createElement("div");
    wrap.className = "code-wrap";
    pre.parentNode.insertBefore(wrap, pre);
    wrap.appendChild(pre);
    const button = document.createElement("button");
    button.type = "button";
    button.className = "copy";
    button.textContent = label;
    button.addEventListener("click", () => {
      navigator.clipboard.writeText(pre.innerText.replace(/\n$/, "")).then(() => {
        window.borealeCount?.("copy", pre.closest("[id]")?.id);
        button.textContent = done;
        button.classList.add("done");
        setTimeout(() => { button.textContent = label; button.classList.remove("done"); }, 1600);
      });
    });
    wrap.appendChild(button);
  }
})();

// The section in view, marked in the page's table of contents.
(function () {
  const links = Array.from(document.querySelectorAll(".toc a"));
  if (!links.length || !("IntersectionObserver" in window)) return;
  const byId = new Map(links.map((a) => [decodeURIComponent(a.hash.slice(1)), a]));
  const visible = new Set();
  const observer = new IntersectionObserver((entries) => {
    for (const e of entries) e.isIntersecting ? visible.add(e.target.id) : visible.delete(e.target.id);
    const first = Array.from(byId.keys()).find((id) => visible.has(id));
    if (!first) return;
    links.forEach((a) => a.classList.toggle("active", byId.get(first) === a));
  }, { rootMargin: "0px 0px -70% 0px" });
  for (const id of byId.keys()) {
    const heading = document.getElementById(id);
    if (heading) observer.observe(heading);
  }
})();

// The documentation's search, over docs/search.json (the API's over
// api/search.json): each word typed must be
// in the section; its name counts more than its text.
(function () {
  const box = document.querySelector(".doc-search");
  if (!box || !window.fetch) return;
  const input = box.querySelector("input");
  const list = box.querySelector("ol");
  // The links' base: the index's language folder, or data-base (the API's).
  const base = input.dataset.base ?? input.dataset.index.replace(/docs\/search\.json$/, "");
  let index = null;
  box.hidden = false;
  function load() {
    if (index) return Promise.resolve(index);
    return fetch(input.dataset.index).then((r) => r.json()).then((data) => (index = data));
  }
  function fold(s) { return s.toLowerCase().normalize("NFD").replace(/[̀-ͯ]/g, ""); }
  // What the last word is to the entry's own name (its last part, `setText` of
  // `Button::setText`): the whole of it, its start, a word's; a page or a
  // class comes before what is in it.
  function rank(e, word) {
    const name = fold((e.h || e.p).split("::").pop());
    const place = name === word ? 60 : name.startsWith(word) ? 30 : name.split(/[^\p{L}\p{N}]+/u).some((w) => w.startsWith(word)) ? 10 : 0;
    return place + (place && (!e.h || !e.u.includes("#")) ? 15 : 0);
  }
  function search() {
    const words = fold(input.value).split(/\s+/).filter((w) => w.length > 1);
    if (!words.length) { list.hidden = true; list.textContent = ""; return; }
    load().then((entries) => {
      const found = [];
      for (const e of entries) {
        const name = fold(`${e.p} ${e.h}`), text = fold(e.t);
        let score = 0;
        for (const w of words) {
          if (name.includes(w)) score += 10;
          else if (text.includes(w)) score += 1;
          else { score = 0; break; }
        }
        if (score) found.push([score + rank(e, words[words.length - 1]), e]);
      }
      found.sort((a, b) => b[0] - a[0] || (a[1].h || a[1].p).length - (b[1].h || b[1].p).length);
      input.dataset.audienceFound = found.length;
      list.textContent = "";
      if (!found.length) {
        const p = document.createElement("p");
        p.textContent = input.dataset.none;
        list.appendChild(p);
      }
      for (const [, e] of found.slice(0, 12)) {
        const li = document.createElement("li");
        const a = document.createElement("a");
        a.href = base + e.u;
        a.textContent = e.h || e.p;
        if (e.h) {
          const small = document.createElement("small");
          small.textContent = e.p;
          a.appendChild(small);
        }
        li.appendChild(a);
        list.appendChild(li);
      }
      list.hidden = false;
    });
  }
  input.addEventListener("input", search);
  input.addEventListener("focus", load, { once: true });
  input.addEventListener("keydown", (event) => {
    if (event.key === "Escape") { input.value = ""; search(); }
    if (event.key === "Enter") { const a = list.querySelector("a"); if (a) location.href = a.href; }
  });
  // "/" goes to the search, as on GitHub.
  document.addEventListener("keydown", (event) => {
    if (event.key === "/" && !/^(INPUT|TEXTAREA|SELECT)$/.test(document.activeElement.tagName)) {
      event.preventDefault();
      input.focus();
    }
  });
})();

// On a phone, the documentation's list of pages starts folded, under the
// page's title (open in the HTML, for a page read without script).
(function () {
  const menu = document.querySelector(".doc-menu");
  if (menu && window.matchMedia("(max-width: 56.1875em)").matches) menu.open = false;
})();

// A block of code wider than its box: its right edge fades while there is
// more to scroll.
for (const pre of document.querySelectorAll(".code-wrap > pre")) {
  const box = pre.parentElement;
  const update = () => box.classList.toggle("more", pre.scrollLeft + pre.clientWidth < pre.scrollWidth - 2);
  pre.addEventListener("scroll", update, { passive: true });
  if ("ResizeObserver" in window) new ResizeObserver(update).observe(pre);
  update();
}

// The home page's screen: its button pressed, the picture shows what the
// activity answers, as long as Aurore keeps a toast.
(function () {
  const result = document.querySelector(".result");
  if (!result) return;
  const button = result.querySelector(".press");
  const status = result.querySelector("[role=status]");
  let timer = 0;
  button.hidden = false;
  button.addEventListener("click", () => {
    window.borealeCount?.("press", "example");
    result.classList.add("on");
    status.textContent = status.dataset.said;
    clearTimeout(timer);
    timer = setTimeout(() => { result.classList.remove("on"); status.textContent = ""; }, 2600);
  });
})();
