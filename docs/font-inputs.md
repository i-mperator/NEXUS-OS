# Font atlas reference inputs

[tools/font.py](../tools/font.py) rasterizes selected glyphs as 4-bit coverage values. These digests identify the particular source files used for the reference reconstruction. Font and rasterizer upgrades can change the bytes.

| File | SHA-256 |
|---|---|
| `DejaVuSans.ttf` | `ae7b7855e115a5966d8b1b3f80f254ccc117ec86f9965e202ee2940453837280` |
| `DejaVuSans-Bold.ttf` | `5c1247acef7f2b8522a31742c76d6adcb5569bacc0be7ceaa4dc39dd252ce895` |
| `DejaVuSansMono.ttf` | `c805f9436dbc268644c1d9584f01a601a653e028e08fd74b9b949f6cf8304d88` |
| `os/assets/atlas.bin` | `f8294a768fe57c2ea3962b2988242b7752d33347f92732d9120dd8d10f5eaed2` |

Use the [regeneration procedure](development.md) and keep the [font notice](../os/assets/FONT-LICENSE.txt) with derived binaries.
