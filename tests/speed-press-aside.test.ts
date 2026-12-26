// tc.Speed.PressAside (the 3D game's campaign pages): a button on a page is answered in the frame it is pressed in, and
// that frame waits for the rules twice over: for the order (66 ms on average and 162 at worst on the MacBook Air's
// campaign logs of the night of 24 December 2026) and for the page read again (50 and 197). With the switch on the rules
// answer on their own thread, as a march's are, with what the page and the hand ask after it, and the page changes a few
// frames later. Held here, by reading the 3D game's sources: off as it comes, and then the press is what it was; the rules
// are asked the same things in the same order either way; an answer asked ahead is taken only where it is the very next
// thing asked; and nothing opens, closes or presses a page over an answer still to come.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand/Campaign';
const session = readFileSync(`${source}/CampaignSession.cpp`, 'utf8');
const sessionHead = readFileSync(`${source}/CampaignSession.h`, 'utf8');
const player = readFileSync(`${source}/CampaignPlayerController.cpp`, 'utf8');
const playerHead = readFileSync(`${source}/CampaignPlayerController.h`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b, from).toBeGreaterThan(a);
  return text.slice(a, b);
};
const of = (name: string): string => between(session, `FCampaignSession::${name}(`, '\n}\n');
const mine = (name: string): string => between(player, `ACampaignPlayerController::${name}(`, '\n}\n');
const press = mine('PressPage');
const after = mine('AfterPress');
const aside = between(press, 'if (const int32 Aside = CVarPressAside.GetValueOnGameThread();', '\n\t\treturn;\n\t}\n\tFString Note, Next;');
const guess = between(aside, '(const FCampaignSession::FActAnswer& Answer)\n\t\t\t{', '\n\t\t\t},');
const order = of('Order');
const call = of('CallRules');

describe('a page\'s button answered beside the game', () => {
  it('is off as it comes, and off the press is what it was: the order, then all that follows it, in the same frame', () => {
    expect(player).toMatch(/CVarPressAside\(\s*TEXT\("tc\.Speed\.PressAside"\), 0,/);
    expect(aside).toContain('if (const int32 Aside = CVarPressAside.GetValueOnGameThread(); Aside >= 2 || (Aside == 1 && !bScripted))');
    expect(press.endsWith([
      '\tFString Note, Next;', '\tTArray<FSortie> Sorties;', '\tFActExtras Extras;',
      '\tconst bool bOk = Session->Act(Action, PageRegion(Page.Id), Note, &Sorties, &Next, &Extras);',
      '\tAfterPress(Action, bOk, Note, Next, Sorties, Extras);'].join('\n'))).toBe(true);
    // (only a press given aside is ever out, so with the switch off FinishPress does nothing wherever it is called)
    expect(player.match(/bPressOut = true;/g)).toHaveLength(1);
    expect(aside).toContain('bPressOut = true;');
    expect(playerHead).toContain('bool bPressOut = false;');
    expect(mine('FinishPress')).toContain('{\n\tif (bPressOut)\n\t{');
    // (and only an act given aside ever asks a page or a fleet ahead)
    expect(session.match(/Next\.Rooms|Next\.Fleet/g)!.length).toBeGreaterThan(0);
    expect(player.match(/\.Rooms\.Emplace\(/g)).toHaveLength(2);
    expect(guess.match(/\.Rooms\.Emplace\(/g)).toHaveLength(2);
  });

  it('gives both ways of answering one reading of the answer, and one half that follows it', () => {
    expect(of('Act')).toContain('ReadAct(Object, bOk, OutNote, OutSorties, OutOpen, OutExtras);');
    expect(of('ActAside')).toContain('ReadAct(Answer, Read->bOk, Read->Note, &Read->Sorties, &Read->Open, &Read->Extras);');
    for (const one of ['Act', 'ActAside']) {
      expect(of(one), one).toContain('TEXT("act"), PageArgs(Action, RegionId)');
    }
    expect(aside).toContain('Me->AfterPress(Pressed, Answer.bOk, Answer.Note, Answer.Open, Answer.Sorties, Answer.Extras);');
    expect(aside.indexOf('Me->bPressOut = false;')).toBeLessThan(aside.indexOf('Me->AfterPress('));
    expect(after).toContain('Page = Session->Page(Id, PageRegion(Id));');
  });

  it('works out on the rules\' thread what will be asked, from nothing but what it was given', () => {
    const given = between(aside, '[Room, City', '](const FCampaignSession::FActAnswer& Answer)');
    for (const each of ['Room', 'City = RaiseDesk.City', 'Selected = SelectedRegion', 'Army = ArmyRegion', 'Hand = PickedCorps', 'bPlain = !bByRail && !bBySea', 'Adjective = HandAdjective()', 'Fleet = FleetInHand']) {
      expect(given, each).toContain(each);
    }
    for (const never of ['this', 'Session->', 'Map', 'Page.', 'PageRegion(', 'SelectedRegion', 'ArmyRegion', 'RaiseDesk', 'FleetInHand']) {
      expect(guess, never).not.toContain(never);
    }
    // (the rule for a page's province is one, given what it reads)
    expect(playerHead).toContain('return RegionOfPage(Id, RaiseDesk.City, SelectedRegion, ArmyRegion);');
    expect(playerHead).toContain('static int32 RegionOfPage(const FString& Id, int32 City, int32 Selected, int32 Army)');
    // (the page: none where AfterPress puts it away, else the one the rules name where it is another, then the same one)
    expect(guess).toContain('Answer.Extras.Shell != INDEX_NONE || Answer.Extras.SeaFight != INDEX_NONE || Answer.Sorties.Num() > 0 || Answer.Open == TEXT("close")');
    expect(guess).toContain('if (!Answer.Open.IsEmpty() && Answer.Open != Room)');
    expect(after).toContain('if (bOk && !Next.IsEmpty() && Next != Page.Id)');
    expect(guess.indexOf('Ask.Rooms.Emplace(Answer.Open,')).toBeLessThan(guess.indexOf('Ask.Rooms.Emplace(Room,'));
  });

  it('asks the rules in the order the game thread does: the hand\'s questions, the fleet in hand, the page', () => {
    const thread = between(order, 'AsideRun = AsyncThread(', '8 * 1024 * 1024);');
    const places = ['Ask(TEXT("stands")', 'Ask(TEXT("reach")', 'Ask(TEXT("railShow")', 'AskInTurn(TEXT("fleetInHand")', 'AskInTurn(TEXT("page")'].map((x) => thread.indexOf(x));
    expect(places.every((x) => x > 0)).toBe(true);
    expect([...places].sort((a, b) => a - b)).toEqual(places);
    // (in AfterPress the table and the hand come before the page)
    expect(after.indexOf('RefreshOrders();')).toBeGreaterThan(-1);
    expect(after.indexOf('RefreshOrders();')).toBeLessThan(after.indexOf('Session->Page('));
    // (by the same words, so that each is found)
    expect(of('Page')).toContain('CallRules(TEXT("page"), PageArgs(Id, RegionId), Object)');
    expect(of('FleetInHand')).toContain('CallRules(TEXT("fleetInHand"), RegionArgs(FleetId), Object)');
    // (one that cannot be answered ends the asking, and a page that does not read is followed by the next)
    expect(thread).toContain('bInTurn = Read.IsValid() && !(Read->TryGetBoolField(TEXT("ok"), bReads) && bReads);');
  });

  it('takes an answer asked ahead only where it is the very next thing asked, and keeps none past the button\'s own Then', () => {
    const taken = between(call, 'if (!bQuestion && !IsBesideTheWar(Function))', 'const FString Key =');
    expect(taken.indexOf('RulesMemo.Reset();')).toBeLessThan(taken.indexOf('PressAhead.Num() > 0'));
    expect(taken).toContain('if (PressAhead[0].Function == Function && PressAhead[0].Arguments == ArgumentsJson)');
    expect(taken.indexOf('PressAhead.RemoveAt(0);')).toBeLessThan(taken.indexOf('PressAhead.Reset();'));
    // (an order still being answered is taken before the kept answers are looked at)
    expect(call.indexOf('SettleOrder();')).toBeLessThan(call.indexOf('PressAhead'));
    const deliver = of('Deliver');
    expect(deliver).toContain('AsideThen = nullptr;\n\t\tRun();\n\t\tPressAhead.Reset();');
    expect(of('DropAside')).toContain('PressAhead.Reset();');
    expect(of('SettleOrder')).toContain('PressAhead = MoveTemp(Job->Ahead);');
    expect(sessionHead).toContain('TArray<FAskedAhead> PressAhead;');
  });

  it('lets nothing open, close or press a page before the answer still to come is laid', () => {
    for (const name of ['OpenPage', 'ClosePage', 'StepBackPage']) {
      expect(mine(name), name).toMatch(/\)\n\{\n\tFinishPress\(\);/);
    }
    for (const name of ['EnterKey', 'EscapeKey', 'SpaceKey', 'TabKey']) {
      const key = mine(name);
      expect(key.indexOf('FinishPress();'), name).toBeGreaterThan(-1);
      expect(key.indexOf('FinishPress();'), name).toBeLessThan(key.indexOf('if (IsAnswering())'));
    }
    // (a second button: the first is laid, and the second goes on only where its page still stands, by a copy of its words)
    expect(press).toContain('const FString Again = Action, On = Page.Id;\n\t\tFinishPress();\n\t\tif (bPageOpen && Page.Id == On)\n\t\t{\n\t\t\tPressPage(Again);');
    expect(aside).toContain('const FString Pressed = Action, Room = Page.Id;\n\t\tSession->Deliver(true);');
    // (the month's end finishes any answer first, as it always has)
    expect(mine('FinishAnswer')).toContain('Session->Deliver(true);');
    // (every place that reads a page into the room is one of those, or runs after them)
    expect(player.match(/\bPage = (Session->Page\(|MoveTemp\(Was\)|Then;)/g)).toHaveLength(6);
  });
});
