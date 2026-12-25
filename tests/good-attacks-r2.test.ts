// ATTACKS WORTH MAKING (src/campaign/goodattacks.ts, Rules/moves-attacks.ts; the campaign's sixth round of 24 December
// 2026): the page MOVE THE ARMY lists every enemy province and besieged town the player could take this month, with its
// chance, its corps and its price, and one press orders the safe ones. No corps stands in two rows, nothing the page calls
// safe leaves ground open behind it, and an attack is ordered on the odds it has at that moment.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { roadTo } from '../src/campaign/aims';
import { addCorps, atWar, computeSupply, hostileUnits } from '../src/campaign/game';
import { goalOf } from '../src/campaign/goals';
import { DEAR, DEAR_CORPS, SURE, SURE_LOW, attacksNow, readAgain, type GoodAttack } from '../src/campaign/goodattacks';
import { armiesSeen, sightOf } from '../src/campaign/intel';
import { followers, leftEmpty } from '../src/campaign/leftempty';
import { marchOf, staffMarch } from '../src/campaign/marches';
import { FAIR, OUTWEIGHED, weight } from '../src/campaign/openground';
import { quietArmies } from '../src/campaign/radiosilence';
import { holdsLine, lullKey } from '../src/campaign/round';
import { loadGame, saveGame } from '../src/campaign/save';
import { attackOutlook, orderAttack, stormOutlook, whyNotStormTown } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import { Rng } from '../src/core/rng';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { attacksRow, forgetOpened, worth, worthFighting } from '../unreal/TheaterCommand/Rules/moves-attacks';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Row { title: string; lines: string[]; tones?: string[]; buttons: Button[] }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: Row[] }[] }
interface Did { ok: boolean; note: string; view: { todo: { k: string; t: string; tip: string }[] } }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const game = (): Game => loadGame((TC().save() as { text: string }).text)!;
const page = (): Page => TC().page('moves') as Page;
const act = (what: string): Did => TC().act(what, -1) as Did;
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });

/** A saved war of the picture steps, as the 3D game opens it. */
function open(name: string, change: (g: Game) => void = () => {}): Game {
  TC().load(read(`Tools/map_feel/${name}.save.json`));
  TC().r2Ship(SHIP);
  const g = game(); change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return game();
}
const SOV = 'feel3-sov-dec1941', GER = 'feel4-ger-dec1941';
const byId = (g: Game, ids: number[]): Corps[] => ids.map((id) => g.corps.find((c) => c.id === id)!);
const attacks = (p: Page) => p.sections.find((x) => x.heading.startsWith('ATTACKS WORTH MAKING'));
const all = (p: Page): Button | undefined => p.top.find((b) => b.act === 'strike:all');
const pct = (x: number): number => Math.round(x * 100);

describe('the list of attacks worth making', () => {
  for (const name of [SOV, GER]) {
    it(`${name}: every row can be ordered as it stands, beside all the others`, () => {
      const g = open(name), list = attacksNow(g);
      expect(list.length).toBeGreaterThanOrEqual(4);
      const sent = list.flatMap((x) => x.corps);
      expect(new Set(sent).size).toBe(sent.length); // (no corps in two attacks)
      expect(new Set(list.map((x) => `${x.what}${x.at}`)).size).toBe(list.length);
      for (const x of list) {
        const r = g.regions[x.at], cs = byId(g, x.corps);
        expect(x.chance).toBeGreaterThanOrEqual(FAIR);
        if (x.what === 'attack') {
          expect(hostileUnits(g, r, g.human!).length).toBe(x.foes);
          expect(x.foes).toBeGreaterThan(0);
          for (const c of cs) { expect(r.nb).toContain(c.reg); expect(c.ap).toBeGreaterThan(0); expect(x.from).toContain(c.reg); }
          // The chance on the row is the one the attack's own card gives for the same corps.
          expect(attackOutlook(g, cs, r)!.chance).toBeCloseTo(x.chance, 6);
        } else {
          expect(whyNotStormTown(g, x.at)).toBeNull();
          for (const c of cs) expect(c.reg).toBe(x.at);
          expect(stormOutlook(g, x.at, cs)!.chance).toBeCloseTo(x.chance, 6);
        }
        expect({ ...readAgain(g, x)!, guard: x.guard }).toEqual(x); // (nothing has changed: read again, it is the same attack)
      }
    });

    it(`${name}: what it calls safe is likely, known, and leaves nothing open behind it`, () => {
      const g = open(name), list = attacksNow(g), sure = list.filter((x) => x.sure);
      expect(sure.length).toBeGreaterThanOrEqual(2);
      for (const x of sure) {
        expect(pct(x.chance)).toBeGreaterThanOrEqual(SURE * 100);
        expect(x.lo).toBeGreaterThanOrEqual(SURE_LOW);
        expect(x.report).toBe(false);
        expect(x.bare).toEqual([]);
        if (x.what === 'attack') for (const p of leftEmpty(g, g.human!, byId(g, x.corps), g.regions[x.at]).places) expect(p.stay.length).toBeGreaterThan(0);
      }
      // The safe ones stand first, and each kind the best chance first.
      expect(list.map((x) => x.sure)).toEqual([...sure.map(() => true), ...list.filter((x) => !x.sure).map(() => false)]);
      const falling = (xs: GoodAttack[]): void => { for (let i = 1; i < xs.length; i++) expect(xs[i].chance).toBeLessThanOrEqual(xs[i - 1].chance + 1e-9); };
      expect(sure.length + list.filter((x) => !x.sure).length).toBe(list.length);
      falling(sure);
    });
  }

  it('is empty at peace', () => {
    const g = open(GER);
    g.nations[g.human!].atWar = [];
    expect(attacksNow(g)).toEqual([]);
  });
});

// (The playtest of round six, 24 December 2026: armies told to hold at Warsaw and Lublin were sent into Brest, corps bound for
// Hamburg turned round for it, and fronts that gave their strength to a safe attack fell the same month.)
describe('what the list never touches', () => {
  /** The first sure attack on the page, and the province most of it comes from. */
  const first = (g: Game): { x: GoodAttack; from: number; ids: number[] } => {
    const x = attacksNow(g).find((y) => y.sure && y.what === 'attack')!;
    return { x, from: x.from[0], ids: x.corps.filter((id) => g.corps.find((c) => c.id === id)!.reg === x.from[0]) };
  };
  const sent = (g: Game): Set<number> => new Set(attacksNow(g).flatMap((x) => x.corps));

  it('an army told to hold its line', () => {
    const { from, ids } = first(open(SOV));
    TC().hold(from, true);
    const g = game(), mine = g.corps.filter((c) => c.reg === from && c.nat === 'SOV' && holdsLine(g, c)).map((c) => c.id), before = new Map(g.corps.map((c) => [c.id, c.ap]));
    expect(ids.every((id) => mine.includes(id))).toBe(true);
    expect(mine.some((id) => sent(g).has(id))).toBe(false);
    act('strike:all');
    for (const c of game().corps) if (mine.includes(c.id)) expect([c.id, c.reg, c.ap]).toEqual([c.id, from, before.get(c.id)]);
    // ...but one that holds because this page found it nothing to do is free as soon as there is something.
    const h = open(SOV, (x) => { for (const id of ids) { x.flags[`held:${id}`] = (from + 1) * 2; x.flags[lullKey(id)] = (from + 1) * 2; } });
    expect(ids.some((id) => sent(h).has(id))).toBe(true);
  });

  it('a corps on a march he ordered himself; one the staff sends up is free', () => {
    const { ids } = first(open(SOV)), moscow = game().regions.find((r) => r.name === 'Gorky')!.id;
    TC().move(ids, moscow);
    let g = game();
    const own = ids.filter((id) => marchOf(g, g.corps.find((c) => c.id === id)!) === moscow);
    expect(own.length).toBeGreaterThan(0);
    expect(own.some((id) => sent(g).has(id))).toBe(false);
    act('strike:all');
    g = game();
    for (const id of own) expect(marchOf(g, g.corps.find((c) => c.id === id)!)).toBe(moscow);
    for (const id of own) expect(staffMarch(g, g.corps.find((c) => c.id === id)!)).toBe(false);
    open(SOV);
    act('moves:send');
    g = game();
    const up = g.corps.filter((c) => c.nat === 'SOV' && marchOf(g, c) >= 0);
    expect(up.length).toBeGreaterThan(10);
    expect(up.every((c) => staffMarch(g, c))).toBe(true);
    // (An order of his own to the same corps is his own march again.)
    TC().move([up[0].id], moscow);
    g = game();
    expect(staffMarch(g, g.corps.find((c) => c.id === up[0].id)!)).toBe(false);
  });

  it('an army off the air: an attack would end its silence', () => {
    const { from, ids } = first(open(SOV)), did = act(`silence:hush:${from}`), g = game();
    expect([did.note, quietArmies(g).length]).toEqual([did.note, 1]);
    const quiet = quietArmies(g)[0].corps;
    expect(ids.some((id) => quiet.includes(id))).toBe(true);
    expect(quiet.some((id) => sent(g).has(id))).toBe(false);
    expect(attacks(page())!.text).toContain('Armies you told to hold, armies you put on radio silence and corps you sent somewhere yourself are left out.');
    act('strike:all');
    expect(quietArmies(game())[0].corps).toEqual(quiet);
  });

  /** The enemy's divisions in a province as the map gives them: the middle of the band on his army's flag. */
  const shown = (g: Game, j: number): number => armiesSeen(g).filter((a) => a.reg === j && atWar(g, a.nat, g.human!)).reduce((n, a) => n + (a.est ? (a.est.lo + a.est.hi) / 2 : 0), 0);
  /** The provinces this attack would turn from stronger to no stronger than the enemy beside them, the beaten counted where they can fall back beside them. */
  const turned = (g: Game, x: GoodAttack): number[] => {
    const gone = new Set(followers(g, byId(g, x.corps), g.regions[x.at])), me = g.human!;
    const back = g.regions[x.at].nb.filter((j) => atWar(g, me, g.regions[j].ctrl) && !g.regions[j].units.some((c) => !c.dead && c.nat === me));
    return x.from.filter((id) => {
      const ours = g.regions[id].units.filter((c) => !c.dead && c.nat === me), stay = weight(g, ours.filter((c) => !gone.has(c))), nb = g.regions[id].nb;
      const others = nb.reduce((n, j) => n + (j === x.at ? 0 : shown(g, j)), 0), most = others + (back.some((j) => nb.includes(j)) ? shown(g, x.at) : 0);
      return [others, most].some((foe) => foe > 0.01 && weight(g, ours) > foe + 0.01 && stay < foe - 0.01);
    });
  };

  it('the strength of a front that is the stronger today', () => {
    for (const name of [SOV, GER]) {
      const g = open(name);
      for (const x of attacksNow(g)) if (x.what === 'attack') expect([x.at, x.sure ? turned(g, x) : []]).toEqual([x.at, []]);
    }
    // (Vologda, 76% with three corps: of the four at Yaroslavl the 7 divisions at Kalinin and Vologda's own beaten would find too few.)
    const g = open(SOV), vologda = attacksNow(g).find((x) => g.regions[x.at].name === 'Vologda')!, yaroslavl = g.regions.find((r) => r.name === 'Yaroslavl')!.id;
    expect(vologda.chance).toBeGreaterThan(SURE);
    expect([vologda.sure, vologda.thin, turned(g, vologda)]).toEqual([false, [yaroslavl], [yaroslavl]]);
    expect(attacks(page())!.rows.find((r) => r.title.startsWith('Vologda'))!.lines.at(-1)).toBe('It would leave Yaroslavl no stronger than the enemy who would then stand beside it, so it is yours to call.');
    // Two corps more at Yaroslavl, and the same attack is safe: some go, and enough stay.
    const h = open(SOV, (s) => { for (const n of ['a', 'b']) addCorps(s, 'SOV', `Test guard ${n}`, 'inf', 3, 'Yaroslavl', {}); }), now = attacksNow(h).find((x) => x.at === vologda.at)!;
    expect([now.sure, now.thin, turned(h, now)]).toEqual([true, [], []]);
  });

  it('a place next door to a far stronger enemy: a win would only put the force in front of it', () => {
    // (September 1940: Mersa Matruh at about 90% with 1.1 divisions, and 6.1 Italian ones at Sidi Barrani beside it.)
    const stand = (g: Game, x: GoodAttack): number => weight(g, followers(g, byId(g, x.corps), g.regions[x.at]));
    const near = (g: Game, x: GoodAttack): number => g.regions[x.at].nb.reduce((n, j) => n + shown(g, j), 0);
    for (const name of [SOV, GER]) {
      const g = open(name);
      for (const x of attacksNow(g)) if (x.what === 'attack') expect([x.at, !!x.trap && x.sure, near(g, x) > OUTWEIGHED * stand(g, x) + 0.01]).toEqual([x.at, false, !!x.trap]);
    }
    // Two worn Italian corps at Mersa Matruh, and the two British ones of El Alamein: a safe attack while nobody stands behind it.
    const matruh = (host: number): { x: GoodAttack; press: string[]; line: string } => {
      const g = open('feel3-uk-nov1940', (s) => {
        for (const c of s.regions.find((r) => r.name === 'Mersa Matruh')!.units) c.str = 0.3;
        if (host) addCorps(s, 'ITA', 'Test host', 'inf', host, 'Sidi Barrani', {});
      });
      const p = page(), x = attacksNow(g).find((q) => g.regions[q.at].name === 'Mersa Matruh')!;
      return { x, press: p.top.map((b) => b.label), line: attacks(p)!.rows.find((r) => r.title.startsWith('Mersa Matruh'))!.lines.at(-1)! };
    };
    const alone = matruh(0), weak = matruh(2), strong = matruh(6);
    expect([alone, weak].map(({ x, press }) => [x.sure, x.trap, press.includes('ATTACK MERSA MATRUH')])).toEqual([[true, undefined, true], [true, undefined, true]]);
    expect([strong.x.sure, strong.x.trap, strong.press.some((l) => l.startsWith('ATTACK'))]).toEqual([false, { behind: strong.x.from }, false]);
    expect(strong.x.chance).toBe(weak.x.chance);
    expect(strong.line).toBe('More than twice their weight of the enemy stands next door to Mersa Matruh, and may drive them out again with nobody left at El Alamein behind them, so it is yours to call.');
  });

  it('a dear win: it stands on the list with its price, for him to call', () => {
    for (const name of [SOV, GER]) for (const x of attacksNow(open(name))) if (x.sure && x.won !== null) expect(x.won).toBeLessThan(Math.min(DEAR, DEAR_CORPS * x.corps.length));
    // (Germany, once its three sieges are over: Latvia at 72%, for about 68,000 men.)
    open(GER);
    act('strike:all');
    const g = game(), latvia = attacksNow(g).find((x) => g.regions[x.at].name === 'Latvia')!;
    expect(Math.round(latvia.chance * 100)).toBeGreaterThanOrEqual(SURE * 100);
    expect([latvia.dear, latvia.sure]).toEqual([true, false]);
    const line = (): string => attacks(page())!.rows.find((r) => r.title.startsWith('Latvia'))!.lines.at(-1)!;
    // (With two reasons the row has the graver one: here a stronger enemy next door as well.)
    expect(line()).toBe('More than twice their weight of the enemy stands next door to Latvia, and may drive them out again, so it is yours to call.');
    const near = new Set(g.regions[latvia.at].nb.flatMap((j) => g.regions[j].units).filter((c) => c.nat === 'SOV').map((c) => c.id));
    g.corps = g.corps.filter((c) => !near.has(c.id));
    for (const j of g.regions[latvia.at].nb) g.regions[j].units = g.regions[j].units.filter((c) => !near.has(c.id));
    TC().load(saveGame(g)); TC().r2Ship(SHIP);
    expect(line()).toBe('It is dear even if it is won, so it is yours to call.');
  });
});

describe('the page MOVE THE ARMY', () => {
  it('shows a row an attack with chance, corps, price and two presses, and says why one is left to him', () => {
    const g = open(SOV), list = attacksNow(g), p = page(), part = attacks(p)!, sure = list.filter((x) => x.sure);
    expect(p.headline).toMatch(new RegExp(`^${list.length} attacks look worth making\\.`));
    expect(p.sections[0]).toBe(part); // (what he would look for first stands first)
    expect(part.rows.length).toBe(Math.min(8, list.length));
    expect(all(p)!.label).toBe(`ATTACK AT ${sure.length} PLACES`);
    expect(p.top[0].act).toBe('strike:all');
    list.forEach((x, i) => {
      const row = part.rows[i], key = `strike:${x.what === 'storm' ? 's' : 'a'}${x.at}`;
      expect(row.title).toMatch(/ {2}\u00B7 {2}(about \d+%|\d+ to \d+%)$/);
      expect(row.title.startsWith('Storm ')).toBe(x.what === 'storm');
      // (Above who goes, what is to be won there: only where there is something.)
      const from = row.lines.findIndex((l) => l.startsWith(`${x.corps.length} corps`));
      expect([from === 0 || from === 1, row.tones!.length]).toEqual([true, row.lines.length]);
      expect(row.buttons.map((b) => [b.label, b.act])).toEqual(x.what === 'storm' ? [['STORM IT', key], ['PICK UP THE ARMY', `goto:army:${x.from[0]}`]] : [['ATTACK', key], ['OPEN ITS CARD', `goto:attack:${x.from[0]}:${x.at}:${x.corps.join('.')}`]]);
      expect(row.lines.some((l) => /yours to call\.$/.test(l))).toBe(!x.sure);
      // What it costs if it is won, and what if it is not.
      if (x.what === 'attack') expect(row.lines[from + 1]).toMatch(/^Likely to cost you about [\d,]+ men if it is won, [\d,]+ if it is thrown back\.$/);
    });
    const bill = Number(/Likely to cost you about ([\d,]+) men in all\./.exec(all(p)!.tip)![1].replace(/,/g, ''));
    expect(Math.abs(bill - sure.reduce((n, x) => n + (x.won ?? 0), 0))).toBeLessThan(60);
    expect(part.text).toContain('Armies you told to hold and corps you sent somewhere yourself are left out.');
  });

  it('says above who goes what is to be won there, and what he plays for there; nothing for plain ground', () => {
    const g = open(SOV), list = attacksNow(g), rows = attacks(page())!.rows, row = (name: string): string[] => rows.find((r) => r.title.startsWith(name))!.lines;
    const factories = g.regions.find((r) => r.name === 'Orel')!.fac;
    expect(factories).toBe(1);
    expect(row('Orel')[0]).toBe('To win back: a factory.');
    // Berlin is what the long campaign asks for, and Uman the first province of the shortest way there.
    expect(goalOf(g, 'SOV', 'long')!.hold).toContain('Berlin');
    const way = roadTo(g, 'SOV', g.byName.Berlin)!;
    expect(way.next.name).toBe('Uman');
    expect(row('Uman')[0]).toBe(`The first of ${way.marches} marches on the road to Berlin, which your long campaign asks for.`);
    expect(row('Vologda')[0]).toMatch(/^\d+ corps from /);
    // A capital says whose it is.
    expect(worth(g, g.byName.Helsinki.id)).toBe("To win: Finland's capital and a factory.");
    expect(worth(g, g.byName.Berlin.id)).toMatch(/^To win: Germany's capital(,| and) .*\.$/);
  });

  it('names the next largest every other month, so a battle he leaves alone is not named for ever', () => {
    // (The playtest of 24 December 2026, third look: Helsinki in 31 of 57 months of the Soviet war.)
    const row = (at: number, foes: number, chance: number): GoodAttack => ({ what: 'attack', at, foes, chance, corps: [1, 2, 3] }) as unknown as GoodAttack;
    const three = [row(5, 2, 0.6), row(6, 4, 0.5), row(7, 3, 0.8)], all = (): boolean => true, said = (list: GoodAttack[], turn: number, field = all as (x: GoodAttack) => boolean) => { const w = worthFighting(list, turn, field); return w && [w.it.at, w.first]; };
    expect(said(three, 10)).toEqual([6, true]);
    expect(said(three, 11)).toEqual([7, false]);
    expect(said(three, 12)).toEqual([6, true]);
    // Alone, or with no other that has a field of its own, it is the biggest every month; a walkover is none.
    expect(said([three[1]], 11)).toEqual([6, true]);
    expect(said(three, 11, (x) => x.at === 7)).toEqual([7, true]);
    expect(said([row(6, 4, 0.95)], 10)).toBeNull();
    // The sentence on the row.
    const lines = (turn: number): string[] => { const g = open(GER); g.turn = turn; return attacks(page())!.rows.flatMap((r) => r.lines.filter((l) => / battle here that could go either way\./.test(l))); };
    const at = open(GER).turn + (open(GER).turn % 2);
    expect(lines(at)).toHaveLength(1);
    expect(lines(at)[0]).toMatch(/^The biggest battle here/);
    expect(lines(at + 1)).toHaveLength(1);
    expect(lines(at + 1)[0]).toMatch(/^(A big|The biggest) battle here/);
  });

  it('names the biggest battle that could go either way, once, and opens its card with the row\'s own corps', () => {
    for (const name of [SOV, GER]) {
      const g = open(name), list = attacksNow(g).slice(0, 8), part = attacks(page())!, big = /^The biggest battle here that could go either way\. To command it yourself, open its card( before you order them all)?\.$/;
      const at = part.rows.findIndex((r) => r.lines.some((l) => big.test(l)));
      expect(part.rows.filter((r) => r.lines.some((l) => /^The biggest battle/.test(l)))).toHaveLength(1);
      const open45 = list.filter((x) => x.what === 'attack' && pct(x.chance) >= 45 && pct(x.chance) <= 85);
      expect(open45).toContain(list[at]);
      expect(list[at].foes).toBe(Math.max(...open45.map((x) => x.foes)));
      // The ground has a field of its own for these corps, as the card asks (CampaignPlayerController::WeighFieldOffer).
      expect((TC().battleLook(list[at].corps, list[at].at) as { ticket: unknown }).ticket).toBeTruthy();
      // The card reads the corps of the row and nobody else: the same chance, and no army beside them brought in by the staff.
      const card = TC().previewAttack(list[at].corps, list[at].at, false) as { ids: number[]; chancePct: number };
      expect([...card.ids].sort((a, b) => a - b)).toEqual([...list[at].corps].sort((a, b) => a - b));
      expect(Math.abs(card.chancePct - pct(list[at].chance))).toBeLessThanOrEqual(1);
    }
    // The 3D side of that press: the army at the first number in hand, the corps named after the second, and the card without the staff's widening.
    const cpp = read('Source/TheaterCommand/Campaign/CampaignPlayerController.cpp'), way = cpp.slice(cpp.indexOf('Parts[1] == TEXT("attack") && Parts.Num() >= 5 && PickUpArmyIn(Number)'));
    expect(way.slice(0, 1200)).toMatch(/FCString::Atoi\(\*Parts\[3\]\);[\s\S]*Parts\[4\]\.ParseIntoArray\(Named, TEXT\("\."\)\);[\s\S]*bAttack[\s\S]*PickedCorps\.Reset\(\);[\s\S]*OpenFaceOffAside\(Enemy, false\);/);
  });

  it('no win is automatic: an attack the list calls safe is lost about as often as its chance says', () => {
    // (Brian, 25 December 2026, with his yes to the list: "I don't want it to be an automatic win if he predicts it".)
    open(SOV);
    const text = (TC().save() as { text: string }).text, sure = attacksNow(game()).filter((x) => x.sure && x.what === 'attack').slice(0, 2), N = 30;
    expect(sure.length).toBeGreaterThan(0);
    for (const x of sure) {
      let won = 0;
      for (let i = 0; i < N; i++) {
        const g = loadGame(text)!;
        g.rng = new Rng(1000 + i * 7919);
        computeSupply(g);
        if (orderAttack(g, x.corps.map((id) => g.corps.find((c) => c.id === id)!), g.regions[x.at])?.taken) won++;
      }
      // (Thirty throws: within a fifth of the chance on the row, and never all of them.)
      expect(won).toBeLessThan(N);
      expect(Math.abs(won / N - x.chance)).toBeLessThan(0.2);
    }
    expect(attacks(page())!.text).toContain("The chance is your staff's estimate, not a promise: every attack is a battle of its own, and some will be thrown back.");
  });

  it('orders one attack from its row, with exactly the corps it names', () => {
    const g = open(SOV), x = attacksNow(g).find((y) => y.what === 'attack' && y.sure)!, sent = new Set(x.corps);
    const before = new Map(g.corps.map((c) => [c.id, c.ap]));
    const did = act(`strike:a${x.at}`), h = game();
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/It cost you [\d,]+ men/);
    // (Corps that did not go have their month still before them; those that went have used it.)
    for (const c of h.corps) if (!sent.has(c.id) && c.nat === h.human) expect(c.ap).toBe(before.get(c.id));
    for (const c of h.corps) if (sent.has(c.id) && !c.dead) expect(c.ap).toBeLessThan(before.get(c.id)!);
    // The page keeps what it came to for the rest of the month.
    expect(attacks(page())!.text).toContain(did.note.slice(0, 40));
  });

  it('orders every safe one at one press and leaves the rest alone', () => {
    const g = open(GER), list = attacksNow(g), sure = list.filter((x) => x.sure), rest = list.filter((x) => !x.sure);
    expect(rest.length).toBeGreaterThan(0);
    const did = act('strike:all'), h = game();
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/^\d attacks: /);
    expect(did.note).toMatch(/of your men lost, [\d,]+ of theirs\./);
    const told = (did.note.match(/^(\d) attacks/)?.[1] ?? '0'), left = did.note.match(/Not ordered at (.*?):/);
    expect(Number(told) + (left ? left[1].split(/, | and /).length : 0)).toBe(sure.length);
    for (const x of rest) for (const id of x.corps) { const a = g.corps.find((c) => c.id === id)!, b = h.corps.find((c) => c.id === id)!; expect(b.reg).toBe(a.reg); expect(b.ap).toBe(a.ap); }
  });

  it('names no place as "not ordered" that it still calls safe', () => {
    for (const name of [SOV, GER]) {
      open(name);
      const left = act('strike:all').note.match(/Not ordered at (.*?):/)?.[1] ?? '', g = game();
      for (const x of attacksNow(g)) if (x.sure) expect(left).not.toContain(g.regions[x.at].name);
    }
  });

  it('answers a press that has gone stale in words, and orders nothing', () => {
    open(SOV);
    const before = (TC().save() as { text: string }).text, did = act('strike:a0');
    expect(did.ok).toBe(false);
    expect(did.note).toMatch(/no longer worth making/);
    expect((TC().save() as { text: string }).text).toBe(before);
  });

  it('has no such part at peace', () => {
    open(GER, (g) => { for (const n of Object.values(g.nations)) { if (n.atWar.includes(g.human!)) n.atWar = n.atWar.filter((x) => x !== g.human); } g.nations[g.human!].atWar = []; });
    const p = page();
    expect(attacks(p)).toBeUndefined();
    expect(all(p)).toBeUndefined();
  });
});

describe("the chief's list", () => {
  const row = (d: Did) => d.view.todo.find((t) => t.t === 'GROUND YOU COULD TAKE THIS MONTH');
  const view = (): Did['view'] => TC().view() as Did['view'];
  it('names the safe attacks of the month, and drops them once they are ordered', () => {
    const g = open(GER), sure = attacksNow(g).filter((x) => x.sure);
    const t = view().todo.find((x) => x.t === 'GROUND YOU COULD TAKE THIS MONTH')!;
    expect(t.k).toBe('page:moves');
    expect(t.tip).toContain('70% or better');
    expect(sure.length).toBeGreaterThan(0);
    expect(row(act('strike:all'))).toBeUndefined();
  });

  it('keeps to the month as it opened, until the war\'s switches are set: then the front is read again', () => {
    const g = open(SOV), tikhvin = g.regions.find((r) => r.name === 'Tikhvin')!;
    const said = (): string => attacksRow(g, true)!.tip;
    expect(said()).toContain('Viipuri, Uman and Tikhvin');
    for (let i = 0; i < 4; i++) addCorps(g, 'GER', `Test wall ${i}`, 'inf', 3, tikhvin.name, {});
    computeSupply(g);
    expect(attacksNow(g).some((x) => x.at === tikhvin.id && x.sure)).toBe(false);
    expect(said()).toContain('Tikhvin');
    forgetOpened();
    expect(said()).not.toContain('Tikhvin');
    expect(attacksRow(g, false)).toBeNull();
  });

  it('has its row in the month he declares the war', () => {
    const g = open(SOV), foes = g.nations.SOV.atWar;
    g.nations.SOV.atWar = [];
    expect(attacksRow(g, true)).toBeNull();
    g.nations.SOV.atWar = foes;
    expect(attacksRow(g, true)!.tip).toContain('Viipuri');
  });

  it('is silent where no attack is safe', () => {
    // Every corps has had its month, and every one that stood round a town is gone from it.
    const g = open(GER, (x) => { for (const c of x.corps) if (c.nat === x.human) { c.ap = 0; if (atWar(x, x.human!, x.regions[c.reg].ctrl)) { x.regions[c.reg].units = x.regions[c.reg].units.filter((u) => u !== c); } } x.corps = x.corps.filter((c) => !(c.nat === x.human && atWar(x, x.human!, x.regions[c.reg].ctrl))); });
    expect(attacksNow(g)).toEqual([]);
    expect(view().todo.some((x) => x.t === 'GROUND YOU COULD TAKE THIS MONTH')).toBe(false);
    expect(all(page())).toBeUndefined();
  });
});
