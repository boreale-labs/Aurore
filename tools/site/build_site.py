#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0

"""Builds Aurore's website (site/README.md) into <out-dir>: a home page, the
documentation (docs/*.md), the changelog (CHANGELOG.md) and the page not
found, in the consoles' 15 languages (LANGUAGES): English at the root, the
others each in its folder (/fr/, /de/, /zh-hant/…).

- The texts around the content are site/i18n/<language>.json (en-US.json
  the reference; a key missing elsewhere is an error, tools/site/check_site.py
  says which). They are HTML: `{{repo}}` in them is the repository's address.
- The documentation is the Markdown of docs/, in English: every other
  language shows the same pages under its own header, saying so. Links between the
  docs and to the README become the site's pages, any other file of the
  repository links to GitHub, and GitHub's `> [!NOTE]` blocks become callouts.
  Each page is published in Markdown next to it too, listed in llms.txt.
- The home page's pictures are site/assets/shots/ (tools/site/shots.py), the
  documentation's the README's (.github/readme/), the preview image and the icon Aurore's own (.github/branding/).
- SITE_API names a folder holding the API reference tools/site/build_api.py
  built (from Doxygen's XML): it is published in /api/, and the pages
  link to it. Without it, they do not.
- SITE_DEMO names the folder of the demo built for a browser (platforms/web/README.md,
  <build>/web/): it is published in /demo/, and the pages offer to try it.
  Without it, they do not.
- SITE_URL is the site's address (https://aurore.boreale.dev/ by default), for the links that must be absolute: the canonical page, the
  other languages, the preview image, the sitemap. SITE_NOINDEX=1 keeps a
  preview out of search engines.

Usage: tools/site/build_site.py <out-dir> [repo-root]          (needs Python-Markdown and PyYAML)
"""
import datetime
import functools
import html
import json
import os
import re
import shutil
import sys
from pathlib import Path
from urllib.parse import urlsplit

import markdown

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "ci"))
import stack as under_the_hood  # noqa: E402 (tools/ci/stack.py: the versions and figures of "Under the hood")

# What Boréale's sites share (library/boreale-site, a submodule): the
# consoles' 15 languages (LANGUAGES: the catalog's code, the folder, the name,
# the html lang), the header's menus, the links out and their UTM tags, the
# audience (Umami), the common texts and assets.
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "library", "boreale-site"))
import boreale_site as boreale  # noqa: E402
from boreale_site import LANGUAGES, OG_LOCALES, UMAMI_GATEWAY, landscape  # noqa: E402
import place  # noqa: E402 (tools/site/place.py: the home page's scene)

REPO_URL = "https://github.com/boreale-labs/Aurore"
AURORE = boreale.Site("aurore", os.environ.get("SITE_URL"))
SITE_URL = AURORE.url
VERSIONS = {}  # the projects' latest releases, for the menu of Boréale's sites (main())
# A pull request's preview: kept out of search engines, and without Umami's
# tracker (site/README.md).
NOINDEX = os.environ.get("SITE_NOINDEX") == "1"
API_DIR = os.environ.get("SITE_API", "")
DEMO_DIR = os.environ.get("SITE_DEMO", "")
# The documentation in the sidebar's order: (page, group, short name).
DOCS = [
    ("getting-started", "start", "Aurore in 15 minutes"),
    ("migrating-from-borealis", "start", "Migrating from borealis"),
    ("platforms", "start", "Platforms"),
    ("porting", "start", "Porting an app"),
    ("architecture", "guides", "Architecture"),
    ("views", "guides", "Views"),
    ("themes", "guides", "Themes"),
    ("cadran", "guides", "Cadran"),
    ("styles", "guides", "Styles"),
    ("safe-areas", "guides", "Safe areas"),
    ("components", "guides", "Components"),
    ("profiles", "guides", "Platform profiles"),
    ("xml-attributes", "reference", "XML attributes"),
    ("input", "reference", "Keyboard and mouse"),
    ("fonts", "reference", "Fonts"),
    ("environment", "reference", "Environment variables"),
    ("hooks", "reference", "Hooks"),
    ("changes", "reference", "Every change and its API"),
    ("testing", "tools", "Testing"),
    ("inspector", "tools", "Inspector"),
    ("hot_reload", "tools", "Hot reload"),
    ("reference-bench", "tools", "The pixel bench"),
    ("overlay", "tools", "Overlay (design note)"),
]
GROUPS = ["start", "guides", "reference", "tools"]
# The home page's pictures (site/assets/shots/, drawn by tools/site/shots.py).
# The demo's library in four looks, each by day and by night: the name, its
# theme file (None: Cadran, the demo's own).
LOOKS = [("Cadran", None), ("Winter", "@res/themes/winter/theme.theme"), ("Prism", "@res/themes/prism/theme.theme"),
         ("Aurora", "@res/themes/aurora/theme.theme")]
# The demo on each simulated console (docs/platforms.md, Simulated platforms):
# the id, the name (None: the catalog's), the screen.
CONSOLES = [("3ds", "New 3DS", "320 × 240 + 400 × 240"), ("ps4", "PS4", "1920 × 1080"),
            ("switch", "Nintendo Switch", "1280 × 720"), ("vita", "PS Vita", "960 × 544"),
            ("phone", None, "1600 × 720")]
PLATFORMS = ["Nintendo Switch", "Android", "iOS", "Windows", "macOS", "Linux", "PS4", "PS Vita", "New 3DS", "Browser"]
MADE_WITH = ["playguard", "pulka"]  # boreale-site's sites.json says their names, addresses and status
# Only the site's own files, no inline script or style (a <meta>: GitHub
# Pages sends no headers). connect-src: the documentation's search index, and
# Umami, which counts the audience (boreale-site's UMAMI_WEBSITE).
CSP = ("default-src 'none'; script-src 'self'; style-src 'self'; img-src 'self' data:; font-src 'self'; "
       f"connect-src 'self' {UMAMI_GATEWAY}; manifest-src 'self'; base-uri 'none'; form-action 'none'")
# The README's sections (GitHub's anchors) and the home page's that say the same.
README_SECTIONS = {"features": "tools", "use-it-in-your-project": "start", "made-with-borealis": "made"}

ROOT = "."


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


@functools.lru_cache(maxsize=None)
def catalogs(root):
    """Each language's texts: site/i18n/'s and boreale-site's common ones
    (the menu of Boréale's sites, the language button)."""
    return boreale.catalogs(Path(root, "site", "i18n"))


class Texts:
    """The site's texts in one language: HTML, `{{repo}}` filled in."""

    def __init__(self, lang):
        self.lang = lang
        self.texts = catalogs(ROOT)[lang]

    def __call__(self, key):
        if key not in self.texts:
            raise SystemExit(f"site: no text {key!r} in site/i18n/{self.lang}.json")
        return self.texts[key].replace("{{repo}}", REPO_URL)

    def plain(self, key):
        """The text without its markup, for an attribute or a title."""
        return html.unescape(re.sub(r"<[^>]+>", "", self(key)))


def punctuation(lang, mark):
    """A colon or a full stop the code adds after a text, as `lang` writes it:
    French's space before the colon, Chinese and Japanese full-width marks."""
    if lang.startswith(("ja", "zh")):
        return {":": "：", ".": "。"}[mark]
    if lang.startswith("fr") and mark == ":":
        return "\u00a0:"
    return mark


# ---- Code ------------------------------------------------------------------

CPP_KEYWORDS = {"auto", "bool", "break", "case", "char", "class", "const", "constexpr", "continue", "default",
                "delete", "do", "double", "else", "enum", "explicit", "false", "float", "for", "if", "inline", "int",
                "namespace", "new", "nullptr", "override", "private", "protected", "public", "return", "size_t",
                "static", "std", "struct", "switch", "template", "this", "true", "typename", "using", "virtual",
                "void", "while", "uint32_t", "int32_t", "uint8_t", "float"}
TOKENS = {
    "cpp": re.compile(r'(?P<c>//[^\n]*|/\*.*?\*/)|(?P<p>^[ \t]*#[^\n]*)|(?P<s>"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\')'
                      r'|(?P<n>\b\d[\w.]*\b)|(?P<w>\b[A-Za-z_]\w*\b)', re.S | re.M),
    "xml": re.compile(r'(?P<c><!--.*?--!?>)|(?P<t></?[\w:.-]+|/?>)|(?P<a>\b[\w:-]+(?==))|(?P<s>"[^"]*")', re.S),
    "sh": re.compile(r'(?P<c>(?:^|(?<=\s))#[^\n]*)|(?P<s>"(?:\\.|[^"\\])*"|\'[^\']*\')|(?P<v>\$\w+|\$\{[^}]*\})'
                     r'|(?P<o>(?<=\s)--?[\w-]+(?:=\S*)?)', re.M),
}
CLASSES = {"c": "tok-comment", "p": "tok-pre", "s": "tok-string", "n": "tok-number", "t": "tok-tag",
           "a": "tok-attr", "v": "tok-var", "o": "tok-option", "w": "tok-keyword"}
ALIASES = {"c++": "cpp", "cxx": "cpp", "c": "cpp", "hpp": "cpp", "h": "cpp", "bash": "sh", "shell": "sh",
           "console": "sh", "cmake": "sh", "html": "xml", "svg": "xml"}


def highlight(code, lang):
    """`code` (raw text) as HTML, its comments, strings, tags and keywords in
    spans: a few colours, no library, nothing for a language not listed."""
    lang = ALIASES.get(lang, lang)
    pattern = TOKENS.get(lang)
    if not pattern:
        return html.escape(code, quote=False)
    out, at = [], 0
    for m in pattern.finditer(code):
        kind = m.lastgroup
        if kind == "w" and m.group(0) not in CPP_KEYWORDS:
            continue
        out.append(html.escape(code[at:m.start()], quote=False))
        out.append(f'<span class="{CLASSES[kind]}">{html.escape(m.group(0), quote=False)}</span>')
        at = m.end()
    out.append(html.escape(code[at:], quote=False))
    return "".join(out)


def highlight_blocks(body):
    """The fenced code of rendered Markdown, highlighted."""
    def block(m):
        lang = m.group(1) or ""
        return (f'<pre tabindex="0"><code class="language-{lang}">'
                f'{highlight(html.unescape(m.group(2)), lang.lower())}</code></pre>')
    return re.sub(r'<pre><code(?: class="language-([\w+-]+)")?>(.*?)</code></pre>', block, body, flags=re.S)


# ---- Markdown ----------------------------------------------------------------

def github_slug(value, separator="-"):
    """The anchor GitHub gives a heading, so links written for GitHub still work."""
    s = html.unescape(re.sub(r"<[^>]+>", "", value)).strip().lower()
    s = re.sub(r"[^\w\- ]", "", s)
    return s.replace(" ", separator)


ALERTS = {"NOTE": "note", "TIP": "tip", "IMPORTANT": "important", "WARNING": "warning", "CAUTION": "caution"}


def alerts(body):
    """GitHub's "> [!WARNING]" blockquotes as callouts."""
    body = re.sub(r"<blockquote>\s*<p>\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*(?:<br\s*/?>)?\s*",
                  lambda m: f'<div class="callout {ALERTS[m.group(1)]}">\n<p>', body)
    out, stack = [], []
    for token in re.split(r"(<blockquote>|</blockquote>|<div class=\"callout [a-z]+\">)", body):
        if token == "<blockquote>" or token.startswith('<div class="callout'):
            stack.append(token)
            out.append(token)
        elif token == "</blockquote>":
            opened = stack.pop() if stack else "<blockquote>"
            out.append("</div>" if opened.startswith("<div") else token)
        else:
            out.append(token)
    return "".join(out)


def repo_link(path, anchor=""):
    """A file or folder of the repository, on GitHub."""
    kind = "tree" if os.path.isdir(os.path.join(ROOT, path)) else "blob"
    return f"{REPO_URL}/{kind}/main/{path}{anchor}"


def rewrite_links(body, source, lang, to_root, assets):
    """Links of a document of the repository (`source`, its path) as the site's."""
    folder = os.path.dirname(source)
    pages = {p for p, _, _ in DOCS}

    def target(url):
        parts = urlsplit(url)
        if parts.scheme or url.startswith(("#", "mailto:", "//")):
            return url
        path = os.path.normpath(os.path.join(folder, parts.path)).replace(os.sep, "/")
        anchor = f"#{parts.fragment}" if parts.fragment else ""
        name = os.path.basename(path)
        if path.startswith("docs/") and name.endswith(".md") and name[:-3] in pages:
            return f"{to_root}{boreale.folder(lang)}docs/{name[:-3]}/{anchor}"
        if path == "README.md":
            # The README's sections the home page has; the others on GitHub.
            if parts.fragment and parts.fragment not in README_SECTIONS:
                return f"{REPO_URL}#{parts.fragment}"
            return f"{to_root}{boreale.folder(lang)}{'#' + README_SECTIONS[parts.fragment] if parts.fragment else ''}"
        if path == "CHANGELOG.md":
            return f"{to_root}{boreale.folder(lang)}changelog/"
        if path.startswith(".github/readme/") and name.endswith((".png", ".gif")):
            assets.add(f"screenshots/{name}")
            return f"{to_root}assets/screenshots/{name}"
        return repo_link(path, anchor)

    return re.sub(r'(href|src)="([^"]+)"',
                  lambda m: f'{m.group(1)}="{html.escape(target(html.unescape(m.group(2))))}"', body)


def render_doc(page_name, lang, to_root, assets):
    """(title, html, toc) of docs/<page>.md."""
    source = f"docs/{page_name}.md"
    md = markdown.Markdown(extensions=["tables", "fenced_code", "sane_lists", "toc"],
                           extension_configs={"toc": {"slugify": github_slug, "toc_depth": "2-3"}})
    body = md.convert(read(source))
    m = re.search(r"<h1[^>]*>(.*?)</h1>", body, re.S)
    title = html.unescape(re.sub(r"<[^>]+>", "", m.group(1))) if m else page_name
    body = re.sub(r"<h1[^>]*>.*?</h1>", "", body, count=1, flags=re.S)
    body = alerts(rewrite_links(body, source, lang, to_root, assets))
    body = highlight_blocks(body)
    # An anchor of the text's own, for GitHub, where the heading has the same.
    body = re.sub(r'<p><a id="([^"]+)"></a></p>\n(?=<h\d id="\1")', "", body)
    # An option in a line of text stays with its hyphen.
    body = re.sub(r"(?<!<pre>)<code>(-{1,2}\w)", r'<code><span class="nb">\1</span>', body)
    # A wide table scrolls on its own, not the page.
    body = body.replace("<table>", '<div class="table" tabindex="0"><table>').replace("</table>", "</table></div>")
    return title, body, md.toc_tokens


def plain(html_text):
    return re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", "", html_text))).strip()


# ---- The changelog -----------------------------------------------------------

# A release's heading in CHANGELOG.md (release-please's): "## [1.2.0](link) (2026-10-18)".
RELEASE = re.compile(r"^## \[?(\d+\.\d+\.\d+)\]?(?:\([^)]*\))? \((\d{4}-\d\d-\d\d)\)\s*$", re.M)


def releases():
    """[(version, date, html)] of CHANGELOG.md, the newest first."""
    text = read("CHANGELOG.md")
    heads = list(RELEASE.finditer(text))
    out = []
    for i, m in enumerate(heads):
        end = heads[i + 1].start() if i + 1 < len(heads) else len(text)
        body = markdown.markdown(text[m.end():end].replace("\n### ", "\n#### ").strip(), extensions=["sane_lists"])
        out.append((m.group(1), m.group(2), body.replace("<h4>", "<h3>").replace("</h4>", "</h3>")))
    return out


def with_own_version(versions):
    """boreale.dev's versions, with Aurore's own from the CHANGELOG.md of this
    checkout: the file release-please just wrote says what was released, where
    boreale.dev's versions.json can still be the previous one when the site
    builds right after a release (it is rebuilt by the release in parallel)."""
    found = releases()
    return {**versions, "aurore": found[0][0]} if found else dict(versions)


# ---- Pages -------------------------------------------------------------------

def json_ld(data):
    """schema.org data: a data block, not a script, which the CSP lets be."""
    text = json.dumps(data, ensure_ascii=False, indent=1).replace("</", "<\\/")
    return f'<script type="application/ld+json">\n{text}\n</script>\n'


def nav(t, lang, to_root):
    """The header's links, in the home page's order: [(key, address)]."""
    base = f"{to_root}{boreale.folder(lang)}"
    links = [("nav_screens", f"{base}#screens"), ("nav_code", f"{base}#code"), ("nav_looks", f"{base}#looks"),
             ("nav_docs", f"{base}docs/getting-started/")]
    # The API's link is there when the API reference is built
    return links + ([("nav_api", f"{to_root}api/")] if API_DIR else [])


def opening(body):
    """A page of the documentation or of the API in two: its title (with the
    line over it and the one under it, the API's), which stands under the
    sky, and the rest."""
    m = re.search(r'(?:<p class="api-eyebrow">(?:(?!</p>).)*</p>\s*)?<h1[^>]*>.*?</h1>(?:\s*<p class="lede">.*?</p>)?', body, re.S)
    if not m:
        return "", body
    head = f'  <section class="hero hero-inner" lang="en">\n    {m.group(0)}\n  </section>'
    return head, body[:m.start()] + body[m.end():]


def home_title(t):
    """The home page's title, which the share image says too (boreale-site's tools/share_images.py)."""
    return f"Aurore — {t.plain('hero_title_plain')}"


def translations():
    """{path: the codes of the languages that have the page in their own words}, for the pages shown in English
    elsewhere: the documentation and the changelog (boreale-site's Site.indexing())."""
    return {**{f"docs/{p}/": ["en-US"] for p, _, _ in DOCS}, "changelog/": ["en-US"]}


def page(t, lang, to_root, path, title, body, description=None, home=False, structured=(), indexed=True,
         markdown_url=None, lost=""):
    """A whole page: `path` is its place under the language's folder ('' or
    'docs/x/'), `body` what stands under the sky and the rest, or one text
    whose title is taken out of it (opening())."""
    hl = boreale.html_lang(lang)
    description = description or t.plain("meta_description")
    full_title = title or home_title(t)
    url = AURORE.address(lang, path)
    head = []
    if indexed:
        head.append(AURORE.indexing(lang, path, languages=translations().get(path)))
    if markdown_url:
        head.append(f'<link rel="alternate" type="text/markdown" href="{markdown_url}">')
    if NOINDEX or not indexed:
        head.append('<meta name="robots" content="noindex">')
    # The root's 404.html (`lost`, the site's path) sends to its language's.
    first_visit = " data-first-visit" if home and lang == "en-US" else f' data-lost="{lost}"' if lost else ""
    base = f"{to_root}{boreale.folder(lang)}"
    demo = ("nav_demo", f"{to_root}demo/{demo_query(lang)}") if DEMO_DIR else None
    here = "nav_api" if path.startswith("api/") else "nav_docs" if path.startswith("docs/") else None
    hero, main = opening(body) if isinstance(body, str) else body
    footer = landscape.footer(
        AURORE, lang, t.texts, to_root,
        columns=[(t("docs_title"), [(html.escape(n), f"{base}docs/{p}/") for p, g, n in DOCS if g == "start"]
                  + ([(t("api_title"), f"{to_root}api/")] if API_DIR else [])),
                 (t("footer_project"), [("GitHub", REPO_URL), (t("changelog"), f"{base}changelog/"),
                                        (t("vs_footer"), f"{base}borealis/"), (t("stack_eyebrow"), f"{base}stack/"),
                                        (t("footer_issues"), f"{REPO_URL}/issues/new")])],
        about=[t("footer_license")], fine=t("footer_nintendo"))
    umami = "" if NOINDEX else AURORE.audience(to_root) + "\n"
    return f"""<!doctype html>
<html lang="{hl}" data-lang="{lang}"{first_visit}>
<head>
<meta charset="utf-8">
<meta name="referrer" content="no-referrer">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta http-equiv="Content-Security-Policy" content="{CSP}">
<title>{html.escape(full_title)}</title>
<meta name="description" content="{html.escape(description)}">
{landscape.theme(to_root if home else None)}
{chr(10).join(head)}
<link rel="icon" href="{to_root}assets/marks/aurore.svg" type="image/svg+xml">
<link rel="icon" href="{to_root}assets/icon.png" type="image/png" sizes="256x256">
<link rel="apple-touch-icon" href="{to_root}assets/icon.png">
<link rel="manifest" href="{to_root}manifest.webmanifest">
<link rel="alternate" type="application/atom+xml" href="{SITE_URL}releases.atom" title="Aurore releases">
<link rel="preload" href="{to_root}assets/fonts/sora.woff2" as="font" type="font/woff2" crossorigin>
<link rel="preload" href="{to_root}assets/fonts/figtree.woff2" as="font" type="font/woff2" crossorigin>
<script src="{to_root}assets/reading.js"></script>
<link rel="stylesheet" href="{to_root}assets/boreale.css">
<link rel="stylesheet" href="{to_root}assets/landscape.css">
<link rel="stylesheet" href="{to_root}assets/site.css">
{f'<link rel="stylesheet" href="{to_root}assets/place.css">{chr(10)}' if home else ""}<meta property="og:type" content="website">
<meta property="og:site_name" content="Aurore">
<meta property="og:title" content="{html.escape(full_title)}">
<meta property="og:description" content="{html.escape(description)}">
<meta property="og:url" content="{url}">
{AURORE.share_image(lang, home_title(t))}
<meta property="og:locale" content="{OG_LOCALES[lang]}">
{"".join(json_ld(d) for d in structured)}<script src="{to_root}assets/lang.js"></script>
<script src="{to_root}assets/boreale.js" defer></script>
<script src="{to_root}assets/chrome.js" defer></script>
<script src="{to_root}assets/site.js" defer></script>
{umami}</head>
<body data-copy="{t.plain('copy')}" data-copied="{t.plain('copied')}">
{AURORE.skip(t.texts)}
{landscape.sky() if home else AURORE.sky()}
  {landscape.header(AURORE, lang, t.texts, to_root, path, links=nav(t, lang, to_root), cta=demo, github=REPO_URL, current=here, home=base, latest=VERSIONS)}
{hero}
</div>
<main id="main">
{main}
</main>
{footer}
</body>
</html>
"""


# The home page's first screen, its activity and a test of both; their three
# texts are the page's, in its language (hello()), as in the picture beside them.
HELLO_XML = """<!-- resources/xml/activity/hello.xml -->
<aurore:AppletFrame>
    <aurore:Box
        title="Hello"
        axis="column"
        alignItems="center"
        justifyContent="center"
        gap="20">

        <aurore:Label
            text="{welcome}"
            fontSize="24" />

        <aurore:Button
            id="hello_button"
            style="primary"
            width="300"
            text="{say}" />

    </aurore:Box>
</aurore:AppletFrame>"""

HELLO_CPP = """// hello_activity.hpp
#include <aurore.hpp>

class HelloActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/hello.xml");

    void onContentAvailable() override
    {
        button->registerClickAction([](aurore::View*) {
            aurore::Application::notify("{said}");
            return true;
        });
    }

  private:
    AURORE_BIND(aurore::Button, button, "hello_button");
};"""

HELLO_TEST = """// tests/hello_tests.cpp
AURORE_TEST(says_hello)
{
    aurore::test::Harness h;
    h.push(new HelloActivity());

    AURORE_CHECK(h.hasText("{welcome}"));
    AURORE_CHECK_EQ(h.focusText(), "{say}");

    h.press(aurore::BUTTON_A);
    h.step();
    h.release(aurore::BUTTON_A);
    h.advance(700); // milliseconds
    AURORE_CHECK(h.matchesReference("said"));
}"""

SUBMODULE_SH = """git submodule add -b main \\
  https://github.com/boreale-labs/aurore.git library/aurore
git submodule update --init --recursive
cp -r library/aurore/resources resources"""

LINK_CMAKE = """include(library/aurore/library/cmake/commonOption.cmake)
include(library/aurore/library/cmake/toolchain.cmake)
project(my_app)

add_subdirectory(library/aurore/library)
program_target(my_app "src/main.cpp")
target_link_libraries(my_app PRIVATE Aurore::aurore)"""


def code_block(code, lang, label=None, t=None):
    caption = f'<figcaption>{label}</figcaption>' if label else ""
    return (f'<figure class="code">{caption}<pre tabindex="0"><code class="language-{lang}">{highlight(code, lang)}</code></pre>'
            f'</figure>')


def choice(name, label, options, panes, css):
    """One of several, chosen by a row of names (radio buttons: the arrows go
    from one to the next, and it works without script): `options` the names,
    `panes` what each shows, in the same order (site.css's .choice)."""
    names = "".join(f'<label><input type="radio" name="{name}"{" checked" if i == 0 else ""}><span>{option}</span></label>'
                    for i, option in enumerate(options))
    return (f'<div class="choice {css}">\n      <div class="choice-bar" role="radiogroup" aria-label="{label}">{names}</div>\n'
            f'      <div class="choice-panes">\n        ' + "\n        ".join(panes) + "\n      </div>\n    </div>")


def picture(light, dark, alt, width, height, css=""):
    """A picture alone, the visitor's theme's (landscape.shot() without its frame)."""
    source = f'<source media="(prefers-color-scheme: dark)" srcset="{dark}">' if dark else ""
    return (f'<picture{f" class={css}" if css else ""}>{source}<img src="{light}" alt="{html.escape(alt)}" width="{width}" height="{height}" '
            f'loading="lazy" decoding="async"></picture>')


def shot_size(name):
    """A picture of site/assets/shots/, its width and height, read from its header (lossy WebP)."""
    with open(os.path.join(ROOT, "site", "assets", "shots", f"{name}.webp"), "rb") as f:
        head = f.read(30)
    return int.from_bytes(head[26:28], "little") & 0x3fff, int.from_bytes(head[28:30], "little") & 0x3fff


def hello(code, t):
    """HELLO_XML, HELLO_CPP or HELLO_TEST with its texts in the page's language."""
    for text in ("welcome", "say", "said"):
        code = code.replace(f"{{{text}}}", t.plain(f"shot_hello_{text}"))
    return code


def code_section(t, lang, to_root):
    """A screen in XML and its activity, beside the screen they draw: a real
    picture of it, whose button, pressed, shows what the activity answers."""
    base, shots = f"{to_root}{boreale.folder(lang)}", f"{to_root}assets/shots/hello/{lang}"
    panes = [f'<pre tabindex="0"><code class="language-{kind}">{highlight(hello(code, t), kind)}</code></pre>'
             for code, kind in ((HELLO_XML, "xml"), (HELLO_CPP, "cpp"))]
    size = shot_size(f"hello/{lang}-dark")
    return f"""  <section class="section" id="code">
    <div class="section-head">
      <h2>{t("code_title")}</h2>
      <p>{linked(t, "code_text", reload=f"{base}docs/hot_reload/")}</p>
    </div>
    <div class="code-pair">
      {choice("file", t.plain("nav_code"), [f"{t('code_xml')} <small>XML</small>", f"{t('code_cpp')} <small>C++</small>"], panes, "editor")}
      <figure class="result">
        <div class="shot-frame">
          {picture(f"{shots}-light.webp", f"{shots}-dark.webp", t.plain("code_alt"), *size)}
          {picture(f"{shots}-light-said.webp", f"{shots}-dark-said.webp", t.plain("shot_hello_said"), *size, css="said")}
        </div>
        <figcaption>{t("code_result")} <button class="button press" type="button" hidden>{t("code_press")}</button></figcaption>
        <p class="sr" role="status" data-said="{t.plain("shot_hello_said")}"></p>
      </figure>
    </div>
    <p class="more"><a href="{base}docs/getting-started/#3-a-screen-from-xml-3-minutes">{t("code_link")}</a></p>
  </section>"""


def tests_section(t, lang, to_root):
    """A test of the screen above, as the harness runs it (docs/testing.md)."""
    return f"""  <section class="section split middle" id="tests">
    <div class="section-head">
      <h2>{t("tests_title")}</h2>
      <p>{t("tests_text")}</p>
      <p class="more"><a href="{to_root}{boreale.folder(lang)}docs/testing/">{t("tests_link")}</a></p>
    </div>
    {code_block(hello(HELLO_TEST, t), "cpp")}
  </section>"""


def looks_section(t, lang, to_root):
    """The demo's library in several themes."""
    panes = []
    for name, _ in LOOKS:
        shot = f"looks/{lang}-{name.lower()}"
        panes.append(picture(f"{to_root}assets/shots/{shot}-light.webp", f"{to_root}assets/shots/{shot}-dark.webp",
                             t.plain("looks_alt").replace("{theme}", name), *shot_size(f"{shot}-light")))
    return f"""  <section class="section" id="looks">
    <div class="section-head">
      <h2>{t("looks_title")}</h2>
      <p>{t("looks_text")}</p>
    </div>
    {choice("look", t.plain("looks_label"), [name for name, _ in LOOKS], panes, "looks")}
    <p class="more"><a href="{to_root}{boreale.folder(lang)}docs/themes/">{t("looks_link")}</a></p>
    <p class="soon">{linked(t, "looks_next", profiles=f"{to_root}{boreale.folder(lang)}docs/profiles/")}</p>
  </section>"""


def screens_section(t, lang, to_root):
    """The demo on each simulated console; each opens it, in the browser, on that console (platforms/web/page/demo.js)."""
    items = []
    for key, name, screen in CONSOLES:
        label = name or t.plain(f"console_{key}")
        alt = t.plain("console_alt").replace("{console}", label)
        name = html.escape(label)
        if DEMO_DIR:
            language = "" if lang == "en-US" else f"&amp;lang={lang}"
            name = f'<a href="{to_root}demo/?simulate={key}{language}">{name}</a>'
        items.append(f'      <li class="on-{key}">'
                     + picture(f"{to_root}assets/shots/consoles/{key}.webp", None, alt, *shot_size(f"consoles/{key}"))
                     + f'<p><strong>{name}</strong> <span>{screen.replace(" × ", "&nbsp;×&nbsp;")}</span></p></li>')
    return f"""  <section class="section" id="screens">
    <div class="section-head">
      <h2>{t("screens_title")}</h2>
      <p>{t("screens_text")}</p>
    </div>
    <ul class="consoles swipe">
{chr(10).join(items)}
    </ul>
  </section>"""


def release_line(t, base):
    """The latest release and its date, under the home page's buttons."""
    version, date, _ = releases()[0]
    text = t("hero_status").replace("{version}", version).replace(
        "{date}", f'<time datetime="{date}">{boreale.day(datetime.date.fromisoformat(date), t.lang)}</time>')
    return f'<small><a href="{base}changelog/#v{version}">{text}</a></small>'


def demo_audience(page):
    """The published demo counted as the site's pages are (AURORE.audience()'s
    tag, with the demo's data-before-send): the site's copy of the tracker,
    and Umami's address in the page's connect-src. Not in a preview
    (NOINDEX), as the pages' tracker isn't."""
    with open(page, encoding="utf-8") as f:
        text = f.read()
    csp = "connect-src 'self';"
    if text.count(csp) != 1 or text.count("</head>") != 1:
        sys.exit(f"build_site: {page} has not the one connect-src and </head> expected")
    # data-before-send: demo.js leaves out the first load of a first visit,
    # which loads the page again under its service worker (auroreAudience).
    tag = AURORE.audience("../", before_send="auroreAudience") + "\n</head>"
    text = text.replace(csp, f"connect-src 'self' {UMAMI_GATEWAY};").replace("</head>", tag)
    with open(page, "w", encoding="utf-8") as f:
        f.write(text)


def demo_query(lang):
    """The demo in the page's language (the browser's for English)."""
    return "" if lang == "en-US" else f"?lang={lang}"


def hero_actions(t, lang, to_root, base, more=""):
    """The home page's two actions, the same at its opening and at its end."""
    guide = f"{base}docs/getting-started/"
    if DEMO_DIR:
        buttons = (f'<a class="button primary" href="{to_root}demo/{demo_query(lang)}">{t("cta_demo")}</a>'
                   f'<a class="button" href="{guide}">{t("cta_start")}</a>')
    else:
        buttons = f'<a class="button primary" href="{guide}">{t("cta_start")}</a><a class="button" href="{REPO_URL}">{t("cta_github")}</a>'
    return f'<div class="actions">{buttons}{more}</div>'


# The figures of "Under the hood" (tools/ci/stack.py's), in this order
STACK_FIGURES = [("ci", "{ci_jobs}"), ("tests", "{tests}"), ("refs", "{references}"),
                 ("actions", "{actions_pinned}/{actions}")]
STACK_CHECKS = ["sanitizers", "fuzz", "deprecated", "format", "notices", "upstream"]
STACK = {}  # tools/ci/stack.py's facts, read once (stack_facts())


def stack_facts():
    if not STACK:
        STACK.update(under_the_hood.facts())
    return STACK


def stack_body(t):
    """Under the hood: what Aurore is built with and how it is checked, read
    from the repository when the site is built (tools/ci/stack.py)."""
    facts = stack_facts()
    figures = landscape.facts([(value.format(**facts["figures"]), t(f"stack_fig_{k}")) for k, value in STACK_FIGURES])
    versions = "".join(
        f'<li><span>{t("stack_language") if name == "Language" else html.escape(name)}</span> <code>{html.escape(version)}</code></li>'
        for name, version in facts["versions"])
    checks = "".join(f"<li>{t(f'stack_check_{k}')}</li>" for k in STACK_CHECKS)
    hero = f"""  <section class="hero hero-inner">
    <h1>{t("stack_title")}</h1>
    <p class="lede">{t("stack_text")}</p>
  </section>"""
    return hero, f"""  <section class="section figures first">
    {figures}
  </section>
  <section class="section split">
    <h2>{t("stack_versions")}</h2>
    <ul class="versions">{versions}</ul>
  </section>
  <section class="section split">
    <h2>{t("stack_checks")}</h2>
    <div><ul class="checks">{checks}</ul>
    <p class="more"><a href="{REPO_URL}#-under-the-hood">{t("stack_link")}</a></p></div>
  </section>"""


def linked(t, key, **addresses):
    """A text of the catalogs, its {names} the addresses given."""
    text = t(key)
    for name, address in addresses.items():
        text = text.replace("{" + name + "}", address)
    return text


def step(t, key, code="", kind="sh", more=""):
    return (f'<li><h3>{t(key)}</h3><p>{t(f"{key}_text")}</p>'
            + (code_block(code, kind) if code else "") + more + "</li>")


def made_with(t, lang, to_root):
    """The apps built with Aurore, each with its main screen, as boreale-site's sites.json knows them."""
    sites = {s["key"]: s for _, group in AURORE.groups for s in group}
    cards = []
    for key in MADE_WITH:
        s = sites[key]
        soon = f' <small class="soon-mark">{t("sites_soon")}</small>' if s.get("status") == "soon" else ""
        shot = f"apps/{lang}-{key}"
        screen = picture(f"{to_root}assets/shots/{shot}-light.webp", f"{to_root}assets/shots/{shot}-dark.webp",
                         t.plain("made_alt").replace("{app}", s["name"]), *shot_size(f"{shot}-light"))
        cards.append(f'<li>{screen}<h3><img src="{to_root}assets/marks/{key}.svg" alt="" width="32" height="32" loading="lazy">'
                     f'<a href="{s["url"]}{boreale.folder(lang)}">{s["name"]}</a>{soon}</h3><p>{t(f"made_{key}")}</p></li>')
    return "".join(cards)


def home_body(t, lang, to_root):
    base = f"{to_root}{boreale.folder(lang)}"
    docs = f"{base}docs/"
    hero = f"""  <section class="hero">
    <h1>{t("hero_h1")}</h1>
    <p class="lede">{t("hero_text")}</p>
    {hero_actions(t, lang, to_root, base, release_line(t, base))}
  </section>
  {place.scene(t.plain("scene_label"))}"""
    facts = landscape.facts([(t(f"fact_{k}"), t(f"fact_{k}_text")) for k in ("code", "platforms", "licence")])
    tools = landscape.rows([
        (t("f_components_title"), t("f_components_text")),
        (f'<a href="{docs}inspector/">{t("tool_inspector")}</a>', t("tool_inspector_text")),
        (f'<a href="{docs}hooks/">{t("tool_hooks")}</a>', t("tool_hooks_text")),
        (t("vs_new_a11y_title"), t("vs_new_a11y_text"))], phone="swipe")
    guide = f'<p class="more"><a href="{docs}getting-started/">{t("step_guide")}</a></p>'
    ways = landscape.rows([
        (t("way_template"), linked(t, "way_template_text", template=f"{REPO_URL}/tree/main/examples/template")),
        (t("way_borealis"), linked(t, "way_borealis_text", migrate=f"{docs}migrating-from-borealis/")),
        (t("way_demo"), linked(t, "way_demo_text", build=f"{docs}getting-started/#1-build-the-demo-3-minutes"))], phone="fold")
    questions = "".join(
        f"<details><summary>{t(f'q_{k}')}</summary><p>"
        + linked(t, f"q_{k}_text", switch2=f"{docs}platforms/#nintendo-switch-2-beta", vs=f"{base}borealis/") + "</p></details>"
        for k in ("licence", "console", "switch2", "borealis", "stable"))
    main = f"""  <section class="section first">
    {facts}
  </section>

{screens_section(t, lang, to_root)}

  <section class="section" id="made">
    <h2>{t("made_h2")}</h2>
    <ul class="apps swipe">{made_with(t, lang, to_root)}</ul>
  </section>

{code_section(t, lang, to_root)}

{tests_section(t, lang, to_root)}

{looks_section(t, lang, to_root)}

  <section class="section split" id="tools">
    <div class="section-head">
      <h2>{t("tools_title")}</h2>
      <p class="more"><a href="{base}borealis/">{t("vs_home_link")}</a></p>
    </div>
    {tools}
  </section>

  <section class="section split" id="start">
    <h2>{t("start_h2")}</h2>
    <ol class="steps fold">
      {step(t, "step_add", SUBMODULE_SH)}
      {step(t, "step_link", LINK_CMAKE, "cmake")}
      {step(t, "step_write", more=guide)}
    </ol>
  </section>
  <div class="wrap ways">
    {ways}
  </div>

  <section class="section split" id="questions">
    <h2>{t("questions_title")}</h2>
    <div class="questions">{questions}</div>
  </section>

  <div class="ground">
    <section class="section">
      <div class="section-head">
        <h2>{t("close_title")}</h2>
        <p>{t("close_text")}</p>
        {hero_actions(t, lang, to_root, base)}
      </div>
    </section>
  </div>"""
    return hero, main


# ---- Aurore and borealis -----------------------------------------------------
# What Aurore adds to or changes from xfangfang/borealis' wiliwili branch, the
# commit it starts from (vs_body()). Only what the code, its history and its
# documentation show; the speed figures are the README's, not here.

UPSTREAM_URL = "https://github.com/xfangfang/borealis/tree/wiliwili"
# What borealis has nothing of.
VS_NEW = ["cadran", "themes", "styles", "a11y", "text", "harness", "inspector", "density"]
# What both have, side by side, by theme: (key, borealis', Aurore's); None is
# the catalogue's vs_<key>_was / vs_<key>_now, a string the same in every language.
VS_SIDES = [
    ("look", [("look", None, None), ("colours", None, None), ("layout", "Yoga 2.0.0", None),
              ("corners", None, None), ("highlight", None, None), ("images", None, None)]),
    ("text", [("catalogues", None, None), ("switch", None, None), ("lookups", None, None),
              ("fonts", None, None), ("keyboard", None, None), ("focus", None, None)]),
    ("build", [("cpp", "C++17", None), ("target", "<code>borealis</code>", "<code>Aurore::aurore</code>, <code>Aurore::test</code>"),
               ("options", "<code>PLATFORM_*</code>, <code>USE_*</code>, <code>BRLS_*</code>", None),
               ("systems", None, None), ("platforms", None, None),
               ("libraries", "Yoga 2.0.0, SDL 2.28.5, tinyxml2 9.0.0, nlohmann/json 3.11, glad 0.1.27",
                "Yoga 3.2.2, SDL 3.4.22 / 2.32.10, tinyxml2 11.0.0, nlohmann/json 3.12.0, glad 2.0.8"),
               ("sounds", None, None), ("links", None, None), ("licence", "Apache 2.0", None)]),
]
VS_FIXES = ["counter", "destroyed", "hidden", "controllers", "recycler", "fonts", "logger", "disabled"]
# The authors of the commits picked from other forks, by their GitHub
# handle (those with an account linked to the commit).
VS_PICKERS = ["Nika0000", "XITRIX", "carlchina", "xlanor", "dragonflylee", "kawaii-flesh", "PalindromicBreadLoaf",
              "AMSNX", "eliasrosa", "youngzyl", "FayeSpica", "Jackiechen259", "Kiriox94"]
# Pickers whose GitHub profile answers 404 (2026-12-01): named, not linked.
VS_NO_PROFILE = {"AMSNX"}
# The names an app changes: borealis' line, then Aurore's.
VS_RENAMES = [
    ("cpp", "#include <borealis.hpp>", "#include <aurore.hpp>"),
    ("cpp", "brls::Application::init();", "aurore::Application::init();"),
    ("cpp", 'BRLS_BIND(brls::Button, button, "go");', 'AURORE_BIND(aurore::Button, button, "go");'),
    ("xml", '<brls:Box axis="column">', '<aurore:Box axis="column">'),
    ("xml", 'textColor="@theme/brls/text"', 'textColor="@theme/aurore/text"'),
    ("sh", "target_link_libraries(app borealis)", "target_link_libraries(app PRIVATE Aurore::aurore)"),
    ("sh", "cmake -DPLATFORM_DESKTOP=ON -DUSE_SDL2=ON", "cmake -DAURORE_PLATFORM=DESKTOP -DAURORE_WINDOW=SDL2"),
    ("sh", "BRLS_LANG=fr ./app", "AURORE_LANG=fr ./app"),
]
VS_MOVE = ["names", "cpp", "licence"]
VS_PROJECT = ["docs", "ci", "releases", "security", "template", "notices"]


def vs_renames():
    """The names an app changes, as a diff."""
    lines = []
    for lang, old, new in VS_RENAMES:
        lines.append(f'<span class="del"><span class="sign" aria-hidden="true">−</span>{highlight(old, lang)}</span>')
        lines.append(f'<span class="add"><span class="sign" aria-hidden="true">+</span>{highlight(new, lang)}</span>')
    return f'<pre class="diff no-copy" tabindex="0"><code>{"".join(lines)}</code></pre>'


def vs_body(t, lang, to_root):
    """The page on what Aurore adds to borealis: (what stands under the sky, the rest)."""
    base = f"{to_root}{boreale.folder(lang)}"
    migrate = f"{base}docs/migrating-from-borealis/"
    lineage = "\n".join(
        f'      <li class="{css}"><strong>{name}</strong> <span>{t(f"vs_line_{key}")}</span></li>'
        for css, key, name in (("node", "origin", "natinusala/borealis"), ("node", "wiliwili", "xfangfang/borealis · wiliwili"),
                               ("pick", "forks", t("vs_line_forks_name")), ("pick", "playguard", t("vs_line_playguard_name")),
                               ("node now", "aurore", "boreale-labs/Aurore")))
    new = landscape.rows([(t(f"vs_new_{k}_title"), t(f"vs_new_{k}_text")) for k in VS_NEW])
    tables = []
    for group, rows in VS_SIDES:
        body = "\n".join(
            f'          <tr><th scope="row">{t(f"vs_{group}_{k}")}</th>'
            f'<td data-side="borealis">{was if was is not None else t(f"vs_{group}_{k}_was")}</td>'
            f'<td class="now" data-side="Aurore">{now if now is not None else t(f"vs_{group}_{k}_now")}</td></tr>'
            for k, was, now in rows)
        tables.append(f"""    <div class="sides">
      <h3 id="sides-{group}">{t(f"vs_group_{group}")}</h3>
      <table aria-labelledby="sides-{group}">
        <thead><tr><td></td><th scope="col">borealis</th><th scope="col">Aurore</th></tr></thead>
        <tbody>
{body}
        </tbody>
      </table>
    </div>""")
    fixes = "".join(f"<li>{t(f'vs_fix_{k}')}</li>" for k in VS_FIXES)
    pickers = "".join(f"<li>{h}</li>" if h in VS_NO_PROFILE else f'<li><a href="https://github.com/{h}">{h}</a></li>'
                      for h in VS_PICKERS)
    move = "".join(f"<li>{t(f'vs_move_{k}')}</li>" for k in VS_MOVE)
    project = landscape.rows([(t(f"vs_project_{k}_title"), t(f"vs_project_{k}_text").replace("{guides}", str(len(DOCS))))
                              for k in VS_PROJECT])
    hero = f"""  <section class="hero hero-inner">
    <h1>{t("vs_title")}</h1>
    <p class="lede">{t("vs_lede")}</p>
    <div class="actions">
      <a class="button primary" href="{migrate}">{t("vs_cta_migrate")}</a>
      <a class="button" href="{UPSTREAM_URL}">{t("vs_cta_upstream")}</a>
    </div>
    <p class="compared">{t("vs_compared")}</p>
  </section>"""
    main = f"""  <section class="section split" id="lineage">
    <h2>{t("vs_line_caption")}</h2>
    <ol class="lineage">
{lineage}
    </ol>
  </section>

  <section class="section split" id="new">
    <div class="section-head">
      <h2>{t("vs_new_title")}</h2>
      <p>{t("vs_new_text")}</p>
    </div>
    {new}
  </section>

  <section class="section" id="sides">
    <div class="section-head">
      <h2>{t("vs_sides_title")}</h2>
      <p>{t("vs_sides_text")}</p>
    </div>
{chr(10).join(tables)}
  </section>

  <section class="section split" id="fixes">
    <div class="section-head">
      <h2>{t("vs_fixes_title")}</h2>
      <p>{t("vs_fixes_text")}</p>
    </div>
    <div>
      <ul class="checks">{fixes}</ul>
      <div class="pickers">
        <h3>{t("vs_pickers_title")}</h3>
        <p>{t("vs_pickers_text")}</p>
        <ul>{pickers}</ul>
      </div>
    </div>
  </section>

  <section class="section split" id="move">
    <div class="section-head">
      <h2>{t("vs_move_title")}</h2>
      <p>{t("vs_move_text")}</p>
      <p class="more"><a href="{migrate}">{t("vs_move_link")}</a></p>
    </div>
    <div>
      <ul class="checks">{move}</ul>
      {vs_renames()}
    </div>
  </section>

  <section class="section split" id="project">
    <h2>{t("vs_project_title")}</h2>
    {project}
  </section>

  <div class="ground">
    <section class="section">
      <div class="section-head">
        <h2>{t("vs_band_title")}</h2>
        <p>{t("vs_band_text")}</p>
        <div class="actions"><a class="button primary" href="{migrate}">{t("vs_cta_migrate")}</a></div>
      </div>
    </section>
  </div>"""
    return hero, main


def docs_list(t, lang, to_root, current):
    base = f"{to_root}{boreale.folder(lang)}"
    groups = []
    for group in GROUPS:
        items = "".join(
            f'<li><a href="{base}docs/{p}/"{" aria-current=\"page\"" if p == current else ""}>{html.escape(n)}</a></li>'
            for p, g, n in DOCS if g == group)
        groups.append(f'<div class="doc-group"><h3>{t(f"docs_{group}")}</h3><ul>{items}</ul></div>')
    if API_DIR:
        groups.append(f'<div class="doc-group"><h3>API</h3><ul><li><a href="{to_root}api/">{t("api_title")}</a></li></ul></div>')
    return '    <div class="doc-list">\n      ' + "\n      ".join(groups) + "\n    </div>"


def doc_body(t, lang, to_root, page_name, assets):
    title, body, toc = render_doc(page_name, lang, to_root, assets)
    note = f'<p class="callout note">{t("doc_untranslated")}</p>\n' if t("doc_untranslated") else ""
    toc_items = "".join(f'<li><a href="#{h["id"]}">{h["name"]}</a></li>' for h in toc)
    # A link to each section, to share it.
    body = re.sub(r'<(h[23]) id="([^"]+)">(.*?)</h[23]>',
                  lambda m: f'<{m.group(1)} id="{m.group(2)}">{m.group(3)}<a class="anchor" href="#{m.group(2)}" '
                            f'aria-label="{t.plain("anchor_link")}"></a></{m.group(1)}>', body, flags=re.S)
    names = [p for p, _, _ in DOCS]
    at = names.index(page_name)
    base = f"{to_root}{boreale.folder(lang)}"
    pager = "".join(
        f'<a class="{cls}" href="{base}docs/{names[i]}/"><span>{t(label)}</span>{html.escape(DOCS[i][2])}</a>'
        for cls, label, i in (("prev", "previous", at - 1), ("next", "next", at + 1)) if 0 <= i < len(names))
    first = re.search(r"<p>(.*?)</p>", body, re.S)
    description = plain(first.group(1)) if first else title
    if len(description) > 180:
        description = description[:177].rsplit(" ", 1)[0] + "…"
    folded = (f'<details class="toc-mobile"><summary>{t("on_this_page")}</summary><ul>{toc_items}</ul></details>\n'
              if toc_items else "")
    search = (f'<div class="doc-search" hidden><input type="search" data-audience="search" placeholder="{t.plain("search_placeholder")}" '
              f'aria-label="{t.plain("search_placeholder")}" aria-controls="doc-results" autocomplete="off" '
              f'spellcheck="false" enterkeyhint="search" data-index="{base}docs/search.json" '
              f'data-none="{t.plain("search_none")}"><kbd class="search-key" aria-hidden="true">/</kbd>'
              f'<ol id="doc-results" class="doc-results" hidden></ol></div>')
    return title, description, body, f"""  <div class="wrap doc">
    <nav class="doc-nav" aria-label="{t.plain('docs_title')}">
      {search}
      <details class="doc-menu" open><summary>{t("docs_title")}</summary>
{docs_list(t, lang, to_root, page_name)}
      </details>
    </nav>
    <article class="prose" data-copy="{t.plain('copy')}" data-copied="{t.plain('copied')}" lang="en">
      <h1 id="{github_slug(title)}">{html.escape(title)}</h1>
      {note}{folded}{body}
      <nav class="pager" aria-label="{t.plain('docs_title')}">{pager}</nav>
      <p class="edit"><a href="{REPO_URL}/blob/main/docs/{page_name}.md">{t("doc_on_github")}</a></p>
    </article>
    {f'<nav class="toc" aria-label="{t.plain("on_this_page")}"><p>{t("on_this_page")}</p><ul>{toc_items}</ul></nav>' if toc_items else ""}
  </div>"""


def changelog_body(t, lang):
    found = releases()
    note = f'<p class="callout note">{t("changelog_english")}</p>\n' if t("changelog_english") and found else ""
    parts = []
    if not found:
        parts.append(f'<p>{t("changelog_none")} <a href="{REPO_URL}/commits/main">{t("changelog_commits")}</a>{punctuation(t.lang, ".")}</p>')
    for version, date, body in found:
        parts.append(f'<section class="release-entry"><h2 id="v{version}">{version} '
                     f'<small><time datetime="{date}">{date}</time></small></h2>\n{body}\n'
                     f'<p><a href="{REPO_URL}/releases/tag/v{version}">GitHub · v{version}</a></p></section>')
    hero = f"""  <section class="hero hero-inner">
    <h1>{t("changelog_title")}</h1>
    <p class="lede">{t("changelog_intro")} {t("changelog_semver")}</p>
  </section>"""
    return hero, f"""  <div class="wrap">
    <article class="prose releases">
      {note}{chr(10).join(parts)}
      <p class="edit"><a href="{SITE_URL}releases.atom">Atom</a> · <a href="{REPO_URL}/blob/main/CHANGELOG.md">CHANGELOG.md</a></p>
    </article>
  </div>"""


def search_entries(page_name, title, body):
    """The search index' entries of a page: its introduction, then each section."""
    parts = re.split(r'<h2 id="([^"]*)">(.*?)</h2>', body, flags=re.S)
    entries = [{"p": title, "h": "", "u": f"docs/{page_name}/", "t": plain(parts[0])[:1500]}]
    for i in range(1, len(parts), 3):
        entries.append({"p": title, "h": plain(parts[i + 1]), "u": f"docs/{page_name}/#{parts[i]}",
                        "t": plain(parts[i + 2])[:3000]})
    return entries


# ---- For search engines and AI assistants --------------------------------------

def software(t, lang):
    found = releases()
    data = {
        "@context": "https://schema.org",
        "@type": "SoftwareSourceCode",
        "name": "Aurore",
        "url": f"{SITE_URL}{boreale.folder(lang)}",
        "description": t.plain("meta_description"),
        "codeRepository": REPO_URL,
        "programmingLanguage": "C++",
        "runtimePlatform": PLATFORMS,
        "license": "https://www.apache.org/licenses/LICENSE-2.0",
        "image": f"{SITE_URL}assets/social/{lang}.jpg",
        "isBasedOn": "https://github.com/xfangfang/borealis",
        "author": {"@type": "Person", "name": "JigSawFr", "url": "https://github.com/JigSawFr"},
        "isPartOf": {"@type": "Organization", "name": "Boréale", "url": "https://boreale.dev/"},
    }
    if found:
        data["version"] = found[0][0]
    return data


def doc_data(t, lang, page_name, title, description):
    home = f"{SITE_URL}{boreale.folder(lang)}"
    url = f"{home}docs/{page_name}/"
    return [
        {"@context": "https://schema.org", "@type": "TechArticle", "headline": title, "description": description,
         "url": url, "inLanguage": "en", "about": {"@type": "SoftwareSourceCode", "name": "Aurore"},
         "isPartOf": {"@type": "WebSite", "name": "Aurore", "url": home}},
        {"@context": "https://schema.org", "@type": "BreadcrumbList", "itemListElement": [
            {"@type": "ListItem", "position": 1, "name": "Aurore", "item": home},
            {"@type": "ListItem", "position": 2, "name": t.plain("docs_title"), "item": f"{home}docs/getting-started/"},
            {"@type": "ListItem", "position": 3, "name": title, "item": url}]},
    ]


def markdown_doc(page_name, assets):
    """docs/<page>.md as published next to its page: its links absolute."""
    source = f"docs/{page_name}.md"
    pages = {p for p, _, _ in DOCS}

    def target(m):
        url = m.group(2)
        parts = urlsplit(url)
        if parts.scheme or url.startswith(("#", "mailto:")):
            return m.group(0)
        path = os.path.normpath(os.path.join("docs", parts.path)).replace(os.sep, "/")
        anchor = f"#{parts.fragment}" if parts.fragment else ""
        name = os.path.basename(path)
        if path.startswith("docs/") and name.endswith(".md") and name[:-3] in pages:
            url = f"{SITE_URL}docs/{name[:-3]}.md{anchor}"
        elif path == "README.md":
            url = f"{SITE_URL}{anchor}"
        else:
            url = repo_link(path, anchor)
        return f"{m.group(1)}{url}{m.group(3)}"

    return re.sub(r"(\]\()([^)\s]+)(\))", target, read(source))


def llms_txt(t, descriptions, full=None):
    """llms.txt (llmstxt.org): what Aurore is and where its documentation is."""
    lines = ["# Aurore", "", f"> {t.plain('meta_description')}", "", t.plain("hero_text"), "",
             f"- {t.plain('q_borealis_text')}",
             "- Built with: " + ", ".join(v if n == "Language" else f"{n} {v}" for n, v in stack_facts()["versions"]),
             f"- {t.plain('q_licence_text')}",
             f"- Source: {REPO_URL}", ""]
    for group in GROUPS:
        lines += [f"## {t.plain(f'docs_{group}')}", ""]
        lines += [f"- [{name}]({SITE_URL}docs/{p}.md): {descriptions[p]}" for p, g, name in DOCS if g == group]
        lines.append("")
    lines += ["## Optional", "", f"- [Changelog]({SITE_URL}changelog/)",
              f"- [{t.plain('vs_page_title')}]({SITE_URL}borealis/): {t.plain('vs_description')}",
              f"- [Contributing]({REPO_URL}/blob/main/CONTRIBUTING.md)"]
    if API_DIR:
        lines.append(f"- [API reference (Doxygen)]({SITE_URL}api/)")
    if DEMO_DIR:
        lines.append(f"- [The demo in a browser (Emscripten, WebGL 2)]({SITE_URL}demo/)")
    if not full:
        lines.append(f"- [The whole documentation in one file]({SITE_URL}llms-full.txt)")
        return "\n".join(lines) + "\n"
    return "\n".join(lines) + "\n\n" + "\n\n".join(full) + "\n"


def releases_atom():
    found = releases()
    entries = "".join(f"""  <entry>
    <title>Aurore {version}</title>
    <id>{REPO_URL}/releases/tag/v{version}</id>
    <link rel="alternate" type="text/html" href="{SITE_URL}changelog/#v{version}"/>
    <updated>{date}T00:00:00Z</updated>
    <content type="html">{html.escape(body)}</content>
  </entry>
""" for version, date, body in found)
    updated = found[0][1] if found else "2026-10-01"
    return f"""<?xml version="1.0" encoding="utf-8"?>
<feed xmlns="http://www.w3.org/2005/Atom">
  <title>Aurore releases</title>
  <subtitle>A Switch-like interface for your app, on every screen</subtitle>
  <id>{SITE_URL}releases.atom</id>
  <link rel="self" href="{SITE_URL}releases.atom"/>
  <link rel="alternate" type="text/html" href="{SITE_URL}changelog/"/>
  <updated>{updated}T00:00:00Z</updated>
  <author><name>JigSawFr</name><uri>{REPO_URL}</uri></author>
  <icon>{SITE_URL}assets/marks/aurore.svg</icon>
{entries}</feed>
"""


def sitemap():
    """sitemap.xml, each page dated by the last commit that touched its source (a shallow clone dates none)."""
    docs = {f"docs/{p}/": boreale.changed(ROOT, f"docs/{p}.md") for p, _, _ in DOCS}
    pages = boreale.changed(ROOT, "site", "tools/site/build_site.py")
    paths = ["", "borealis/", "stack/", *docs, "changelog/"]
    dates = {"": pages, "borealis/": pages, "stack/": pages, **docs, "changelog/": boreale.changed(ROOT, "CHANGELOG.md")}
    return AURORE.sitemap(paths, languages=translations(), lastmod=dates)


def redirect_page(to, canonical, lang):
    """A page that sends its visitor on (GitHub Pages has no redirects)."""
    return (f'<!doctype html>\n<html lang="{lang}">\n<meta charset="utf-8">\n<meta name="referrer" content="no-referrer">\n<meta name="robots" content="noindex">\n'
            f'<meta http-equiv="refresh" content="0; url={to}">\n<link rel="canonical" href="{canonical}">\n'
            f'<title>Aurore</title>\n<a href="{to}">{canonical}</a>\n')


def write(out, rel, text):
    path = os.path.join(out, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if rel.endswith(".html"):
        text = AURORE.links_out(text)
    elif rel.endswith((".md", ".txt")):
        text = AURORE.untagged(text)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


def main():
    global ROOT
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    out = sys.argv[1]
    ROOT = sys.argv[2] if len(sys.argv) > 2 else "."
    global VERSIONS
    VERSIONS = with_own_version(boreale.latest_versions())
    os.makedirs(out, exist_ok=True)
    assets = set()  # the README's screenshots a page of the documentation shows
    count = 0
    descriptions, full = {}, []
    for lang, folder, _, _ in LANGUAGES:
        t = Texts(lang)
        base = f"{folder}/" if folder else ""
        to_root = "../" if folder else ""
        write(out, f"{base}index.html",
              page(t, lang, to_root, "", "", home_body(t, lang, to_root), home=True,
                   structured=[{"@context": "https://schema.org", "@type": "WebSite", "name": "Aurore",
                                "url": f"{SITE_URL}{base}", "inLanguage": boreale.html_lang(lang)}, software(t, lang)]))
        index = []
        for name, _, short in DOCS:
            doc_root = to_root + "../../"
            title, description, content, body = doc_body(t, lang, doc_root, name, assets)
            index += search_entries(name, short, content)
            descriptions[name] = description
            write(out, f"{base}docs/{name}/index.html",
                  page(t, lang, doc_root, f"docs/{name}/", f"{title} · Aurore", body, description=description,
                       structured=doc_data(t, lang, name, title, description),
                       markdown_url=f"{SITE_URL}docs/{name}.md"))
            if lang == "en-US":
                text = markdown_doc(name, assets)
                write(out, f"docs/{name}.md", text)
                full.append(text)
            count += 1
        write(out, f"{base}docs/index.html",
              redirect_page("getting-started/", f"{SITE_URL}{base}docs/getting-started/", lang))
        write(out, f"{base}docs/search.json", json.dumps(index, ensure_ascii=False, separators=(",", ":")))
        write(out, f"{base}changelog/index.html",
              page(t, lang, to_root + "../", "changelog/", f"{t.plain('changelog_title')} · Aurore",
                   changelog_body(t, lang)))
        write(out, f"{base}borealis/index.html",
              page(t, lang, to_root + "../", "borealis/", f"{t.plain('vs_page_title')} · Aurore",
                   vs_body(t, lang, to_root + "../"), description=t.plain("vs_description")))
        write(out, f"{base}stack/index.html",
              page(t, lang, to_root + "../", "stack/", f"{t.plain('stack_eyebrow')} · Aurore", stack_body(t),
                   description=t.plain("stack_text")))
        count += 4
    t = Texts("en-US")
    write(out, "llms.txt", llms_txt(t, descriptions))
    write(out, "llms-full.txt", llms_txt(t, descriptions, full))
    write(out, "sitemap.xml", sitemap())
    write(out, "releases.atom", releases_atom())
    at_root = urlsplit(SITE_URL).path == "/"
    if at_root:
        write(out, "robots.txt", f"User-agent: *\nAllow: /\n\nSitemap: {SITE_URL}sitemap.xml\n")
    # The root's 404.html, the English one, served at any address: its links
    # start from the site's root, and boreale-site's lang.js sends to the
    # 404.html of the address' language, else of the one chosen, else of the
    # browser's.
    root_path = urlsplit(SITE_URL).path
    for lang, folder, _, _ in LANGUAGES:
        t = Texts(lang)
        base = f"{folder}/" if folder else ""
        block = (f'<h1>{t("not_found_title")}</h1><p class="lede">{t("not_found_text")}</p>'
                 f'<p class="actions"><a class="button primary" href="{root_path}{base}">{t("home")}</a> '
                 f'<a class="button" href="{root_path}{base}docs/getting-started/">{t("docs_title")}</a></p>')
        write(out, f"{base}404.html", page(t, lang, root_path, "", f"{t.plain('not_found_title')} · Aurore",
                                           ('  <div class="hero hero-inner lost">\n' + block + "\n  </div>", ""), indexed=False,
                                           lost="" if folder else root_path))
    write(out, "manifest.webmanifest", json.dumps({
        "name": "Aurore", "short_name": "Aurore", "start_url": "./", "scope": "./", "display": "browser",
        "background_color": "#0b1424", "theme_color": "#0b1424",
        "icons": [{"src": "assets/marks/aurore.svg", "sizes": "any", "type": "image/svg+xml"},
                  {"src": "assets/icon.png", "sizes": "256x256", "type": "image/png"}]}, indent=1) + "\n")
    # The site's own files, boreale-site's (fonts, marks, the tracker,
    # lang.js, boreale.css and .js), then the README's screenshots and
    # Aurore's icons.
    # assets/ made afresh: copy_assets() refuses a file already there.
    shutil.rmtree(os.path.join(out, "assets"), ignore_errors=True)
    shutil.copytree(os.path.join(ROOT, "site", "assets"), os.path.join(out, "assets"))
    boreale.copy_assets(Path(out))
    # The scene's screens open on the landscape: their outline (tools/site/place.py)
    write(out, "assets/place.css", place.css())
    shutil.copy(os.path.join(ROOT, ".github", "branding", "icon.png"), os.path.join(out, "assets", "icon.png"))
    for path in sorted(assets):
        os.makedirs(os.path.join(out, "assets", os.path.dirname(path)), exist_ok=True)
        shutil.copy(os.path.join(ROOT, ".github", "readme", os.path.basename(path)), os.path.join(out, "assets", path))
    if at_root:
        # What a domain's root is asked for: the kit's, the mark at 16, 32 and 48.
        shutil.copy(os.path.join(ROOT, ".github", "branding", "favicon.ico"), os.path.join(out, "favicon.ico"))
    if API_DIR:
        shutil.copytree(API_DIR, os.path.join(out, "api"), dirs_exist_ok=True)
    if DEMO_DIR:
        shutil.copytree(DEMO_DIR, os.path.join(out, "demo"), dirs_exist_ok=True)
        if not NOINDEX:
            demo_audience(os.path.join(out, "demo", "index.html"))
    open(os.path.join(out, ".nojekyll"), "w").close()
    print(f"site: {count} pages in {len(LANGUAGES)} languages, {len(assets)} images"
          f"{', the API reference' if API_DIR else ''}{', the demo' if DEMO_DIR else ''}, in {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
