# Own-water recordings (test only)

The naval rules' fleet actions, recorded with the "Friendly torpedoes" switch on (campaign flag `ownWater`). The
computer fights both sides. Each file is named `own-water-<name>.json` so that sea_show_test's `own_water.txt` (which
holds them strictly) never names the shipped recordings of the same keys.

These are the 27 November 2026 files from `naval-battles/own-water-r2/field-1127/recordings/` (the field-1127
delivery), copied here unchanged. They were made with the naval rules at c1027cae3 (on 61c805c10), where the rules'
recorder and TC.seaStart write `field.ownWater: true` on every own-water battle. They are the same battles as the
25 November files byte for byte but that one field: each is 16 bytes longer, `,"ownWater":true` as the field's last key,
just before `"views"`; take it out and each is byte-equal to the 25 November file of its key (see "Changes" below).
Same seeds, same views, same `heldFor` and `clearFrom`, same end.

They are test recordings for the sea show's cloud tests (`Tools/sea_show/run.sh`). The torpedo words test
(`sea_words_test.cpp`) pins its lines to them. They do not replace `Content/Data/SeaBattles`, which belongs to the
rules' joins.

| File | md5 | Bytes | Seed | Views | What the views set |
|---|---|---|---|---|---|
| `own-water-light-ships.json` | `e940c178f3196273a4a79b8c887ee5b0` | 1580951 | 63591 | 289 | 35 piece-views with `heldFor` (in 23 views) and 40 with `clearFrom` (in 26 views), all on Force H (the attacker, the views' `me`); 11 of the 40 while routing (Destroyers 4, 426 to 442 s; Destroyers 5, 426 and 428 s) |
| `own-water-two-lines.json` | `af2fbe1da7bf4dcf16fab45e722f7d05` | 1840870 | 23996 | 305 | 5 piece-views with `heldFor`, all on the Battle Fleet's Destroyers 3 (the defender), 372 to 380 s |
| `own-water-two-lines-sailors.json` | `99b3bb1a2c0af829e90ed9f1d9f0ed81` | 1915554 | 71510 | 315 | the same 5, with the sailors' rescue in the after card |
| `own-water-samar.json` | `f191703d9b53589c08a8e198d37323ea` | 1619295 | 16077 | 220 | none. The scene still holds 5 tubes of Taffy 3's Destroyers 2 (the defender) from 215.1 to 235.5 s. The game now reads the switch on from the field (`field.ownWater` true; no view field), so played as the defender that hold shows its held words in the game itself, not only in the words test |
| `own-water-samar-sailors.json` | `2b417c44295d881be90304096c182ddb` | 1621843 | 16077 | 220 | the same, with the sailors' after card: the game reads the switch on from the field, so played as the defender the Destroyers 2 hold (215.1 to 235.5 s) shows its held words in the game itself, not only in the words test |

- Every file has `field.ownWater: true`, so the game reads the switch on from the field itself
  (`SeaFeed::FriendlyTorpedoes`). `own_water.txt` still names all five, as the second reading for any recording made
  before the field. The words test and sea_show_test each check that a recording in an `own-water-r2` folder is on by
  its field, whatever the list says.
- The `-sailors` files are the same actions recorded with the sailors' rules too: their `after` card carries
  `sailors`, `rescue` and `abandoned`.
- `light-ships`, `two-lines` and `samar` have the same keys as the shipped recordings in `Content/Data/SeaBattles`, but
  they are different fights. The shipped ones were recorded before the switch, so they have other seeds (except samar),
  other lengths, no torpedo fields and no `field.ownWater`.
- Every view's `me` is `att`. Neither side is human, so `ordered` never appears. The naval thread's
  `tests/own-water-orders-r2.test.ts` covers the player's order on the rules side. `sea_words_test.cpp` covers it in the
  scene with a view written by hand.
- The rules give the names with a count of one to ten in words and figures from 11: "four destroyers of Force H". The
  log keeps figures.
- `clearUntil` is the second the torpedo heads pass the ship where she lies, when the rules let her go. It is never later
  than the salvo's landing.

## Changes

27 November 2026 (the field-1127 delivery, the naval thread's README of 23:22Z): all five were replaced by the files
above. Each new file is the 25 November file with one contiguous insertion of the 16 bytes `,"ownWater":true`, inside
the `field` object as its last key, just before `},"views"`, and nothing else: checked byte for byte here, and each
parses as JSON with `field.ownWater` true. The 25 November files were light-ships `dd31a5163d350bf4d68471d6a880c593`,
two-lines `02dd7c93115c91177cb96db3e82bdcf7`, two-lines-sailors `f16738923cc6c286fd4004af2831265c`, samar
`fe43a293cbf589d8000d9d9ca32698e2` and samar-sailors `49c6608422760f6dc24c518b44432a35`. Before this the game read
samar and samar-sailors as off (no `field.ownWater` and no view field), and only the words test's own-water list
turned the switch on there.

25 November 2026: the naval thread delivered the five from `naval-battles/own-water-r2/recordings/`, copied here
unchanged. 17:47 to 17:52Z the same day: `light-ships`, `two-lines` and `two-lines-sailors` were replaced after two
rules changes; `samar` and `samar-sailors` did not change. Their seeds and view counts are unchanged. Compared with the
first delivery (light-ships `ea539b93ba9b436a4179d8420528fe17`, two-lines `e1f5c25b293f65fc0abe650bd0dae14b`,
two-lines-sailors `319f427c9ddf912537e53d436cd1ca0f`), only these fields differ, checked field by field:

- **`clearUntil`** (light-ships, all 40 piece-views): it was the salvo's landing, 464.1 s. The ship took up her orders
  20 to 56 s before the count reached 0: Destroyers 3's field ended at 408 s when the line still read 57 seconds,
  Destroyers 5's at 430 s (35 seconds) and Destroyers 4's at 444 s (21 seconds). It is now the second the heads pass her,
  and each turn clear ends within one view (2 s) of its count's 0: Destroyers 3 at 406.1 s, Destroyers 5 at 430.8 s and
  Destroyers 4 at 443.2 s.
- **`heldForName` and `clearFromName`** (light-ships 35 and 40 piece-views, two-lines and two-lines-sailors 5 each):
  "4 destroyers of Force H" is now "four destroyers of Force H", "2 destroyers" is now "two destroyers", and two-lines'
  "4 destroyers of the Battle Fleet" is now "four destroyers of the Battle Fleet".

At the same time the UI director worded a turn clear while routing, which the scene does by itself from the piece's own
state: "Breaking off, and turning clear of torpedoes fired by four destroyers of Force H.", with no count and no orders
to take up again. The tag stays "Turning clear of torpedoes". `sea_words_test.cpp` pins these lines.
