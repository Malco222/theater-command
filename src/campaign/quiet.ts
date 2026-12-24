/**
 * (Release 2, "run the quiet months". The campaign playtest of 24 December 2026, finding 1: Greece, Turkey and
 * Hungary had 196 months with no battle and 53 without any order, and no press ended months until something needed
 * the player.) What can stop a run of quiet months, as data: the reasons, in the order they are told, and how each row
 * of the chief of staff's list is weighed. The doorway (campaign-bridge.ts, TC.needsYou) gathers the signs from the
 * game's own readings, all of them things the player is shown; this file holds no rule of the war and changes nothing.
 * Display only.
 */

/** A run of quiet months never ends more than this many months for one press. */
export const QUIET_MOST = 12;

export type QuietKey = 'over' | 'capital' | 'war' | 'danger' | 'siege' | 'ground' | 'battle' | 'enemy' | 'supplies' | 'peace'
  | 'warning' | 'offer' | 'goal' | 'ready' | 'research' | 'afford' | 'cabinet' | 'list';

/**
 * One reason a run stops. `mode` 'stands': it stops every month while the thing stands (a red alarm). 'new': it stops
 * once, in the month the thing came, measured against how the war stood when the player handed the month over; he
 * pressed the run knowing whatever stood then. `says` is the reason in plain words, for a tip or a list.
 */
export interface QuietReason { key: QuietKey; mode: 'stands' | 'new'; says: string }

/** Every reason, the most pressing first: where several hold in one month, the first of them is the one told. */
export const QUIET_REASONS: QuietReason[] = [
  { key: 'over', mode: 'stands', says: 'the war is over for your country' },
  { key: 'capital', mode: 'new', says: 'your capital has changed hands' },
  { key: 'war', mode: 'new', says: 'a country is newly at war with you, or a war of yours has ended' },
  { key: 'danger', mode: 'stands', says: 'a red alarm stands: an enemy is on your home ground, or your country can fall' },
  { key: 'siege', mode: 'stands', says: 'a town of yours is besieged' },
  { key: 'ground', mode: 'new', says: 'a province of yours has changed hands' },
  { key: 'battle', mode: 'new', says: 'your forces fought this month' },
  { key: 'enemy', mode: 'new', says: 'an enemy army stands beside your ground where none stood last month' },
  { key: 'supplies', mode: 'stands', says: 'a corps of yours has no supplies' },
  { key: 'peace', mode: 'new', says: 'an enemy offers peace' },
  { key: 'warning', mode: 'new', says: 'a warning is addressed to you' },
  { key: 'offer', mode: 'new', says: 'an offer or a question waits for your answer' },
  { key: 'goal', mode: 'new', says: 'a goal of yours is won or lost, or its next step has changed; or your next aim is won, left or newly set' },
  { key: 'ready', mode: 'new', says: 'something you ordered is ready' },
  { key: 'research', mode: 'new', says: 'a research is done and a design team is idle' },
  { key: 'afford', mode: 'new', says: 'the treasury can now pay for something it could not last month' },
  { key: 'cabinet', mode: 'new', says: 'the cabinet asks something of you' },
  { key: 'list', mode: 'new', says: "something new stands on the chief of staff's list" },
];

/** A row of the chief of staff's list, as the doorway makes it (todoRows). */
export interface QuietRow { k: string; t: string; tip: string }

/**
 * How one kind of row of the chief's list is weighed. A row belongs to the first class whose `k` matches its key and
 * whose `t` matches its title (both regular expressions; '' matches all). `key` null: a standing chore, which never
 * stops a run. `by` says when a row of the class counts as new: 'stands' always (a red alarm); 'title' when no row of
 * the class had the same title at the hand-over; 'count' when the class had no row then or its number has grown;
 * 'there' when the class had no row then. `why` is the sentence told: {t} is the row's title as a sentence, {tip} the
 * first sentence of its tip, and {task} that sentence without the speaker it opens with ("The war cabinet: Recruit an
 * agent" gives "Recruit an agent").
 */
export interface QuietRowClass { id: string; k: string; t: string; key: QuietKey | null; by: 'stands' | 'title' | 'count' | 'there'; why: string }

export const QUIET_ROWS: QuietRowClass[] = [
  { id: 'peace', k: '^page:peace$', t: '', key: 'peace', by: 'title', why: '{t}.' },
  // (The campaign playtest of 24 December 2026, second look, finds 5 and 6.) The war is decided and he has not chosen how
  // it ends, and land his cabinet asks whether to take: a run stops the month the row comes, and never for the row alone.
  { id: 'last-act', k: '^page:lastact$', t: '', key: 'offer', by: 'there', why: 'The war between the alliances is decided, and how it ends is yours to choose.' },
  { id: 'annex', k: '^page:annex$', t: '', key: 'offer', by: 'count', why: '{tip}.' },
  { id: 'cause', k: '^diplomacy$', t: '', key: 'offer', by: 'title', why: '{t}.' },
  // (The campaign playtest of 24 December 2026, find 7.) Trouble away from home: an army of his with nowhere to fall back
  // to, and an enemy at or near a town his campaign asks for. Each stops a run the month it first stands, or grows.
  { id: 'cornered', k: '^siege:', t: '(BACKS? TO THE SEA|NO WAY BACK)$', key: 'enemy', by: 'count', why: 'Trouble abroad: {t}.' },
  { id: 'goal-town', k: '^goto:', t: '((IS|ARE) THREATENED|IS UNDER SIEGE)$', key: 'enemy', by: 'title', why: '{t}.' },
  { id: 'besieged', k: '^goto:', t: 'BESIEGED$', key: 'siege', by: 'stands', why: '{t}.' },
  { id: 'supplies', k: '^goto:', t: 'NO SUPPLIES$', key: 'supplies', by: 'stands', why: '{t}.' },
  { id: 'cabinet-falls', k: '^page:cabinet$', t: 'ABOUT TO FALL$', key: 'cabinet', by: 'there', why: 'The cabinet is about to fall.' },
  { id: 'cabinet-head', k: '^page:cabinet$', t: 'WANTS A HEAD$', key: 'offer', by: 'there', why: 'The cabinet wants a head, and waits for your answer.' },
  { id: 'promise-due', k: '^page:cabinet$', t: 'PROMISE IS DUE THIS MONTH$', key: 'cabinet', by: 'there', why: 'Your promise to the cabinet is due this month.' },
  { id: 'promise-next', k: '^page:cabinet$', t: 'PROMISE IS DUE NEXT MONTH$', key: null, by: 'there', why: '' },
  { id: 'directive', k: '^page:cabinet$', t: '^A NEW DIRECTIVE$', key: 'cabinet', by: 'there', why: 'The cabinet has set a new directive: {task}.' },
  // (A directive is told when it is set. Its two reminders are chores: with them a quiet country stopped three months in every five.)
  // (Set aside while his country is in danger it asks nothing of him either: the alarm itself is what stops a run.)
  { id: 'directive-due', k: '^page:cabinet$', t: 'DIRECTIVE IS (DUE|SET ASIDE)', key: null, by: 'there', why: '' },
  { id: 'woken', k: '^siege:', t: '^THE ENEMY ', key: 'enemy', by: 'title', why: '{t}.' },
  { id: 'besieging', k: '^siege:', t: '^YOU BESIEGE ', key: null, by: 'there', why: '' },
  { id: 'road', k: '^siege:', t: '', key: 'list', by: 'title', why: '{t}.' },
  { id: 'generals', k: '^generals$', t: '', key: null, by: 'there', why: '' },
  { id: 'idle', k: '^research$', t: '', key: 'research', by: 'count', why: '{t}.' },
  { id: 'route', k: '^page:trade$', t: 'CUT$', key: 'list', by: 'count', why: '{t}.' },
  { id: 'house', k: '^page:trade$', t: '', key: 'afford', by: 'there', why: 'A country is ready to sign a trade agreement, and a trading house of yours is free.' },
  { id: 'airfield', k: '^field:', t: '', key: null, by: 'there', why: '' },
  { id: 'ruins', k: '^page:repairs$', t: '', key: null, by: 'there', why: '' },
  { id: 'uncovered', k: '^page:spies$', t: 'UNCOVERED$', key: 'list', by: 'count', why: '{t}.' },
  { id: 'spies', k: '^page:spies$', t: '', key: null, by: 'there', why: '' },
  { id: 'atom', k: '^page:atom$', t: '', key: 'list', by: 'count', why: '{t}.' },
  { id: 'order', k: '^arsenal$', t: '', key: 'afford', by: 'there', why: 'Nothing is on order, and the treasury can pay for something.' },
  { id: 'towns', k: '^page:home$', t: 'CAN BUILD', key: 'afford', by: 'there', why: 'The treasury can now pay for a building in one of your towns.' },
  { id: 'queue', k: '^page:home$', t: '', key: null, by: 'there', why: '' },
  { id: 'short', k: '^page:goals$', t: 'SHORT OF YOUR GOAL$', key: null, by: 'there', why: '' },
  // (Release 2, aims.ts: the row of his next aim stands for months. A run stops when the aim is won, left or newly
  // set, and the doorway says that from the news's own lines; the row itself never stops one.)
  { id: 'aim', k: '^page:goals$', t: '^(NEXT AIM: |YOUR NEXT AIM$)', key: null, by: 'there', why: '' },
  { id: 'step', k: '^page:goals$', t: '', key: 'goal', by: 'title', why: '{t}.' },
  // (Anything else, and any row a later build adds: told once, the month it comes.)
  { id: 'other', k: '', t: '', key: 'list', by: 'title', why: 'New on your list: {t}.' },
];

/** The class a row of the chief's list belongs to: always one, as the last class takes every row. */
export function quietRowClass(row: QuietRow): QuietRowClass {
  for (const c of QUIET_ROWS) if ((!c.k || new RegExp(c.k).test(row.k)) && (!c.t || new RegExp(c.t).test(row.t))) return c;
  return QUIET_ROWS[QUIET_ROWS.length - 1];
}

/** The number a row's title begins with: "3 CORPS HAVE NO SUPPLIES" is 3, "A CORPS HAS NO SUPPLIES" is 1. */
export function quietRowCount(t: string): number {
  const m = /^(\d+)\b/.exec(t);
  return m ? Number(m[1]) : 1;
}

/** A row as the hand-over's mark keeps it: its class, its title and its number. */
export interface QuietRowMark { id: string; t: string; n: number }
export const quietRowMark = (row: QuietRow): QuietRowMark => ({ id: quietRowClass(row).id, t: row.t, n: quietRowCount(row.t) });

/**
 * A title of the chief's list as a sentence: "ATHENS IS BESIEGED" is "Athens is besieged". The list is set in capitals,
 * so a name is given its capital back where `names` knows the word (the doorway hands it the map's names in small letters).
 */
export function quietSentence(t: string, names: (word: string) => boolean): string {
  const words = t.split('  \u00B7  ')[0].toLowerCase().split(' ');
  const out = words.map((w, i) => {
    const bare = w.replace(/[^a-z\u00E0-\u00FF'-]/g, '');
    if (i === 0 || (bare.length > 1 && names(bare))) return w.replace(/[a-z\u00E0-\u00FF]/, (ch) => ch.toUpperCase());
    return w;
  });
  return out.join(' ');
}

/** The first sentence of a tip, without its full stop. */
export function quietTip(tip: string): string {
  const m = /^(.*?[.!?])(\s|$)/.exec(tip);
  return (m ? m[1] : tip).replace(/[.!?]$/, '');
}

/** A tip's first sentence without the speaker it opens with: what follows its first colon, or all of it where there is none. */
export function quietTask(tip: string): string {
  const said = quietTip(tip);
  const at = said.indexOf(': ');
  return at < 0 ? said : said.slice(at + 2);
}

/** A sign that something needs the player: which reason, and the sentence for it. */
export interface QuietSign { key: QuietKey; why: string }

/**
 * The rows of the chief's list that count against a run: `now` as the list stands, `before` as the mark kept it at the
 * hand-over (null where there is no mark: then only what stands counts).
 */
export function quietRowSigns(now: QuietRow[], before: QuietRowMark[] | null, names: (word: string) => boolean): QuietSign[] {
  const out: QuietSign[] = [];
  for (const row of now) {
    const c = quietRowClass(row);
    if (!c.key) continue;
    if (c.by !== 'stands') {
      if (!before) continue;
      const had = before.filter((x) => x.id === c.id);
      if (c.by === 'there' && had.length) continue;
      if (c.by === 'title' && had.some((x) => x.t === row.t)) continue;
      if (c.by === 'count' && had.length && quietRowCount(row.t) <= Math.max(...had.map((x) => x.n))) continue;
    }
    out.push({ key: c.key, why: c.why.replace('{t}', quietSentence(row.t, names)).replace('{tip}', quietTip(row.tip)).replace('{task}', quietTask(row.tip)) });
  }
  return out;
}

/** The signs in the order the reasons are told: the first is the one the player reads. */
export function quietOrder(signs: QuietSign[]): QuietSign[] {
  const rank = (k: QuietKey): number => { const i = QUIET_REASONS.findIndex((r) => r.key === k); return i < 0 ? QUIET_REASONS.length : i; };
  return signs.map((x, i) => ({ x, i })).sort((a, b) => rank(a.x.key) - rank(b.x.key) || a.i - b.i).map((y) => y.x);
}

const QUIET_NUMBERS = ['No', 'One', 'Two', 'Three', 'Four', 'Five', 'Six', 'Seven', 'Eight', 'Nine', 'Ten', 'Eleven', 'Twelve'];

/**
 * The one line the card leads with when a run stops. `months` is how many months the press ended, `to` the month now
 * open ("March 1941": the card itself is headed by the month just closed, so the line says which month it is now).
 * `cause` 'need': something needs him, and `why` says what. 'most': the run reached its limit with nothing needing
 * him. 'asked': he stopped it with a key or a click. Anything else: the screen stopped it.
 */
export function quietLine(months: number, to: string, cause: string, why: string): string {
  const n = QUIET_NUMBERS[months] ?? String(months);
  const passed = `${months === 1 ? (cause === 'need' ? 'One month' : 'One quiet month') : `${n} quiet months`} passed: it is now ${to}.`;
  if (cause === 'need') return `${passed} Stopped because: ${why || 'something needs you.'}`;
  if (cause === 'most') return `${passed} Nothing needed you: press RUN QUIET MONTHS to run on.`;
  if (cause === 'asked') return `${passed} You stopped the run.`;
  return `${passed} The run stopped there.`;
}
