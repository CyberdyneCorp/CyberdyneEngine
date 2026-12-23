# `content/vegetation/` — licence and provenance

## Licence

**CC0 1.0 Universal** (public domain dedication). Everything here is derived from four models
published by [Poly Haven](https://polyhaven.com), whose [licence](https://polyhaven.com/license) puts
every asset under CC0: commercial use is allowed and no attribution is required. It is recorded here
because the repository records everything it ships that others made.

| here | original |
|---|---|
| `fir.plant`, `fir_*.png` | [`fir_sapling_medium`](https://polyhaven.com/a/fir_sapling_medium) |
| `broadleaf.plant`, `broadleaf_*.png` | [`tree_small_02`](https://polyhaven.com/a/tree_small_02) |
| `shrub.plant`, `shrub_*.png` | [`searsia_burchellii`](https://polyhaven.com/a/searsia_burchellii) |
| `fern.plant`, `fern_*.png` | [`fern_02`](https://polyhaven.com/a/fern_02) |

## How they were made

`tools/content/make_plants.py` reads the 1K glTF originals, reduces them and writes every file here
but this one, the README and `originals.json`. The originals, about 300 MB, are not in the
repository. `originals.json` pins each by SHA-256, and the script refuses one that differs.

```
python3 tools/content/make_plants.py --originals <empty directory> --fetch          # rewrite
python3 tools/content/make_plants.py --originals <that directory> --check           # compare
```
