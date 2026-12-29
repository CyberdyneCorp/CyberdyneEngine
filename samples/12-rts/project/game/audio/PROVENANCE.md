# The strategy game's sounds — licence and provenance

`tools/content/make_rts_sounds.py` made every clip here: pieces of recordings that their authors published under
**CC0 1.0** ([the dedication](https://creativecommons.org/publicdomain/zero/1.0/)), and music that it plays itself. CC0
asks for no credit. It is given here all the same.

The recordings were taken from OpenGameArt on 2026-12-29, after the licence on each page was read: it was CC0, and no
other. The files are not kept in the repository. `originals.json` has the page, the author, the address and the sha256 of
each, and the script refuses one that is another.

One page contradicts itself in its comments. That of the grunts gives CC0 as its only licence, and its author writes there
"You have my blessing to do whatever you want with this sound file". On 2023-02-28 another user, asked whether it was CC0
or GPL, answered that it was GPL. The author replied the same day that they "really do not mind what you do with the sound
clip". It is used by the licence that the page states and by the author's own words.

| recording | author | what was made of it | sha256 |
|---|---|---|---|
| [20-sword-sound-effects-attacks-and-clashes](https://opengameart.org/content/20-sword-sound-effects-attacks-and-clashes) | StarNinjas | `sword-1` to `-4`: its clashes 1, 2, 5 and 8 | `f363c80ea1627548d336370750651b0d2d092978148ecfb3642717c2efb54b6b` |
| [swishes-sound-pack](https://opengameart.org/content/swishes-sound-pack) | artisticdude | `bow-1`, `-2`: its swishes 11 and 13 | `7980215241b739a787dcf26f660ce510bb237900968789395a86911619795693` |
| [100-cc0-metal-and-wood-sfx](https://opengameart.org/content/100-cc0-metal-and-wood-sfx) | rubberduck | `arrow-1`, `-2`, `chop-2`, `hammer-1` to `-3`, `raze`, `order` | `be6eba63b03409ac0c77787a956b1503a7c186403d04aef9725c52644a4b7878` |
| [grunts-male-death-and-pain](https://opengameart.org/content/grunts-male-death-and-pain) | thebardofblasphemy | `fall-1` to `-4`: four cries of a longer take | `3f00fba827f20ff9ccea1bc07d2c21ab8d3a36e81b48a6005cf8459f02779586` |
| [mining-sample](https://opengameart.org/content/mining-sample) | jordan4ibanez | `dig-1` to `-3`: three strokes | `20902ac5912292e82799a95cd667296b7f0f163c8ca7d64107ab2f97c4cce10f` |
| [tree-chop-fall-thud](https://opengameart.org/content/tree-chop-fall-thud) | kheetor | `chop-1`: its first stroke | `21842dd004b46315a5d52be80997773421d8b1d3a0d473ddbcad388efd93b33a` |
| [their-coming-generic-horn-sound](https://opengameart.org/content/their-coming-generic-horn-sound) | StumpyStrust | `alarm`: its first two seconds | `4f2e3500b4f06470727012e36709931d3edfc186d78999cee59674a521d06538` |
| [85-short-music-jingles](https://opengameart.org/content/85-short-music-jingles) | Kenney | `finished`, `trained`: its pizzicato 10 and 4 | `be324b6cf26e35c95c2a344569a2470512819d0246cc81328bef3499de3682e5` |
| [51-ui-sound-effects-buttons-switches-and-clicks](https://opengameart.org/content/51-ui-sound-effects-buttons-switches-and-clicks) | Kenney | `click`: its click 1 | `66026b9e39859b85964dbb3ee7a2d1fc46a6a406bb3e97c8b0defee0e25fb369` |

`victory`, `defeat` and `theme` have the repository's own licence ([`LICENSE`](../../../../../LICENSE)). The theme is
that of [`content/audio/music`](../../../../../content/audio/PROVENANCE.md), in mono and not compressed, as a cue plays
nothing else. The two short ones are a few horns made of sines, on its chords.

```sh
python3 tools/content/make_rts_sounds.py --originals DIR --fetch
python3 tools/content/make_rts_sounds.py --originals DIR --check
```

needs ffmpeg and numpy. `--check` compares what it makes with what is here, and allows the last few steps of 16 bits by
which two decoders differ. Every clip is 16-bit mono at 48 kHz.

| file | bytes | sha256 |
|---|---:|---|
| `clips/alarm.wav` | 211,244 | `be996c67217f7b7aee0c2c63035feb3589131336b660a0bd39cec91ee2385f12` |
| `clips/arrow-1.wav` | 23,084 | `0cca8084a6a9767849bd6476d696c10f0561bb7ab4b76bcaafe6be55db812f5d` |
| `clips/arrow-2.wav` | 23,084 | `e28cddef5bffeb33530b1279094ad9aa57faa483775481253f04bd3261665e8f` |
| `clips/bow-1.wav` | 9,644 | `059a6ced394cc0a8993dce9cc54e1defe0818b082665cab94778838a06003f84` |
| `clips/bow-2.wav` | 6,764 | `a994cf1bfa541118f8d383968fc42a9e35f30c5e1a710650c976339cfeac2d9b` |
| `clips/chop-1.wav` | 26,924 | `dc1e2707f784dce83b5beaee4bea3b1159705b975ddf3de544791474be5d9582` |
| `clips/chop-2.wav` | 28,844 | `eb1cb033665051b7bb464d6968fe1b9b946c93364852b39c74748c17f81e0777` |
| `clips/click.wav` | 7,724 | `dc418ff071d1d2abe1c3f9e59adf034e475a57264387a3e2b79bda772357b5b2` |
| `clips/defeat.wav` | 312,044 | `66292c02bf269572e4679954c292bbbadbc9150ce6b4a3aba79800e22adeb026` |
| `clips/dig-1.wav` | 43,244 | `7226575665e0b8580fdeabd208536d480c952368929e76e23eb5554aaffd13c8` |
| `clips/dig-2.wav` | 43,244 | `22f7ee8dbe6364719eaa0d5939f74606e4d9231b515465b0a7268fa126f5884d` |
| `clips/dig-3.wav` | 43,244 | `3c6898801db49c4829c6bc53d0e3a0472d06ff4517848d4b41f7d167a330ab60` |
| `clips/fall-1.wav` | 40,364 | `1c9b31d1c7a156c73189faad673337758b2dbf54f8e5531f6c97ed097278754f` |
| `clips/fall-2.wav` | 63,404 | `eb993dbc1285e55a411c64a0ded509f5995778091c4249d040c7fd077b3f34fb` |
| `clips/fall-3.wav` | 42,284 | `7214829df3665910da91c077df8a8d6ddff0f551e4a8174d7d89a38f069c2efc` |
| `clips/fall-4.wav` | 59,564 | `6ec5d330ca2383e8c51f973a09dcfbdb4f0914abb81559cd14b3ba94479359a7` |
| `clips/finished.wav` | 75,884 | `9d783f8c81702dd415f4ac08ca14b8d023311570e546ed841fbc06b25916f326` |
| `clips/hammer-1.wav` | 21,164 | `2f98d22209906248084b1af21916125cb29d5b83b57ca8c42628a6f1a8f2dd6a` |
| `clips/hammer-2.wav` | 21,164 | `0cfce67f90d4755cc069077a56916e70ba5886cd0927692436e32c0db4361063` |
| `clips/hammer-3.wav` | 21,164 | `b954744b9c216d2d2923675cdd524ec6fc91d30f11689d363027ea656b24e3b2` |
| `clips/order.wav` | 13,484 | `1b94423b56a755fc7a7946538932e30e35d8b40b1b345e316ba47b1ebc1ffad1` |
| `clips/raze.wav` | 124,844 | `79350aa5f3eb8e55f9e172adb04b4a0d97659db8bf9457fff41e1c1c4a0969af` |
| `clips/sword-1.wav` | 43,244 | `76572f2a5a490be3ac53b8af38cb506bbf14f18d9ea37bb5bb69813608b017c9` |
| `clips/sword-2.wav` | 43,244 | `4d0cdf9976205b9f4d7825799b1b7313d599ad2f1ce3fb682258135f60da79dd` |
| `clips/sword-3.wav` | 43,244 | `f558b8cc877015cfb5afa6048ec03ff67e46bd481495eccfc06856ee05e8b02c` |
| `clips/sword-4.wav` | 43,244 | `28badff91cb3d9f04c2d2536eb9424210fbb05d7013c4fde24cb6c4e1bdb1a7f` |
| `clips/theme.wav` | 3,072,044 | `62aac1ff310c6fd0c261d140f988cab27e1dd4c56de06d22fd5f2559666ab4d1` |
| `clips/trained.wav` | 52,844 | `34a5fe215c607d808b20b270252133afa56d32c9d4890c3c3aac3c5b8865d0eb` |
| `clips/victory.wav` | 288,044 | `8ad9ea877e2b34e58a6913c249557973403005f1c38134959b81e8da88125288` |
