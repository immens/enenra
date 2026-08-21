# doctest host-test dependency

This directory vendors the minimum files needed to run host tests offline.
It is not part of the ESP-IDF target source graph.

- Upstream: <https://github.com/doctest/doctest>
- Version: `v2.5.3`
- License: MIT (`LICENSE.txt`)
- Release archive SHA-256:
  `174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331`
- `include/doctest/doctest.h` SHA-256:
  `cfd518a3ef90f67e1f3ba514df23fb3627437de1a2feeba78cf5062a40021421`
- `LICENSE.txt` SHA-256:
  `0fe0b331fa1513dcce8604ff1fa925f32d1cea17d8aeb1c2471fad40d291adc5`

To update the dependency, download the official release archive, verify and record its SHA-256, replace
only `doctest/doctest.h` and `LICENSE.txt`, then run `./tools/check.sh full`. Do not replace this pinned
copy with configure-time downloads or an unpinned package-manager dependency.
