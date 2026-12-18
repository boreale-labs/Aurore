# Local patches to libretro-common

Upstream: [libretro/libretro-common](https://github.com/libretro/libretro-common),
which has no tags or releases. Vendored here: 3 `.c` files and `.gitignore`
in this folder, and 14 headers in
`library/include/aurore/extern/libretro-common/`.

## Origin

Aurore's history does not record which upstream commit each file was copied
from. The import (`5474dbf`) and the later changes are all in Aurore's own
commits. The table gives the upstream commit whose file differs least from
the current file (line count of `diff`, checked on 2026-12-16 against the
full upstream history). This is the nearest version, not a verified origin.

| File | Differing lines | Nearest upstream commit |
|---|---|---|
| `features/features_cpu.c` | 73 | `5cb6e21` (2024-07-01) |
| `encodings/encoding_utf.c` | 8 | `d119d58` (2022-08-01) |
| `compat/compat_strl.c` | 2 | `f192b7b` (2020-01-31) |

## Local changes in Aurore

Commits that changed these files since the import, oldest first:

- `5474dbf` (2023-12-01): import, in the commit "Add set logger output".
- `2922f4a` (2024-06-27): "Update libretro-common to 1.19.1", which rewrote
  `encoding_utf.c` and `features_cpu.c` (about 300 lines each).
- `126623b` (2024-06-27): "Fix Android build error" (`features_cpu.c`).
- `9b68e5d` (2024-06-30): "Fix PS4 time error" (`features_cpu.c`).
- `aa247ad` (2026-11-30): switch tick rate (#187), in `features_cpu.c`.
- `7e5bdd8` (2026-10-28): headers moved to `library/include/aurore/`.

The current files differ from the nearest upstream commit in the ways shown
by `diff`. Itemising each difference, and marking which are deliberate, is
still to do.

## Headers

Of the 14 headers in `library/include/aurore/extern/libretro-common/`, 3
match upstream `HEAD` (`boolean.h`, `retro_assert.h`, `retro_inline.h`) and
11 differ. Their origin was not checked.

## Updating

Upstream has no version to follow. Before changing a file, compare it with
the nearest commit above and record each change here.
