// The war kept by itself is never written over, never lost, and says when it could not be saved (Release 2; the
// playtester who tries to break the game, 26 December 2026, finds 1 and 2).
// @ts-ignore (node's own module)
import { execFileSync, spawnSync } from 'node:child_process';
// @ts-ignore (node's own module)
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
// @ts-ignore (node's own module)
import { tmpdir } from 'node:os';
// @ts-ignore (node's own module)
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const source = (f: string) => readFileSync(`${game}/Source/TheaterCommand/Campaign/${f}`, 'utf8');
const compiler = ['c++', 'clang++', 'g++'].find((c) => spawnSync(c, ['--version']).status === 0);
const between = (s: string, a: string, b: string) => {
  const from = s.indexOf(a);
  expect(from, a).toBeGreaterThan(-1);
  const to = s.indexOf(b, from + a.length);
  expect(to, b).toBeGreaterThan(-1);
  return s.slice(from, to);
};

describe('the war kept by itself', () => {
  const mode = source('CampaignGameMode.cpp');

  it.skipIf(!compiler)('outlives a full disk of every size and a game stopped at every step of a save', () => {
    const out = mkdtempSync(join(tmpdir(), 'save-'));
    try {
      execFileSync(compiler as string, ['-std=c++20', '-O1', `-I${game}/Source/TheaterCommand`, `${game}/Tools/save_keeping/save_test.cpp`, '-o', join(out, 'save_test')]);
      // (it ends with an error where one of its checks fails)
      expect(execFileSync(join(out, 'save_test'), { encoding: 'utf8' })).toMatch(/40 months, 10 stops, 0 faults/);
    } finally {
      rmSync(out, { recursive: true, force: true });
    }
  }, 60_000);

  it('goes onto the disk one way only: at a month\'s end, from the menu and on quitting', () => {
    const save = between(mode, 'void ACampaignGameMode::SaveCampaign(bool bAside)', 'bool ACampaignGameMode::TakeSaveTrouble(');
    expect(save).toContain('NoteSave(SaveWork(MoveTemp(Text))());');
    expect(save).toContain('SaveWriting = Async(EAsyncExecution::ThreadPool, SaveWork(MoveTemp(Text)));');
    // (written straight only in the disk SaveKeeping is given, never over SaveFile())
    expect(mode).not.toMatch(/SaveStringToFile\([^;]*\*SaveFile\(\)/);
    expect(save.match(/SaveStringToFile\(/g)).toHaveLength(1);
  });

  it('says when it could not be saved, on the map and beside CONTINUE', () => {
    expect(between(mode, 'FString ACampaignGameMode::OtherMapNote() const', 'if (bWholeWarStranded')).toContain('return SaveTrouble.IsEmpty() ? KeptNote : SaveTrouble;');
    expect(source('CampaignPlayerController.cpp')).toMatch(/Keeper->TakeSaveTrouble\(Unsaved\)\)\s*\{\s*Notify\(Unsaved, /);
    expect(mode).toContain("Your war could not be saved: this computer's disk is full. Your last save is safe.");
  });

  it('is read from the one kept before it where the save will not open, by every way in', () => {
    // (CONTINUE reads in ReadSavedCampaign, or, where it is not read ahead yet, in ContinueCampaign itself)
    const ways = ['bool ACampaignGameMode::KeepAutosaveAsWar(', 'bool ACampaignGameMode::IsAutosaveKept()', 'void ACampaignGameMode::ContinueAhead(',
      mode.includes('bool ACampaignGameMode::ReadSavedCampaign(') ? 'bool ACampaignGameMode::ReadSavedCampaign(' : 'bool ACampaignGameMode::ContinueCampaign('].filter((way) => mode.includes(way));
    expect(ways.length).toBeGreaterThan(2);
    for (const way of ways) {
      const body = mode.slice(mode.indexOf(way), mode.indexOf('\n}\n', mode.indexOf(way)));
      expect(body, way).toContain('KeptFile()');
      expect(body, way).not.toContain('SaveFile()');
    }
  });
});
