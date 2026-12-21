# Windows

What the Windows build embeds in the executable: the icon (`aurore.ico`, written
by `tools/render_icons.mjs`), the application manifest (`resource.manifest`) and
the version resource (`resource.rc.in`, which the root `CMakeLists.txt` fills in
and compiles). The platform's code is the desktop one, in
`library/lib/platforms/desktop/`; how to build is in
[docs/platforms.md](../../docs/platforms.md).
