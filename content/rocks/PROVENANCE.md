# `content/rocks/` — licence and provenance

## Licence

**CC0 1.0 Universal** (public domain dedication). Everything here is derived from five models
published by [Poly Haven](https://polyhaven.com), whose [licence](https://polyhaven.com/license) puts
every asset under CC0: commercial use is allowed and no attribution is required. Each asset's own
page says so too. It is recorded here because the repository records everything it ships that others
made.

| rock | original |
|---|---|
| `crag` | [`namaqualand_boulder_04`](https://polyhaven.com/a/namaqualand_boulder_04) |
| `block` | [`namaqualand_boulder_03`](https://polyhaven.com/a/namaqualand_boulder_03) |
| `ledge` | [`namaqualand_boulder_02`](https://polyhaven.com/a/namaqualand_boulder_02) |
| `slab` | [`namaqualand_boulder_05`](https://polyhaven.com/a/namaqualand_boulder_05) |
| `round` | [`namaqualand_boulder_06`](https://polyhaven.com/a/namaqualand_boulder_06) |

## How they were made

`tools/content/make_rocks.py` reads the 1K glTF originals and writes every file here but this one,
the README and `originals.json`. The originals, about 26 MB, are not in the repository.
`originals.json` pins each by SHA-256, and the script refuses one that differs.

```
python3 tools/content/make_rocks.py --originals <empty directory> --fetch          # rewrite
python3 tools/content/make_rocks.py --originals <that directory> --check           # compare
```
