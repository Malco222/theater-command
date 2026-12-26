// The saved war told ahead (waste, 25 December 2026: tc.Speed.ContinueAhead, 0 as it comes). CONTINUE stood still
// while the rules read the saved campaign: which map it was saved on, then the war itself, a quarter to half a second
// on the whole world in the Mac's logs of 24 December. With the switch on the rules are told those two things on a
// thread of their own while the opening screen is looked at, and CONTINUE takes the answers, but only where the saved
// war is letter for letter the one told then, nothing else has been told to the rules since, and their helper still
// runs. Anything else, and what was told ahead is thrown away and CONTINUE asks as it always did.
//
// The kit's own proof (unreal/TheaterCommand/Tools/continue_ahead/run.sh: the game's own reading of a saved war, its
// own CONTINUE and its own RulesHost.cpp, cut out of the sources, talking down real pipes to a real helper with the
// real book) runs here where there is a compiler, and what that proof takes on trust is pinned: the switch comes off
// and ships off, the take is as strict as said, every way of telling the rules is counted, a war is opened in two
// places only and both mind what is kept, and what the proof's stand-ins tell the rules is what the game tells them.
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
const kit = `${game}/Tools/continue_ahead`;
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

describe('the saved war told ahead (tc.Speed.ContinueAhead)', () => {
  const session = read(`${source}/Campaign/CampaignSession.cpp`);
  const mode = read(`${source}/Campaign/CampaignGameMode.cpp`);
  const host = read(`${source}/Rules/RulesHost.cpp`);

  it('has its kit whole', () => {
    for (const name of ['run.sh', 'cut.py', 'proof.cpp', 'more_stand_ins.h', '../rules_ahead/cut.py', '../rules_ahead/jsc_stand_in.cjs', '../rules_ahead/shim/CoreMinimal.h', '../rules_ahead/shim/shim.cpp']) {
      expect(existsSync(`${kit}/${name}`), name).toBe(true);
    }
    // (the saved wars its sittings continue)
    for (const name of ['usa-1942-03-landings-on', 'chn-1942-03-alone']) {
      expect(existsSync(`${game}/Tools/pacific_run/saves/${name}.json.gz`), name).toBe(true);
    }
  });

  it('comes switched off, and is on no ship list', () => {
    expect(session).toContain('TEXT("tc.Speed.ContinueAhead"), 0,');
    expect(read(`${source}/Release2Ship.cpp`)).not.toContain('ContinueAhead');
    // (asked for by the game mode alone, which does nothing at 0, and nothing in a run of steps or pictures under 2)
    const ahead = body(mode, 'void ACampaignGameMode::ContinueAhead(bool bRunOfSteps)');
    expect(ahead).toContain('if (ContinueAheadStep >= 2 || Wish <= 0 || (bRunOfSteps && Wish < 2) || !Session.IsValid() || Session->IsRunning())');
    expect(count(session, 'CVarContinueAhead.')).toBe(1);
  });

  it('takes a kept answer only where nothing came between, and each answer once', () => {
    const take = body(session, 'bool FCampaignSession::TakeSaveAhead(const TCHAR* Function, const FString& SaveText, FString& OutJson)');
    // the next one kept, and the one asked for
    expect(take).toContain('if (!Next || (Next == &Job.Peek) != bWantsMap)');
    // nothing told to the rules since, by the host's own count, and each told alone
    expect(take).toContain('else if (!Job.Peek.bAlone || (Job.Told == 2 && !Job.Read.bAlone) || !Host.IsValid() || Host->Told() != Last.After)');
    // only an answer, never a failure
    expect(take).toContain('else if (!Job.Peek.bOk || (Job.Told == 2 && !Job.Read.bOk))');
    // of a helper that still runs
    expect(take).toContain('else if (Host->HelperGone())');
    // the same saved war, capitals and all (the engine's == passes over capitals)
    expect(take).toContain('else if (!Job.Text.Equals(SaveText, ESearchCase::CaseSensitive))');
    // thrown away before anything is handed over, and handed over by moving it out
    expect(take.indexOf('DropSaveAhead(Why);')).toBeGreaterThan(-1);
    expect(take.indexOf('OutJson = MoveTemp(Next->Json);')).toBeGreaterThan(take.indexOf('DropSaveAhead(Why);'));
    expect(take).toContain('WaitSaveAhead();');
    // (and the two that take: the reading of a saved war, nothing else)
    expect(count(session, 'TakeSaveAhead(TEXT("')).toBe(2);
    expect(body(session, 'FSaveChart FCampaignSession::PeekChart(const FString& SaveText)')).toContain('if (!TakeSaveAhead(TEXT("peekChart"), SaveText, Json)');
    expect(body(session, 'bool FCampaignSession::Load(const FString& SaveText)')).toContain('const bool bRead = TakeSaveAhead(TEXT("load"), SaveText, Json)');
  });

  it('counts every way of telling the rules, in the order told', () => {
    expect(count(host, 'ToldCount.fetch_add(1, std::memory_order_acq_rel);')).toBe(3);
    for (const head of [
      'bool FRulesHost::Evaluate(const FString& Source, const FString& SourceName, FString& OutError)',
      'bool FRulesHost::LoadScript(const FString& Path, FString& OutError)',
      'bool FRulesHost::Call(const FString& Function, const FString& ArgumentsJson, FString& OutResultJson, FString& OutError)',
    ]) {
      // (counted under the gate that lets one thing be told at a time, before anything is told)
      expect(body(host, head).startsWith(`\n${head}\n{\n\tFScopeLock Hold(&Gate);\n\tToldCount.fetch_add(1, std::memory_order_acq_rel);`), head).toBe(true);
    }
    // (the door to the helper is still those three: tests/waste-rules-ahead.test.ts holds it to them)
    expect(count(host, 'Impl->AskSo(')).toBe(3);
    expect(read(`${source}/Rules/RulesHost.h`)).toContain('int64 Told() const { return ToldCount.load(std::memory_order_acquire); }');
    // (told ahead on the rules' thread: each of the two says whether it was told alone)
    expect(session).toContain('Job->Peek.bAlone = Job->Peek.After == Before + 1;');
    expect(session).toContain('Job->Read.bAlone = Before == Job->Peek.After && Job->Read.After == Before + 1;');
  });

  it('is begun once, at an idle opening screen, and never over a war or another question', () => {
    const begin = body(session, 'bool FCampaignSession::BeginSaveAhead(const FString& SaveText)');
    expect(begin).toContain('if (bSaveAheadSpent || SaveAhead.IsValid() || !bReady || bRunning || !Host.IsValid() || SaveText.IsEmpty()');
    expect(begin).toContain('|| IsAnswering() || SceneAsk.IsValid() || HandAsk.IsValid())');
    expect(begin).toContain('bSaveAheadSpent = true;');
    expect(count(session, 'bSaveAheadSpent = ')).toBe(1); // (never unspent)
    // the war itself only once its map is in, still good, and judged as CONTINUE judges it
    const ahead = body(mode, 'void ACampaignGameMode::ContinueAhead(bool bRunOfSteps)');
    expect(ahead).toContain('if (!FitsPeeked(Peeked, Session->SaveAheadText(), Why))');
    expect(ahead.trimEnd().endsWith('Session->LoadSaveAhead();')).toBe(true);
    expect(body(mode, 'bool ACampaignGameMode::FitsTable(const FString& Text, FString& Why, FString* OutChart)')).toContain(
      'return FitsPeeked(Session.IsValid() ? Session->PeekChart(Text) : FSaveChart(), Text, Why, OutChart);',
    );
    // the controller asks each frame of an idle opening screen that offers CONTINUE, and of no other
    const controller = read(`${source}/Campaign/CampaignPlayerController.cpp`);
    expect(count(controller, '->ContinueAhead(')).toBe(1);
    expect(controller).toContain(
      'if (Opening.bVisible && !Opening.bWorking && !Opening.SavedLine.IsEmpty() && !WarDue && !bEnterWhenLaid)\n\t{\n\t\tif (ACampaignGameMode* AheadMode = GetMode())\n\t\t{\n\t\t\tAheadMode->ContinueAhead(bScripted || TheaterSpeed::PictureRun());',
    );
    // (the rules are begun once in a game mode's life, so the host a kept answer came from is the host it is set against)
    expect(count(mode, 'Session->Prepare(')).toBe(1);
  });

  it('opens a war in two places only, and both mind what is kept; whoever asks the rules waits for it first', () => {
    expect(count(session, 'bRunning = true;')).toBe(2);
    const begin = session.slice(session.indexOf('\nbool FCampaignSession::Begin(const FString& Human,'), session.indexOf('\nFString FCampaignSession::Save()\n'));
    expect(begin).toContain('bRunning = true;');
    expect(begin.indexOf('DropSaveAhead(TEXT("a new war is begun instead"));')).toBeGreaterThan(begin.indexOf('DropAside();'));
    expect(begin.indexOf('Host->Call(')).toBeGreaterThan(begin.indexOf('DropSaveAhead('));
    expect(body(session, 'bool FCampaignSession::Load(const FString& SaveText)')).toContain('bRunning = true;');
    expect(body(session, 'void FCampaignSession::SettleOrder()').startsWith(
      '\nvoid FCampaignSession::SettleOrder()\n{\n\tWaitSceneAsk(); // (the month\'s scene being asked for comes first: the rules answer one thing at a time)\n\tWaitSaveAhead();',
    )).toBe(true);
    expect(body(session, 'void FCampaignSession::Settle()')).toContain('SettleOrder();');
    expect(body(session, 'void FCampaignSession::DropAside()')).toContain('Settle();');
    expect(body(session, 'FCampaignSession::~FCampaignSession()')).toContain('SaveAheadRun.Wait();');
  });

  it("tells the rules after a war is read what the proof's stand-ins tell them", () => {
    const load = body(session, 'bool FCampaignSession::Load(const FString& SaveText)');
    const ship = load.indexOf('ShipWarSwitches(*Host, Json);');
    const battle = load.indexOf('TellBattleRules();');
    const scene = load.indexOf('TellSubScene();');
    expect(ship).toBeGreaterThan(load.indexOf('TakeSaveAhead('));
    expect(battle).toBeGreaterThan(ship);
    expect(scene).toBeGreaterThan(battle);
    expect(count(load, 'Host->Call(')).toBe(1); // (the reading itself; the three after it are these)
    expect(body(session, 'void FCampaignSession::TellBattleRules()')).toContain('Host->Call(TEXT("teamFire"), bOn ? TEXT("[true]") : TEXT("[false]"), Json, Error)');
    expect(body(session, 'void FCampaignSession::TellSubScene()')).toContain('Host->Call(TEXT("subSceneOn"), GetSubScene() == TEXT("off") ? TEXT("[false]") : TEXT("[true]"), Json, Error)');
    const proof = read(`${kit}/proof.cpp`);
    expect(proof).toContain('Host->Call(TEXT("teamFire"), TEXT("[false]"), Json, Error);');
    expect(proof).toContain('Host->Call(TEXT("subSceneOn"), TEXT("[true]"), Json, Error);');
    // (and the game mode's two that the proof writes by hand are the game's)
    expect(body(mode, 'bool ACampaignGameMode::RestoreCampaign(const FString& SaveText)')).toContain('if (!Session.IsValid() || !Session->Load(SaveText))');
  });

  it.skipIf(!has('g++') || !has('node') || !has('python3'))('passes its own proof: CONTINUE tells the rules what it always told them, and takes the same war', () => {
    const lay = mkdtempSync(join(tmpdir(), 'tc-continue-ahead-'));
    try {
      const done = run(['/bin/bash', `${kit}/run.sh`], { OUT: lay, BEFORE: '' });
      expect(done.out, done.out.slice(-4000)).toMatch(/\nPASS: \d\d+ checks\. [^\n]*\n$/);
      expect(done.code).toBe(0);
    } finally {
      rmSync(lay, { recursive: true, force: true });
    }
  }, 540_000);
});
