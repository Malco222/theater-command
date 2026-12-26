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
  { key: 'battle', mode: 'new', says: 'your army fought this month, or a raid or a fight at sea cost more than a little' },
  { key: 'enemy', mode: 'new', says: 'an enemy army stands beside your ground where none stood last month' },
  { key: 'supplies', mode: 'stands', says: 'a corps of yours has no supplies' },
  { key: 'peace', mode: 'new', says: 'an enemy offers peace' },
  { key: 'warning', mode: 'new', says: 'a warning is addressed to you' },
  { key: 'offer', mode: 'new', says: 'an offer or a question waits for your answer' },
  { key: 'goal', mode: 'new', says: 'a goal of yours is won or lost, or its next step has changed; or your next aim is won, left or newly set' },
  { key: 'ready', mode: 'new', says: 'something you ordered is ready' },
  { key: 'research', mode: 'new', says: 'a research is done and a research team is idle' },
  { key: 'afford', mode: 'new', says: 'the treasury can now pay for something it could not last month' },
  { key: 'cabinet', mode: 'new', says: 'the cabinet asks something of you' },
  { key: 'list', mode: 'new', says: "something new stands on the chief of staff's list" },
];

/** A row of the chief of staff's list, as the doorway makes it (todoRows). */
export interface QuietRow { k: string; t: string; tip: string; /** The kind of job a directive's row stands for, as the doorway names it. */ sort?: string }

/**
 * How one kind of row of the chief's list is weighed. A row belongs to the first class whose `k` matches its key and
 * whose `t` matches its title (both regular expressions; '' matches all). `key` null: a standing chore, which never
 * stops a run. `by` says when a row of the class counts as new: 'stands' always (a red alarm); 'title' when no row of
 * the class had the same title at the hand-over; 'count' when the class had no row then or its number has grown;
 * 'there' when the class had no row then. `why` is the sentence told: {t} is the row's title as a sentence, {tip} the
 * first sentence of its tip, and {task} that sentence without the speaker it opens with ("The war cabinet: Recruit an
 * agent" gives "Recruit an agent").
 */
export interface QuietRowClass {
  id: string; k: string; t: string; key: QuietKey | null; by: 'stands' | 'title' | 'count' | 'there'; why: string;
  /** For a row that says which kind of job it is (QuietRow `sort`): the kinds this class takes. Left out, the class takes every kind. */
  sort?: string[];
  /**
   * (The campaign playtest of 24 December 2026, second look, fix 1.) For a row that does not stop a run and is still
   * worth a word: the sentence the card a run stops on gives it, among what passed in the months he did not see. It is
   * told as `by` counts it new. Left out, the row is not told at all: his list shows it.
   */
  told?: string;
}

/**
 * The cabinet's directive that is kept by doing nothing: spare the army (government.json `directives`). Set, it is told
 * among the skipped months and does not stop a run. Every other directive stops the run once, when it is set: one left
 * unmet costs him the cabinet's trust, and building up a town or the army takes months, so a word a month before it
 * is due would come too late to act on. (The campaign playtest of 24 December 2026, second look, fix 1, asked that
 * the small directives stop no run. A stop when one falls due was built and measured: it moved Greece's stops and
 * removed one, 14 presses where 15 stood. So they stop it when set, as before, and the reminders never do.)
 */
export const QUIET_KEPT = ['spare'];

export const QUIET_ROWS: QuietRowClass[] = [
  { id: 'peace', k: '^page:peace$', t: '', key: 'peace', by: 'title', why: '{t}.' },
  // (The campaign playtest of 24 December 2026, second look, finds 5 and 6.) The war is decided and he has not chosen how
  // it ends, and land his cabinet asks whether to take: a run stops the month the row comes, and never for the row alone.
  { id: 'lost-war', k: '^page:lastact$', t: '^(YOUR COUNTRY IS IN ENEMY HANDS|YOU LAY DOWN YOUR ARMS)', key: 'offer', by: 'there', why: 'Your country is in enemy hands, and whether to fight on is yours to choose.' },
  { id: 'last-act', k: '^page:lastact$', t: '', key: 'offer', by: 'there', why: 'The war between the alliances is decided, and how it ends is yours to choose.' },
  { id: 'annex', k: '^page:annex$', t: '', key: 'offer', by: 'count', why: '{tip}.' },
  // (The same playtest's third round, find 4.) Bids for his goods: while nothing is sold they stop a run again
  // after 4 months, 10 and 22 (goods-page.ts bidsSort; the notice "Bids are waiting" is the first stop), since each month
  // costs him the money and one press on the page ends it, a sale or "sell to nobody". While an old contract still pays,
  // the row stops nothing: that notice comes when the contract has run out.
  { id: 'bids', k: '^page:goods$', t: '', key: 'offer', by: 'there', why: 'Countries at war still bid for your goods, and nothing is sold until you choose.', sort: ['unsold'] },
  { id: 'bids-wait', k: '^page:goods$', t: '', key: null, by: 'there', why: '' },
  { id: 'cause', k: '^diplomacy$', t: '', key: 'offer', by: 'title', why: '{t}.' },
  // (Release 2, war meetings, meeting.ts.) An ally's letter waits one month for its answer, and a place he promised an ally is
  // his to hand over: each stops a run the month it comes. A meeting he left ends with the month he hands over: it stops none.
  { id: 'ally-table', k: '^page:table:meet$', t: '', key: null, by: 'there', why: '' },
  { id: 'ally-owed', k: '^page:table:', t: '^YOU OWE ', key: 'offer', by: 'title', why: '{t}, as you promised.' },
  { id: 'ally-writes', k: '^page:table:', t: '', key: 'offer', by: 'title', why: '{t}.' },
  // (The campaign playtest of 24 December 2026, find 7.) Trouble away from home: an army of his with nowhere to fall back
  // to, and an enemy at or near a town his campaign asks for. Each stops a run the month it first stands, or grows.
  { id: 'cornered', k: '^siege:', t: '(BACKS? TO THE SEA|NO WAY BACK)$', key: 'enemy', by: 'count', why: 'Trouble abroad: {t}.' },
  { id: 'goal-town', k: '^goto:', t: '((IS|ARE) THREATENED|IS UNDER SIEGE)$', key: 'enemy', by: 'title', why: '{t}.' },
  { id: 'besieged', k: '^goto:', t: '(BESIEGED|CAN BE STORMED)$', key: 'siege', by: 'stands', why: '{t}.' },
  { id: 'supplies', k: '^(goto:|page:moves$)', t: 'NO SUPPLIES$', key: 'supplies', by: 'stands', why: '{t}.' },
  // (The Pacific playtest of 24 December 2026, finds A37, J34 and J64; forgotten.ts.) Corps cut off where only a ship can
  // reach them stop a run the month the row comes and again the month their stores give out; garrisons that have
  // withered and hold on are told by the list alone. A force ashore with its harbour wrecked stops it once, and so
  // does a fleet that waits for his order while the enemy is about; with nobody near, the fleet is a chore.
  { id: 'cut-off-last', k: '^siege:', t: '( CUT OFF | ARE CUT OFF )', key: 'supplies', by: 'title', why: '{t}: their stores run out this month.', sort: ['last'] },
  { id: 'cut-off', k: '^siege:', t: '( CUT OFF | ARE CUT OFF )', key: 'supplies', by: 'title', why: '{t}.' },
  { id: 'withered', k: '^siege:', t: ' HOLDS? OUT UNFED', key: null, by: 'there', why: '' },
  { id: 'no-harbour', k: '^goto:', t: '(^NO HARBOUR AT | HAS NO HARBOUR$)', key: 'supplies', by: 'title', why: '{tip}.' },
  { id: 'fleet-near', k: '^page:fleet:', t: '', key: 'list', by: 'there', why: 'A fleet under your own orders lies idle in harbour while the enemy is about.', sort: ['near'] },
  { id: 'fleet-idle', k: '^page:fleet:', t: '', key: null, by: 'there', why: '' },
  // (The same playtest, Japan's war, J53 and J63: the oil and the supplies ran out and no run would have stopped for it.)
  // Each stops a run once when it is about to run out and once when it has, and not again until it has clearly left that
  // state (runningdry.ts); the plain row, months ahead, stops none and is told among the months he did not see.
  { id: 'oil-out', k: '^page:oil$', t: '(HAS RUN OUT|EMPTY)$', key: 'warning', by: 'there', why: '{t}.' },
  { id: 'oil-low', k: '^page:oil$', t: '^OIL RUNS OUT ', key: 'warning', by: 'there', why: '{t}.' },
  { id: 'supplies-out', k: '^page:supplies$', t: 'EMPTY$', key: 'warning', by: 'there', why: '{t}.' },
  { id: 'supplies-low', k: '^page:supplies$', t: '^SUPPLIES RUN OUT ', key: 'warning', by: 'there', why: '{t}.' },
  // (Whole campaigns, the second night, 26 December 2026.) A fleet he laid up to save oil can sail again: no month waits for it, and it is told once.
  { id: 'laid-up', k: '^page:oil$', t: ' CAN SAIL AGAIN$', key: null, by: 'title', why: '', told: '{t}.' },
  { id: 'stores-year', k: '^page:(oil|supplies)$', t: '', key: null, by: 'title', why: '', told: '{t}, at this rate.' },
  { id: 'cabinet-falls', k: '^page:cabinet$', t: 'ABOUT TO FALL$', key: 'cabinet', by: 'there', why: 'The cabinet is about to fall.' },
  { id: 'cabinet-head', k: '^page:cabinet$', t: 'WANTS A HEAD$', key: 'offer', by: 'there', why: 'The cabinet wants a head, and waits for your answer.' },
  { id: 'promise-due', k: '^page:cabinet$', t: 'PROMISE IS DUE THIS MONTH$', key: 'cabinet', by: 'there', why: 'Your promise to the cabinet is due this month.' },
  { id: 'promise-next', k: '^page:cabinet$', t: 'PROMISE IS DUE NEXT MONTH$', key: null, by: 'there', why: '' },
  { id: 'directive-kept', k: '^page:cabinet$', t: '^A NEW DIRECTIVE$', key: null, by: 'there', why: '', sort: QUIET_KEPT, told: 'The cabinet set a new directive: {task}.' },
  { id: 'directive', k: '^page:cabinet$', t: '^A NEW DIRECTIVE$', key: 'cabinet', by: 'there', why: 'The cabinet has set a new directive: {task}.' },
  // (A directive is told when it is set. Its two reminders are chores: with them a quiet country stopped three months in every five.)
  // (Set aside while his country is in danger it asks nothing of him either: the alarm itself is what stops a run.)
  { id: 'directive-due', k: '^page:cabinet$', t: 'DIRECTIVE IS (DUE|SET ASIDE)', key: null, by: 'there', why: '' },
  // (The campaign playtest of 26 December 2026.) An army his frontier posts have warned him of: the card stopped the run the month it came.
  { id: 'frontier', k: '^(goto:|page:moves$)', t: 'ARMY ON YOUR FRONTIER$', key: null, by: 'there', why: '' },
  // (The newcomer's playtest of 26 December 2026.) The capital, and the country with it, can fall next month: a red alarm, every month it stands.
  { id: 'seat-falls', k: '^((goto|siege):|page:moves$)', t: ' CAN FALL NEXT MONTH$', key: 'danger', by: 'stands', why: '{t}.' },
  // (arrived.ts; the small countries' playtest of 25 December 2026, find 18.) A run stops for enemy troops where none stood
  // by itself, and names the place; so the row adds only the months in which an army there has grown.
  // (A town away from home that he has stood beside for longer, find 42 of the campaign's playtest, stopped it when it was new.)
  { id: 'arrived-old', k: '^(goto|siege):', t: '^A STRONGER ENEMY ', key: null, by: 'there', why: '', sort: ['old'] },
  { id: 'arrived', k: '^(goto|siege):', t: '^A STRONGER ENEMY ', key: 'enemy', by: 'title', why: '{t}.' },
  { id: 'woken', k: '^siege:', t: '^THE ENEMY ', key: 'enemy', by: 'title', why: '{t}.' },
  // (The night of 26 December 2026: one division round Chungking for 27 months.) A siege that never bites stops a run once: the row says who can close the ring.
  { id: 'ring-open', k: '^(page:moves|siege:)', t: '( IS NOT SHUT IN|^A SIEGE IS TOO WEAK TO BITE)$', key: 'list', by: 'title', why: '{t}: its stores are not running down.' },
  { id: 'besieging', k: '^siege:', t: '^YOU BESIEGE ', key: null, by: 'there', why: '' },
  // (The same playtest, find 1.) Two provinces or more lie open: one row for all of them, which opens MOVE THE ARMY. It stops
  // a run the month it comes, and not again while it stands, whichever provinces they are.
  // (The second night of whole campaigns, 26 December 2026; lastblow.ts.) One march that ends a war stops a run the month it can be made.
  { id: 'last-blow', k: '^(page:moves$|siege:)', t: ' ENDS (THE|A) WAR( WITH |$)', key: 'list', by: 'title', why: '{t}.' },
  { id: 'open-ground', k: '^page:moves$', t: '(^A PROVINCE LIES| PROVINCES LIE) OPEN$', key: 'list', by: 'there', why: '{t}.' },
  // (The sixth round, goodattacks.ts.) What his armies could take is an offer that stands for as long as the war does: it stops no run.
  { id: 'strikes', k: '^page:moves$', t: '^GROUND YOU COULD TAKE', key: null, by: 'there', why: '' },
  // (Find 47 of the campaign playtest of 25 December 2026, the bridge's moves-around.ts.) A front that has stood still for months stops
  // a run in the months its row comes: once a way round it is found, and again after half a year.
  { id: 'still', k: '^page:moves$', t: '^YOUR FRONT STANDS STILL$', key: 'list', by: 'there', why: '{tip}.' },
  { id: 'faraway', k: '^page:moves$', t: '^YOUR ARMY (IS FAR FROM THE WAR|WAITS FOR A LANDING|HAS NO SHIPS)$', key: 'list', by: 'there', why: '{tip}.' },
  // (The same night's Japan, the bridge's moves-plan.ts.) The landings his southern army was gathered for: the month the first of them can sail, and not again as each does.
  { id: 'planned', k: '^page:moves$', t: ' OF YOUR PLAN (CAN SAIL|WAITS? FOR A FLEET)$', key: 'list', by: 'there', why: '{t}.' },
  { id: 'road', k: '^siege:', t: '', key: 'list', by: 'title', why: '{t}.' },
  // (watchnow.ts) Shores a landing could sail for months ago already: the red row stopped the run when each was news.
  { id: 'shores-old', k: '^page:coast$', t: '', key: null, by: 'there', why: '' },
  // (The third playtest of 24 December 2026, find 1; reserves.ts.) Corps that wait in the rear stand on the list for as long
  // as he leaves them: a chore, so it stops no run, and it is told once among the months he did not see.
  { id: 'reserves', k: '^page:moves$', t: ' WAIT IN THE REAR$', key: null, by: 'there', why: '', told: '{t} (MOVE THE ARMY sends them up).' },
  // (And those that wait for ships, seareserves.ts: Britain's run of 1939 stopped in November for three of them.)
  { id: 'reserves-sea', k: '^page:moves$', t: ' WAIT FOR SHIPS$', key: null, by: 'there', why: '', told: '{t} (MOVE THE ARMY ships them out).' },
  { id: 'generals', k: '^(generals|page:command)$', t: '', key: null, by: 'there', why: '' },
  { id: 'idle', k: '^research$', t: '', key: 'research', by: 'count', why: '{t}.' },
  { id: 'route', k: '^page:trade$', t: 'CUT$', key: 'list', by: 'count', why: '{t}.' },
  // (The same fix: 3 of Greece's 12 stops were this row. The chance stands from month to month, so it is told and no more.)
  { id: 'house', k: '^page:trade$', t: '', key: null, by: 'there', why: '', told: 'A country was ready to sign a trade agreement, and a trading house of yours was free.' },
  { id: 'airfield', k: '^field:', t: '', key: null, by: 'there', why: '' },
  { id: 'ruins', k: '^page:repairs$', t: '', key: null, by: 'there', why: '' },
  // (The second night of whole campaigns, 26 December 2026, find 12; the bridge's bombed-row.ts.) Raids go on for years: told once, and no stop.
  { id: 'bombed', k: '^goto:', t: '^BOMBERS KEEP HITTING ', key: null, by: 'there', why: '', told: '{t}.' },
  { id: 'uncovered', k: '^page:spies$', t: 'UNCOVERED$', key: 'list', by: 'count', why: '{t}.' },
  { id: 'spies', k: '^page:spies$', t: '', key: null, by: 'there', why: '' },
  { id: 'atom', k: '^page:atom$', t: '', key: 'list', by: 'count', why: '{t}.' },
  // (The campaign playtest of 24 December 2026, find 6: "a run of quiet months went past 13,591 in hand".) Money that has
  // lain idle stops a run once, in the month it is told, and again only when he has spent or it has doubled (townworth.ts).
  // (The playtester's last look: he saves for one unit, and his staff leaves that money alone, staffspends.ts savesFor.) The
  // month the treasury holds its price.
  // (Played again that evening, find 1: Greece had saved enough in November 1939 and let quiet months pass until March 1941.)
  // Left there, it stops a run again after three months, and after a year.
  { id: 'saved', k: '^arsenal$', t: '^YOU HAVE SAVED ENOUGH$', key: 'afford', by: 'there', why: '{tip}.', sort: ['saved'] },
  { id: 'saved-old', k: '^arsenal$', t: '^YOU HAVE SAVED ENOUGH$', key: null, by: 'there', why: '' },
  // (Find 3 of the same: Romania's price for paratroopers was there for four months, their research was not
  // begun, and nothing said so.) The month the price is there and something else is not, and again when that is something new.
  { id: 'saved-waits', k: '^arsenal$', t: '^YOUR SAVINGS WAIT', key: 'afford', by: 'title', why: '{tip}.' },
  { id: 'money', k: '', t: '^MONEY LIES IDLE$', key: 'afford', by: 'there', why: '{tip}.', sort: ['new'] },
  { id: 'money-old', k: '', t: '^MONEY LIES IDLE$', key: null, by: 'there', why: '' },
  // (The third look of the same playtest, find 2: Hungary's reserve stood spent for four years, no run stopped for it and
  // the treasury went from 2,982 to 49,310.) It stops a run once, the month he can first call up more of his people, and
  // again after a year of leaving it, half a year where he has made a call since (noteMen); as long as it stands it is a chore.
  { id: 'men', k: '^page:men$', t: '', key: 'list', by: 'there', why: 'The reserve has no men left for a new corps, and you can call up more of your people (THE RESERVE OF MEN).', sort: ['new'] },
  { id: 'men-old', k: '^page:men$', t: '', key: null, by: 'there', why: '' },
  // (Release 2, wish.ts; the playtest of 25 December 2026.) A unit he has asked for comes later than promised, waits for
  // men only he can call up, or cannot come: the month the row comes, for each unit. And money free beside what is put by for one.
  { id: 'wish', k: '^arsenal$', t: '', key: 'list', by: 'title', why: '{tip}.', sort: ['wish'] },
  // (Its second playtest: Greece's units waited for men seven months running. That stops a run the month it comes and after a year.)
  { id: 'wish-old', k: '^arsenal$', t: ' WAITS? FOR MEN$', key: null, by: 'there', why: '' },
  // (The playtest of the monthly orders, 25 December 2026, finds 2 and 3.) The enemy beside his ground outnumbers his army and
  // a corps can be paid for: it stops a run the month the row comes, and so does the money for a corps his goal still lacks.
  { id: 'army', k: '^arsenal$', t: '^YOUR ARMY COULD BE LARGER$', key: 'afford', by: 'there', why: 'The enemy beside your ground has more divisions than your whole army, and the treasury can pay for a corps.' },
  { id: 'order-else', k: '^arsenal$', t: '^NOTHING ELSE IS ON ORDER$', key: 'afford', by: 'there', why: '{tip}.' },
  { id: 'order', k: '^arsenal$', t: '', key: 'afford', by: 'there', why: 'Nothing is on order, and the treasury can pay for something.' },
  { id: 'towns', k: '^page:home$', t: '^YOU CAN PAY FOR ', key: 'afford', by: 'there', why: 'The treasury can now pay for a building worth its price in one of your towns.' },
  { id: 'queue', k: '^page:home$', t: '', key: null, by: 'there', why: '' },
  { id: 'short-pays', k: '^page:goals$', t: 'SHORT OF YOUR GOAL$', key: 'afford', by: 'there', why: 'The treasury can now pay for a corps toward your goal.', sort: ['pays'] },
  { id: 'short', k: '^page:goals$', t: 'SHORT OF YOUR GOAL$', key: null, by: 'there', why: '' },
  // (Release 2, aims.ts: the row of his next aim stands for months. A run stops when the aim is won, left or newly
  // set, and the doorway says that from the news's own lines; the row itself never stops one.)
  { id: 'aim', k: '^page:goals$', t: '^(NEXT AIM: |YOUR NEXT AIM$)', key: null, by: 'there', why: '' },
  // (The clock of a campaign, whose title counts its months: a run stops as it comes and in its last three months, not in
  // each month between. The late wars of 26 December 2026: it was "New on your list" every month.)
  { id: 'clock-last', k: '^page:goals$', t: ' CAMPAIGN: [123] MONTHS? LEFT$', key: 'goal', by: 'title', why: '{t}.' },
  { id: 'clock', k: '^page:goals$', t: ' CAMPAIGN: \\d+ MONTHS LEFT$', key: 'goal', by: 'there', why: '{t}.' },
  // (An army still to go ashore opens MOVE THE ARMY where his staff sees a crossing for it: every title of these says goal or objective.)
  { id: 'step', k: '^page:(goals|moves)$', t: '(OBJECTIVE|YOUR GOAL)', key: 'goal', by: 'title', why: '{t}.' },
  // (Anything else, and any row a later build adds: told once, the month it comes.)
  { id: 'other', k: '', t: '', key: 'list', by: 'title', why: 'New on your list: {t}.' },
];

/** The class a row of the chief's list belongs to: always one, as the last class takes every row. */
export function quietRowClass(row: QuietRow): QuietRowClass {
  for (const c of QUIET_ROWS) if ((!c.k || new RegExp(c.k).test(row.k)) && (!c.t || new RegExp(c.t).test(row.t)) && (!c.sort || (!!row.sort && c.sort.includes(row.sort)))) return c;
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

/** Whether a row of a class is new since the hand-over whose list is `before` ('stands' is new every month it stands). */
function quietNewRow(c: QuietRowClass, row: QuietRow, before: QuietRowMark[]): boolean {
  if (c.by === 'stands') return true;
  const had = before.filter((x) => x.id === c.id);
  if (c.by === 'there') return !had.length;
  if (c.by === 'title') return !had.some((x) => x.t === row.t);
  return !had.length || quietRowCount(row.t) > Math.max(...had.map((x) => x.n));
}
const quietFill = (words: string, row: QuietRow, names: (word: string) => boolean): string =>
  words.replace('{t}', quietSentence(row.t, names)).replace('{tip}', quietTip(row.tip)).replace('{task}', quietTask(row.tip));

/**
 * The rows of the chief's list that count against a run: `now` as the list stands, `before` as the mark kept it at the
 * hand-over (null where there is no mark: then only what stands counts).
 */
export function quietRowSigns(now: QuietRow[], before: QuietRowMark[] | null, names: (word: string) => boolean): QuietSign[] {
  const out: QuietSign[] = [];
  for (const row of now) {
    const c = quietRowClass(row);
    if (!c.key || (c.by !== 'stands' && !before) || !quietNewRow(c, row, before ?? [])) continue;
    out.push({ key: c.key, why: quietFill(c.why, row, names) });
  }
  return out;
}

/** The rows that came since the hand-over, do not stop a run and are told all the same (QuietRowClass `told`): each as its sentence. */
export function quietRowsTold(now: QuietRow[], before: QuietRowMark[], names: (word: string) => boolean): string[] {
  const out: string[] = [];
  for (const row of now) {
    const c = quietRowClass(row);
    if (!c.key && c.told && quietNewRow(c, row, before)) out.push(quietFill(c.told, row, names));
  }
  return out;
}

/**
 * What a month of raids and fights at sea may cost him and still pass for little: a run is not stopped for less. (The
 * campaign playtest of 24 December 2026, second look, fix 1: Britain from September 1939 pressed RUN QUIET MONTHS eight
 * times for eight months, the first six for "Enemy aircraft came over London" or "Your ships fought: North Sea".)
 * Sized on that same war: in Britain's dearest month before May 1940 its air force lost 12 aircraft of about a thousand,
 * its own raids counted, and its navy 2 cruisers and destroyers of some sixty. So the run stops for twice that: `aircraft`
 * or `ships` (cruisers, destroyers and submarines) lost in the month. A small country has less to lose: for it the
 * figure is `share` of what it had as the month was handed over, and never under `least`, as one loss is no blow.
 * Whatever the count, four things always stop it: a battleship or a carrier sunk, his or the enemy's; the first raid of
 * the war on his capital; a town of his that a raid brings onto his list of damaged towns; and one it leaves in ruins.
 */
export const QUIET_LITTLE = { aircraft: 25, ships: 4, share: 0.1, least: 2 };

/** Whether a month's losses are more than little: `lost` of the `had` he had, against QUIET_LITTLE's figure for them. */
export function quietDear(what: 'aircraft' | 'ships', lost: number, had: number): boolean {
  return lost >= Math.max(QUIET_LITTLE.least, Math.min(QUIET_LITTLE[what], Math.ceil(had * QUIET_LITTLE.share)));
}

/** The raids and sea fights of one month that touched him, counted for the card a run stops on. */
export interface QuietFights {
  /** The places on his ground that were raided, his aircraft lost there and the raiders shot down. */
  raided: string[]; lostHome: number; downHome: number;
  /** His aircraft's other flights that met or struck the enemy, his losses on them and the enemy's. */
  flown: number; lostOut: number; downOut: number;
  /** Where his ships fought, once for each fight ("in the North Sea"); ships of his lost, and the enemy's sunk, to guns or bombs. */
  seas: string[]; shipsLost: number; shipsSunk: number;
  /** How often his ships shelled a coast. */
  shelled: number;
}

const quietTimes = (n: number): string => (n === 1 ? 'once' : n === 2 ? 'twice' : `${(QUIET_NUMBERS[n] ?? String(n)).toLowerCase()} times`);
const quietNumber = (n: number): string => (n < 10 ? (QUIET_NUMBERS[n] ?? String(n)).toLowerCase() : String(n));
const quietNames = (all: string[]): string => (all.length < 2 ? all.join('') : `${all.slice(0, -1).join(', ')} and ${all[all.length - 1]}`);
/** Each different entry of a list with how often it is there, the commonest first. */
function quietTally(all: string[]): { what: string; n: number }[] {
  const out: { what: string; n: number }[] = [];
  for (const what of all) { const had = out.find((x) => x.what === what); if (had) had.n++; else out.push({ what, n: 1 }); }
  return out.map((x, i) => ({ x, i })).sort((a, b) => b.x.n - a.x.n || a.i - b.i).map((y) => y.x);
}

/**
 * The one line that counts the raids and sea fights of the months he did not see, '' where there were none: "London was
 * raided in three of these months: 14 aircraft lost, 9 shot down. Your ships fought twice in the North Sea: no ship lost."
 */
export function quietFightsLine(unseen: { month: string; fights: QuietFights | null }[]): string {
  const all = unseen.filter((m): m is { month: string; fights: QuietFights } => !!m.fights);
  const sum = (f: (x: QuietFights) => number): number => all.reduce((n, m) => n + f(m.fights), 0);
  const cap = (t: string): string => t.slice(0, 1).toUpperCase() + t.slice(1);
  const planes = (lost: number, down: number): string => `${lost ? `${lost} aircraft` : 'no aircraft'} lost, ${down || 'none'} shot down`;
  const out: string[] = [];
  const hit = all.filter((m) => m.fights.raided.length);
  if (hit.length) {
    const places = quietTally(hit.flatMap((m) => m.fights.raided.filter((x, i, xs) => xs.indexOf(x) === i))).map((x) => x.what);
    const more = places.length - 3;
    const who = more > 0 ? `${places.slice(0, 3).join(', ')} and ${quietNumber(more)} more ${more === 1 ? 'place' : 'places'}` : quietNames(places);
    const when = hit.length === 1 ? `in ${hit[0].month}` : hit.length === unseen.length ? `in all ${quietNumber(hit.length)} of these months` : `in ${quietNumber(hit.length)} of these months`;
    out.push(`${cap(who)} ${places.length === 1 ? 'was' : 'were'} raided ${when}: ${planes(sum((x) => x.lostHome), sum((x) => x.downHome))}.`);
  }
  const flown = sum((x) => x.flown);
  if (flown) out.push(`Your own aircraft went out ${quietTimes(flown)}: ${planes(sum((x) => x.lostOut), sum((x) => x.downOut))}.`);
  const seas = quietTally(all.flatMap((m) => m.fights.seas));
  const lost = sum((x) => x.shipsLost), sunk = sum((x) => x.shipsSunk);
  const ships = `${lost ? `${quietNumber(lost)} ${lost === 1 ? 'ship' : 'ships'}` : 'no ship'} lost${sunk ? `, ${quietNumber(sunk)} sunk` : ''}`;
  if (seas.length) out.push(`Your ships fought ${quietNames(seas.map((x) => `${quietTimes(x.n)} ${x.what}`))}: ${ships}.`);
  else if (lost || sunk) out.push(`At sea: ${ships}.`);
  const shelled = sum((x) => x.shelled);
  if (shelled) out.push(`Your ships shelled an enemy coast ${quietTimes(shelled)}.`);
  return out.join(' ');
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
