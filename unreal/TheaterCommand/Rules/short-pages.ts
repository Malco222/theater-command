// SHORT PAGES: a page opens with what matters this month, and the rest of it waits behind a button (26 December 2026).
//
// Brian, 26 December 2026: "make it fun and easy to play and UI, make it smoother, faster, and cleaner to play". Counted
// that day in saved wars, the words on a page as it opens: SEA CROSSINGS 7,000, THE SECRET SERVICE 1,800, YOUR STAFF
// 1,500, MOVE THE ARMY 1,200, most of them a grey block of rules read once, or the fine print of a row he passes by.
//
// Nothing is taken off a page. What is put behind a button:
//   MORE               the lines of a row beyond its first thirty words, and the orders on it he seldom gives. A line in
//                      green, amber or red is always shown, and so is the row's own red warning.
//   SHOW ALL n         a long list's rows after its first few (every page puts the ones that matter first).
//   HOW IT WORKS       at the foot of the page, one button for each text that explains and asks for nothing.
//   a part of its own  what he sets once a war, as the depth he plays at and the history dial: where it stands is
//                      shown, and the choices open from there (TUCKED).
// What he opens stays open, on that page, until he puts it away: he is not made to press for it again next month.
//
// The buttons are doors ("open:staff~row.one"): the 3D game asks for the page anew, with the part's name after a ~, and
// no order is given (campaign-bridge.ts pageWithNotes; CampaignSession.cpp Page). The month's report, the raid card and
// the BUILD board are drawn by the 3D game itself and are left as they are.
//
// Its own switch, tc.UI.ShortPages: with it the 3D game asks TC.page(id, region, true). Without it a page is what it
// always was, to the byte. No rule of the war reads any of this, and nothing of it is saved.

import type { PageButton, PageRow } from './page-words';

interface Row extends PageRow { alarm?: string; picture?: string }
interface Section { heading: string; text: string; rows: Row[] }
interface AnyPage { note: string; sections: Section[] }

/** Words: a row's lines before MORE, the text over a list of rows, a text of its own, the page's note under its title. */
const ROW = 30, LEAD = 26, TEXT = 45, NOTE = 36;
/** Rows of a list before SHOW ALL, and how much longer a list must be for it to be worth a button. */
const ROWS = 7, SLACK = 2;
/** The lines of a list in one text, one under another, as the secret service's file. */
const FILE = 4;
/** A page whose rows are what he came for (every army, every attack with its price) shows more of them; one whose rows are
 *  all alike, less. `calm`: its red warnings go with a place he may never sail to, and are no reason to show the row.
 *  `lead`: words over a list. (GOALS, 26 December 2026: "2 of 3 done, decided at the end of December 1945 (24 months left)"
 *  is the last line there, and waited behind HOW IT WORKS.) */
const ROOM: Record<string, { rows?: number; row?: number; lead?: number; calm?: true }> = {
  forces: { rows: 12 }, moves: { rows: 5, row: 46 }, goals: { row: 60, lead: 120 }, spies: { rows: 8, row: 14 }, crossings: { rows: 5, calm: true },
};
/** Parts set once a war: the rows that say where it stands now (`now`), and what the button to the others says. */
const TUCKED: Record<string, { part: RegExp; now: RegExp; label: string }[]> = {
  staff: [
    { part: /^HOW DEEP YOU PLAY/, now: /where you are/, label: 'CHANGE HOW DEEP YOU PLAY' },
    { part: /^THE HISTORY DIAL/, now: /where it stands/, label: 'TURN THE DIAL' },
  ],
};
/** Orders on a row that wait behind MORE: a cover, how often to report, sending an agent away for good. */
const SELDOM = /^(COVER:|REPORT (RARELY|OFTEN)|RETIRE$)/;

/** What he has opened, by page and part, until he puts it away. */
const opened = new Set<string>();

const words = (t: string): number => t.split(/\s+/).filter((w) => /[\p{L}\p{N}]/u.test(w)).length;
/** A name for a part or a row that stays the same as its figures change: its words up to the first dot, letters only. */
const slug = (t: string): string => t.split('  \u00B7  ')[0].toLowerCase().replace(/[^\p{L}]+/gu, '-').replace(/^-|-$/g, '').slice(0, 40) || 'x';
/** A text's first whole sentences within so many words (one at the least), and the rest of it. */
function lead(text: string, most: number): [string, string] {
  const parts = text.split(/(?<=[.!?])\s+(?=[\p{Lu}\d])/u);
  let n = 0, at = 0;
  while (at < parts.length && (at === 0 || n + words(parts[at]) <= most)) n += words(parts[at++]);
  return [parts.slice(0, at).join(' '), parts.slice(at).join(' ')];
}
/** What a door shows of the text behind it while the mouse rests on it: whole, or its first whole sentences. */
const hint = (t: string): string => {
  const flat = t.replace(/\s+/g, ' ').trim(), w = flat.split(' '), first = w.length <= 60 ? flat : lead(flat, 48)[0];
  return words(first) <= 60 ? first : `${w.slice(0, 48).join(' ')}...`;
};

/** One of his doors on the page: opens the part named, or puts it away. */
const door = (id: string, key: string, label: string, tip: string): PageButton => ({ label, act: `open:${id}~${key}`, ok: true, tip });

/** The page asked for, and the part of it a button named: "staff~row.one" is the page staff with that part opened or put
 *  away. "abroad~" is the page with nothing left out, for the 3D game's own look at its buttons (CampaignPlayerController.cpp CardFixFor). */
export function askedPage(asked: string): { id: string; whole: boolean } {
  const at = asked.indexOf('~');
  if (at < 0) return { id: asked, whole: false };
  const key = asked.replace('~', '|');
  if (at < asked.length - 1 && !opened.delete(key)) opened.add(key);
  return { id: asked.slice(0, at), whole: at === asked.length - 1 };
}

/** One row, cut to its first lines and the orders he gives often; opened, whole with LESS after its orders. */
function shortRow(id: string, key: string, r: Row, most: number): Row {
  let n = 0, full = false;
  const shown: number[] = [], kept: number[] = [];
  r.lines.forEach((line, k) => {
    const tone = r.tones?.[k];
    if (tone === 'green' || tone === 'amber' || tone === 'red') { shown.push(k); return; }
    n += words(line);
    if (!full && (shown.length === 0 || n <= most)) shown.push(k); else { full = true; kept.push(k); }
  });
  // (A last few words are not worth a press.)
  if (kept.length && kept.reduce((sum, k) => sum + words(r.lines[k]), 0) <= 8) { shown.push(...kept.splice(0)); shown.sort((a, b) => a - b); }
  const seldom = r.buttons.filter((b) => SELDOM.test(b.label)), often = r.buttons.filter((b) => !SELDOM.test(b.label));
  if (!kept.length && !(seldom.length && r.buttons.length > 5)) return r;
  if (opened.has(`${id}|${key}`)) return { ...r, buttons: [...r.buttons, door(id, key, 'LESS', 'Puts the rest of it away again.')] };
  const rest = [...kept.map((k) => r.lines[k]), ...(seldom.length ? [`Orders: ${seldom.map((b) => b.label.toLowerCase()).join(', ')}.`] : [])];
  return { ...r, lines: shown.map((k) => r.lines[k]), ...(r.tones ? { tones: shown.map((k) => r.tones![k] ?? '') } : {}), buttons: [...often, door(id, key, 'MORE', hint(rest.join(' ')))] };
}

/** The page as it opens: short, with a door to everything it leaves out. */
export function shortPage<P extends AnyPage>(id: string, page: P): P {
  if ('month' in page || 'home' in page || 'card' in page) return page;
  const room = ROOM[id.split(':')[0]] ?? {}, rows = room.rows ?? ROWS, most = room.row ?? ROW;
  const how: { key: string; label: string; text: string }[] = [];
  const bar = (key: string, label: string, tip: string): Row => ({ nat: '', title: '', lines: [], tones: ['muted'], buttons: [door(id, key, label, tip)] });
  const [note, about] = lead(page.note, NOTE);
  if (about && words(page.note) > NOTE) how.push({ key: 'how.page', label: 'ABOUT THIS PAGE', text: about });
  const sections: Section[] = [];
  for (const s of page.sections) {
    const part = slug(s.heading), tuck = TUCKED[id]?.find((t) => t.part.test(s.heading));
    let text = s.text, list: Row[] = s.rows;
    if (tuck) {
      const now = s.rows.filter((r) => tuck.now.test(r.title)), key = `part.${part}`;
      if (now.length && now.length < s.rows.length) {
        const open = opened.has(`${id}|${key}`);
        const at = door(id, key, open ? 'PUT THE OTHERS AWAY' : tuck.label, open ? 'Shows only where it stands.' : hint(s.text));
        if (!open) {
          sections.push({ heading: s.heading, text: '', rows: now.map((r) => ({ ...shortRow(id, `row.${part}.${slug(r.title)}`, r, most), buttons: [...r.buttons, at] })) });
          continue;
        }
        list = s.rows.map((r) => (now.includes(r) ? { ...r, buttons: [...r.buttons, at] } : r));
        sections.push({ ...s, rows: list });
        continue;
      }
    }
    if (!s.rows.length && text.includes('\n')) {
      // (A file: one line under another, the newest first.)
      const lines = text.split('\n').filter((l) => l.trim()), key = `all.${part}`;
      if (lines.length > FILE + SLACK) {
        const open = opened.has(`${id}|${key}`);
        sections.push({ ...s, text: open ? text : lines.slice(0, FILE).join('\n'), rows: [bar(key, open ? 'SHOW FEWER' : `SHOW ALL ${lines.length}`, open ? 'Shows the newest again.' : 'Shows the older ones too.')] });
        continue;
      }
    } else if (!s.rows.length && words(text) > TEXT) {
      how.push({ key: `how.${part}`, label: s.heading.split('  \u00B7  ')[0].toUpperCase(), text });
      continue;
    } else if (s.rows.length && words(text) > (room.lead ?? LEAD)) {
      const [first, rest] = lead(text, room.lead ?? LEAD);
      if (rest) { text = first; how.push({ key: `how.${part}`, label: s.heading.split('  \u00B7  ')[0].toUpperCase(), text: rest }); }
    }
    // (Two rows of one name, as two corps of one number, are told apart by their order.)
    const met = new Map<string, number>();
    list = list.map((r) => {
      const name = slug(r.title), n = (met.get(name) ?? 0) + 1;
      met.set(name, n);
      return shortRow(id, `row.${part}.${name}${n > 1 ? `.${n}` : ''}`, r, most);
    });
    if (list.length > rows + SLACK) {
      const key = `all.${part}`, open = opened.has(`${id}|${key}`);
      const first = open ? list : list.filter((_, k) => k < rows || (!room.calm && !!s.rows[k].alarm));
      if (open || first.length < list.length) list = [...first, bar(key, open ? 'SHOW FEWER' : `SHOW ALL ${list.length}`, open ? 'Shows the first of them again.' : `${list.length - first.length} more: ${hint(s.rows.filter((_, k) => k >= rows).slice(0, 12).map((r) => r.title.split('  \u00B7  ')[0]).join(', '))}`)];
    }
    sections.push({ ...s, text, rows: list });
  }
  if (how.length) {
    const read = how.filter((h) => opened.has(`${id}|${h.key}`)), left = how.filter((h) => !read.includes(h));
    sections.push({
      heading: 'HOW IT WORKS', text: '',
      rows: [
        ...(left.length ? [{ nat: '', title: '', lines: [], tones: ['muted'], buttons: left.map((h) => door(id, h.key, h.label, hint(h.text))) }] : []),
        ...read.map((h): Row => ({ nat: '', title: h.label, lines: [h.text], buttons: [door(id, h.key, 'PUT IT AWAY', 'Puts it away again.')] })),
      ],
    });
  }
  return { ...page, note, sections };
}
