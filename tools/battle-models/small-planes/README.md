# The eight aircraft of the smaller countries

Built on 24 December 2026 in place of the plain `Fighter` and `Bomber` (Brian: "What are these? They look old compared to
our new onee"): the PZL P.24 (Greece), the Gloster Gladiator, the Fokker D.XXI, the Morane M.S.406, the Polikarpov I-16,
the Curtiss Hawk 75, the Macchi C.200 and the Bristol Blenheim IV.

These files belong to the aircraft modeller's workshop, which stands on the branch `claude/project-thread-cbpguf`
(`tools/battle-models/`), not to the older `planes.py` beside this folder. To build one again: take that branch's
`tools/battle-models/`, lay these files over it (`planes.py`, `fitout.py`, `damage.py`, `codes.py` and `tallies.py` are that
branch's with both halves of this work joined; the others are new), and run its `export.py NAME`. Then, in
`unreal/TheaterCommand/Tools/`, `planes_fine.py` and `plane_shade.py`, and `tools/plane-skins/skin.py NAME` for the paint.

The two halves were built and drawn apart (four aircraft each); the joined five files compile, but no aircraft has been
built again from them joined.
