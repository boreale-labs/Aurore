# LG webOS TV

The packaging of the webOS build (`-DAURORE_PLATFORM=WEBOS`): the `appinfo.json`
template and the two icons (`icon.png`, `largeIcon.png`, written by
`tools/gen/render_icons.mjs`). The root `CMakeLists.txt` assembles them with the
program in `build/webos/<app id>/` and packs an `.ipk` when `ares-package` is
installed. How to build is in [docs/platforms.md](../../docs/platforms.md).
