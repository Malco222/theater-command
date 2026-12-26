// The rules begun ahead (waste, 25 December 2026: tc.Speed.RulesAhead, 0 as it comes). The rules read their book,
// 14 MB, in a quarter of a second on the Mac, and the game stood and waited for it once the campaign table was built.
// With the switch on the rules' helper is started before the table and told everything the start tells it, without
// being waited for; once the table stands the same is told again, and only where that is letter for letter what was
// told then are those answers taken. Anything else, and that helper goes and the rules are begun as they always were.
//
// The kit's own proof (unreal/TheaterCommand/Tools/rules_ahead/run.sh: the game's own RulesHost.cpp and its own start,
// cut out of CampaignSession.cpp, talking down real pipes to a real helper) runs here where there is a compiler, and
// what that proof takes on trust is pinned: the switch comes off and ships off, the game mode begins the rules before
// its table and drops what no table wanted, the start itself is the old one on another host, every way of telling
// the rules goes through the one door that keeps count, and the player's notes are asked for as the proof asks.
// @ts-ignore (node's own module: the test runs the kit's tools)
import { spawnSync } from 'node:child_process';
// @ts-ignore (node's own module: the test reads the 3D game's files from the tree)
import { existsSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
// @ts-ignore (node's own module)
import { tmpdir } from 'node:os';
// @ts-ignore (node's own module)
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const source = `${game}/Source/TheaterCommand`;
const kit = `${game}/Tools/rules_ahead`;
const read = (path: string): string => readFileSync(path, 'utf8');
const run = (words: string[], env?: Record<string, string>): { code: number | null; out: string } => {
  // @ts-ignore (node's own: the test's surroundings, handed on to the kit)
  const done = spawnSync(words[0], words.slice(1), { encoding: 'utf8', env: { ...process.env, ...env } });
  return { code: done.status, out: `${done.stdout}${done.stderr}` };
};
const has = (tool: string): boolean => run([tool, '--version']).code === 0;
const count = (text: string, piece: string): number => text.split(piece).length - 1;
/** A function's text, from the line that is its head to the first line that is a closing brace alone. */
const body = (text: string, head: string): string => {
  const from = text.indexOf(`\n${head}\n`);
  expect(from, head).toBeGreaterThan(-1);
  return text.slice(from, text.indexOf('\n}\n', from));
};

describe('the rules begun ahead (tc.Speed.RulesAhead)', () => {
  it('has its kit whole', () => {
    for (const name of ['run.sh', 'cut.py', 'host_proof.cpp', 'session_proof.cpp', 'jsc_stand_in.cjs', 'shim/CoreMinimal.h', 'shim/shim.cpp']) {
      expect(existsSync(`${kit}/${name}`), name).toBe(true);
    }
  });

  it('comes switched off, and is on no ship list', () => {
    const session = read(`${source}/Campaign/CampaignSession.cpp`);
    expect(session).toContain('TEXT("tc.Speed.RulesAhead"), 0,');
    expect(read(`${source}/Release2Ship.cpp`)).not.toContain('RulesAhead');
    // (asked as the launch has it: the table lays -TheaterSet= only later, and a ship-list row is laid as the module starts)
    expect(body(session, 'void FCampaignSession::BeginRulesAhead()')).toContain(
      'LaunchAhead::WishAtStart(TEXT("tc.Speed.RulesAhead"), CVarRulesAhead.GetValueOnGameThread()) == 0',
    );
  });

  it('is begun by the game mode before its table, and dropped where no table wanted it', () => {
    const mode = read(`${source}/Campaign/CampaignGameMode.cpp`);
    expect(count(mode, 'FCampaignSession::BeginRulesAhead();')).toBe(1);
    expect(count(mode, 'FCampaignSession::DropRulesAhead();')).toBe(1);
    const begun = mode.indexOf('FCampaignSession::BeginRulesAhead();');
    const table = mode.indexOf('Table = World->SpawnActor<ACampaignMapActor>(');
    const prepared = mode.indexOf('Session->Prepare(Error)');
    const dropped = mode.indexOf('FCampaignSession::DropRulesAhead();');
    expect(table).toBeGreaterThan(begun);
    expect(prepared).toBeGreaterThan(table);
    expect(dropped).toBeGreaterThan(prepared);
    // (nothing leaves the function between the two: what is begun is always taken or dropped)
    expect(mode.slice(begun, dropped)).not.toMatch(/\breturn\b/);
  });

  it.skipIf(!has('python3'))('starts the rules as it always did, on another host: PrepareWith is Prepare with three lines changed', () => {
    const lay = mkdtempSync(join(tmpdir(), 'tc-rules-ahead-cut-'));
    try {
      const cut = run(['python3', `${kit}/cut.py`, '--self', `${source}/Campaign/CampaignSession.cpp`, lay]);
      expect(cut.code, cut.out).toBe(0);
      const was: string = read(join(lay, 'cut_before_start.inc'));
      expect(was.startsWith('bool FCampaignSession::Prepare(FString& OutError)\n')).toBe(true);
      expect(was).toContain('\tHost = MakeUnique<FRulesHost>();\n');
      expect(was).toContain('\tconst FChartChoice& Laid = FCampaignMapData::ChartChoice();\n');
      expect(was).not.toMatch(/\b(Begun|Chart)\b/);
    } finally {
      rmSync(lay, { recursive: true, force: true });
    }
  });

  it('keeps a host begun ahead only where all of it was told again, and begins from nothing otherwise', () => {
    const prepare = body(read(`${source}/Campaign/CampaignSession.cpp`), 'bool FCampaignSession::Prepare(FString& OutError)');
    expect(prepare).toContain('Begun->AskAgain();');
    expect(prepare).toContain('if (PrepareWith(MoveTemp(Begun), FCampaignMapData::ChartChoice(), Why) && Host.IsValid() && Host->AllTaken())');
    expect(prepare).toContain('Host.Reset();');
    expect(prepare.trimEnd().endsWith('return PrepareWith(nullptr, FCampaignMapData::ChartChoice(), OutError);')).toBe(true);
  });

  it('tells the rules through one door that keeps count, letter for letter, and never more than a pipe holds', () => {
    const host = read(`${source}/Rules/RulesHost.cpp`);
    // (Evaluate, LoadScript and Call; Ask itself is called by the helper's start and by that door alone)
    expect(count(host, 'Impl->AskSo(')).toBe(3);
    expect(count(host, 'Impl->Ask(')).toBe(0);
    expect(host).toContain('!ToldAhead[Taken].Equals(Line, ESearchCase::CaseSensitive)');
    const most = Number(/static constexpr int32 MaxBytesAhead = (\d+);/.exec(host)?.[1]);
    expect(most).toBeGreaterThan(1000);
    expect(most).toBeLessThanOrEqual(16384 / 2); // (the Mac's pipe holds 16,384 bytes before the one who writes waits)
    // (a helper that has ended since is never taken, whatever it left in the pipe)
    expect(body(host, 'void FRulesHost::AskAgain()')).toContain('if (Impl->HelperEnded())');
  });

  it("asks for the player's notes as the proof's stand-in does", () => {
    const call = 'Host.IsValid() && !Host->Call(TEXT("notebook"), FString::Printf(TEXT("[%s]"), ';
    const notes = body(read(`${source}/Campaign/CampaignSession.cpp`), 'void FCampaignSession::ReadNotebook()');
    expect(count(notes, 'Host->')).toBe(1);
    expect(notes).toContain(`${call}*Clean), Json, Error)`);
    expect(read(`${kit}/session_proof.cpp`)).toContain(`${call}GNotebook.c_str()), Json, Error)`);
  });

  it.skipIf(!has('g++') || !has('node') || !has('python3'))('passes its own proof: every kind of start tells the rules what it always told them', () => {
    const lay = mkdtempSync(join(tmpdir(), 'tc-rules-ahead-'));
    try {
      const done = run(['/bin/bash', `${kit}/run.sh`], { OUT: lay });
      expect(done.out, done.out.slice(-4000)).toMatch(/\n\d\d+ checks, 0 faults\nPASS\n$/);
      expect(done.code).toBe(0);
    } finally {
      rmSync(lay, { recursive: true, force: true });
    }
  }, 480_000);
});
