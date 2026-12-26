// Bundles one doorway of the rules into the one JavaScript file the game runs, in American spelling.
//   node Tools/american/build.mjs <doorway.ts> <out.js> <the bundle's first line>
// The options are those build_rules.sh and build_land_rules.sh have always given esbuild. TC_SPELLING=british bundles
// the rules as they are written, letter for letter as before this tool.

import { dirname, join, resolve } from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';
import { REPO, american } from './plugin.mjs';

const [entry, outfile, banner] = process.argv.slice(2);
if (!entry || !outfile || !banner) { console.error('usage: node Tools/american/build.mjs <doorway.ts> <out.js> <the bundle\'s first line>'); process.exit(2); }
const { build } = createRequire(join(REPO, 'package.json'))('esbuild');
const british = process.env.TC_SPELLING === 'british';
try {
  await build({
    entryPoints: [resolve(entry)], outfile: resolve(outfile), bundle: true, format: 'iife', platform: 'neutral', target: 'es2020', charset: 'utf8', logLevel: 'warning',
    banner: { js: banner },
    // (always from the project's folder, so the bundle's path notes read the same whoever runs it, from wherever)
    absWorkingDir: join(dirname(fileURLToPath(import.meta.url)), '..', '..'),
    plugins: british ? [] : [american],
  });
} catch { process.exit(1); }
if (british) console.log('(TC_SPELLING=british: the words as the sources write them)');
