// The air battle's own rule switches (Brian, 11 December 2026, after a 3D bomber raid on his Play build; the rules
// helper's items 19, 21 and 22). Each moves what the battle counts, so each is off until switched on, and off the
// battle is today's to the byte:
//
// - units: the fighters fly in their air force's real tactical units ("the fighter wings are too big with 100
//   fighters"): a campaign group bigger than its air force's tactical group (a Gruppe, a wing, a group) comes up as
//   several of them, each with its own name, airfield and fight (squadrons.ts).
// - day: the day of the battle has its own say ("I don't want every outcome of every air battle to be exactly the same
//   ... sometimes the bombers to do better and the fighters to do better, but in a realistic manner"): the cloud over
//   the target, how well the controllers vector the defence, whether the escort makes the rendezvous, how the leaders
//   fly that day, each told to the player (day.ts).
// - aces: named aces and veteran bomber crews ("some way to see when an ace is in the battle or a veteran bombing
//   crew ... perform better ... distinct difference"): an ace scores at his own, higher rate and is named when he scores
//   and if he falls; a veteran crew's gunners shoot straighter and the crew holds on through damage (aces.ts).
// - rejoin (25 December 2026; Brian, 24 December: "making sure the gameplay during the battles is easy and fun yet
//   realistic"): a fighter group in the player's hand whose task is over takes up the next by itself: one he sent at an
//   enemy goes back to its bombers once that enemy is beaten, a defender's turns on the next raider (sim.ts takeUp).
// - crash: an aircraft going down out of control through a tight box of bombers may run into one and take her down too,
//   a loss on top of what the guns brought down, unless her pilots see it coming in time to push clear (Brian, 25
//   December 2026: "if a plane is spiring out of of formation and going down it can hit and take down another plane",
//   "have the other planes aware and try to avoid if possible", "enemy planes going down can take out bombers to if
//   they cant control it"; crash.ts).
//
// The 3D game's Battle rules card sets them once a battle (TC.airRules, the battle bridge; rows flyRealUnits,
// flyDayLuck, flyAces, flyRejoin and flyCrashes; which are shipped on is in Release2Ship.cpp). A cloud run or a test can force them by TC_AIRRULES in its
// environment or (globalThis as any).TC_AIRRULES = 'units,day,aces,rejoin,crash' (a comma list), as TC_FLY forces the raid kinds.

export type AirRule = 'units' | 'day' | 'aces' | 'rejoin' | 'crash';
export const AIR_RULES: AirRule[] = ['units', 'day', 'aces', 'rejoin', 'crash'];

let set: Record<AirRule, boolean> = { units: false, day: false, aces: false, rejoin: false, crash: false };

/**
 * The switches: given some, sets those (the others keep what they were); either way answers which are on now, the
 * forced ones (TC_AIRRULES) counted on.
 */
export function airRules(to?: Partial<Record<string, unknown>>): Record<AirRule, boolean> {
  if (to) for (const k of AIR_RULES) if (k in to) set[k] = !!to[k];
  const G = globalThis as { TC_AIRRULES?: unknown; process?: { env?: Record<string, string | undefined> } };
  const forced = String(G.TC_AIRRULES ?? G.process?.env?.TC_AIRRULES ?? '').split(',').map((x) => x.trim());
  return Object.fromEntries(AIR_RULES.map((k) => [k, set[k] || forced.includes(k)])) as Record<AirRule, boolean>;
}

/** Whether one switch is on now. */
export const airRuleOn = (k: AirRule): boolean => airRules()[k];

/** Every switch back off (the tests' own reset). */
export function airRulesOff(): void {
  set = { units: false, day: false, aces: false, rejoin: false, crash: false };
}
