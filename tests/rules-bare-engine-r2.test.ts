// The 3D game runs the rules in JavaScriptCore, by itself: the language and no browser or node round it. A rule that
// calls what only those bring (structuredClone, a timer, the page) passes every test here and stops the game there.
// Found on 23 December 2026 in captured orders: the month a general was taken with his papers ended in "structuredClone
// is not defined". This reads the sources the game's bundle is made of; the browser's own pages (src/campaign/ui) are not in it.
import { describe, expect, it } from 'vitest';

const SOURCES = {
  // @ts-ignore (vite's own: the test reads the rules' sources)
  ...import.meta.glob('../src/{campaign,core}/**/*.ts', { query: '?raw', import: 'default', eager: true }),
  // @ts-ignore
  ...import.meta.glob('../unreal/TheaterCommand/Rules/*.ts', { query: '?raw', import: 'default', eager: true }),
} as Record<string, string>;
const HOST = /(?<![\w.$'"`-])(structuredClone|setTimeout|setInterval|setImmediate|queueMicrotask|requestAnimationFrame|fetch|atob|btoa)\s*\(|(?<![\w.$'"`-])(performance|localStorage|document|window|process|Buffer|crypto)\.\w|new (TextEncoder|TextDecoder|URL|Worker|AbortController)\b/;
/** The code of a line, without a comment that begins on it or a line inside one. */
const code = (line: string): string => (/^\s*(\/\/|\*|\/\*)/.test(line) ? '' : line.replace(/\s\/\/ .*$/, ''));
const calls = (src: string): string[] => src.split('\n').filter((l) => HOST.test(code(l))).map((l) => l.trim());

describe('the rules run in an engine with nothing round it', () => {
  it('no rule calls what only a browser or node has', () => {
    const files = Object.entries(SOURCES).filter(([f]) => !f.includes('/campaign/ui/'));
    expect(files.length).toBeGreaterThan(100);
    expect(files.flatMap(([f, src]) => calls(src).map((l) => `${f}: ${l}`))).toEqual([]);
  });

  it('the scan sees such a call, and is not taken in by words in a comment or a sentence', () => {
    expect(calls('  plan: mine ? structuredClone(planOf(g)) : null,')).toHaveLength(1);
    expect(calls('setTimeout(() => 1, 0);')).toHaveLength(1);
    expect(calls('// (no structuredClone(x) here)')).toEqual([]);
    expect(calls("const t = 'the window. It is open';")).toEqual([]);
  });
});
