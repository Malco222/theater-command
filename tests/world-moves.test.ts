// tc.UI.WorldMoves (release 2, the 3D game): late in a war on the whole world a month's end takes 5 to 20 seconds, and
// all the table said meanwhile was evening. The rules tell the game, between two countries, how many have had their month,
// and END THE MONTH counts them: "31 of 62 countries". Its hand and a line go by how long they take, a great power's month
// being ten times a small country's. OFF until Brian has seen it. Held here: the game's side reads three numbers in one,
// waits for nobody, and is the old button while off.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const read = (file: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${file}`, 'utf8');

describe('the 3D game\'s side', () => {
  const host = read('Rules/RulesHost.cpp');
  const session = read('Campaign/CampaignSession.cpp');
  const player = read('Campaign/CampaignPlayerController.cpp');
  const hud = read('Campaign/CampaignHUD.cpp');

  it('is off as it comes, and no row turns it on before Brian has seen it', () => {
    expect(player).toMatch(/CVarWorldMoves\(\s*TEXT\("tc\.UI\.WorldMoves"\), 0,/);
    expect(read('Release2Ship.cpp')).not.toContain('tc.UI.WorldMoves');
  });

  it('hands the rules its listener before they load, only where it is asked for', () => {
    const at = session.indexOf('globalThis.TC_HOST_MONTH_PROGRESS = typeof __moved ===');
    expect(at).toBeGreaterThan(-1);
    expect(at).toBeLessThan(session.indexOf('if (!Host->LoadScript(bReal ? RealRules'));
    expect(session.slice(at - 400, at)).toContain('TEXT("tc.UI.WorldMoves")');
    // (both ways the rules run know __moved: the helper's own line, and a function of the game's)
    expect(host).toContain("var __moved = function (a, b, c) { print('%' + (a | 0) + '/' + (b | 0) + '/' + (c | 0)); };");
    expect(host).toContain('JSObjectMakeFunctionWithCallback(Impl->Context, MovedName, &MovedCallback)');
  });

  it('reads the helper\'s count as a line of its own, never as the answer, and drops last month\'s before the next', () => {
    const ask = host.slice(host.indexOf('bool Ask(const FString& Line'), host.indexOf('FRulesHost::FRulesHost()'));
    const count = ask.indexOf('Got.StartsWith(TEXT("%"))');
    expect(count).toBeGreaterThan(-1);
    expect(count).toBeLessThan(ask.indexOf('Got.StartsWith(TEXT("="))'));
    const aside = session.slice(session.indexOf('void FCampaignSession::EndMonthAside('));
    expect(aside.indexOf('FRulesHost::ForgetMonthProgress();')).toBeLessThan(aside.indexOf('Order(TEXT("endMonth")'));
    // (as many bits written as read: the count, of how many, the share in thousandths)
    expect(host).toContain('<< 40) | (static_cast<uint64>(All) << 16) | static_cast<uint64>(FMath::Clamp(Share, 0, 1000))');
    expect(host).toContain('static_cast<int32>(Told >> 40);');
    expect(host).toContain('(Told >> 16) & 0xFFFFFFu');
    // (three numbers in one, so no reader meets half of a count; no lock, so no frame waits for the rules)
    expect(host).toContain('std::atomic<uint64> MonthMoved{ 0 };');
  });

  it('shows it on END THE MONTH only while he waits for the month', () => {
    expect(player).toContain('return bMonthTurning && IsWorldMovesStyle() && FRulesHost::GetMonthProgress(OutMoved, OutOf, OutShare);');
    expect(hud).toContain('TEXT("%d of %d countries"), Moved, Of');
    expect(hud).toMatch(/\.Hand_Lambda\(\[this\]\(\) \{ return static_cast<float>\(MonthOf\([^\n]*\)\) \+ WorldMoved\(\); \}\)/);
  });

  it('has its picture taken while the month is played, once a month, for Brian to see on his Mac first', () => {
    const steps = read('Campaign/CampaignStepPlayer.cpp');
    expect(steps).toMatch(/bMonth && !bWaitSeen && Player\.GetWorldMoved\(Moved, Of, Share\) && Share >= 0\.5f/);
    expect(steps).toContain('TEXT("step-%03d-waiting.png"), Logged + 1');
  });
});
