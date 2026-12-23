# Local patches to Yoga

Upstream: [facebook/yoga](https://github.com/facebook/yoga), tag `v3.2.2`
(commit `8e31207cf`). Vendored: `yoga/` (the sources), `cmake/`, `LICENSE`
and `README.md` of this folder.

## Local patches

Two. `diff -r` against the tag shows only these two files.

In `yoga/algorithm/CalculateLayout.cpp` (2026-12-24, marked `Aurore:`):
`justifyMainAxis` adds up a container measured without its flex step
(`canSkipFlex`) from its children's flex basis, whatever their minimum and
maximum. A child of a set height with a larger minimum (a row grown with the
text) was laid out at its minimum in a container measured for its height, so
it went past its end. The basis is now kept within the two, as
`calculateFlexLine` does. Covered by `tests/unit/text_scale_tests.cpp`. Drop
the patch if upstream does the same.

In `yoga/event/event.cpp` (2026-12-20): the anonymous-namespace list
entry `Node` is renamed `SubscriberNode`. It sits in `facebook::yoga` beside
`yoga::Node`, and CodeQL (no build, so no anonymous-namespace separation)
reported `resolveRef`'s `static_cast<Node*>` as a type confusion between the
two (code scanning alert 33). Behaviour is the same. Drop the patch if
upstream renames it.

Not copied from upstream: `cmake/yoga-config.cmake.in`, and everything
outside the sources (JavaScript and Java bindings, tests, `gentest`,
fixtures).

## History

- `257ed50` (2026-12-03): 3.2.1 to 3.2.2, a clean copy of the tag.
- `d41632a` (2026-10-26): move to 3.2.1, with the Yoga 2 layout errata
  dropped (see `plans/aurore/borealis-comparison.md`). Not a patch to
  `yoga/`: the tree no longer differs from upstream.
- `5474dbf` (2023-12-01): first import, in the commit "Add set logger
  output".

## Updating

Copy `yoga/` from the new tag, then run `diff -r` against it. Any
difference is a local patch: list it here, with the reason and the upstream
PR when there is one. `upstream.yml` tells when a newer tag exists.
