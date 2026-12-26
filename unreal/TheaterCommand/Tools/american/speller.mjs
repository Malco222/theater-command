// British to American spelling in one text, by the table in words.mjs. Plain JavaScript with nothing of Node in it:
// the campaign's bundle carries it as well, for wars saved before the words changed (old-saves.mjs).

import { BRITISH_SPELLERS, KEEP_BRITISH, SPELL_PHRASES, SPELL_STEMS, THEIR_UNITS } from './words.mjs';

const SPELL_TABLE = new Map();
for (const [was, now, ends] of SPELL_STEMS) for (const e of ends) SPELL_TABLE.set(was + e, now + e);
/** Every British word of the table, in small letters. */
export const SPELL_WORDS = [...SPELL_TABLE.keys()];
export const americanWord = (word) => SPELL_TABLE.get(word.toLowerCase());

/** The new word in the old one's capitals: small, Capital, ALL CAPITALS. Null where the old one is written another way ("ArmouredCar" is a name in the code). */
function inItsCase(was, now) {
  if (was === was.toLowerCase()) return now;
  if (was === was.toUpperCase() && was.length > 1) return now.toUpperCase();
  if (was[0] === was[0].toUpperCase() && was.slice(1) === was.slice(1).toLowerCase()) return now[0].toUpperCase() + now.slice(1);
  return null;
}

const keptAlways = KEEP_BRITISH.map(([re]) => new RegExp(re, 'g'));
const keptAsTheirs = THEIR_UNITS.map((re) => new RegExp(re, 'g'));
const phraseRows = SPELL_PHRASES.map(([re, now]) => [new RegExp(`\\b(${re})\\b`, 'gi'), now, /s\?$/.test(re)]);
const WORD_RUN = /[A-Za-z\u00C0-\u024F]+/g;
// (one quick look, so that a text with nothing British in it costs next to nothing: the starts of the table's words)
const WORD_STARTS = new Set(SPELL_WORDS.map((w) => w.slice(0, 4)));
const QUICK_LOOK = new RegExp(`(?:${[...WORD_STARTS].join('|')})`, 'i');

/** Whether a country's units keep the British spelling. */
export const spellsBritish = (nat) => BRITISH_SPELLERS.includes(nat);

/**
 * A word that belongs to the machine though it stands in a longer text: one that touches ':' or '=' on the side where
 * another word follows at once ("flag:harbour:JAP:Pearl Harbor"), '_', '|' or a digit, or stands in braces ("{armour}")
 * or in quotation marks before a colon, a field of a file the game writes ("\"colour\": 3"; an escape comes here as \u0001).
 */
function machineWord(s, a, b) {
  const p = s[a - 1] ?? '', n = s[b] ?? '';
  if (p === '_' || n === '_' || p === '|' || /\d/.test(p) || /\d/.test(n)) return true;
  if (/^["\u0001]+:/.test(s.slice(b, b + 4)) && /["\u0001]/.test(p)) return true;
  if (p === ':' || p === '=' || p === '{' || n === '}' || n === '=') return true;
  return n === ':' && b + 1 < s.length && !/\s/.test(s[b + 1]);
}

/** The stretches of a text that keep their spelling. */
function keptStretches(s, nat) {
  const out = [];
  for (const re of spellsBritish(nat) ? [...keptAlways, ...keptAsTheirs] : keptAlways) { re.lastIndex = 0; for (let m; (m = re.exec(s)); ) { out.push([m.index, m.index + m[0].length]); if (!m[0].length) re.lastIndex++; } }
  return out;
}

/**
 * The places of a text to change: [from, to, what is said instead]. `nat` is the country the game files the text under,
 * where it does (its units keep the British spelling if it is one of those that write it).
 */
export function wordPlaces(s, nat) {
  if (!QUICK_LOOK.test(s)) return [];
  const out = [];
  let safe = null;
  const free = (a, b) => { safe ??= keptStretches(s, nat); return !safe.some(([x, y]) => a < y && b > x); };
  for (const [re, now, many] of phraseRows) {
    re.lastIndex = 0;
    for (let m; (m = re.exec(s)); ) {
      const a = m.index, b = a + m[0].length;
      if (!free(a, b)) continue;
      const word = many && /s$/i.test(m[0]) ? `${now}s` : now;
      out.push([a, b, m[0] === m[0].toUpperCase() ? word.toUpperCase() : m[0][0] === m[0][0].toUpperCase() ? word[0].toUpperCase() + word.slice(1) : word]);
    }
  }
  const taken = out.length;
  WORD_RUN.lastIndex = 0;
  for (let m; (m = WORD_RUN.exec(s)); ) {
    const now = SPELL_TABLE.get(m[0].toLowerCase());
    if (now === undefined) continue;
    const a = m.index, b = a + m[0].length, said = inItsCase(m[0], now);
    if (said === null || machineWord(s, a, b) || !free(a, b)) continue;
    if (taken && out.slice(0, taken).some(([x, y]) => a < y && b > x)) continue;
    out.push([a, b, said]);
  }
  return taken ? out.sort((p, q) => p[0] - q[0]) : out;
}

/** A text with its places changed. */
export function putWords(s, where) {
  if (!where.length) return s;
  let out = '', at = 0;
  for (const [a, b, now] of where) { out += s.slice(at, a) + now; at = b; }
  return out + s.slice(at);
}

/**
 * Whether a text is one a player reads, by its shape alone: one with a space in it, or one word with a capital
 * ("Harbour", "MOTORISED"). A single word in small letters, or a chain of them ("no-harbour", "harbour:12"), is a key.
 */
export const playerReads = (s) => /\s/.test(s) || /^[^\w]*(?:[A-Z][a-z\u00C0-\u024F]+|[A-Z]{2,})(?:['\u2019]?s|['\u2019]S)?[.!?:;,)\u2026]*$/.test(s);

/** One whole text respelt, by all of the above. */
export const respell = (s, nat) => (playerReads(s) ? putWords(s, wordPlaces(s, nat)) : s);
