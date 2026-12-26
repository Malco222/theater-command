# Winter woods, Rome and Athens: what to look at on the Mac (no row of its own)

Three mends of the campaign map's new land and towns (rows `truewoods` and `truetowns`), after the Mac's own pictures of the night of 24 to 25 December 2026. Code only: no content step, no new picture, no material changed.

**The leafless trees were white all over.** Snow lay on every tree alike, as much as on the open ground. On a fir that is a snowy fir; on a bare tree, which is thin twigs, it made a white blob with ragged edges, and a wood of them
looked like scraps of paper round Moscow and along the Baltic. Now each tree carries its own share (`Carries` in Campaign/MapWoods.h): a leafless one up to a quarter of what lies on the ground, on darker, wet twigs; a fir from an
eighth to two thirds. The ground between them keeps its snow. The land battles' winter trees follow the same look.
The old look beside it: `-TheaterTrueLandLook=SnowEven:1`. Back to it for good: `SnowEven = 1.0f` in CampaignTrueLand.h.

**Rome's arena was a plain drum** that read as a wooden lid. It is now a ring of arches with its outer wall broken down on the near side, tiers of seats and the bare cellars at the bottom, and the domed temple has its porch and the open
eye in its dome. **Athens** had the same arena; it has its own rock now, with the roofless marble temple on it (a tenth kind of landmark, `case 9` in CampaignMiniatures.cpp). Without `truetowns` both towns are what they always were,
point for point.

**A wood is drawn from the eye's side.** The trees of a square were laid from north to south, so with the eye looking north the farthest were painted first and the near ones over them. Laid the other way about, the hidden ones are
refused by their depth. The picture is the same. Counted off the Mac over the woods south of Moscow: a quarter fewer dots of leaves worked out (1.29 screens' worth down to 0.99 at working height, 1.08 to 0.81 near). What that is in frames
is not known: it helps only as far as the leaves are what holds the picture up there. `-TheaterTrueLandLook=NearFirst:0` draws them the old way.

## On the Mac

1. The look: one launch with `wintermend.steps.txt` and `-TheaterSeason=5`, about 2 minutes. Right and wrong are written at each step.
2. The price, if there is time (about 2 minutes a launch): `northwoods.steps.txt` with `-TheaterSeason=5`, and
   - nothing more: the woods as they are now;
   - `-TheaterTrueLandLook=NearFirst:0`: drawn from the far side, as in the night of 25 December;
   - `-TheaterTrueLandLook=Close:0.5`: half the trees. If this is much faster, the trees are the price;
   - `-TheaterTrueLandLook=Floor:0,Shade:0`: no dark ground under them. If this is much faster, the shade is the price;
   - `-TheaterTrueWoods=0`: the old trees, for the bar.
   The first and the last are the ones that matter if only two can be flown.
