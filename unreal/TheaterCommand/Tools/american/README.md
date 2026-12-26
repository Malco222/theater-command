# American spelling

Every text a player reads is in American spelling: harbor, defense, motorized, armor, truck, radio, gray, toward. The
names of British and Commonwealth units, ships and offices keep their own ("1st Armoured Brigade", "Sudan Defence
Force", "HMS Honour"). One table of words, `words.mjs`, does it in two ways:

- **The rules** (`src`, `data`, `Rules/*.ts`) stay as they are written. The words are changed while a bundle is made:
  `Tools/build_rules.sh` and `Tools/build_land_rules.sh` hand every source to `plugin.mjs` on its way in.
- **The C++, the game's own data files and the picture steps** are changed in place, by `apply`.

So write as you like in the rules, and run `apply` after writing C++.

## After a merge

    cd unreal/TheaterCommand
    node Tools/american/american.mjs apply     # respells what the merge brought; a second run finds nothing to change
    Tools/build_rules.sh
    Tools/build_land_rules.sh
    node Tools/american/american.mjs check     # ends with 1 and a list if a player would still read something British

Two lines clash in a merge because one side is respelt? Take the other side's line whole, then run `apply`. The bundles
are never merged: build them again.

`apply --dry` lists what it would change. `check --keys` also lists the single words it took for keys and left.

## To undo it

- For a look at the old words in the rules: `TC_SPELLING=british Tools/build_rules.sh` (and `build_land_rules.sh`). The
  bundle is then, byte for byte, what it was before this tool.
- For good: `git revert` the commits "American spelling: ..." (the newest first), then build both bundles again. Wars
  saved meanwhile load and play; the names and the news already in them stay American, and a unit the rules look up by
  such a name is no longer found (the air fleet "Moscow Air Defense" stays at the strength it has).

## What is changed and what is a key

A string is a text when it has a space in it, or is one word with a capital ("Harbour", "HONOURS"). One word in small
letters ('harbour'), or words joined by ':' '_' '-' ('harbour:12', 'lorries:first'), is a key and stays. So do names of
fields, words in braces or before '=' or ':' inside a text, comments, the log's lines, and the fields of a data file
that begin with '_'. A word chosen straight into a sentence is a text: `` `lies in ${port ? 'harbour' : 'dock'}` ``.

What cannot be told by its shape stands in `words.mjs`, each row with its reason:

- `SHOWN`: a single small word that is read after all ("harbour" in a list of what a town pays).
- `KEYS`: a word with a capital that is a key after all ("Colour", the name of a painted sheet).
- `LOGGED`: C++ files whose sentences go to the log alone.
- `RULES_BESIDES`: where a unit's name depends on its country, or a data file needs a row more.
- `DATA`: the files under Content/Data the player reads, and which fields of them.
- `KEEP_BRITISH`, `THEIR_UNITS`: the names that keep their spelling. In the data files the country is known (the field
  or the row it stands under), and "Armoured", "Motorised" and "Defence" stay in the names of units of Britain, Canada,
  Australia, New Zealand, South Africa, India and Ireland. In a sentence only the names listed stay.
- `SPELL_STEMS`, `SPELL_PHRASES`: the words themselves. `ALIKE`: words that only look British ("four", "advertise").

A new British word: `check` names it if it looks British and is in no list. Put it in `SPELL_STEMS`, or in `ALIKE`.

A regular expression in the rules that looks for a British word finds both spellings in the bundle: `/harbour$/`
becomes `/(?:harbour|harbor)$/`.

## Wars saved before

Names are looked up from a saved war in the rules' tables (which division joined which corps), so the campaign's
bundle respells the texts of a saved war as it is loaded (`old-saves.mjs`, put behind `TC.load` by `plugin.mjs`).
Numbers, keys and orders are not touched. What `TC.save` writes now ends with `"american":1`, and such a war is read
as it is. (The rules pass over the field, with this tool or without it.)

## Traps

- A corps' nickname is drawn by the letters of its name, so a few corps earn another one than in the British bundle.
- Two tables that look a name up in each other must say it alike: `check` compares every name of the data files.
- A step file (`*.steps.txt`) presses a button by its words: `apply` respells those too. A press written in a script or
  a flight list of another kind is not seen.
- Tests read the rules' sources, so they see the British words; a test that reads the C++ sees the American ones.
- A save compared with one of the browser's or of an older bundle differs in its texts, in the mark at its end, and in
  the flags `dk:said:<desk>`, which add up the letters of a sentence. So does the `stamp` of `TC.digest`.
- `words.mjs` and `speller.mjs` are carried in the campaign's bundle for the saved wars. Keep their outer names unusual
  (a plain `words` would make esbuild rename that word all over the bundle), and keep `ALIKE` a plain string.
