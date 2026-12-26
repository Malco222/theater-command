// A war saved before the words changed, read in American spelling: the names of its corps, its news, its reports and
// its nicknames. Names are looked up in the rules' tables (which division joined which corps), so a saved name must say
// what the tables say now. Carried in the campaign's bundle; it changes texts only, never a key, a number or an order.

import { wordPlaces, putWords, playerReads, respell, spellsBritish } from './speller.mjs';

const NATION_CODE = /^(?:UK|[A-Z]{3})$/;

/** The save's text with its words respelt; the very same text where there was nothing to change. */
export function oldWar(text) {
  let war;
  try { war = JSON.parse(text); } catch { return text; }
  if (!war || typeof war !== 'object') return text;
  // First the names of the units that keep the British spelling, so that the news of a battle says them as their own cards do.
  const named = new Set();
  let changed = false;
  const nameOut = (x, nat) => {
    if (Array.isArray(x)) { for (const y of x) if (y && typeof y === 'object') nameOut(y, nat); return; }
    const own = typeof x.nat === 'string' ? x.nat : nat;
    if (spellsBritish(own)) for (const k of ['name', 'was', 'from', 'joins']) if (typeof x[k] === 'string' && respell(x[k]) !== respell(x[k], own)) named.add(x[k]);
    for (const k of Object.keys(x)) if (x[k] && typeof x[k] === 'object') nameOut(x[k], NATION_CODE.test(k) ? k : own);
  };
  nameOut(war, undefined);
  const say = (s, nat) => {
    if (!playerReads(s)) return s;
    let where = wordPlaces(s, nat);
    if (!where.length) return s;
    // (a sentence is not a name: only the units' own names in it keep their spelling)
    if (named.size) for (const name of named) for (let at = s.indexOf(name); at >= 0; at = s.indexOf(name, at + 1)) where = where.filter(([a, b]) => b <= at || a >= at + name.length);
    if (!where.length) return s;
    changed = true;
    return putWords(s, where);
  };
  const go = (x, nat) => {
    if (Array.isArray(x)) { for (let i = 0; i < x.length; i++) if (typeof x[i] === 'string') x[i] = say(x[i], nat); else if (x[i] && typeof x[i] === 'object') x[i] = go(x[i], nat); return x; }
    const own = typeof x.nat === 'string' ? x.nat : nat;
    let moved = null;
    for (const k of Object.keys(x)) {
      const v = x[k];
      if (typeof v === 'string') x[k] = say(v, NATION_CODE.test(k) ? k : /^(?:text|note|line|detail|why)$/.test(k) ? undefined : own);
      else if (v && typeof v === 'object') x[k] = go(v, NATION_CODE.test(k) ? k : own);
      if (/\s/.test(k)) { const now = say(k, own); if (now !== k) (moved ??= new Map()).set(k, now); }
    }
    // (a field named for a unit: the same fields in the same order, by their new names)
    return moved ? Object.fromEntries(Object.entries(x).map(([k, v]) => [moved.get(k) ?? k, v])) : x;
  };
  war = go(war, undefined);
  return changed ? JSON.stringify(war) : text;
}

/**
 * What a war written by this bundle ends with: its words are the tables' already, so nothing is looked for in it. At the
 * end, for save.ts loadGame knows a war of its own day by how the text begins. (The rules pass over a field they do not know.)
 */
const SPELT = ',"american":1}';

/** Puts it before the campaign's own LOAD, and the mark on what its SAVE writes. */
export function readsOldWars(table) {
  const { load, save } = table;
  table.load = (text, ...more) => load(typeof text === 'string' && !text.slice(-40).trimEnd().endsWith(SPELT) ? oldWar(text) : text, ...more);
  table.save = (...x) => {
    const out = save(...x);
    if (out && typeof out.text === 'string' && out.text.endsWith('}')) out.text = out.text.slice(0, -1) + SPELT;
    return out;
  };
}
