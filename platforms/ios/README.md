# iOS and tvOS

The packaging of the iOS and tvOS builds (`-DAURORE_PLATFORM=IOS` or `TVOS`): the
`Info.plist` template (`iOSBundleInfo.plist.in`), the launch storyboards
(`iphoneos/`, `tvos/`) and the asset catalog with the app icon
(`Images.xcassets`, written by `tools/gen/render_icons.mjs`). The demo's `ios_bundle()`
call in the root `CMakeLists.txt` gives them to the app. The platform's code is
in `platforms/common/sdl/` and `platforms/common/desktop/`, and how to build is in
[docs/platforms.md](../../docs/platforms.md).
