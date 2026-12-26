// The cabinet heeds the alarm (government.ts cabinetAlarmOn), after the campaign playtest of 24 December 2026, find 12: in
// December 1939 a player's Finland was told "Take Belomorsk" by its cabinet on the card that said "Finland can fall next
// month". Every war here is started and played month by month as the 3D game does it, on the seeds where the playtest's
// quarrel comes: the Soviet attack in November 1939, the alarm in December.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { aimView, judgeAims, layAim } from '../src/campaign/aims';
import { redAlarm } from '../src/campaign/danger';
import { setAsideInAlarm, setCabinetAlarm } from '../src/campaign/government';
import { quietRowClass } from '../src/campaign/quiet';
import { loadGame } from '../src/campaign/save';
import type { Directive, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Todo { k: string; t: string; tip: string; tone?: number }
interface View { date: string; todo: Todo[]; seal: { region: number; left: number } | null; cabinetAlarm: boolean }
interface Page { sections: { heading: string; rows: { title: string; lines: string[]; buttons: { label: string; act: string }[] }[] }[]; top: { label: string }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text())! as Game;
const view = (): View => TC().view() as View;
const dir = (g: Game): Directive | undefined => g.nations.FIN.gov?.dir;
const row = () => (TC().page('cabinet') as Page).sections[0].rows[0];
const cabinetRow = (): Todo | undefined => view().todo.find((r) => r.k === 'page:cabinet');
const news = (g: Game, re: RegExp): string[] => g.headlines.filter((h) => h.turn === g.turn && re.test(h.text)).map((h) => h.text);

const ID = 'cabinetalarmrule';
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true' && m[2] !== 'quickbuildrule') SHIP.push(m[2]);
// (Without Quick building: these scenes are months of one war, found by playing it, in which the alarm comes and goes. With
// it the Soviet Union has other divisions at the frontier and the alarm stands in other months.)
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; });

function start(human: string | null, seed: number, ship = SHIP): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human, view: 'grand', seed, world: true, level: door.level, depth: door.depth, ship });
  TC().r2Ship(ship);
}
const without = SHIP.filter((id) => id !== ID);
const months = (n: number): void => { for (let i = 0; i < n; i++) TC().endMonth(); };

describe('the cabinet heeds the alarm', () => {
  it('asks for the capital to be held, not for Belomorsk, on the card that says Finland can fall next month', () => {
    start('FIN', 1);
    expect(view().cabinetAlarm).toBe(true);
    months(3);
    const g = game(), d = dir(g)!;
    expect(view().date).toBe('December 1939');
    expect(redAlarm(g, 'FIN')).toBe(true);
    expect(d).toMatchObject({ kind: 'hold', title: 'Hold Helsinki', region: g.nations.FIN.capital, capital: 6 });
    expect(d.text).toContain('Finland is in danger, so the war cabinet asks for one thing only: hold Helsinki to the end of April 1940.');
    expect(cabinetRow()?.t).toBe('A NEW DIRECTIVE');
    expect(news(g, /^A directive from the war cabinet: /)).toHaveLength(1);
    // (Seen on the Mac, 25 December 2026: the next aim laid beside it was still "Take Belomorsk".) The aim is the same as the cabinet's.
    expect(aimView(g, 'FIN')).toMatchObject({ state: 'open', id: 'hold', title: 'Hold Helsinki' });
    // One that sent him out before the alarm is set aside for it, without blame; so is a town to win back that nothing of his reaches.
    for (const [n, town, why] of [[2, 'Belomorsk', 'your own country is in danger'], [1, 'Stalingrad', 'no road or ship of yours reaches it now']] as const) {
      const h = game(), told = h.headlines.length;
      Object.assign(h.flags, { 'aim:row': n, 'aim:at': h.byName[town].id, 'aim:laid': h.turn - 1, 'aim:by': h.turn + 6 });
      expect(aimView(h, 'FIN').state).toBe('open');
      expect(judgeAims(h, 'FIN')).toBeNull();
      expect(h.headlines.slice(told).map((x) => x.text)).toEqual([`Finland's next aim "${n === 1 ? 'Take back' : 'Take'} ${town}" is set aside: ${why}.`]);
      expect([h.flags['aim:end'], h.flags['aim:won'] ?? 0, layAim(h, 'FIN')]).toEqual([4, 0, 'Hold Helsinki']);
    }
    // Held through its months with the enemy never at the town, it is withdrawn at no cost; the same job is not asked for
    // twice running, and no town is asked for while the alarm stands.
    let asked = '';
    for (let i = 0; i < 7; i++) {
      months(1);
      const now = game(), x = dir(now);
      if (redAlarm(now, 'FIN') && x) expect(['take', 'relief']).not.toContain(x.kind);
      asked += x ? 'h' : '-';
      expect(now.nations.FIN.gov!.missed).toBe(0);
    }
    // (Since the army at the gates is weighed, 26 December 2026, the alarm goes out in the months it is too weak to attack: then, two months on, the cabinet may ask for Helsinki again.)
    expect(asked).toBe('hhhh--h');
  }, 240000);

  it('switched off, the cabinet asks as it always did, and the war is the one a build without the rule plays', () => {
    start('FIN', 1, without);
    months(3);
    expect(view().cabinetAlarm).toBe(false);
    const g = game();
    expect(redAlarm(g, 'FIN')).toBe(true);
    expect(dir(g)).toMatchObject({ kind: 'take', title: 'Take Belomorsk' });
    const plain = text();
    start('FIN', 1);
    expect((TC().act(`${ID}:off`) as { ok: boolean }).ok).toBe(true);
    months(3);
    const off = JSON.parse(text()) as { flags: Record<string, unknown> };
    // (the one thing the ship list writes in every war it meets: that it has offered the switch)
    expect(off.flags[`r2:${ID}`]).toBe(1);
    delete off.flags[`r2:${ID}`];
    expect(JSON.stringify(off)).toBe(JSON.stringify(JSON.parse(plain)));
  }, 240000);

  it('a town asked for before the alarm is set aside while it stands, its clock still, and runs on afterwards', () => {
    // An older war that takes the switch in January, with Belomorsk already asked for.
    start('FIN', 2, without);
    months(4);
    expect(view().date).toBe('January 1940');
    expect(dir(game())).toMatchObject({ title: 'Take Belomorsk', due: 8 });
    expect((TC().act(`${ID}:on`) as { note: string }).note).toMatch(/^The cabinet heeds the alarm: from your next month on, while your country can fall next month, the war cabinet asks for no enemy town\./);
    expect(view().seal).toMatchObject({ left: 4 });
    // February and March: the alarm stands.
    for (const first of [true, false]) {
      months(1);
      const g = game();
      expect(redAlarm(g, 'FIN')).toBe(true);
      expect(dir(g)!.due - g.turn + 1).toBe(3);
      expect(cabinetRow()).toMatchObject({ t: 'THE DIRECTIVE IS SET ASIDE', tip: 'Take Belomorsk. Set aside while Helsinki is in danger: its clock does not run, and it cannot be held against you. Open THE CABINET.' });
      expect(cabinetRow()!.tone).toBeUndefined();
      expect(quietRowClass(cabinetRow()!).key).toBeNull(); // (the alarm stops a run of quiet months, not this)
      const r = row();
      expect(r.title).toBe('Take Belomorsk  \u00B7  set aside');
      expect(r.lines).toContain('Set aside while Helsinki is in danger: its clock does not run, and it cannot be held against you.');
      expect(r.lines).toContain('Set by the war cabinet. Once the danger has passed you have 3 months to do it.');
      expect(r.lines.join(' ')).not.toMatch(/by the end of|Ignored:|attack card (?:reads|gives)/);
      expect(r.buttons.map((b) => b.label)).toContain('GIVE IT UP');
      expect(view().seal).toBeNull();
      // Told once, the month it begins.
      expect(news(g, /set aside while/)).toEqual(first ? ["The war cabinet's directive is set aside while Helsinki is in danger: Take Belomorsk. Its clock does not run until the danger has passed."] : []);
    }
    // A save read back in stands as it stood.
    const saved = text();
    TC().load(saved);
    expect(cabinetRow()?.t).toBe('THE DIRECTIVE IS SET ASIDE');
    // April: the alarm is over. Two months were not counted: three are left, and its words give the new last month.
    months(1);
    const g = game();
    expect(redAlarm(g, 'FIN')).toBe(false);
    expect(dir(g)).toMatchObject({ title: 'Take Belomorsk', due: 10 });
    expect(dir(g)!.held).toBeUndefined();
    expect(dir(g)!.text).toContain('by the end of June 1940');
    expect(news(g, /stands again/)).toEqual(["The danger has passed, and the war cabinet's directive stands again: Take Belomorsk, by the end of June 1940."]);
    expect(row().title).toBe('Take Belomorsk  \u00B7  3 months left');
    expect(view().seal).toMatchObject({ left: 3 });
    // Switched off while it is set aside, it stands again at once with the months it had.
    TC().load(saved);
    TC().act(`${ID}:off`);
    expect(row().title).toBe('Take Belomorsk  \u00B7  3 months left');
  }, 240000);

  it('one whose last month ran out as the alarm came is not held against him, and has that month when the danger is past', () => {
    start('FIN', 2, without);
    months(7);
    expect(view().date).toBe('April 1940');
    expect(redAlarm(game(), 'FIN')).toBe(false);
    expect(cabinetRow()?.t).toBe('A DIRECTIVE IS DUE THIS MONTH');
    const due = text();
    months(1);
    expect(dir(game())).toBeUndefined();
    expect(game().nations.FIN.gov!.missed).toBe(1);
    TC().load(due);
    TC().act(`${ID}:on`);
    months(1);
    const g = game();
    expect(redAlarm(g, 'FIN')).toBe(true);
    expect(g.nations.FIN.gov!.missed).toBe(0);
    expect(dir(g)!.due).toBe(g.turn);
    expect(row().lines).toContain('Set by the war cabinet. Once the danger has passed you have 1 month to do it.');
  }, 240000);

  it('a town asked for this very month, before the month had finished opening, is taken back unseen for the capital', () => {
    // (The cabinet sits before the month's drafts and losses are in: the alarm can come between the two.)
    start('FIN', 1, without);
    months(3);
    const g = game();
    expect(dir(g)!.title).toBe('Take Belomorsk');
    setCabinetAlarm(g, true);
    setAsideInAlarm(g);
    expect(dir(g)).toMatchObject({ kind: 'hold', title: 'Hold Helsinki' });
    expect(news(g, /Belomorsk/).filter((t) => /directive/.test(t))).toEqual([]);
    expect(news(g, /^A directive from the war cabinet: /)).toHaveLength(1);
    expect(g.nations.FIN.gov!.log.filter((l) => l.turn === g.turn).map((l) => l.text)).toEqual(['Directive: Hold Helsinki.']);
  }, 240000);

  it('a war nobody plays is the same save with the rule on or off', () => {
    const played = (ship: string[]): string => {
      start(null, 1, ship);
      months(5);
      const o = JSON.parse(text()) as { flags: Record<string, unknown> };
      delete o.flags[`r2:${ID}`];
      delete o.flags.cabAlarm;
      return JSON.stringify(o);
    };
    expect(played(SHIP)).toBe(played(without));
  }, 240000);

  it('ships on, as a campaign rule of the ship list, and OPTIONS has its row with its words under THIS WAR', () => {
    expect(cpp).toMatch(/\{ TEXT\("cabinetalarm"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("cabinetalarmrule"\), true, TEXT\("[^"]+"\), false \},/);
    // (A rule row of the ship list only switches the rule on: the row he reads is the controller's, as its neighbours'.)
    const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/Campaign/${f}`, import.meta.url), 'utf8') as string;
    const controller = src('CampaignPlayerController.cpp');
    expect(controller).toMatch(/Add\(TEXT\("cabinetalarmrule"\), TEXT\("The cabinet heeds the alarm"\), TEXT\("While your country can fall next month, [^"]+"\),\s+Now\.bCabinetAlarm \? TEXT\("ON"\) : TEXT\("OFF"\), Now\.bCabinetAlarm\);/);
    expect(controller).toContain('Id == TEXT("cabinetalarmrule") || ');
    expect(controller).toContain('Id == TEXT("cabinetalarmrule") ? Now.bCabinetAlarm : ');
    expect(src('CampaignSession.cpp')).toContain('Object->TryGetBoolField(TEXT("cabinetAlarm"), Out.bCabinetAlarm);');
    expect(src('CampaignView.h')).toMatch(/\tbool bCabinetAlarm = false;/);
    expect(src('CampaignOptionShelves.h')).toContain('{ TEXT("cabinetalarmrule"), TEXT("war") }');
    expect(SHIP).toContain(ID);
  });
});
