// tc.Speed.HandAhead (the 3D game's campaign map): the frame in which an army is taken in hand asked the rules five
// questions (whether it stands, where it can reach, what the trains can do, what a gate keeps, its province's orders):
// 15 to 20 ms of a frame 42 to 72 ms long on the Mac's campaign logs of 23 December 2026, and more in a great country's
// war. They are now asked on the rules' own thread while the pointer rests on the flag, and kept as tc.Speed.RulesMemo
// keeps a question's answer, so the press finds them answered. Held here, by reading the 3D game's sources: only
// questions are asked, by the arguments the hand itself uses, of nothing but what the thread was given; nothing waits
// for it but what must ask the rules; whatever changes the war takes its answers before the kept ones are forgotten;
// and off, nothing is asked ahead.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const session = readFileSync(`${source}/Campaign/CampaignSession.cpp`, 'utf8');
const sessionHead = readFileSync(`${source}/Campaign/CampaignSession.h`, 'utf8');
const bargains = readFileSync(`${source}/Campaign/BargainCalls.cpp`, 'utf8');
const player = readFileSync(`${source}/Campaign/CampaignPlayerController.cpp`, 'utf8');
const playerHead = readFileSync(`${source}/Campaign/CampaignPlayerController.h`, 'utf8');
const steps = readFileSync(`${source}/Campaign/CampaignStepPlayer.cpp`, 'utf8');
const speed = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const speedHead = readFileSync(`${source}/Campaign/TheaterSpeed.h`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b, from).toBeGreaterThan(a);
  return text.slice(a, b);
};
const of = (name: string): string => between(session, `FCampaignSession::${name}(`, '\n}\n');
const ahead = of('HandAhead');
const take = of('TakeHandAsk');
const settle = of('Settle');
const deliver = of('Deliver');
const call = of('CallRules');
const thread = between(ahead, 'HandAskRun = AsyncThread(', '8 * 1024 * 1024);');
const questions = between(session, 'static const TSet<FString> Questions = {', '};');

describe('what an army asks as it is taken in hand, asked ahead', () => {
  it('is on as it comes, and off asks nothing ahead', () => {
    expect(speed).toMatch(/CVarHandAhead\(\s*TEXT\("tc\.Speed\.HandAhead"\), 1,/);
    expect(speed).toContain('bool HandAhead()\n\t{\n\t\treturn CVarHandAhead.GetValueOnGameThread() != 0;\n\t}');
    expect(speedHead).toContain(' *   tc.Speed.HandAhead    1 (default');
    expect(speedHead).toContain('bool HandAhead(); // (tc.Speed.HandAhead)');
    // (the first thing it does; and it needs the rules' own thread and the kept answers)
    expect(ahead.indexOf('if (!TheaterSpeed::HandAhead() || !TheaterSpeed::RulesMemo() || CVarRulesAside.GetValueOnGameThread() == 0)\n\t{\n\t\treturn;')).toBeGreaterThan(-1);
    expect(ahead.indexOf('!TheaterSpeed::HandAhead()')).toBeLessThan(ahead.indexOf('HandAsk = Job;'));
    // (nothing else makes a hand's asking: with the switch off there is never one to wait for or to take)
    expect(session.match(/HandAsk = Job;/g)).toHaveLength(1);
    expect(session.match(/MakeShared<FHandAsk/g)).toHaveLength(1);
  });

  it('is never waited for where it is asked, and steps aside for an order, a month\'s scene and a hand being asked for', () => {
    expect(ahead).toContain('if (!bRunning || !Host.IsValid() || RegionId == INDEX_NONE || IsAnswering() || SceneAsk.IsValid() || HandAsk.IsValid() || !View.bHumanUp)\n\t{\n\t\treturn;');
    for (const never of ['.Wait()', 'Settle(', 'SettleOrder(', 'Deliver(', 'TakeHandAsk(', 'CallRules(', 'Host->Call(', 'RulesMemo.Reset', 'RulesMemo.Add', 'TakeView(']) {
      expect(ahead, never).not.toContain(never);
    }
    // (an order's own answering is what IsAnswering says; the hand asked ahead is not an order, so the table takes its presses)
    expect(sessionHead).toContain('bool IsAnswering() const { return Aside.IsValid() || static_cast<bool>(AsideThen); }');
    // (this hand's reach kept already: nothing is asked; one whose answers could not be kept is not asked for every frame)
    expect(ahead).toContain('if (Field.Num() == 0 || RulesMemo.Contains(FString(TEXT("reach|")) + ReachArgs(Field)))\n\t{\n\t\treturn;');
    expect(ahead).toContain('if (RegionId == HandAskRegion && Now - HandAskAt < 1.0)\n\t{\n\t\treturn;');
    expect(ahead.indexOf('RulesMemo.Contains(FString(TEXT("reach|")) + ReachArgs(Field))')).toBeLessThan(ahead.indexOf('Job->Ids = MoveTemp(Field);'));
  });

  it('asks only questions, which change nothing in the war and are kept', () => {
    const asked = [...thread.matchAll(/Ask\(TEXT\("([A-Za-z]+)"\)/g)].map((m) => m[1]);
    expect(asked).toEqual(['stands', 'reach', 'railShow', 'gateLeft', 'province']);
    for (const name of asked) {
      expect(questions, name).toContain(`TEXT("${name}")`);
    }
    // (the rules are asked nothing else there)
    expect(thread.match(/Rules->Call\(/g)).toHaveLength(1);
    expect(thread).toContain('if (!Rules->Call(Question, Asked, Said, Wrong))');
  });

  it('asks them by the arguments the hand itself uses, so that a kept answer is found', () => {
    // (the hand: his corps there that can be ordered, those in the field, else the town's; its general, else the adjective)
    expect(ahead).toContain('if (Unit.Region != RegionId || Unit.Nation != View.Human)\n\t\t{\n\t\t\tcontinue;\n\t\t}\n\t\tif (General.IsEmpty() && !Unit.General.IsEmpty())\n\t\t{\n\t\t\tGeneral = Unit.General;\n\t\t}\n\t\tif (Unit.bCanOrder)\n\t\t{\n\t\t\t(Unit.bInTown ? InTown : Field).Add(Unit.Id);');
    expect(ahead).toContain('if (Field.Num() == 0)\n\t{\n\t\tField = MoveTemp(InTown);\n\t}');
    expect(ahead).toContain('Job->Army = General.IsEmpty() ? FString::Printf(TEXT("the %s army"), *Adjective) : FString::Printf(TEXT("%s\'s army"), *General);');
    const pick = between(player, 'bool ACampaignPlayerController::PickUpArmyIn(int32 RegionId)', '\n}\n');
    expect(pick).toContain('if (Unit.Region == RegionId && Unit.Nation == View.Human && Unit.bCanOrder)\n\t\t{\n\t\t\t(Unit.bInTown ? Within : Orderable).Add(Unit.Id);');
    expect(pick).toContain('if (Orderable.Num() == 0)\n\t{\n\t\tOrderable = MoveTemp(Within);\n\t}');
    const orders = between(player, 'void ACampaignPlayerController::RefreshOrders()', '\n}\n');
    expect(orders).toContain('HandArmy = General.IsEmpty() ? FString::Printf(TEXT("the %s army"), *Adjective) : FString::Printf(TEXT("%s\'s army"), *General);');
    expect(orders).toContain('const FString Adjective = Nation && !Nation->Adjective.IsEmpty() ? Nation->Adjective : View.Human;');
    // (each question's own arguments, made one way for the question and for the asking ahead)
    expect(thread).toContain('Ask(TEXT("stands"), RegionArgs(Job->Region));');
    expect(thread).toContain('Ask(TEXT("reach"), ReachArgs(Job->Ids));');
    expect(thread).toContain('Ask(TEXT("railShow"), RailShowArgs(Job->Ids, Walked, Job->Army, Job->Ids));');
    expect(thread).toContain('Ask(TEXT("gateLeft"), ReachArgs(Job->Ids));');
    expect(thread).toContain('Ask(TEXT("province"), RegionArgs(Job->Region));');
    expect(session).toContain('if (CallRules(TEXT("stands"), RegionArgs(RegionId), Object))');
    expect(session).toContain('!CallRules(TEXT("reach"), ReachArgs(CorpsIds), Object)');
    expect(session).toContain('!CallRules(TEXT("railShow"), RailShowArgs(CorpsIds, March, Army, ArmyIds), Object)');
    expect(session).toContain('if (!CallRules(TEXT("province"), RegionArgs(RegionId), Object))');
    // (gateLeft's arguments are spelt out where it is asked: the same text as the reach's)
    expect(session).toContain('CallRules(TEXT("gateLeft"), FString::Printf(TEXT("[[%s]]"), *IdList(CorpsIds)), Object)');
    expect(session).toContain('FString ReachArgs(const TArray<int32>& CorpsIds)\n\t{\n\t\treturn FString::Printf(TEXT("[[%s]]"), *IdList(CorpsIds));');
    // (the ground walked to, as RefreshOrders hands it to the railway's question)
    expect(thread).toContain('if (!bAttack && War.IsEmpty())\n\t\t\t\t\t{\n\t\t\t\t\t\tWalked.Add(static_cast<int32>(Entry->GetIntegerField(TEXT("id"))));');
    expect(orders).toContain('if (!Step.bAttack && !Step.IsWar())\n\t\t\t{\n\t\t\t\tWalked.Add(Step.Region);');
    expect(orders).toContain('FRailShow Trains = Session->RailShow(PickedCorps, Walked, HandArmy, HandArmyIds);');
  });

  it('reads nothing on the rules\' thread but what it was given', () => {
    expect(ahead).toContain('HandAskRun = AsyncThread([Rules, Job]()');
    expect(thread).toContain('auto Ask = [Rules, &Job](const FString& Question, const FString& Asked) -> FString');
    for (const never of ['this', 'View', 'RulesMemo', 'HandAskRegion', 'HandAskAt', 'Host', 'Aside', 'SceneAsk', 'bRunning', 'TheaterSpeed::', 'THEATER_SPEED_SCOPE', 'UE_LOG', 'CVar', 'General', 'Field', 'InTown', 'Adjective', 'RegionId']) {
      expect(thread, never).not.toMatch(new RegExp(`\\b${never.replace(/[:]/g, '\\$&')}\\b`));
    }
    // (said done last, and read only after that)
    expect(thread.trimEnd().endsWith('Job->bDone.store(true, std::memory_order_release);\n\t},')).toBe(true);
    expect(take.indexOf('HandAsk->bDone.load(std::memory_order_acquire)')).toBeLessThan(take.indexOf('Job->Kept'));
  });

  it('is taken into the kept answers on the game thread, waited for only where asked to', () => {
    expect(take).toContain('if (!HandAsk.IsValid())\n\t{\n\t\treturn;\n\t}');
    expect(take).toContain('if (!HandAsk->bDone.load(std::memory_order_acquire))\n\t{\n\t\tif (!bWait)\n\t\t{\n\t\t\treturn;\n\t\t}');
    expect(take).toContain('HandAskRun.Wait();');
    expect(take).toContain('if (TheaterSpeed::RulesMemo() && IsQuestion(Kept.Function))\n\t\t{\n\t\t\tRulesMemo.Add(Kept.Function + TEXT("|") + Kept.Arguments, MoveTemp(Kept.Json));');
    // (the key is the one CallRules looks a question up by)
    expect(call).toContain('const FString Key = bQuestion && TheaterSpeed::RulesMemo() ? Function + TEXT("|") + ArgumentsJson : FString();');
    // (once a frame where it is in; waited for before an order or a month's scene is given to the rules' thread)
    expect(deliver.indexOf('TakeHandAsk(bWait);')).toBeGreaterThan(-1);
    expect(deliver.indexOf('TakeHandAsk(bWait);')).toBeLessThan(deliver.indexOf('if (Aside.IsValid()'));
    const order = between(session, 'void FCampaignSession::Order(', 'AsideRun = AsyncThread(');
    expect(order.indexOf('Deliver(true);')).toBeGreaterThan(-1);
    expect(order.indexOf('Deliver(true);')).toBeLessThan(order.indexOf('RulesMemo.Reset();'));
    const scene = between(session, 'void FCampaignSession::SubSceneAside(', 'SceneAskRun = AsyncThread(');
    expect(scene).toContain('Deliver(true);');
    // (and the session does not go while the thread is at work)
    expect(between(session, 'FCampaignSession::~FCampaignSession()', '\n}\n')).toContain('if (HandAskRun.IsValid())\n\t{\n\t\tHandAskRun.Wait();');
  });

  it('is taken before anything that changes the war forgets the kept answers', () => {
    const order = between(session, 'void FCampaignSession::Order(', 'AsideRun = AsyncThread(');
    // (every call but a question already kept waits for it and takes it, before the kept answers are forgotten)
    expect(settle).toBe('FCampaignSession::Settle()\n{\n\tTakeHandAsk(true); // (tc.Speed.HandAhead: a hand\'s questions being asked ahead come first, and are kept before whatever follows may forget them)\n\tSettleOrder();');
    const taken = call.indexOf('if (HandAsk.IsValid() && !(IsQuestion(Function) && TheaterSpeed::RulesMemo() && RulesMemo.Contains(Function + TEXT("|") + ArgumentsJson)))\n\t{\n\t\tTakeHandAsk(true);\n\t}');
    expect(taken).toBeGreaterThan(-1);
    expect(taken).toBeLessThan(call.indexOf('SettleOrder();'));
    expect(taken).toBeLessThan(call.indexOf('RulesMemo.Reset();'));
    expect(taken).toBeLessThan(call.indexOf('RulesMemo.Find(Key)'));
    expect(taken).toBeLessThan(call.indexOf('Host->Call('));
    expect(call).not.toMatch(/\bSettle\(\);/); // (its own waiting is the two above)
    // (whatever else forgets the kept answers has settled first, in its own function, or forgets them for a new war)
    const bodies = session.split(/\n(?=[A-Za-z][^\n]* FCampaignSession::[A-Za-z~]+\()/);
    let forgets = 0;
    for (const body of bodies) {
      const name = (body.match(/FCampaignSession::([A-Za-z~]+)\(/) ?? [])[1] ?? '';
      if (name === 'CallRules' || name === 'TakeHandAsk' || name === 'HandAhead' || name === 'SettleOrder') {
        continue; // (SettleOrder: an order's own forgetting; its two callers have taken the hand, as held above and below)
      }
      let at = body.indexOf('RulesMemo.Reset();');
      while (at > -1) {
        ++forgets;
        const before = body.slice(0, at);
        expect(/\b(Settle|DropAside)\(\);|Deliver\(true\);|TakeHandAsk\(true\);/.test(before), `${name} forgets the kept answers with no hand taken first`).toBe(true);
        at = body.indexOf('RulesMemo.Reset();', at + 1);
      }
    }
    expect(forgets).toBeGreaterThan(8);
    expect(session.match(/\bSettleOrder\(\);/g)).toHaveLength(2); // (Settle's and CallRules')
    // (and no hand is being asked for while an order is: HandAhead steps aside for one, and an order waits for the hand before it begins)
    expect(order.indexOf('Deliver(true);')).toBeLessThan(order.indexOf('Aside = Job;'));
    // (and whatever asks the rules itself has settled first, but the two the war's start and load tell after their own)
    for (const [text, where] of [[session, 'the session'], [bargains, 'the bargains']] as const) {
      for (const body of text.split(/\n(?=[A-Za-z][^\n]* FCampaignSession::[A-Za-z~]+\()/)) {
        const name = (body.match(/FCampaignSession::([A-Za-z~]+)\(/) ?? [])[1] ?? '';
        const asks = body.indexOf('Host->Call(');
        if (asks < 0 || name === 'CallRules' || name === 'TellBattleRules' || name === 'TellSubScene') {
          continue;
        }
        expect(/\b(Settle|DropAside)\(\);|Deliver\(true\);/.test(body.slice(0, asks)), `${where}: ${name} asks the rules with nothing settled first`).toBe(true);
      }
    }
    for (const teller of ['TellBattleRules();', 'TellSubScene();']) {
      for (const body of bodies) {
        const name = (body.match(/FCampaignSession::([A-Za-z~]+)\(/) ?? [])[1] ?? '';
        const at = body.indexOf(teller);
        if (at > -1) {
          expect(/\b(Settle|DropAside)\(\);/.test(body.slice(0, at)), `${name} tells the rules with nothing settled first`).toBe(true);
        }
      }
    }
  });

  it('is asked for while the pointer rests on a flag of his that is not in hand', () => {
    const tick = between(player, 'void ACampaignPlayerController::PlayerTick(float DeltaTime)', '\nvoid ACampaignPlayerController::');
    const rest = between(tick, 'AArmyPiece* Rested = ', 'RestedFlag = Rested;');
    expect(rest).toContain('!bBusy && !IsAnswering() && !bRightHeld && (!bLeftHeld || WaitingFlag.Get() == PointedPiece) && !bPointerOverPanel');
    expect(rest).toContain('&& PointedPiece && RingedPiece.Get() != PointedPiece && CanPickUp(PointedPiece) ? PointedPiece : nullptr;');
    // (the same flag two frames running: a pointer passing over asks nothing)
    expect(rest).toContain('if (Rested && RestedFlag.Get() == Rested)\n\t\t{\n\t\t\tHandAheadIn(Rested->GetRegionId());');
    // (after the table is known busy or not, and before the press is read: a press this frame finds last frame's rest)
    expect(tick.indexOf('const bool bBusy = IsTableBusy();')).toBeLessThan(tick.indexOf('AArmyPiece* Rested = '));
    expect(tick.indexOf('AArmyPiece* Rested = ')).toBeLessThan(tick.indexOf('const bool bLeftPress = WasInputKeyJustPressed(EKeys::LeftMouseButton);'));
    const into = between(player, 'void ACampaignPlayerController::HandAheadIn(int32 RegionId)', '\n}\n');
    expect(into).toContain('if (!Session || !Map.IsValid() || RegionId == INDEX_NONE || RegionId == ArmyRegion)\n\t{\n\t\treturn;');
    expect(into).toContain('Session->HandAhead(RegionId, Nation && !Nation->Adjective.IsEmpty() ? Nation->Adjective : Human);');
    expect(playerHead).toContain('void HandAheadIn(int32 RegionId);');
    expect(playerHead).toContain('TWeakObjectPtr<AArmyPiece> RestedFlag;');
    // (taking the army up is as it was: it asks what it asked, and finds it kept)
    expect(player.match(/HandAheadIn\(/g)).toHaveLength(3); // (its head, the pointer's rest and a run's)
  });

  it('can be played by a run\'s steps, which move no pointer', () => {
    const rested = between(player, 'void ACampaignPlayerController::PickUpRested(int32 RegionId)', '\n}\n');
    expect(rested).toContain('HandAheadIn(RegionId);\n\tRestedPickUp = RegionId;\n\tRestedPickUpAt = FPlatformTime::Seconds() + 0.25;');
    const tick = between(player, 'void ACampaignPlayerController::PlayerTick(float DeltaTime)', '\nvoid ACampaignPlayerController::');
    expect(tick).toContain('if (RestedPickUp != INDEX_NONE && FPlatformTime::Seconds() >= RestedPickUpAt)\n\t{\n\t\tconst int32 RestedDue = RestedPickUp;\n\t\tRestedPickUp = INDEX_NONE;\n\t\tif (!bBusy && !IsAnswering())\n\t\t{\n\t\t\tPickUpArmyIn(RestedDue);');
    const verb = between(steps, 'else if (Verb == TEXT("rest-select-province"))', '\n\telse if (Verb == TEXT("select-unit"))');
    expect(verb).toContain('if (!Find(Step.Target) || Region == INDEX_NONE)\n\t\t{\n\t\t\tbMissing = true;');
    expect(verb).toContain('if (!Player.IsTableBusy())\n\t\t\t{\n\t\t\t\tPlayer.PickUpRested(Region);');
    // (the step is judged no sooner than 1.1 s after the press, well after the quarter of a second)
    expect(steps).toContain('const float Settle = bMonth ? 2.5f : bAir ? AirSettle : bLand ? LandSettle : 1.1f;');
  });
});
