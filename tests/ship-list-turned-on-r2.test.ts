// Every campaign rule that the 3D's ship list has ON is one the bridge can turn on in a war (Rules/campaign-bridge.ts,
// R2_SHIP). A row without a line there is ON in the list and off in every war he plays, and no other test says so: found
// on 26 December 2026, when Peace at a price came into the joined line without its line.
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';

const HERE = 'unreal/TheaterCommand/';
const LIST: string = readFileSync(`${HERE}Source/TheaterCommand/Release2Ship.cpp`, 'utf8');
const BRIDGE: string = readFileSync(`${HERE}Rules/campaign-bridge.ts`, 'utf8');

/** The rules named by rows of the kind CampaignRule that ship ON, by the id OPTIONS presses them with. */
const ON: string[] = [...LIST.matchAll(/^\t\t\{ TEXT\("\w+"\), EKind::CampaignRule, (?:TEXT\("(?:[^"\\]|\\.)*"\), ){2}TEXT\("([\w:]+)"\), true,/gm)].map((m) => m[1]);
const TABLE: string = BRIDGE.slice(BRIDGE.indexOf('const R2_SHIP'), BRIDGE.indexOf('\n};', BRIDGE.indexOf('const R2_SHIP')));
const KNOWN = new Set([...TABLE.matchAll(/^ {2}'?([\w:]+)'?: \(s\)/gm)].map((m) => m[1]));

describe('the ship list and the wars', () => {
  it('reads the list and the table', () => {
    expect(ON.length).toBeGreaterThan(80);
    expect(KNOWN.size).toBeGreaterThanOrEqual(ON.length);
  });

  it('can turn on every rule that ships ON', () => {
    expect(ON.filter((id) => !KNOWN.has(id))).toEqual([]);
  });
});
