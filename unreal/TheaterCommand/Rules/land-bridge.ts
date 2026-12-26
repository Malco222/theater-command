// The doorway between the land battle rules and the 3D game's live ground battle (release 2).
//
// Brian, 22 November 2026 02:55Z: "i want the ground battles to be playable. im the general who controls their
// deployment and who to attack and move on a map with tactics". The battle is fought by the browser prototype's own
// land rules (src/battle/land) as he watches; this file only starts it, passes his orders, and hands back what was
// fought as JSON in the recording's own shapes (src/battle/land/live.ts). Tools/build_land_rules.sh bundles it into
// Content/Rules/land-rules.js, which the game runs in a rules engine of its own on a worker thread: the campaign's
// rules (campaign-rules.js, release 1) are not touched and never wait on a battle.
//
// The game calls these by name through the global object TC (this engine's own; the campaign's TC is another):
//
//   TC.landPieces()                        -> [{ key, title, date, att, def, seeds }]: the set pieces that can be fought
//   TC.landStart(key, seed, { me, setup, platoons, staff, radio, relief, rider, cutters, smoke, bocage, phones, bearers, patrol, captured, worn, mud, scars, blast, escort, trucks, mech, spg, td, cars, aa, light, life, hatches, seasoned, leaders, tankmind, tankmg, pierce, runs, longshot, sight, exits, teamwork, fallen, ownpace, japan, snipers, ownkit, soundranging, shellwise, snowquiet, crossing, looksOn }) -> the recording's header: the field, the blocks,
//                                             the sky, and the setup room when the player deploys first. me 'att' | 'def'
//                                             | null (a film). staff and radio (direct command) are on unless false
//   TC.landStartTicket(look, opts)         -> the same header for a campaign battle (release 2, switched): the campaign's
//                                             TC.battleLook answer as it stands ({ ticket, live: { fog, seen, designYears,
//                                             kitYears, sky, latLon } }) or a bare ticket, opts as landStart's (and any of live's, which they
//                                             override); the last delta's over goes back to TC.battleSettleLand
//   TC.landResult()                        -> { over }: the battle's result once it is over (null before), as the
//                                             campaign's TC.battleSettleLand takes it; the battle is kept
//   TC.landTick(seconds, maxSteps)         -> a delta: what was fought in up to `seconds` more (none while setup is open).
//                                             It opens {"t":..., and {"t":...,"end":... when it is the battle's last
//   TC.landTo(t, maxSteps)                 -> a delta: fought on to battle time t
//   TC.landScout(t, maxSteps)              -> a delta of events and views alone: what a copy of the battle, sent ahead, finds
//                                             up to battle time t (the row "quickpass"). The battle itself has not moved; the next
//                                             call goes on from there, an order or a landTo calls it home. {"t":...,"halt":true:
//                                             the battle ends there, or asks the player
//   TC.landCounsel(steps)                  -> { busy, note }: the player's chief of staff goes on thinking orders through on
//                                             copies of the fight, at most that many steps of them (the row "opening"), and
//                                             the one he points out now: "3 181.2 196.2 12 7 5 flank even" (which one it is in
//                                             this battle, from when until when he offers it, the block to send, the enemy to
//                                             send it at, his other block that is on that enemy or -1, why, and the words by
//                                             his pointer, or none), or "". The battle itself has not moved. busy: he has more
//                                             to think about at once
//   TC.landPass(t, maxSteps)               -> a delta: fought on to battle time t with nobody watching the men (the same row):
//                                             the same fight, a fortieth of the work, no men in it; they stand again where
//                                             their blocks have got to in the next landTo
//   TC.landOrder(command)                  -> { ok, why?, note? }: one of the player's orders, in the rules' shapes (core/types Command):
//                                             move { units, x, y, face?, run? }, line, attack { units, target }, hold,
//                                             withdraw, land:fire, land:staff { units } (back to his staff), auto. Each
//                                             may carry at: the battle time shown when he gave it (the rules run ahead of
//                                             the screen; by radio the wait counts from then)
//                                             land:wait { units } (hold until relieved: dig in for a corps coming up
//                                             from next door; release 2, the rules' sim.relief)
//   TC.landWaitWhy(id)                     -> { why, due }: why that block of his may not wait for help (null where it
//                                             may), and the battle second help could reach it there (null where not)
//                                             land:cut { units, x, y } (hedge cutters: tanks cut a gap through the hedge
//                                             there), land:smoke { units, x0, y0, x1, y1 } (smoke on call: men on foot lay
//                                             a screen along that line); a refusal says why
//                                             land:fallBack {} (all fall back, release 1.5: his whole army goes back behind
//                                             the ground it drew up on, and the battle ends as his withdrawal; no orders after;
//                                             land:end then has the rest fought out at once, unseen)
//   TC.landFallBackWhy()                   -> { why }: why his army may not fall back now (null where it may)
//                                             land:pursue and land:end (release 2, opts' pursue: true; the rules' sim.pursue,
//                                             "After the break"): with pursue on an army's break does not end the battle.
//                                             Where the player won, the views carry after: { side, winner, t, phase:
//                                             'ask' }, the delta has ask: true straight after its t, and landTo and
//                                             landTick fight nothing more until he answers: land:pursue
//                                             fights on (phase 'pursue', until: its latest end), land:end ends it there as
//                                             with the switch off; land:end later calls the pursuit off; land:skip, at the
//                                             question or later, has the whole pursuit fought out at once, unseen. Where he lost and
//                                             a computer general pursues, his blocks only fall back: move { units, x, y,
//                                             run? } picks the way back and may hurry it, land:end has the rest fought out
//                                             at once, unseen; every other order is refused, and says why
//   TC.landCutWhy(id, x?, y?)              -> { why }: why that tank block of his may not cut a gap there (null where it may)
//   TC.landSmokeWhy(id, x0?, y0?, x1?, y1?) -> { why }: why that block of his may not lay smoke along that line (null where
//                                             it may); with no point or line, whether it may at all
//   TC.landOutlook([ids], target)          -> { ok, note }: what sending those blocks of his at that enemy would be like, for
//                                             the words by his pointer (the screen's row "odds"): "costly 1.8 3 1" (good, even,
//                                             costly or dear; what he would lose for each one the enemy loses, about; the
//                                             enemy's other units that could fire on them there; those that stand in the way),
//                                             or "" where nothing honest can be said. It changes nothing in the battle
//   TC.landCanPlace(id, x, y)              -> { ok, why }: whether a block may stand there in the setup step
//   TC.landPlace(id, x, y, face)           -> { ok, why }: places it; the next delta starts the men again (reset)
//   TC.landPlaceMany([[id, x, y, face], ...]) -> { ok, why, id?, who? }: places several as one act, all or none; a
//                                             refusal names the block that cannot go (release 2: drawing up together)
//   TC.landDrawUp(kind, ids?)              -> { ok, why, id?, who?, placed }: draws those blocks (none named: all of his)
//                                             up in a 'line', 'two' lines, a 'wedge' or a 'column', facing the enemy
//   TC.landBegin()                         -> { ok }: ends the setup step; the clock runs
//   TC.landHedges(hedges, gates, solids, decks, trunks?, digs?) -> { ok, hedges, gates, solids, decks, trunks?, digs? }: the 3D field's hedge lines [{ kind, points: [[x, y], ...] }]
//                                             and gateways [{ x, y, yaw, width, kind: 'gate' }], metres from the field's
//                                             south-west corner, before the clock runs (false after): a block on a hedge
//                                             line hides as in woods, and the men on foot go through the gates; and its
//                                             houses' and stone walls' boxes [{ x, y, yaw, long, deep, wall? }], for the
//                                             drawn men only (they stand and walk clear of them; the fight never reads them);
//                                             and its bridges' decks [{ ax, ay, bx, by, half, blown? }], for the drawn
//                                             vehicles only (they cross the river on them and nowhere else);
//                                             and its trees' trunks [x, y, foot radius, chest radius, ...], for the drawn
//                                             vehicles only (they go round those too thick to push over);
//                                             and the places in its trenches [x, y, what (8 more: open for a machine gun),
//                                             which trench, ...], for the drawn men of the blocks dug in there only
//   TC.landEnd()                           -> { over }: lets the battle go
//
// Nothing here decides anything about the fight.

import type { Command, FieldTicket, Side } from '../../../src/battle/core/types';
import { LiveBattle, livePiece, liveTicket, ticketSky, type LiveDelta, type LiveOpts, type LiveSky } from '../../../src/battle/land/live';
import type { LandPlace } from '../../../src/battle/land/field';
import { FORMATIONS } from '../../../src/battle/land/formation';
import { PIECES } from '../../../src/battle/land/pieces';
import { ownTeamsLook } from '../../../src/battle/land/own-teams';
import type { Gate, Hedge } from '../../../src/battle/land/sim';
import type { Solid } from '../../../src/battle/land/drill';
import type { Deck } from '../../../src/battle/land/ford';

let live: LiveBattle | null = null;

const none: LiveDelta = { t: 0, men: [], tails: [], rounds: [], events: [], views: [], phases: [], contact: null };

function need(): LiveBattle {
  if (!live) throw new Error('No ground battle is being fought: TC.landStart first.');
  return live;
}

// ---- Drawing up while he places his army: the lines the screen says (the UI director, 26 November 2026 04:22Z) ----
/** The rules' own line for a block dug in (sim.placeable). */
const DUG = 'It is dug in where it stands.';
const DRAWN = { line: 'in a line', two: 'in two lines', wedge: 'in a wedge', column: 'in a column' } as const;
const COUNTED = ['None', 'One', 'Two', 'Three', 'Four', 'Five', 'Six', 'Seven', 'Eight', 'Nine', 'Ten', 'Eleven', 'Twelve'];
/** The grounds that bar a unit from standing on them, as the sentence names each after the unit's name (the UI director, 26 November 2026 05:52Z). */
const BARRED = {
  water: 'it cannot stand in the water', bridge: 'it cannot stand on a bridge', marsh: 'it cannot stand in a marsh', rock: 'it cannot stand on bare rock',
  bunker: 'a bunker stands on that spot',
} as const;
/** A unit's name at the head of a sentence: one that opens with its number takes "The" ("The 2nd Battalion"). */
const theName = (who: string): string => (/^\d/.test(who) ? `The ${who}` : who);
/**
 * Why a unit he would place cannot go there, as a sentence with its name (the rules' own line where the name is not
 * known). The rules' short lines are made whole here, and none names the unit again; any other line of theirs is a
 * whole sentence already and follows the name's (the UI director, 26 November 2026 05:35Z).
 */
function cannotGo(who: string, why: string, on?: keyof typeof BARRED | null): string {
  if (!who) return why;
  const name = theName(who);
  if (why === DUG) return `${name} is dug in where it stands.`;
  if (why === 'Outside your ground.') return `${name} cannot go there: it would stand outside your ground.`;
  if (why === 'Another block stands there.') return `${name} cannot go there: another unit already stands there.`;
  if (why === 'Off the field.') return `${name} cannot go there: it would stand off the field.`;
  // (the ground that bars it, by name: LiveBattle.barredBy; not known, the two that bar every unit)
  if (why === 'Not on water, a bridge or ground it cannot stand on.') return `${name} cannot go there: ${on ? BARRED[on] : 'it cannot stand in the water or on a bridge'}.`;
  return `${name} cannot go there. ${why}`;
}

(globalThis as Record<string, unknown>).TC = {
  landPieces() {
    return PIECES.map((p) => ({
      key: p.key, title: p.title, date: p.date, seeds: p.seeds,
      att: { nat: p.att.nat, adj: p.att.adj, army: p.att.army, general: p.att.general },
      def: { nat: p.def.nat, adj: p.def.adj, army: p.def.army, general: p.def.general },
    }));
  },

  landStart(key: string, seed?: number | null, opts?: { me?: Side | null; setup?: boolean; platoons?: boolean; staff?: boolean; radio?: boolean; hide?: boolean; armour?: boolean; names?: boolean; relief?: boolean; rider?: boolean; cutters?: boolean; smoke?: boolean; bocage?: boolean; phones?: boolean; bearers?: boolean; patrol?: boolean; captured?: boolean; worn?: boolean; mud?: boolean; scars?: boolean; wrecks?: boolean; blast?: boolean; escort?: boolean; trucks?: boolean; mech?: boolean; spg?: boolean; td?: boolean; cars?: boolean; aa?: boolean; light?: boolean; life?: boolean; hatches?: boolean; seasoned?: boolean; leaders?: boolean; tankmind?: boolean; tankmg?: boolean; pierce?: boolean; runs?: boolean; longshot?: boolean; sight?: boolean; exits?: boolean; teamwork?: boolean; fallen?: boolean; ownpace?: boolean; japan?: boolean; snipers?: boolean; atguns?: boolean; gunwise?: boolean; tankwise?: boolean; cracks?: boolean; clearline?: boolean; ownmortars?: boolean; trueambush?: boolean; patient?: boolean; asfought?: boolean; ownkit?: boolean; soundranging?: boolean; shellwise?: boolean; snowquiet?: boolean; crossing?: boolean; pursue?: boolean; looksOn?: string } | null) {
    live = livePiece(key, seed ?? undefined, {
      me: opts?.me ?? null, setup: !!opts?.setup, platoons: opts?.platoons !== false, staff: opts?.staff !== false, radio: opts?.radio !== false,
      hide: opts?.hide !== false, armour: opts?.armour !== false, names: opts?.names !== false, relief: opts?.relief !== false, rider: opts?.rider !== false,
      cutters: opts?.cutters !== false, smoke: opts?.smoke !== false, bocage: !!opts?.bocage,
      phones: opts?.phones !== false, bearers: opts?.bearers !== false, teams: (opts as { teams?: boolean } | null | undefined)?.teams === true, facing: (opts as { facing?: boolean } | null | undefined)?.facing === true, stand: (opts as { stand?: boolean } | null | undefined)?.stand === true, pursue: opts?.pursue === true, patrol: opts?.patrol !== false, captured: opts?.captured !== false, worn: opts?.worn !== false, mud: opts?.mud !== false, scars: opts?.scars !== false, wrecks: opts?.wrecks !== false, blast: opts?.blast === true, escort: opts?.escort === true, trucks: opts?.trucks === true, mech: opts?.mech === true, spg: opts?.spg === true, td: opts?.td === true, cars: opts?.cars === true, aa: opts?.aa === true, light: opts?.light === true, life: opts?.life === true, hatches: opts?.hatches === true, seasoned: opts?.seasoned === true, leaders: opts?.leaders === true, tankmind: opts?.tankmind === true, tankmg: opts?.tankmg === true, pierce: opts?.pierce === true, runs: opts?.runs === true, longshot: opts?.longshot === true, sight: opts?.sight === true, exits: opts?.exits === true, teamwork: opts?.teamwork === true, fallen: opts?.fallen === true, ownpace: opts?.ownpace === true, japan: opts?.japan === true, snipers: opts?.snipers === true, atguns: opts?.atguns === true, gunwise: opts?.gunwise === true, tankwise: opts?.tankwise === true, cracks: opts?.cracks === true, clearline: opts?.clearline === true, ownmortars: opts?.ownmortars === true, trueambush: opts?.trueambush === true, patient: opts?.patient === true, asfought: opts?.asfought === true,
      ownkit: opts?.ownkit === true, soundranging: opts?.soundranging === true, shellwise: opts?.shellwise === true, snowquiet: opts?.snowquiet === true, looksOn: opts?.looksOn, crossing: opts?.crossing === true,
    });
    return live.header();
  },

  /**
   * A campaign battle live (release 2, behind the game's switch): its ticket as the campaign's TC.battleLook gives it,
   * the card's fog (fog, seen: the corps it identified) and each nation's armour design year, with the same switches as
   * landStart. Its result (the last delta's over) goes back to the campaign's TC.battleSettleLand(ids, to, over).
   */
  landStartTicket(
    ticketOrLook: FieldTicket<LandPlace> | { ticket: FieldTicket<LandPlace>; live?: Partial<LiveOpts> & { latLon?: [number, number] } },
    opts?: { me?: Side | null; setup?: boolean; platoons?: boolean; staff?: boolean; radio?: boolean; hide?: boolean; armour?: boolean; names?: boolean; relief?: boolean; rider?: boolean; cutters?: boolean; smoke?: boolean; bocage?: boolean; phones?: boolean; bearers?: boolean; patrol?: boolean; captured?: boolean; worn?: boolean; mud?: boolean; scars?: boolean; wrecks?: boolean; wet?: boolean; blast?: boolean; escort?: boolean; trucks?: boolean; mech?: boolean; spg?: boolean; td?: boolean; cars?: boolean; aa?: boolean; light?: boolean; life?: boolean; hatches?: boolean; seasoned?: boolean; leaders?: boolean; tankmind?: boolean; tankmg?: boolean; pierce?: boolean; runs?: boolean; longshot?: boolean; sight?: boolean; exits?: boolean; teamwork?: boolean; fallen?: boolean; ownpace?: boolean; japan?: boolean; island?: boolean; snipers?: boolean; atguns?: boolean; gunwise?: boolean; tankwise?: boolean; cracks?: boolean; clearline?: boolean; ownmortars?: boolean; trueambush?: boolean; patient?: boolean; asfought?: boolean; ownkit?: boolean; soundranging?: boolean; shellwise?: boolean; snowquiet?: boolean; crossing?: boolean; pursue?: boolean; looksOn?: string; fog?: boolean; seen?: number[]; designYears?: Record<string, number>; kitYears?: Record<string, number>; sky?: LiveSky; latLon?: [number, number] } | null,
  ) {
    // (release 2, the Battle rules card's "teams", off unless true: every infantry force of a campaign battle with its
    // own machine-gun and mortar battalions, cut from its own share and its own men: src/battle/land/own-teams.ts.
    // The same switch turns on the rules' sim.teamsRule, here and in landStart: a team's fire shakes by its own harm,
    // and a defence's line stays in its places while its teams fire; the design director, 25 November 17:52Z.
    // It works only with the card's "facing" on, Units face the fire that hurts most (the rules' sim.faceRule; the
    // design director, 25 November 21:54Z): with `teams` alone the forces are as they were and no team block is laid.
    // "facing" works only with the card's "stand" on, A stand is kept (sim.standRule; the design director, 26 November
    // 01:02Z), so the teams are laid only with all three rows on.)
    const sw = opts as { teams?: boolean; facing?: boolean; stand?: boolean } | null | undefined;
    if (sw?.teams === true && sw?.facing === true && sw?.stand === true) ticketOrLook = ownTeamsLook(ticketOrLook);
    // The campaign's TC.battleLook answer as it stands ({ ticket, live: { fog, seen, designYears, sky } }), or a bare ticket.
    const look = 'ticket' in ticketOrLook && ticketOrLook.ticket ? ticketOrLook : null;
    const ticket = look ? look.ticket : (ticketOrLook as FieldTicket<LandPlace>);
    const o = { ...(look?.live ?? {}), ...(opts ?? {}) };
    // (release 1.5: the place on the earth the campaign's card sends, live.latLon, so the 3D game lays the field the
    // card weighed, desert or steppe or bocage, under that latitude's sun; without it, as before)
    const sky = o.sky ?? (Array.isArray(o.latLon) && o.latLon.length === 2 ? { ...ticketSky(o.wet === false ? { ...ticket, weather: undefined } : ticket), latLon: o.latLon } : undefined);
    live = liveTicket(ticket, {
      me: o.me ?? null, setup: !!o.setup, platoons: o.platoons !== false, staff: o.staff !== false, radio: o.radio !== false,
      hide: o.hide !== false, armour: o.armour !== false, names: o.names !== false, relief: o.relief !== false, rider: o.rider !== false,
      cutters: o.cutters !== false, smoke: o.smoke !== false, bocage: !!o.bocage,
      phones: o.phones !== false, bearers: o.bearers !== false, teams: (o as { teams?: boolean }).teams === true, facing: (o as { facing?: boolean }).facing === true, stand: (o as { stand?: boolean }).stand === true, pursue: o.pursue === true, patrol: o.patrol !== false, captured: o.captured !== false, worn: o.worn !== false, mud: o.mud !== false, scars: o.scars !== false, wrecks: o.wrecks !== false, wet: o.wet !== false, blast: o.blast === true, escort: o.escort === true, trucks: o.trucks === true, mech: o.mech === true, spg: o.spg === true, td: o.td === true, cars: o.cars === true, aa: o.aa === true, light: o.light === true, life: o.life === true, hatches: o.hatches === true, seasoned: o.seasoned === true, leaders: o.leaders === true, tankmind: o.tankmind === true, tankmg: o.tankmg === true, pierce: o.pierce === true, runs: o.runs === true, longshot: o.longshot === true, sight: o.sight === true, exits: o.exits === true, teamwork: o.teamwork === true, fallen: o.fallen === true, ownpace: o.ownpace === true, japan: o.japan === true, island: o.island === true, snipers: o.snipers === true, atguns: o.atguns === true, gunwise: o.gunwise === true, tankwise: o.tankwise === true, cracks: o.cracks === true, clearline: o.clearline === true, ownmortars: o.ownmortars === true, trueambush: o.trueambush === true, patient: o.patient === true, asfought: o.asfought === true,
      fog: !!o.fog, seen: o.seen ?? [], designYears: o.designYears ?? {}, ...(sky ? { sky } : {}),
      // (each army its own kit, the card's "ownkit": each nation's kit year by its own research, as the look carries it)
      ownkit: o.ownkit === true, soundranging: o.soundranging === true, shellwise: o.shellwise === true, snowquiet: o.snowquiet === true, looksOn: o.looksOn, crossing: o.crossing === true, ...(o.kitYears ? { kitYears: o.kitYears } : {}),
    });
    return live.header();
  },

  landTick(seconds: number, maxSteps?: number) {
    return live ? live.tick(seconds, maxSteps ?? 50) : none;
  },

  // (stride 2: the drawn men moved on every other step, for a fast speed the rules could not keep up with; LandLivePace.h)
  landTo(t: number, maxSteps?: number, stride?: number) {
    return live ? live.to(t, maxSteps ?? 50, stride ?? 1) : none;
  },

  landScout(t: number, maxSteps?: number) {
    return live ? live.scout(t, maxSteps ?? 100) : none;
  },

  landPass(t: number, maxSteps?: number) {
    return live ? live.pass(t, maxSteps ?? 200) : none;
  },

  landCounsel(steps?: number) {
    const { busy, opening: o } = need().counsel(steps ?? 100);
    return { busy, note: o ? `${o.n} ${o.t.toFixed(1)} ${o.until.toFixed(1)} ${o.unit} ${o.target} ${o.by ?? -1} ${o.why} ${o.word ?? 'none'}` : '' };
  },

  landOrder(c: Command) {
    const ok = need().order(c);
    const o = c as { do?: string; units?: number[] };
    // (after the break, release 2 `pursue`: an order refused because he must choose first, or because his army has
    // broken, says so before any other reason; his two answers themselves never take this note)
    const after = !ok && o.do !== 'land:pursue' && o.do !== 'land:end' && o.do !== 'land:skip' ? need().afterWhy() : null;
    if (after) return { ok, why: after };
    // (a wait refused says why in the rules' own words: the first of its blocks' reason, for the general's note)
    if (!ok && o.do === 'land:wait' && o.units?.length) return { ok, why: need().waitWhy(Number(o.units[0])).why ?? '' };
    // (so do a cut and a screen refused: hedge cutters and smoke on call)
    const p = c as { x?: number; y?: number; x0?: number; y0?: number; x1?: number; y1?: number };
    if (!ok && o.do === 'land:cut' && o.units?.length) return { ok, why: need().cutWhy(Number(o.units[0]), p.x, p.y) ?? '' };
    if (!ok && o.do === 'land:smoke' && o.units?.length) return { ok, why: need().smokeWhy(Number(o.units[0]), p.x0, p.y0, p.x1, p.y1) ?? '' };
    // (an army that may not fall back, and any order to an army already falling back: all fall back)
    if (!ok && o.do === 'land:fallBack') return { ok, why: need().fallBackWhy() ?? '' };
    if (!ok && need().fallingBack()) return { ok, why: 'Your army is falling back: it takes no new orders.' };
    // (and a night patrol refused)
    const n = c as { unit?: number };
    if (!ok && o.do === 'land:patrol') return { ok, why: need().patrolWhy(Number(n.unit ?? o.units?.[0])) ?? '' };
    // (any other order refused for its blocks: running, gone, not his: AI-13)
    if (!ok) { const why = need().orderWhy(c); return why ? { ok, why } : { ok }; }
    // (a move taken for a block held by an enemy on top of it: it pulls out only slowly, said so, AI-8)
    const note = need().orderNote(c);
    return note ? { ok, note } : { ok };
  },

  landWaitWhy(id: number) {
    return need().waitWhy(Number(id));
  },

  landFallBackWhy() {
    return { why: need().fallBackWhy() };
  },

  landCutWhy(id: number, x?: number | null, y?: number | null) {
    return { why: need().cutWhy(Number(id), x ?? undefined, y ?? undefined) };
  },

  landSmokeWhy(id: number, x0?: number | null, y0?: number | null, x1?: number | null, y1?: number | null) {
    return { why: need().smokeWhy(Number(id), x0 ?? undefined, y0 ?? undefined, x1 ?? undefined, y1 ?? undefined) };
  },

  landOutlook(ids: number[], target: number) {
    const o = need().outlook((ids ?? []).map(Number), Number(target));
    return { ok: true, note: o ? `${o.word} ${o.price.toFixed(1)} ${o.near} ${o.ahead}` : '' };
  },

  landCanPlace(id: number, x: number, y: number) {
    const why = need().canPlace(id, x, y);
    return { ok: why === null, why: why ?? '' };
  },

  landPlace(id: number, x: number, y: number, face?: number | null) {
    const why = need().canPlace(id, x, y);
    const ok = need().place(id, x, y, face ?? undefined);
    return { ok, why: ok ? '' : why ?? 'Not now: the battle has begun.' };
  },

  landPlaceMany(list: number[][]) {
    const l = need(), rows = Array.isArray(list) ? list.filter((p) => Array.isArray(p)).map((p) => p.map(Number)) : [];
    const no = l.canPlaceMany(rows);
    const ok = no === null && l.placeMany(rows);
    const at = no ? rows.find((p) => p[0] === no.id) : undefined;
    return { ok, why: ok ? '' : no ? cannotGo(no.who, no.why, at ? l.barredBy(no.id, at[1], at[2]) : null) : 'Not now: the battle has begun.', ...(no && no.id >= 0 ? { id: no.id, who: no.who } : {}) };
  },

  landDrawUp(kind: string, ids?: number[] | null) {
    const k = FORMATIONS.find((f) => f === kind);
    if (!k) return { ok: false, why: 'No such formation.', placed: 0 };
    const named = Array.isArray(ids) ? ids.map(Number) : [];
    const r = need().drawUp(k, named);
    // The words are the UI director's (26 November 2026 04:22Z): sentences, "unit" and never "block".
    const dug = r.left.filter((b) => b.why === DUG);
    if (!r.ok) {
      const why = r.none === 'room' ? `Your ground has no room to draw them up ${DRAWN[k]}.`
        : r.none === 'stay' && dug.length === r.left.length && dug.length > 1 ? 'They are all dug in where they stand.'
          : r.none === 'stay' ? cannotGo(r.who ?? '', r.why) : r.why;
      return { ok: false, why, ...(r.id !== undefined ? { id: r.id, who: r.who ?? '' } : {}), placed: 0 };
    }
    const notes: string[] = [];
    if (dug.length === 1) notes.push(`${theName(dug[0].who)} is dug in and stays where it stands.`);
    else if (dug.length > 1) notes.push(`${COUNTED[dug.length] ?? dug.length} of them are dug in and stay where they stand.`);
    if (r.off >= 50) notes.push(`Drawn up ${Math.round(r.off / 10) * 10} m off, on the nearest ground that holds them all.`);
    return { ok: true, why: '', placed: r.placed.length, ...(notes.length ? { note: notes.join(' ') } : {}) };
  },

  landBegin() {
    return { ok: need().begin() };
  },

  landHedges(hedges: Hedge[], gates?: Gate[] | null, solids?: Solid[] | null, decks?: Deck[] | null, trunks?: number[] | null, digs?: number[] | null) {
    const l = need();
    // (the houses and walls first: for the drawn men only, so they go in whether or not the hedges are taken)
    const boxes = Array.isArray(solids) ? l.solids(solids) : 0;
    // (and the bridges' decks, for the drawn vehicles only, before the men are looked at again)
    const over = Array.isArray(decks) ? l.decks(decks) : 0;
    const ok = Array.isArray(hedges) && l.hedges(hedges, Array.isArray(gates) ? gates : []);
    const stems = Array.isArray(trunks) ? { trunks: l.trunks(trunks) } : null;
    // (and the places in its trenches, for the drawn men of the blocks dug in there)
    const places = Array.isArray(digs) ? { digs: l.trenches(digs) } : null;
    return { ok, hedges: l.sim.hedges.length, gates: l.sim.gates.length, solids: boxes, decks: over, ...stems, ...places };
  },

  landResult() {
    return { over: live?.sim.over ?? null };
  },

  landEnd() {
    const over = live?.sim.over ?? null;
    live = null;
    return { over };
  },
};
