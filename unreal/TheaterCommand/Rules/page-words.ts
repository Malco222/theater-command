// What the rooms' pages share (sky-land-pages.ts, storm-bread-pages.ts): the shape of a page and a few words.

import { BUDGET } from '../../../src/campaign/economy';

export interface PageButton { label: string; act: string; ok: boolean; tip: string }
export interface PageRow { nat: string; title: string; lines: string[]; buttons: PageButton[]; meter?: number; tones?: string[] }
export interface RoomPage { id: string; title: string; headline: string; note: string; top: PageButton[]; sections: { heading: string; text: string; rows: PageRow[] }[] }

export const money = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');
export const tenth = (n: number): string => (Math.round(n * 10) / 10).toLocaleString('en-US');
export const NOT_UP = 'It is not your month.';
export const cap = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
export const listed = (names: string[]): string => (names.length > 1 ? `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}` : names[0] ?? '');
export const see = (reg: number): PageButton => ({ label: 'SHOW ON THE MAP', act: `goto:region:${reg}`, ok: true, tip: 'Looks at the place on the map.' });
