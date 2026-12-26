// The land rules' side of quickpass.sh: the game's own bundle (Content/Rules/land-rules.js), a battle opened as FLandLive
// opens it, and the calls the test makes of it answered, a line each way: "to 12.500", "scout 40.000", "pass 95.000", and
// "ms" for what the last call took. Usage: node quickpass-rules.mjs <bundle> <test program> <key> <att|def> [its arguments ...]
// (key: a set piece's, or a campaign battle's ticket file, *.json, as the campaign hands it over)
import { spawn } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { basename } from 'node:path';
import { createInterface } from 'node:readline';
import vm from 'node:vm';

const [bundle, program, key, me, ...rest] = process.argv.slice(2);
const world = vm.createContext({ console });
world.globalThis = world;
vm.runInContext(readFileSync(bundle, 'utf8'), world);
const TC = vm.runInContext('TC', world);
// (most of the rows of release 2, as Saturday's game has them)
const rows = Object.fromEntries(['pursue', 'runs', 'gunwise', 'tankwise', 'atguns', 'mech', 'trucks', 'stand', 'facing', 'blast', 'escort', 'pierce', 'longshot', 'sight', 'life', 'soundranging', 'crossing', 'exits',
  'teamwork', 'cars', 'aa', 'seasoned', 'shellwise', 'leaders', 'tankmind', 'tankmg', 'hatches', 'fallen', 'spg', 'td'].map((k) => [k, true]));
const opts = { me, setup: false, platoons: false, ...rows };
const header = key.endsWith('.json') ? TC.landStartTicket(JSON.parse(readFileSync(key, 'utf8')), opts) : TC.landStart(key, 11, opts);
TC.landHedges([], []);
const test = spawn(program, [`${basename(key, '.json')} (${me})`, ...rest], { stdio: ['pipe', 'pipe', 'inherit'] });
test.stdin.write(JSON.stringify(header) + '\n');
let ms = 0;
createInterface({ input: test.stdout }).on('line', (line) => {
  const [what, at] = line.split(' ');
  if (what === 'ms') { test.stdin.write(ms.toFixed(3) + '\n'); return; }
  const from = performance.now(), t = Number(at);
  const said = JSON.stringify(what === 'to' ? TC.landTo(t, 50) : what === 'scout' ? TC.landScout(t) : TC.landPass(t));
  ms = performance.now() - from;
  test.stdin.write(said + '\n');
});
test.stdin.on('error', () => {});
test.on('exit', (code) => process.exit(code ?? 1));
