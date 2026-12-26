// The rules' own engine for the drawing tool: what JavaScriptCore is to the game on the Mac. One request a line on the way in
// ({"op":"load","file":...}, {"op":"run","text":...,"name":...}, {"op":"call","fn":...,"args":...}), one answer a line back.
import { readFileSync, writeSync } from 'node:fs';
import { createInterface } from 'node:readline';
import vm from 'node:vm';

const box = vm.createContext({});
const say = (...words) => writeSync(2, words.join(' ') + '\n');
box.__log = say;
vm.runInContext(`globalThis.console = { log: __log, info: __log, warn: __log, error: __log, debug: __log };
globalThis.__call = function (name, argumentsJson) {
  if (typeof TC !== 'object' || typeof TC[name] !== 'function') throw new Error('The rules have no function called ' + name);
  var out = TC[name].apply(TC, argumentsJson ? JSON.parse(argumentsJson) : []);
  return out === undefined ? 'null' : JSON.stringify(out);
};`, box);

function send(line) {
  const all = Buffer.from(line + '\n', 'utf8');
  for (let at = 0; at < all.length;) {
    try {
      at += writeSync(1, all, at);
    } catch (e) {
      if (e.code !== 'EAGAIN') throw e;
    }
  }
}

for await (const line of createInterface({ input: process.stdin })) {
  const ask = JSON.parse(line);
  try {
    let out = '';
    if (ask.op === 'load') vm.runInContext(readFileSync(ask.file, 'utf8'), box, { filename: ask.file });
    else if (ask.op === 'run') vm.runInContext(ask.text, box, { filename: ask.name });
    else out = box.__call(ask.fn, ask.args);
    send('1' + out);
  } catch (e) {
    send('0' + String((e && e.stack) || e).replaceAll('\n', ' | '));
  }
}
