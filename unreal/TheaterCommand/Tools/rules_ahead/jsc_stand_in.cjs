#!/usr/bin/env node
// A stand-in for the Mac's own JavaScript shell (jsc), for Tools/rules_ahead/run.sh: the three things of it that the
// rules' doorway uses (readline, print, load), on Node. The doorway's own text is run as the game wrote it. Every line
// that reaches the doorway is also written, as it is read, into $RULES_PROOF_HEARD/<process id>.heard, so that the proof
// can set what one helper was told against what another was told.
'use strict';
const fs = require('fs');
const vm = require('vm');
const heardDir = process.env.RULES_PROOF_HEARD || '';
const heard = heardDir ? fs.openSync(heardDir + '/' + process.pid + '.heard', 'w') : -1;
const slow = Number(process.env.RULES_PROOF_SLOW_LOAD || 0); // (ms a load takes longer here, as a big book does)
let kept = Buffer.alloc(0);
globalThis.readline = function () {
	for (;;) {
		const at = kept.indexOf(10);
		if (at >= 0) {
			const line = kept.subarray(0, at).toString('latin1');
			kept = kept.subarray(at + 1);
			if (heard >= 0) fs.writeSync(heard, line + '\n');
			return line;
		}
		const chunk = Buffer.alloc(65536);
		let got = 0;
		try { got = fs.readSync(0, chunk, 0, chunk.length, null); } catch (e) { if (e.code === 'EAGAIN') continue; if (e.code === 'EOF') got = 0; else throw e; }
		if (got <= 0) { if (heard >= 0) fs.writeSync(heard, '(the line to it ended)\n'); return undefined; }
		kept = Buffer.concat([kept, chunk.subarray(0, got)]);
	}
};
globalThis.print = function (...parts) { fs.writeSync(1, parts.join(' ') + '\n'); };
globalThis.load = function (path) {
	if (slow > 0) Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, slow);
	vm.runInThisContext(fs.readFileSync(path, 'utf8'), { filename: path });
};
vm.runInThisContext(fs.readFileSync(process.argv[2], 'utf8'), { filename: process.argv[2] });
