// Release 2: the picture steps for the attack card and the army that holds the capital
// (unreal/TheaterCommand/Tools/map_feel/capitalcard.steps.txt), read in the cloud as the Mac will play them.
//
// The steps load a war the campaign playtest saved (France, June 1940: German armies at Aube and at Champagne, both
// beside Paris) and open four attack cards without sending one. A saved war made for a picture stops showing its
// scene when a rules change moves it, so every sentence the steps' notes promise is read here from that save, through
// the doorway the 3D game reads. Where this fails after a join, the notes or the save are out of date, not the Mac.
import { describe, expect, it } from 'vitest';
// @ts-ignore (node's own module: the test reads the step file and the saved war from the tree)
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Line { label: string; value?: string; effect?: string }
interface Card { ids: number[]; pickedIds: number[]; opened: string; mass: string; massIds: number[]; tone: string; verdict: string; lines: Line[] }
interface Seen { id: number; nat: string; name: string; reg: number; canOrder: boolean }
interface View { date: string; human: string; corps: Seen[]; regions: { ctrl: string }[] }

const dir = 'unreal/TheaterCommand/Tools/map_feel/';
const steps = (readFileSync(`${dir}capitalcard.steps.txt`, 'utf8') as string).split('\n').filter((l) => l.trim() && !l.startsWith('#'));
const notes = readFileSync(`${dir}capitalcard.steps.txt`, 'utf8') as string;
const saved = readFileSync(`${dir}capitalcard-fra-jun1940.save.json`, 'utf8') as string;
const open = (): View => { TC.load(saved); return TC.view() as View; };
const place = (name: string): number => (TC.find(name) as { region: number }).region;
/** What the step `select-unit` takes in hand: every corps of the player's that can be ordered in that corps's province. */
const inHand = (v: View, name: string): number[] => {
  const one = v.corps.find((c) => c.nat === v.human && c.name === name)!;
  return v.corps.filter((c) => c.nat === v.human && c.reg === one.reg && c.canOrder).map((c) => c.id);
};
const line = (c: Card, label: string): Line | undefined => c.lines.find((l) => l.label === label);
const said = (text: string): boolean => notes.replace(/\n# ?/g, ' ').replace(/\s+/g, ' ').includes(text);

describe('the step file', () => {
  it('is these thirteen steps: a load, four cards, and each called off', () => {
    expect(steps).toEqual([
      'load\tcapitalcard-fra-jun1940.save.json', 'look-at\tParis near',
      'select-unit\t4th Army', 'order-province\tAube', 'press\tONLY THE CORPS I PICKED', 'close',
      'select-unit\t9th Army', 'order-province\tAube', 'press\tSEND EVERYONE WHO CAN REACH', 'close',
      'select-unit\t9th Army', 'order-province\tChampagne', 'close',
    ]);
    // No month ends and nothing is sent in.
    expect(steps.some((s) => /^end-month|SEND THEM IN/.test(s))).toBe(false);
  });

  it('names the launch word a picture run needs, and where the save lies', () => {
    expect(said('-TheaterScreenSize=medium')).toBe(true);
    expect(said('The saved war lies beside this file.')).toBe(true);
  });
});

describe('the saved war still shows the scene', () => {
  it('France, June 1940: Paris is the capital, five corps hold it, and German armies stand at Aube and at Champagne beside it', () => {
    const v = open();
    expect(v.human).toBe('FRA');
    expect(v.date).toBe('June 1940');
    const paris = place('Paris');
    expect(inHand(v, '4th Army').length).toBe(5);
    expect(v.corps.find((c) => c.name === '4th Army' && c.nat === 'FRA')!.reg).toBe(paris);
    for (const name of ['Aube', 'Champagne']) {
      expect(v.regions[place(name)].ctrl).toBe('GER');
      expect(v.corps.some((c) => c.nat === 'GER' && c.reg === place(name))).toBe(true);
    }
    const south = inHand(v, '9th Army');
    expect(v.corps.filter((c) => south.includes(c.id)).map((c) => c.name).sort()).toEqual(['9th Army', 'Colonial Corps']);
  });

  it('004: the whole of Paris\'s army on Aube: the staff widens it and does not say it left that army at home', () => {
    const v = open();
    const c = TC.previewAttack(inHand(v, '4th Army'), place('Aube'), true) as Card;
    expect(c.pickedIds.length).toBe(5);
    expect(c.opened.startsWith('The staff has brought in every corps the roads will carry. ')).toBe(true);
    expect(c.opened).not.toContain('except');
    expect(line(c, 'The front')?.value).toBe('6 of 7 corps go in');
    expect(line(c, 'Your capital')).toEqual({ label: 'Your capital', value: 'part of its army goes', effect: 'If this attack wins, the troops you send from Paris follow up into Aube, while an enemy army stands in Champagne, beside the city.' });
    expect(said('"6 of 7 corps go in"') && said('"part of its army goes"')).toBe(true);
    expect(said('"If this attack wins, the troops you send from Paris follow up into Aube, while an enemy army stands in Champagne, beside the city."')).toBe(true);
  });

  it('005: back on his own five: the offer to send everyone carries no caution about Paris', () => {
    const v = open();
    const first = TC.previewAttack(inHand(v, '4th Army'), place('Aube'), true) as Card;
    const c = TC.previewAttack(first.pickedIds, place('Aube'), false) as Card;
    expect(c.ids.length).toBe(5);
    expect(line(c, 'The front')?.value).toBe('4 of 5 corps go in');
    expect(line(c, 'Your capital')?.value).toBe('part of its army goes');
    expect(c.mass.startsWith('2 more corps stand within reach. Send everyone the roads will carry, 6 corps in all, ')).toBe(true);
    expect(c.mass).not.toContain('Paris');
    expect(said('"4 of 5 corps go in"') && said('"2 more corps stand within reach. Send everyone the roads will carry, 6 corps in all, ..."')).toBe(true);
  });

  it('008 and 009: the 9th Army on Aube: the staff brings nobody in, the offer says what it would do to Paris, and sending everyone puts the line on the ticket', () => {
    const v = open();
    const c = TC.previewAttack(inHand(v, '9th Army'), place('Aube'), true) as Card;
    expect(c.ids.length).toBe(2);
    expect(c.pickedIds).toEqual([]);
    expect(c.opened).toBe('');
    expect(line(c, 'Your capital')).toBeUndefined();
    expect(c.mass.startsWith('4 more corps stand within reach. Send everyone the roads will carry, 6 corps in all, ')).toBe(true);
    expect(c.mass.endsWith(' That would take your army out of Paris, your capital, while an enemy army stands in Champagne, beside the city.')).toBe(true);
    const all = TC.previewAttack(c.massIds, place('Aube'), false) as Card;
    expect(all.ids.length).toBe(7); // (the two and the five of Paris: the front takes six of them)
    expect(line(all, 'The front')?.value).toBe('6 of 7 corps go in');
    expect(line(all, 'Your capital')?.value).toBe('part of its army goes');
    expect(line(all, 'Your capital')?.effect).toBe('If this attack wins, the troops you send from Paris follow up into Aube, while an enemy army stands in Champagne, beside the city.');
    expect(said('"4 more corps stand within reach. Send everyone the roads will carry, 6 corps in all, ..." ending "That would take your army out of Paris, your capital, while an enemy army stands in Champagne, beside the city."')).toBe(true);
  });

  it('012: the 9th Army on Champagne: a card in red whose staff names the army it left in Paris, and why', () => {
    const v = open();
    const c = TC.previewAttack(inHand(v, '9th Army'), place('Champagne'), true) as Card;
    expect(c.pickedIds.length).toBe(2);
    expect(c.tone).toBe('loss');
    expect(c.opened.startsWith('The staff has brought in every corps the roads will carry, except your army in Paris: it holds your capital, and an enemy army stands in Aube, beside the city. 4 corps go in ')).toBe(true);
    expect(c.mass.endsWith(' That would take your army out of Paris, your capital, while an enemy army stands in Aube, beside the city.')).toBe(true);
    expect(said('"The staff has brought in every corps the roads will carry, except your army in Paris: it holds your capital, and an enemy army stands in Aube, beside the city. 4 corps go in ..."')).toBe(true);
  });

  it('asking for the cards writes nothing: the war is as it was loaded', () => {
    const v = open();
    const before = (TC.save() as { text: string }).text;
    TC.previewAttack(inHand(v, '4th Army'), place('Aube'), true);
    TC.previewAttack(inHand(v, '9th Army'), place('Champagne'), true);
    expect((TC.save() as { text: string }).text).toBe(before);
  });
});
