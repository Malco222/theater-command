# The sea battle he commands (release 2, row `seacommand`, ON by the owner's yes of 24 December 2026, if the Mac's next run passes)

The owner, 24 November 2026: "an option on the screen just to do an air, land, sea battle"; 24 December: "making sure the
gameplay during the battles is easy and fun yet realistic like I'm watching a World War II movie". Until now
`ASeaBattle` only played recordings. Here he commands a live one: his fleet in his month's action, or a battle of his own.

The rules decide the battle (`src/battle/sea`), the scene shows it (`ASeaBattle`, `SeaShow`), the desk is his hands and
what he reads (`SeaAdmiral`), and the screen only draws the desk and passes on keys and clicks.

| Piece | Files | What it is |
|---|---|---|
| The way in | `Rules/custom-bridge.ts`, `Rules/battle-bridge.ts`, `Rules/sea-offer.ts`, `Campaign/CampaignCustomBattle.cpp`, `Campaign/CampaignSeaOffer.cpp`, `Campaign/CampaignSession.*`, `Campaign/CampaignHUD.cpp`, `Release2Ship.cpp`, `Tools/sea_offer/` | the SEA chip on the page for a battle of his own; the card at the month's end when his fleet meets the enemy |
| The desk | `Battle/SeaAdmiral.{h,cpp}`, `Battle/SeaAdmiralPaint.{h,cpp}`, `Battle/SeaAdmiralScreen.{h,cpp}`, `Tools/sea_admiral/` | plain C++: picks, orders, words, the plot, and the whole screen as a list of boxes, lines and words, which Slate draws in the game and a cloud tool draws as a PNG |
| The scene | `Battle/SeaBattle.{h,cpp}`, `Battle/SeaDirector.{h,cpp}`, `Tools/sea_director/` | the live feed, the camera in his hands, the film camera that finds its own shots, the hand back |

## How he plays it (the same hands as a land battle)

- It opens PAUSED over his fleet, the enemy on the horizon, with three plain lines on what to do. Space begins.
- Left click picks a ship (her tag, her hull, her card in the tray or her mark on the plot); Shift or Control click adds
  or drops one; a drag on the sea draws a box (those in it are ringed as he draws); a double click picks every ship of that kind. Esc lets go (first of the
  ship followed, then of those in hand). Tab the next, Shift+Tab the one before.
- Right click on an enemy: ENGAGE her. On the sea: steer there. A right drag: form a line along it.
- H HOLD, R BREAK OFF (those in hand), L ALL BREAK OFF (asks first), G FULL SPEED and back to cruising (a second right click where the
  order went is full speed too), F MAIN EFFORT (the whole fleet on the enemy picked or under the pointer; ALL FIRE ON where the field says `admiral`), K a carrier's STRIKE.
  (Carriers send their aircraft again by themselves as soon as they are ready; K says at whom.)
- NEXT TIME, on the card of a battle he lost: one lesson in the words of the buttons, from what his gun ships were told while the guns fired and
  how many of their guns bore (`Battle/SeaNextTime.h`; the figures each lesson rests on stand at its Tip). None where he won, broke off
  or gave the battle to the staff, none where nothing he did is known to have cost him it.
- Torpedoes running at his ships are cried out: at whom, and from which side of her (ahead, behind, her left, her right). Every ship turns away from them by herself: the
  rules have no order for it, so the screen has no button. (So it is while the field does not say `admiral`.)
- Where the opening's field says `admiral: true` he has two orders more; without it neither the keys nor a word of them are there
  (the cloud test holds the two pages against each other, thing for thing).
  B BROADSIDE: the ships in hand turn side-on to the enemy, so that every gun bears, till they are told otherwise (a carrier is
  left out; not in the chase). Told so before the guns have met they come on with their fleet first and turn as he comes within
  `orders.broadside.lead` metres of the range they fight side-on at (sim.ts callTurns), so the line over the tray offers it from the first
  minute, to any fleet with a battleship or a cruiser in it; destroyers alone turn their guns on him by themselves. With nobody in hand it is the fleet's: his battleships and cruisers turn. The lighter ships he has told
  nothing keep company with the heavier ones that lie side-on, on their course, until they have a torpedo run to make (sim.ts company). With one ship picked the bar over the tray says how many of her guns can fire: ALL GUNS, MOST GUNS or FEW GUNS,
  and what to do about it.
  T TURN AWAY: the ships in hand with torpedoes at them turn away at full speed; where none of those in hand has any, every ship
  of his that has. The warning names the ship, offers the key, and says so once she is turning; its line shortens as they
  run. `sea.fish` alone is asked then who is in danger and who is turning (not `combUntil` or `sea:comb`).
  F is then the fire of every battleship and cruiser in reach on one ship, and HOLD keeps their place under way. LOCK ON has no button
  there (J, or a double click on her card), so that the bar is no wider.
- What the screen advises is what whole battles played against the rules have shown to work, and no more. Even fights are won 50 times in
  100 with no order at all; with `admiral`, B two minutes before the guns wins 55 to 63 (battleships alone, or with the cruisers; day and
  night), and 70 to 83 where the destroyers are turned too and make no torpedo run (26 December, 40 of a kind). Until that day B on the big
  ships alone LOST: their destroyers and cruisers steamed on by themselves into the whole of his line's fire, and the side that turned won
  0 to 23 in 100. A tester found it; `Tools/sea_admiral` does not play whole battles both ways, tests/sea-orders-r2.test.ts does now.
  Which ship F names before `admiral` (45 to 47), which one the bombers are sent at (45), and pulling hurt ships back (46) change nothing in
  the result; a hurt ship pulled back is a little less often lost, so the red line says "R may save a badly hit ship".
  So the card's advice is the turn to one side, where the field does not say `admiral`.
- Its words: your ships and theirs, never "our" or "we". Their fleet breaking off is said once by its headline and then asked (CHASE THEM, END THE
  BATTLE); until he has answered nothing else speaks of a chase. What went wrong in the rules is for the log (Action::LastError), never his card.
- Tips over the tray, one at a time, half a minute at most, never again once he has done the thing. Without `admiral` five, as they were: pick, engage,
  pace, plot, film. With it three, and only as each matters, for the card has said how a ship is picked and told: B in the last
  two minutes before the guns are in range; F when a battleship, cruiser or carrier of the enemy's in reach is under half her hull (the line names
  her, she is ringed, and F is then for her); T when torpedoes run, which breaks in on the others. Unheeded, each comes twice in a battle at most.
- N STRAIGHT TO THE FIRST GUN (also a click on the line under the top bar, which offers it). The approach runs at eight times the
  pace and still lasts 32 to 69 seconds; N lays the dark over the sea, opens the plot and runs the quiet at up to 120 (two strides of the
  rules a frame at most): two to three seconds. It stops at the first gun, and at aircraft going in on either fleet (N again passes
  those over), at the battle's own pace, low past his flagship at the enemy as the battle opened. N again, Space or Esc stop it; whoever
  watched the film or rode with a ship is back there. The Mac's check: `Tools/sea_live/mac/skip.drive.txt`.
- Space PAUSE and go; - and + the pace (x1, x2, x4). The numbers are NOT the pace: 1 to 9 are his groups, as in every battle
  (Command with a number, Control elsewhere, ties those in hand; the number takes them; twice glides to them). They are tied from the
  start, a number for each kind of ship he brought: battleships, carriers, cruisers, destroyers.
- 0 lets go of the ships picked and says which orders the whole fleet takes (F, B, L). It is the whole army on land and
  every fighter in the air; here it takes nobody in hand, for a whole fleet sent at one enemy loses most battles.
- The tray: a card for each of his pieces. From fifteen pieces on (counted at the start, so that it never changes in the middle of a
  battle) a card for each KIND of ship instead: its number, how many are left, the worst hull, and every hull as a stroke of its
  foot. A click on it, or its number, takes them all in hand and sets their own cards out to the right; a second click, or nobody of
  them in hand any more, puts those away. Shift and a click adds the kind. Twice quickly glides to them. The kinds' cards never move.
- Over the film and while he rides, a moved pointer brings back the top line, the news and the small plot, but neither the tray nor the
  orders: YOUR SHIPS stands small at the picture's foot, and both come to the pointer there and go when it leaves.
- While STRIKE or FIRE asks for an enemy, a click goes past his own ships and their names to the enemy behind them. A pointer at rest
  stays on the ship it came to though her name slides aside, so the names of two ships side by side do not change places under it.
- W A S D and the arrows, Q E, Shift+W S, the wheel, a middle drag and the trackpad fly his view (the sea free eye). J LOCK ON
  (follow the ship in hand; a double click on her card too). I the look from her deck height. V RIDE WITH HER. O the plot, large (the TOP
  VIEW); M folds the small plot at the bottom right. C FILM; C or Esc back. The battle takes orders by the tray and the plot in every view.
- The wheel stops 40 m from what he looks at. On a ship with a living crew (the row `deckcrew`) one more turn brings him ALONGSIDE
  her (`SeaDeckEye`): 20 m off her side by the men nearest to where he looked, down to 7 m. There the same hands go along her (A D and
  the middle drag), up her works (W S), round (Q E) and up and down; he can never come aboard or into her. Turned back past 27 m, or
  sent elsewhere (a glide, the film, a ride), he is off her again. He swings over where the way is open, else it is a cut. Beside a
  ship the quiet runs at the battle's own pace, not at eight times it (`Desk::Beside`), and N leaves her. Over the open sea, and with the
  row off, nothing of this is there.
- The view keeps above the ships it passes. The wheel can bring it in or out past several of them in a second, so it looks two
  seconds along its own way and climbs before the first of them stands under it (SeaLiveEye `ClimbBy`); Tools/sea_live plays a
  whole battle of nothing else (manner "throw").
- One line at the top centre says THE AIM: what wins. Over it the bar between the two flags, WHO BREAKS OFF FIRST: its knot runs to the
  flag of the fleet that is nearer to it; under the pointer it gives both in figures.
- The news at the upper left, three lines at most: what a commander would be told, from the first gun on. The first salvos, the
  battleships' first, the first hit on each side, a battleship, carrier or cruiser down to three quarters, half and a quarter of her hull (each
  once), the ships lost, counted, and whose work it was where he had named her ("Our Battleship 1 knocked out enemy
  Battleship 4"). One line in five real seconds, the weightiest first, never the same words twice (SeaAdmiral's Watch, Report and
  Utter); only a fleet breaking off waits for nothing. `sea_admiral_test news` holds whole battles to it.
- Both fleets number their own ships, so both may have a Battleship 4. Every line of words that names one says whose she is
  ("Our Battleship 2", "Enemy Battleship 4": SeaAdmiral::Hers). Her tag, her card and her mark on the plot keep the short name: colour and mark
  say the side there. The cloud test holds every page to it.
- While the opening card stands, the fleets already steam: the picture behind it is up to 45 seconds of their approach, and
  the battle's own clock starts with Space.
- When the enemy breaks off, the battle holds and asks him: CHASE THEM (P) goes after them at x2, END THE BATTLE (L) lets them go
  with the sea his. It asks once. A battle that plays itself pursues after 3 seconds.
- C, the film, finds its own ships and cuts by itself; back from it he stands over his own fleet, wherever it has sailed. At the
  end the picture stands over ships too, his own first, and the card comes over them.
- Time runs x8 until the fleets are in range and again in the chase, the picture saying so; any pace key takes it in hand.
  Over the film the ships keep their own pace both times, and the time is made good at its cuts (SEA-GRAND.md).
- N once a fleet has broken off: straight to the end of the battle, whatever happens on the way.
  Aircraft going in on a ship bring it back to the battle's own pace until they are done (Stand::bRaided).
- The keys and words above are those of the land and air battles (the thread "Make battles easy and fun" keeps the shared list).
- ALL BREAK OFF and HAND IT TO THE STAFF each ask once, and say what the answer costs. In the chase (the enemy has broken off)
  the rules take a hold, a break off or a course for home as the end of the battle, so these ask END THE CHASE? first.
- At the end a card: who holds the sea, what each side lost, against what the staff expected. CONTINUE (Enter).

Every order works from every place he can see a ship: her hull, her tag, her card, her mark on the plot.

## What the rules give (TC)

- The month that stops at sea (`Rules/sea-offer.ts`). The month is played once, not looked ahead at on a copy, so a month
  that meets nobody costs him nothing. `TC.seaMode('ask' | 'never'[, again])` before the month's end, as the scramble's
  mode is told (the rules open at `never`). Then `TC.endMonth()` answers either the month, or
  `{ steps: [], month: null, sea: { key, title, date, zone, zoneName, words, mine: { nat, adj, fleets, name, line, ships }, theirs, chance, staff } }`
  with no `view`: his fleet has met the enemy, the month has not ended, and the card stands. COMMAND THE FLEET:
  `TC.seaStart(key)`, the battle, `TC.battleEnd()`, then `TC.endMonth()` again, which books his result and may stop at a
  later action. LEAVE IT TO THE STAFF, or a battle that failed: `TC.seaLeave(key[, { rest: true }])` answers the month (or
  its next action) at once; null, and `TC.endMonth()` ends it. `rest`: don't ask again in this war (`again` false in
  `seaMode` says the same where he commanded the battle on the card he ticked it on, true forgets it).
- His own ATTACK on an enemy fleet (the campaign's card `fleetattack:fleet:target`): with the mode at `ask` the card has
  COMMAND THE FLEET (`fleetcommand:fleet:target`, which the C++ keeps to itself: `CommandAttack` in CampaignSeaOffer.cpp)
  beside SEND THEM IN, where the enemy is at sea and his side has a gun ship. `TC.seaAttack(fleet, target)` opens the
  battle that order would come to, found on a copy on the same dice; null where it comes to none (the enemy is not found,
  or makes for port), and the order is given as ever, its act with `:staff` at the end so that its words can say who
  commanded. The rules give the order themselves as `TC.battleEnd()` is asked, with his result in it; the card's act asked
  once more answers what came of it, for the map.
- A save made between a month's battle and its month's end carries the result (`flags.seaFought`, there only in the
  text): the game can be closed on the result's card.
- `TC.seaMaybe()` -> bool: cheap; whether his fleets could meet an enemy this month at all (never false where they do).
  `TC.endMonth()` asks it by itself. `TC.seaLook()` is the older way, a look ahead on a copy; `TC.seaStart(key)` opens
  either's actions. `TC.customSeaStart(spec)`: a battle of his own; null, and `TC.customWhy()` says why.
- A battle of his own (`Rules/custom-bridge.ts`): `TC.customOffer({ sea: true })`, asked so only where a fleet can be
  commanded, opens the sea: `sea: { open, why, buys }`, `seaPlaces` (eight seas), a treasury `sea` and words `seaBlurb` on
  each size, and on each nation `ships`, the kinds it can sail (none without a coast; battleships and carriers where the
  campaign lets it have them). `only: 'sea'` marks a nation for the sea alone (Japan, the dominions, South America's and
  Thailand's navies). `spec` as for land and air with `domain: 'sea'`; at most 18 ships a side, the ships of the Samar recording in
  all. `TC.battleEnd()`'s `after` is then the same card.
- Both starts answer `{ field, head, look, view }`: `field` as before (size, edge, zoneName, ownWater?), and
  `head: { title, date, zoneName, odds, chance, att: { nat, adj, human, fleets: [name], ships: {bb,cv,ca,dd} }, def: {...} }`.
  (`chance` is his side's, 0 to 1, as the staff has it before a shot.)
- `look` is the whole field as a recording has it (`SeaFeed::ReadField`): `field`'s keys, the title, the date and month, the
  latitude and longitude, the two sides, the classes' sizes, the torpedo's and the strike's reach, and the wind.
- A view's sea units carry `nat` (whose ship to draw) and a carrier's `abilities: [{ key: 'strike', winding }]` (her aircraft
  are in the air), as a recording's do.
- Every view of a fleet action has `sea` beside the shared fields (looks only: nothing in the fight reads it):

```
sea: {
  quiet: bool,                    // no gun in range yet: the scene may run the approach fast
  broken: 'att' | 'def' | null,   // the side that has broken off
  near: { att, def },             // 0 to 1, how near each is to breaking off
  odds: number,                   // the card's odds moved by what each side has lost, attacker to defender
  chance: number,                 // his chance if he hands it to the staff now
  minutes: number,                // about how many minutes to range; 0 in range or unknown
  orders: { "<id>": { kind: 'move'|'attack'|'hold'|'leave'|'rescue', x?, y?, target?, fleet? } },   // his own pieces only
  called: { "<id>": "Destroyers 4 · 3 of 4" },   // the name with what it has lost
  strike: { "<id>": { ready: bool, in: seconds, why?: string } }    // his carriers
  // with field.admiral only (orders' kind may be 'broadside' too):
  fish: { "<id>": { in: seconds, evading: bool } },   // his ships with torpedoes on their way to them
  bears: { "<id>": 0.4 to 1 },                        // his gun ships: the share of her guns that bear on the enemy she fires at
}
```
- With `field.admiral` also: `{do:'sea:broadside',units}`, `{do:'sea:evade',units}`, and the event `sea:torpedoMiss` (`unit` the ship it was
  fired at, `extra.from` the ship that fired, `extra.turned` where she had turned on his order) in place of `sea:torpedoHit` for a salvo that missed.
  The scene draws nothing for it: its tracks run on past her, as an empty salvo's always did.
- `field.admiral` is the rule "Your orders at sea" (row `seaorders`, Options row `seaordersrule`, campaign flag `seaOrders`, a battle of his own's rule
  word `seaordersrule`; `src/battle/sea/sim.ts` admiral, its numbers and why in `data/battle/sea.json` orders): ships that hold or have arrived keep way
  on side-on; BROADSIDE and TURN AWAY; the battleships and cruisers fire on the ship F names; a salvo can miss. The computer's line turns side-on
  too, a minute or so after his has (`sea:line` with `why: 'answer'`, and a line in the log). Off, every battle is as before, to the byte.
  `Tools/sea_admiral/live.ts` opens a battle with it by the word `admiral` after the side.
- Orders: `TC.battleOrder(command)`, which answers `{ ok }` (an object either way: read its `ok`): `{do:'move',units,x,y}`, `{do:'attack',units,target}` (two or more pieces: the fleet's
  main effort), `{do:'line',units,x0,y0,x1,y1}`, `{do:'hold',units}`, `{do:'withdraw',units}`, `{do:'withdrawAll',side:'att'|'def'}` (his own),
  `{do:'dice'}`, `{do:'sea:speed',units,speed:'slow'|'cruise'|'flank'}`, the strike `{do:'ability',key:'strike',...}` as `sea-page.ts` sends it.
- `TC.battleTick(battleSeconds)` answers the view. `battleSpeed [1]` first, so that a battle second asked is one given, and
  never more than 4 in one call: the shared clock drops what is over (core/clock.ts, 40 steps of a tenth).
- `TC.battleEnd()` -> as before, and `after: { won, level, title, kicker, lines: [], mine: {bb,cv,ca,dd}, theirs: {...}, expected }`:
  `level` from HIS side ("Close victory"), `mine`/`theirs` the ships sunk, `expected` one line against the staff's reckoning.
  The words follow `sea-page.ts` showAfter.

## What the pieces give each other (C++)

```cpp
// SeaBattle.h (the scene)
bool BeginLiveCall(FCampaignSession* InSession, const FString& Function, const FString& ArgumentsJson);
TFunction<void(const FString& EndJson)> HandBack;    // once, as it closes; TC.battleEnd()'s answer, empty if its rules failed
static bool CommandOn();                             // the row "seacommand", or -TheaterSeaCommand=1
// (the two ways in call them so, and hold the scene in ACampaignPlayerController::LiveSea while it is open, which keeps
//  every key off the map behind it:
//   customSeaStart  [spec]    a battle of his own; there may be no war running (FCampaignSession::CallBattle's IsOwnBattle
//                             names the calls that then pass: customSeaStart, battleTick, -Speed, -Order, -View, -End)
//   seaStart        ["key"]   the month's action (TC.endMonth's sea.key)
//  BeginLiveCall false: nothing is on the screen; the door takes the actor away, and HandBack is not called.
//  HandBack("") or HandBack("null"): the action is the staff's, and the month goes on. CommandOn is asked again at each
//  month's end and each time the page is drawn, so the row counts at once: the command line read afresh, never kept.)

// SeaAdmiral.h (the desk; namespace SeaAdmiral, class Desk; plain C++)
void Begin(const SeaFeed::Json& Opened);             // { field, head, view }
void Take(const SeaFeed::Json& View);                // every battleTick's answer
void Ended(const SeaFeed::Json& End);                // battleEnd's answer; the card stands
void Failed(const std::string& Why);                 // the rules failed: the card says so
struct Stand { int Piece; double X, Y, Face, Long; bool bShown, bAfire; };   // a piece's leading ship as drawn (board metres; Face degrees clockwise from north); bAfire: flames stand on her
struct Lens {                                        // the picture as drawn, for tags and pointing
    std::function<bool(double X, double Y, double Up, double& U, double& V, double& Deep)> OnScreen;   // shares 0 to 1, from the top left; Deep metres; false behind the eye
    std::function<bool(double U, double V, double& X, double& Y)> SeaUnder;                             // the board point under a point of the picture; false in the sky
};                                                   // (the desk keeps both functions until the next See and asks them at his clicks: they must stay good that long)
void See(double BattleT, double RealSeconds, const std::vector<Stand>& Ships, const Lens& Through, double Wide, double High, double Scale);   // each frame, before Paint; the scene gives 0, 0, 1: the screen says its size itself (Room)
void Room(double Wide, double High, double Scale);  void SetMeasure(Measure How);  bool NeedsMeasure() const;  const Sheet& Paint();     // the screen's, as it paints
bool Key(const std::string& Name, bool bDown, bool bShift, bool bChord, bool bRepeat);   // true: his desk took it; false: the camera's or nobody's
bool Down(int Button, double X, double Y, bool bShift, bool bChord);  void Move(double X, double Y);  bool Up(int Button, double X, double Y);  bool Double(int Button, double X, double Y);
                                                     // (Double in place of the second Down, as Slate sends it: Down, Up, Double, Up)
bool Wheel(double X, double Y, double Notches);      // true over the large plot (it zooms); else the camera's
void Leave();                                        // the pointer left the window or the mouse was lost: drags are dropped
bool Press(const std::string& Button);               // a button by its name, as a click on it: "pause", "speed:2", "hold", "breakoff", "strike", "film", "plot", ... (all of them: SeaAdmiral.h)
std::vector<std::string> TakeOrders();               // the rules' command JSONs since last asked, in order
void Answered(bool bOk);                             // once for each of them, in their order: the rules' ok
bool Waiting() const;  bool Over() const;            // the opening card is up; the last view says the battle is over: ask TC.battleEnd
double Pace() const;                                 // battle seconds a real second now: 0 held; with the approach's and the chase's rush
enum class View { Fleet, Film, Ride };  View Looking() const;   int RideOn() const;    // the piece he rides with (-1)
int Locked() const;                                  // the piece the camera follows (J), -1 none
void LetGo();                                        // the scene could not follow her any more: the desk lets go too
bool TakeLook(double& X, double& Y);                 // once: he asked to be taken to a place (a double click on the sea, a plot or an enemy, a click on the small plot, a group's number twice, a line of the news, an arrow at the picture's edge)
bool TakeLow(int& Piece);                            // once: I, the look from her deck height (-1: where his view stands); when the view is low already, back up
bool Closed() const;                                 // CONTINUE was pressed: the scene hands back
std::vector<std::string> TakeSounds();               // "click", "stamp", "bell", ...: CampaignSounds' names; "ship:bb", "ship:cv", "ship:ca" or "ship:dd" as a ship is picked or marked (CampaignSounds::OfOrder; a click where ships do not answer)
void Knows(const std::vector<std::string>& Tips);  std::vector<std::string> TakeLearnt();   // the first battles' tips: what he has learnt, kept by the scene between battles
std::vector<int> InHand() const;  int EnemyInMind() const;  int Side() const;

// SeaAdmiralScreen.h (the screen: SSeaAdmiralScreen, SNew with .Battle(this), over the whole window) asks of ASeaBattle, beside
// FreeKey, FreeWheel, FreeGesture and FreeLetGoKeys:
SeaAdmiral::Desk* Admiral();                         // null: nothing is drawn or taken
UTexture2D* AdmiralFlag(int32 Which);                // 0 his, 1 the enemy's; null: the first letters of the country's word

// SeaDirector.h (the film camera of a live battle; namespace SeaDirector; plain C++): Note(effects, battle time) every frame,
// before the scene spends them; Frame(seen, battle time) while the desk's View is Film, the picture given to
// SeaLiveEye::Keeper::Frame as its Film; Leave() while it is not. It is there first: SeaShow's NextSalvo (a ship's next salvo
// while her guns bear) and InTheAir (the salvos on their way, and whether they strike). Tools/sea_director/run.sh films whole
// battles with it.
```

The desk never sends an order twice and never answers one itself: an order shows softer (dotted, a paler word) until a view says
so. While the battle is held no tick comes, so after an order the scene takes a fresh view (`TC.battleView`, or `TC.battleTick(0)`).

The scene's frame: `Take` when a view came, `See`, (the screen paints), `TakeOrders` and an `Answered` for each, `TakeLook`,
`TakeLow`, `TakeSounds`, then `Pace()` for the next battle seconds. When `Over()`, `TC.battleEnd()` and `Ended`; when `Closed()`,
the hand back.

`Tools/sea_admiral/run.sh` tests the desk and the screen against the rules themselves; with `SEA_ADMIRAL_PICTURES=<folder>` it draws the
screen's moments as pictures. `SheetCheck` (sheet_check.h) holds every page to it: nothing off the picture, no words on words,
nothing Slate would lay in another order.

## Switches

Row `seacommand`, "Command your own sea battles", ON in the ship list since the owner's yes of 24 December 2026 ("Let me
command my ships"), and off again with a note if the Mac's run shows it wrong or slow. `-TheaterSeaCommand=1` turns it on for one run of a build
that has it off. `-TheaterSeaLive=<file>` opens a battle of his own straight from the
command line (the file: `TC.customSeaStart`'s spec as JSON), `-TheaterSeaLiveDrive=<file>` plays it by itself, step by step
(`Battle/SeaLiveDrive.h`), and `-TheaterSeaLivePictures=<folder>` says where its pictures go (`Saved/SeaLive`). Paths are the
project folder's or whole ones. Eight such battles, already played against the rules by `Tools/sea_live/run.sh`, are in
`Tools/sea_live/mac/`: line (a battleship a side, every screen of it), big (the battle fleets), carriers, skip (the key N),
orders (the row `seaorders`: BROADSIDE, every big gun on one ship, a place held under way) and aboard (the row `seaaboard`: the film camera
among the sailors, watched without an order), end (the row `seaepic`: ships filmed to their very end) and opening (the row
`seaopening`: his flagship's men run to their guns as he presses BEGIN).
Battles by night (row `seanights`), and their own drive for the Mac: SEA-NIGHT.md.

Where every ship fires at once (with the row `seaorders` more often), light shells far from the eye leave six of the fourteen
standing columns of water free (`SeaShow::ColumnRoom::BigKept`): before, a cruiser's or a battleship's salvo could fall beside
the ship being watched with no water thrown up.
