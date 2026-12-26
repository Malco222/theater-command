// Where the words stand: reads a TypeScript, JSON or C++ file, finds the texts in it a player reads, and says which
// places of the file the table changes. It never changes a comment, a name in the code, or a key. Used by the bundles'
// build (plugin.mjs), and by american.mjs for the C++ and the game's own data files. No parser is needed: each reader
// below knows only strings, comments and brackets of its language.

import { KEYS, LOGGED, SHOWN } from './words.mjs';
import { americanWord, wordPlaces, playerReads, spellsBritish } from './speller.mjs';

/** The rows of the table that name a place, with how often each was met: `check` names those that never were. */
export const met = new Map([...SHOWN, ...KEYS].map((r) => [r, 0]));
const listed = (rows, file, word, line) => { let hit = null; for (const r of rows) if (r[1] === word && file.endsWith(r[0]) && line.includes(r[2])) { met.set(r, met.get(r) + 1); hit = r; } return hit; };

const lineStarts = (src) => { const at = [0]; for (let i = src.indexOf('\n'); i >= 0; i = src.indexOf('\n', i + 1)) at.push(i + 1); return at; };
function lineOf(at, p) { let a = 0, b = at.length - 1; while (a < b) { const m = (a + b + 1) >> 1; if (at[m] <= p) a = m; else b = m - 1; } return a; }

/** The raw inside of a literal with its escapes blanked, letter for letter: "\nHarbour" is a line's end and a word, not "nHarbour". */
const plain = (raw) => (raw.includes('\\') ? raw.replace(/\\(?:x[0-9A-Fa-f]{2}|u\{[0-9A-Fa-f]+\}|u[0-9A-Fa-f]{4}|U[0-9A-Fa-f]{8}|[^])/g, (m) => (/^\\[nrt\n]/.test(m) ? ' ' : '\u0001').repeat(m.length)) : raw);

/** A single word in small letters that the table knows, or null. */
const single = (text) => (/^[a-z]+$/.test(text) && americanWord(text) !== undefined ? text : null);

// ---- TypeScript ------------------------------------------------------------------------------------------------

const isWord = (x) => x !== '${' && /^[\w$\u00C0-\uFFFF]/.test(x);
const BEFORE_REGEX = new Set(['return', 'typeof', 'case', 'in', 'of', 'delete', 'void', 'throw', 'new', 'else', 'do', 'instanceof', 'await', 'yield']);

/**
 * Every string, template and regular expression of a TypeScript source. A string: { kind: 'str', a, b } (its inside),
 * with the sign before and after it, and `tpl`, the template it stands in directly ("${ok ? 'harbour' : 'sea'}"). A
 * template: { kind: 'tpl', parts: [[a, b], ...] }. An expression: { kind: 're', a, b, flags }.
 */
export function readTs(src) {
  const out = [], stack = [];
  let i = 0, last = ''; // the last sign or word met
  const n = src.length;
  const top = () => stack[stack.length - 1];
  const str = (q) => {
    const a = ++i;
    while (i < n && src[i] !== q) i += src[i] === '\\' ? 2 : 1;
    // (directly in a template: between its brackets are only plain groups)
    let k = stack.length - 1;
    while (k >= 0 && stack[k].open === '(' && !stack[k].call) k--;
    out.push({ kind: 'str', a, b: i, prev: last, next: '', tpl: k >= 0 && stack[k].open === '${' ? stack[k].tpl : null });
    i++; last = 'x"';
  };
  const part = (t) => {
    const a = i;
    while (i < n) {
      if (src[i] === '\\') { i += 2; continue; }
      if (src[i] === '`') { t.parts.push([a, i]); i++; last = 'x"'; return; }
      if (src[i] === '$' && src[i + 1] === '{') { t.parts.push([a, i]); i += 2; stack.push({ open: '${', tpl: t }); last = '${'; return; }
      i++;
    }
  };
  while (i < n) {
    const c = src[i];
    if (c === ' ' || c === '\n' || c === '\t' || c === '\r') { i++; continue; }
    if (c === '/' && src[i + 1] === '/') { i = src.indexOf('\n', i); if (i < 0) break; continue; }
    if (c === '/' && src[i + 1] === '*') { i = src.indexOf('*/', i + 2); if (i < 0) break; i += 2; continue; }
    const seen = out.length ? out[out.length - 1] : null;
    if (seen && seen.next === '' && last === 'x"') seen.next = c;
    if (c === "'" || c === '"') { str(c); continue; }
    if (c === '`') { const t = { kind: 'tpl', parts: [] }; out.push(t); i++; part(t); continue; }
    if (c === '/') {
      const word = isWord(last);
      if (last === '' || (word ? BEFORE_REGEX.has(last) : last !== ')' && last !== ']' && last !== '}' && last !== 'x"')) {
        const a = ++i;
        let set = false;
        while (i < n && (set || src[i] !== '/') && src[i] !== '\n') { if (src[i] === '\\') i++; else if (src[i] === '[') set = true; else if (src[i] === ']') set = false; i++; }
        const b = i++;
        const f = /^[a-z]*/.exec(src.slice(i, i + 8))[0];
        out.push({ kind: 're', a, b, flags: f });
        i += f.length; last = 'x"';
        continue;
      }
      last = '/'; i++;
      continue;
    }
    if (/[\w$\u00C0-\uFFFF]/.test(c)) { const m = /^[\w$\u00C0-\uFFFF]+/.exec(src.slice(i, i + 200))[0]; last = m; i += m.length; continue; }
    if (c === '(' || c === '[' || c === '{') { stack.push({ open: c, call: c === '(' && (isWord(last) ? !BEFORE_REGEX.has(last) : last === ')' || last === ']') }); last = c; i++; continue; }
    if (c === ')' || c === ']' || c === '}') {
      const was = stack.pop();
      i++;
      if (was?.open === '${') { part(was.tpl); continue; }
      last = c;
      continue;
    }
    if ((c === '|' || c === '?' || c === '&') && src[i + 1] === c) { last = c + c; i += 2; continue; }
    if (c === '?' && src[i + 1] === '.') { last = '?.'; i += 2; continue; }
    if (c === '!' && src[i + 1] !== '=' && (isWord(last) ? !BEFORE_REGEX.has(last) : last === ')' || last === ']')) { i++; continue; } // ("n!": there, not a question)
    last = c; i++;
  }
  return out;
}

/**
 * The places a TypeScript source changes: `edits`, [from, to, what stands there instead, the whole text]; the single
 * words left alone as keys (for `check --keys`); and every text taken for one a player reads (`shown`, for `check`).
 */
export function editsTs(src, file) {
  const edits = [], keys = [], shown = [], at = lineStarts(src);
  const line = (p) => { const k = lineOf(at, p); return src.slice(at[k], at[k + 1] ?? src.length); };
  const texts = new Map(); // a template's whole text, its holes as one sign each
  const whole = (t) => { let s = texts.get(t); if (s === undefined) { s = t.parts.map(([a, b]) => plain(src.slice(a, b))).join('\u0002'); texts.set(t, s); } return s; };
  for (const l of readTs(src)) {
    if (l.kind === 'str') {
      const text = plain(src.slice(l.a, l.b));
      const word = single(text);
      if (word) {
        // (a word chosen straight into a sentence: `struck ${port ? 'the harbour' : 'defence'}`)
        const chosen = l.tpl && /\s/.test(whole(l.tpl)) && ['?', ':', '||', '??'].includes(l.prev) && l.next !== '=' && l.next !== '!';
        if (chosen || listed(SHOWN, file, word, line(l.a))) edits.push([l.a, l.b, americanWord(word), src.slice(l.a, l.b)]);
        else keys.push([l.a, word, line(l.a).trim()]);
        continue;
      }
      if (!playerReads(text) || listed(KEYS, file, text, line(l.a))) continue;
      shown.push([l.a, l.b, text, '']);
      for (const [a, b, now] of wordPlaces(text)) edits.push([l.a + a, l.a + b, now, text]);
    } else if (l.kind === 'tpl') {
      const text = whole(l);
      if (!playerReads(text)) continue;
      shown.push([l.parts[0][0], l.parts[0][1], text, '']);
      const found = wordPlaces(text);
      if (!found.length) continue;
      let from = 0;
      for (const [a, b] of l.parts) {
        for (const [x, y, now] of found) if (x >= from && y <= from + b - a) edits.push([a + x - from, a + y - from, now, text]);
        from += b - a + 1;
      }
    } else {
      // An expression that reads the game's own words finds them in either spelling.
      const text = plain(src.slice(l.a, l.b));
      if (!playerReads(text) && !l.flags.includes('i') && !/[A-Z][a-z]{3}/.test(text)) continue;
      for (const [a, b, now] of wordPlaces(text)) edits.push([l.a + a, l.a + b, `(?:${src.slice(l.a + a, l.a + b)}|${now})`, text]);
    }
  }
  return { edits, keys, shown, line: (p) => lineOf(at, p) + 1 };
}

// ---- JSON --------------------------------------------------------------------------------------------------------

/** A JSON text as a tree that remembers where each string stands, and where each object opens. */
export function readJson(src) {
  let i = 0;
  const gap = () => { while (i < src.length && /\s/.test(src[i])) i++; };
  const str = () => { const a = ++i; while (src[i] !== '"') i += src[i] === '\\' ? 2 : 1; const b = i++; return { s: src.slice(a, b), a, b }; };
  const value = () => {
    gap();
    const c = src[i];
    if (c === '"') return str();
    if (c === '[') { const list = []; i++; gap(); if (src[i] === ']') { i++; return { list }; } for (;;) { list.push(value()); gap(); if (src[i++] === ']') return { list }; } }
    if (c === '{') { const rows = [], open = ++i; gap(); if (src[i] === '}') { i++; return { rows, open }; } for (;;) { gap(); const k = str(); gap(); i++; rows.push([k, value()]); gap(); if (src[i++] === '}') return { rows, open }; } }
    const m = /^[^,\]}\s]+/.exec(src.slice(i, i + 40))[0];
    i += m.length;
    return {};
  };
  return value();
}

const NATION = /^(?:UK|[A-Z]{3})$/;

/**
 * The places a data file changes. Every value and every name of a field is read alike, so that a unit's name says the
 * same wherever one table looks it up in another. A field that begins with '_' is a note to the people who work on the
 * file, and is left. `only` (a list of expressions) limits it to the paths a player reads. The country is the nearest
 * one above: a field named for it, a row that begins with it, or the `nat` of the thing.
 */
export function editsJson(src, file, only = null) {
  const edits = [], keys = [], shown = [], at = lineStarts(src);
  const say = (x, path, nat, field) => {
    const text = plain(x.s);
    const word = single(text);
    const where = path.join('.');
    if (word) {
      if (!field && (only || listed(SHOWN, file, word, where))) edits.push([x.a, x.b, americanWord(word), text]);
      else keys.push([x.a, word, where]);
      return;
    }
    if (!playerReads(text) || listed(KEYS, file, text, where)) return;
    if (field && !/\s/.test(text)) return; // (a field's name of one word is the code's)
    shown.push([x.a, x.b, text, where]);
    for (const [a, b, now] of wordPlaces(text, nat)) edits.push([x.a + a, x.a + b, now, text, nat]);
  };
  const go = (x, path, nat) => {
    if (x.s !== undefined) { if (!only || only.some((re) => re.test(path.join('.')))) say(x, path, nat, false); return; }
    if (x.list) {
      const own = x.list.slice(0, 2).find((y) => y.s !== undefined && NATION.test(y.s));
      x.list.forEach((y, k) => go(y, [...path, k], own ? own.s : nat));
      return;
    }
    if (x.rows) {
      const own = x.rows.find(([k, v]) => k.s === 'nat' && v.s !== undefined);
      for (const [k, v] of x.rows) {
        if (k.s.startsWith('_') && k.s !== '_default') continue;
        if (!only) say(k, path, own ? own[1].s : nat, true);
        go(v, [...path, k.s], NATION.test(k.s) ? k.s : own ? own[1].s : nat);
      }
    }
  };
  go(readJson(src), [], undefined);
  return { edits, keys, shown, line: (p) => lineOf(at, p) + 1 };
}

// ---- C++ ---------------------------------------------------------------------------------------------------------

/** Calls whose words only the log, the console or the engine reads. */
const NOT_SHOWN = /^(?:UE_LOG|UE_CLOG|check\w*|verify\w*|ensure\w*|static_assert|IsTrialWord|LoadObject|LoadClass|ConstructorHelpers|Evaluate|Phase|Param|Value|Bool|GetInt|GetBool|GetString|SetBool|SetInt|SetString|SetScalarParameterValue|SetVectorParameterValue|SetTextureParameterValue|TRACE_\w+|SCOPED_\w+|SCOPE_\w+|DECLARE_\w+|FindConsoleVariable|RegisterConsoleCommand|RegisterConsoleVariable|TEXTVIEW)$/;

/**
 * Every string of a C++ source: { a, b } (its inside), the calls it stands in from the inside out, and where its
 * statement began. Raw strings are given too (raw: true).
 */
export function readCpp(src) {
  const out = [], calls = [];
  let i = 0, last = '', from = 0;
  const n = src.length;
  while (i < n) {
    const c = src[i];
    if (c === '\n' || c === ' ' || c === '\t' || c === '\r') { i++; continue; }
    if (c === '/' && src[i + 1] === '/') { i = src.indexOf('\n', i); if (i < 0) break; continue; }
    if (c === '/' && src[i + 1] === '*') { i = src.indexOf('*/', i + 2); if (i < 0) break; i += 2; continue; }
    if (c === '#' && /(?:^|\n)[ \t]*$/.test(src.slice(Math.max(0, i - 40), i))) {
      // (a line for the compiler, with the lines it runs on into: an #include is no text; a #define's strings are)
      if (/^#\s*(?:include|pragma|error|warning)/.test(src.slice(i, i + 20))) { i = src.indexOf('\n', i); if (i < 0) break; continue; }
      i++; continue;
    }
    if (c === '"') {
      if (/^(?:u8|[uUL])?R$/.test(last)) {
        const mark = /^"([^(]*)\(/.exec(src.slice(i, i + 40))[1], a = i + 2 + mark.length, b = src.indexOf(`)${mark}"`, a);
        out.push({ a, b, raw: true, calls: calls.map((x) => x.name), from });
        i = b + mark.length + 2; last = 'x"';
        continue;
      }
      const a = ++i;
      while (i < n && src[i] !== '"') i += src[i] === '\\' ? 2 : 1;
      out.push({ a, b: i, calls: calls.map((x) => x.name), from });
      i++; last = 'x"';
      continue;
    }
    if (c === "'") { i++; while (i < n && src[i] !== "'") i += src[i] === '\\' ? 2 : 1; i++; last = 'x"'; continue; }
    if (/[A-Za-z_\u00C0-\uFFFF]/.test(c)) { const m = /^[\w\u00C0-\uFFFF]+/.exec(src.slice(i, i + 200))[0]; last = m; i += m.length; continue; }
    if (/\d/.test(c)) { const m = /^[\w.']+/.exec(src.slice(i, i + 60))[0].replace(/'$/, ''); last = m; i += m.length; continue; }
    if (c === '(') { calls.push({ name: /^\w+$/.test(last) ? last : '', from }); last = c; i++; continue; }
    if (c === ')') { const was = calls.pop(); if (was) from = was.from; last = c; i++; continue; }
    if (c === ';' || c === '{' || c === '}') { from = i + 1; last = c; i++; continue; }
    last = c; i++;
  }
  return out;
}

/** What is not read by a player though it looks it, by the file's name and what stands before the string. */
const CPP_NOTES = [
  // the ship list's last text of a row, why a feature is on or off: for the people who build the game
  [/Release2Ship\.cpp$/, /(?:true|false),\s*TEXT\("$/],
];

export function editsCpp(src, file) {
  const edits = [], keys = [], shown = [], at = lineStarts(src);
  const line = (p) => { const k = lineOf(at, p); return src.slice(at[k], at[k + 1] ?? src.length); };
  if (LOGGED.some((f) => file.endsWith(f))) return { edits, keys, shown, line: (p) => lineOf(at, p) + 1 };
  for (const l of readCpp(src)) {
    const raw = src.slice(l.a, l.b);
    const text = l.raw ? raw : plain(raw);
    const word = single(text);
    if (word) {
      if (listed(SHOWN, file, word, line(l.a))) edits.push([l.a, l.b, americanWord(word), text]);
      else keys.push([l.a, word, line(l.a).trim()]);
      continue;
    }
    if (!playerReads(text) || listed(KEYS, file, text, line(l.a))) continue;
    if (l.calls.some((c) => NOT_SHOWN.test(c))) continue;
    if (/AutoConsole|IConsoleVariable|AddInfo|AddError|ECVF_/.test(src.slice(l.from, l.a))) continue; // a setting's help in the console
    if (CPP_NOTES.some(([f, before]) => f.test(file) && before.test(src.slice(Math.max(0, l.a - 40), l.a)))) continue;
    shown.push([l.a, l.b, text, '']);
    for (const [a, b, now] of wordPlaces(text)) edits.push([l.a + a, l.a + b, now, text]);
  }
  return { edits, keys, shown, line: (p) => lineOf(at, p) + 1 };
}

/** The picture steps (the .steps.txt files under Tools) press a button by the words on it, so those words go with the screen's. */
export function editsSteps(src) {
  const edits = [], shown = [], at = lineStarts(src);
  for (const m of src.matchAll(/^(press|press-option|scroll-to)\t([^\t\n]+)/gm)) {
    const a = m.index + m[1].length + 1, text = m[2];
    if (!playerReads(text)) continue;
    shown.push([a, a + text.length, text, '']);
    for (const [x, y, now] of wordPlaces(text)) edits.push([a + x, a + y, now, text]);
  }
  return { edits, keys: [], shown, line: (p) => lineOf(at, p) + 1 };
}

/** A source with its places changed. */
export function change(src, edits) {
  if (!edits.length) return src;
  let out = '', at = 0;
  for (const [a, b, now] of [...edits].sort((p, q) => p[0] - q[0])) { out += src.slice(at, a) + now; at = b; }
  return out + src.slice(at);
}

/** The reader for a file by its name. */
export const readerOf = (file) => (file.endsWith('.ts') ? editsTs : file.endsWith('.json') ? editsJson : editsCpp);
export { spellsBritish };
