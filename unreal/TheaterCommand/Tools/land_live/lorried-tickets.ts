// The lorried infantry's campaign tickets for seat.sh and trucks.sh (the land playtest's TESTS-6: the only ticket with
// lorries, the Poznan one, was never in the tree): each set piece's own ticket (ticketOf, the attacker the human side)
// with every infantry force of both sides made lorried ('inf' to 'mot'), as {ticket}. Writes lorried-<piece>.json here.
// Run: npx esbuild Tools/land_live/lorried-tickets.ts --bundle --platform=node --format=esm --outfile=/tmp/lorried-tickets.mjs && node /tmp/lorried-tickets.mjs <folder>
import { writeFileSync } from 'node:fs';
import { PIECES, ticketOf } from '../../../../src/battle/land/pieces';

const out = process.argv[2] ?? '.';
for (const key of ['normandy-1944', 'prokhorovka-1943']) {
  const piece = PIECES.find((p) => p.key === key);
  if (!piece) throw new Error(`no set piece ${key}`);
  const ticket = structuredClone(ticketOf(piece, piece.seeds[0], 'att'));
  let n = 0;
  for (const side of [ticket.att, ticket.def])
    for (const f of side.forces)
      if (f.kind === 'inf') {
        f.kind = 'mot';
        n++;
      }
  const file = `${out}/lorried-${key.split('-')[0]}.json`;
  writeFileSync(file, `${JSON.stringify({ ticket })}\n`);
  console.log(`${file}: ${n} infantry forces lorried`);
}
