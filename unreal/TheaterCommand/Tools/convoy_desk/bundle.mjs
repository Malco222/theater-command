// Bundles live.ts (the game's own bridge, served line by line) for node, in the spelling the game's bundle has
// (Tools/american), so that the desk is tried and drawn with the words a player reads.
//   node Tools/convoy_desk/bundle.mjs <out.mjs>      TC_SPELLING=british: the words as the sources write them

import { createRequire } from 'node:module';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { REPO, american } from '../american/plugin.mjs';

const out = process.argv[2];
if (!out) { console.error('usage: node Tools/convoy_desk/bundle.mjs <out.mjs>'); process.exit(2); }
const here = dirname(fileURLToPath(import.meta.url));
const { build } = createRequire(join(REPO, 'package.json'))('esbuild');
try {
  await build({
    entryPoints: [join(here, 'live.ts')], outfile: resolve(out), bundle: true, format: 'esm', platform: 'node', charset: 'utf8', logLevel: 'warning',
    absWorkingDir: join(here, '..', '..'),
    plugins: process.env.TC_SPELLING === 'british' ? [] : [american],
  });
} catch { process.exit(1); }
