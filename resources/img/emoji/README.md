# Emoji icons

Cadran draws an emoji from here where the console's font has none: those of a
Markdown text (`markdown_view`: a pull request, the release notes of an app),
wherever they are in it, and the language picker's flags (`ui::pick_language`).

There is one picture for each emoji that has a shortcode on GitHub (`:rocket:`;
the table is `library/include/aurore/cadran/util/emoji_codes.hpp`): 1870, 1.3 MB.
A file is named after the emoji's code points in lowercase hex joined by a dash,
without the U+FE0F variation selector nor the skin tone: `1f680.png` for 🚀,
`26a0.png` for ⚠️, `1f1eb-1f1f7.png` for 🇫🇷, `1f468-200d-1f4bb.png` for 👨‍💻
(`emoji::icon_at()` gives the name). Joined emoji that are not here show the
first of them; any other emoji shows nothing, and leaves no gap.

`tools/gen/make_emoji.py` makes the table and the pictures, from gemoji 4.1.0 and
Twemoji; to add an emoji that has no shortcode, name it:

    python3 tools/gen/make_emoji.py <hex>

Graphics: [Twemoji](https://github.com/jdecked/twemoji) 17.0.3, © Twitter, Inc
and other contributors, licensed under
[CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/). Changed: the signs
Twemoji draws all in black (✔️ ✖️ ➕ ➖ 🔝 ©️…, `SIGNS` in the script) are in
its grey, to be seen on a dark theme, and every picture has fewer colours
(`QUALITY`), a difference that does not show and a fifth less weight.
