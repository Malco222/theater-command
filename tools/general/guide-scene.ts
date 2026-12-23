// The saved war of the guide's picture steps (unreal/TheaterCommand/Tools/field_notes/guide.steps.txt): FIRST COMMAND's
// Germany as May 1940 opens, the ten lessons behind it, one line in the intelligence report that can be checked. Made and
// checked through the 3D game's own doorway file, with the ship list on, so a save made here is a save the game made.
// A change of the rules under it can part the war from the words: check it, and make it again where they no longer come.
//
// From the repository's root:
//   npx esbuild tools/general/guide-scene.ts --bundle --platform=node --format=esm --outfile=dist/guide-scene.mjs --log-level=warning
//   node dist/guide-scene.mjs --make     (writes the save)
//   node dist/guide-scene.mjs --check    (plays the steps on it and prints each note; exit code 1 where one does not come)
import { readFileSync, writeFileSync } from 'node:fs';
import '../../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const FOLDER = 'unreal/TheaterCommand/Tools/field_notes', SAVE = `${FOLDER}/guide-ger-may1940.save.json`, BOOK = `${FOLDER}/guide-notebook.json`;
const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8');
const ship: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') ship.push(m[2]);
(globalThis as any).TC_HOME_FRONT = 1; (globalThis as any).TC_BUILD_DOOR = 1; // (as the 3D game sets them for its two boards)
const book = () => JSON.parse(readFileSync(BOOK, 'utf8'));
const note = () => TC.lessonNow({}).note;
/** The first line of the report that can be checked now, as the note's pointer finds it. */
const checkable = () => TC.page('spyreport', -1).sections.flatMap((x: any) => x.rows ?? []).flatMap((r: any) => r.buttons ?? []).find((b: any) => b.ok && /^spyrep:(photo|patrol):/.test(b.act));

if (process.argv.includes('--make')) {
  TC.start({ human: 'GER', view: 'grand', seed: 7, world: true, level: 'cadet', depth: 'field', first: true, ship });
  TC.r2Ship(ship);
  TC.notebook(book());
  while (!/May 1940/.test(JSON.stringify(TC.view().date ?? TC.view()).slice(0, 4000)) && TC.view().turn < 9) TC.endMonth();
  writeFileSync(SAVE, TC.save().text);
  console.log('saved at turn', TC.view().turn);
}
let bad = 0;
const want = (what: string, ok: boolean, shown: unknown): void => { if (!ok) bad++; console.log(ok ? 'ok  ' : 'BAD ', what, '|', typeof shown === 'string' ? shown : JSON.stringify(shown)); };
TC.notebook(book());
TC.load(readFileSync(SAVE, 'utf8'));
TC.r2Ship(ship);
want('goals comes first', note()?.id === 'goals', note());
TC.page('goals', -1);
want('GOALS opened is its deed', TC.lessonNow({}).stamped.includes('goals'), TC.guide({}).state);
TC.lessonAct('again:town');
want('the town note, asked for in the Guide', note()?.id === 'town', note());
const town = TC.page('home', -1).home.towns.find((t: any) => t.best?.ok);
want('a building can be ordered', !!town, town && [town.name, town.best]);
if (town) TC.act(town.best.act);
want('ordering it is the deed', TC.lessonNow({}).stamped.includes('town'), TC.guide({}).state);
TC.lessonAct('again:agent');
want('the agent note', note()?.id === 'agent', note());
TC.lessonAct('later'); // (the agent's note put away, as step 014 does)
TC.lessonAct('again:report');
want('the report note', note()?.id === 'report', note());
want('one line of the report can be checked', !!checkable(), checkable());
if (checkable()) TC.act(checkable().act);
want('checking it is the deed', TC.lessonNow({}).stamped.includes('report'), TC.guide({}).state);
console.log('guide', JSON.stringify(TC.guide({}).groups.at(-1)), 'on', TC.guide({}).on);
process.exit(bad ? 1 : 0);
