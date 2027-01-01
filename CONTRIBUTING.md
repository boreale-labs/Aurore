# Contributing to Aurore

Thanks for helping. Aurore is a fork of [borealis](https://github.com/xfangfang/borealis) (its `wiliwili` branch) used by
[PlayGuard](https://github.com/boreale-labs/playguard) and [Pulka](https://github.com/boreale-labs/pulka): a change here
reaches both apps, so it comes with its tests and keeps the public API working (add, deprecate, then remove).

## Build and test

```sh
git clone --recursive https://github.com/boreale-labs/aurore.git && cd aurore
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DAURORE_PLATFORM=DESKTOP -DAURORE_WINDOW=GLFW \
      -DAURORE_LIBROMFS=ON -DAURORE_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

With CMake 3.25 or later, `cmake --workflow --preset tests` does the same in `build/tests`. The build configurations
other jobs do not cover (install and `find_package`, `AURORE_FETCH_DEPS`, FreeType and FriBidi, the unity build, the
template) are in `tools/ci/ci_variant.sh`, which the `linux (variants)` job runs.

On Linux the tests draw with Mesa's software renderer and need no display (`libegl1 libegl-mesa0 libgl1-mesa-dri`).
A compiler cache speeds rebuilds up: add `-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache`.
The demo is `./build/aurore_demo`; [`docs/testing.md`](docs/testing.md) explains the harness, the references and the
bench.

- **Screenshots**: a test that draws compares with `tests/references/`. When a change alters a screen on purpose, run
  the test with `AURORE_TEST_UPDATE=1`, look at the new pictures, and commit them with the change. In CI a missing
  reference fails.
- **Bench**: `ctest` checks the main loop's counts against `tests/bench_baseline.json`. A change that costs more on
  purpose updates it with `aurore_bench --write-baseline tests/bench_baseline.json` and says why.
- **Format**: `clang-format-18 -i <files>` on what you touch (`.clang-format`); CI checks every file outside `extern/`.
  Reformatting commits are listed in `.git-blame-ignore-revs` (`git config blame.ignoreRevsFile .git-blame-ignore-revs`).
- **Other platforms** (Switch, PS Vita, PS4, New 3DS, Android, iOS, Windows, macOS, a browser) are built by CI: a pull request builds the main combinations of each family, one on macOS and one on iOS (and all of a platform's builds when it touches that platform's folder), a push to `main` builds more, and the whole matrix runs every night. Add the `ci-full` label to a pull request to run all of it before merging; a change to the workflows or to a CMake file does so by itself. The matrices are in `.github/ci-matrices.json` (`pr`: on pull requests, `main`: on pushes to `main` too); the jobs are in one file per family, called by `.github/workflows/ci.yml` (`ci-checks.yml`, `ci-consoles.yml`, `ci-desktop.yml`, `ci-mobile.yml`, `ci-web.yml`), and those that are not required in `ci-optional.yml`. The one required check is `ci-ok`; its summary shows the whole run, failures first. Compiler caches are written by pushes to `main` and by the nightly run, never by pull requests: GitHub keeps 10 GB per repository, and a pull request's copy served no other. The macOS and iOS jobs are not required: GitHub's macOS runners sometimes leave them without a machine until they are cancelled, so their failure does not fail the run; a failure that comes from the change is still fixed. Since 2026-12-21 they are suspended: they run only when the repository or organisation variable `MACOS_CI` is `on`, and `ci-ok` no longer waits for them; set the variable back to run them again.

## File formats

What crosses a version boundary carries an integer `schema`: a reader takes a file of a newer `schema` as far as it
knows it (or as absent), never as an error, and a missing `schema` counts as 1. Adding a key keeps the schema; a key
that changes meaning bumps it.

| Format | `schema` | Read by |
| --- | --- | --- |
| `*.theme` (and what it includes or inherits) | 1, `THEME_SCHEMA` in `library/lib/core/theme.cpp` | `Theme::load`, `loadFile`, `inspect`, `listThemes` ([docs/themes.md](docs/themes.md#the-format)) |
| Profile files (`[profile]`, `[components]`, `[behavior]`, `[providers]`) | 1, `PROFILE_SCHEMA` in `library/include/aurore/core/profile.hpp` | `parseProfile`, `ProfileRegistry::addText` ([docs/profiles.md](docs/profiles.md)) |
| `https://boreale.dev/versions.json` (Boréale's) | 1, `VERSIONS_SCHEMA` in boreale-site (`library/boreale-site`) | `latest_versions()` of boreale-site, called by `tools/site/build_site.py`, for the menu of Boréale's sites |

## Pull requests

- One change per pull request, from a branch named `type/subject` (`fix/rail-focus`, `feat/theme-particles`).
- The title is a [Conventional Commit](https://www.conventionalcommits.org/) with a scope (`fix(theme): …`,
  `feat(cadran): …`): it is checked, it becomes the squash commit, and release-please writes `CHANGELOG.md` from it.
  A breaking change says so (`feat(view)!: …` and a `BREAKING CHANGE:` paragraph).
- New behaviour comes with a test; a fix with a test that fails without it; a visible change with the docs
  (`docs/`, `README.md`).
- Merges: **squash** for a change of ours; **merge** for picks from upstream or other forks, which keep their author
  and their `cherry picked from` line. No rebase of a shared branch.
- A fix that is not specific to Aurore is worth sending [upstream](https://github.com/xfangfang/borealis) too.

## Licences

borealis' code is Apache 2.0, Cadran (`library/lib/cadran`, `library/include/aurore/cadran`) is GPLv3: a new file
takes the licence of the part it belongs to. It starts with two SPDX tags, as its neighbours do:

```cpp
// SPDX-FileCopyrightText: 2026 Your Name
// SPDX-License-Identifier: Apache-2.0
```

(`GPL-3.0-or-later` in Cadran; `#` in a script or a CMake file). A file that cannot hold a comment (an image, a font,
JSON) is covered by [`REUSE.toml`](REUSE.toml), as is third-party code, which goes in `extern/` with its licence, in
[`NOTICE`](NOTICE) and in `resources/THIRD_PARTY_NOTICES.md`; [`library/lib/extern/README.md`](library/lib/extern/README.md)
lists the components, their origin and how to add or update one. CI runs [`reuse lint`](https://reuse.software)
(`pip install reuse`, then `reuse lint`): a file whose licence cannot be told fails it.

## Security

Do not open a public issue for a vulnerability: see [`SECURITY.md`](SECURITY.md).
