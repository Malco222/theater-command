// The BUILD door's list of forces to raise, slim cards (release 2, tc.UI.BuildDoor with tc.UI.CardWhy; Brian, 16
// December 2026: "i still dont find an easy place to build units? also how do you build tanks and planes?").
//
// The Mac's pictures of Tuesday 22 December 2026 showed the list with two cards and the head of a third, where Brian
// had been told about five: a card that cannot be ordered stood four lines tall, and an ORDER AGAIN box with nothing
// to repeat took a card's room over the list. The mend is the 3D game's own layout, with no rule and nothing in a
// save, so there is nothing to play here. What this file holds is the screen code's own text: that a card that
// cannot be ordered is the slim one, that its sentence is cut where the controller's sentence gives the treasury's
// month (the cut and the sentence must go on agreeing), that a long GO button keeps a line of its own, and that the
// empty ORDER AGAIN box is put away through the BUILD door only. The Mac's pictures
// (Tools/map_feel/builddoor.steps.txt, 003 and 004) are its real test.
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';

const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${f}`, import.meta.url), 'utf8') as string;
const pc = src('Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
const hud = src('Source/TheaterCommand/Campaign/CampaignHUD.cpp');
const steps = src('Tools/map_feel/builddoor.steps.txt');
const standing = src('Tools/map_feel/standing.steps.txt');

/** One function of the screen's code, from its opening line to the comment that ends its block. */
function card(): string {
  const from = hud.indexOf('TSharedRef<SWidget> HomeRaiseCard(const FHomeRaise& Offer, bool bWhy, bool bBuilders, bool bAim)');
  expect(from).toBeGreaterThan(0);
  const to = hud.indexOf('// ---- (end release 2)', from);
  expect(to).toBeGreaterThan(from);
  return hud.slice(from, to);
}

describe('the BUILD door\'s list of forces: a card that cannot be ordered is slim', () => {
  it('is the slim card only with the plain reasons on, and only where the order cannot be given', () => {
    const c = card();
    expect(c).toContain('const bool bSlimCard = bWhy && !Offer.bOk;');
    // (a card that can be ordered keeps where it forms, its note and x1 x2 x3 on its face, as before)
    expect(c).toContain('if (!bSlimCard && !Offer.Where.IsEmpty() && !Offer.Note.Contains(Offer.Where))');
    expect(c).toMatch(/if \(!bSlimCard\)\s*\{\s*Words->AddSlot\(\)\.AutoHeight\(\)\.Padding\(0\.0f, 1\.0f, 0\.0f, 0\.0f\)\[HomeWords\(Offer\.bOk \|\| Offer\.Why\.IsEmpty\(\) \? Offer\.Note : Offer\.Why\)\];/);
    expect(c).toContain('bAim ? Aimed(TEXT("order"), Button) : Button');
  });

  it('says what is missing over the card\'s whole width, and where it would form in its tip', () => {
    const c = card();
    const slim = c.slice(c.indexOf('if (bSlimCard)\n'));
    expect(slim).toContain('FString SlimLine = !Fix.Line.IsEmpty() ? Fix.Line : !Offer.Why.IsEmpty() ? Offer.Why : Offer.Note;');
    // (the line is a slot of the card's own column, under the row that holds the name and the button)
    expect(slim.indexOf('SlimWhole->AddSlot()')).toBeGreaterThan(slim.indexOf('[SlimSide]'));
    expect(slim).toContain('.ToolTipText(FText::FromString(SlimTip))[SlimWhole]');
    expect(slim).toContain('TEXT("Forms in %s.")');
    expect(slim).toContain('TEXT("Built in %s.")');
  });

  it('ends the months of saving at the months, by the very words the controller writes', () => {
    const c = card();
    expect(c).toContain('SlimLine.Find(TEXT(" of saving at +"), ESearchCase::CaseSensitive)');
    expect(c).toContain('SlimLine = SlimLine.Left(SavingAt) + TEXT(" of saving.");');
    // (the sentence it cuts: if this changes, the cut finds nothing and the long sentence wraps again)
    expect(pc).toContain('TEXT("Short by %s: about %d month%s of saving at +%s a month.")');
  });

  it('keeps a long GO button on a line of its own, and a short one beside the name', () => {
    const c = card();
    expect(c).toContain('const bool bSlimBeside = !Fix.Button.IsEmpty() && Fix.Button.Len() <= 16;');
    expect(c).toContain('TSharedRef<SWidget> SlimSide = bSlimBeside ? CardGoButton(Fix) : Button;');
    expect(c).toMatch(/if \(!Fix\.Button\.IsEmpty\(\) && !bSlimBeside\)\s*\{\s*SlimWhole->AddSlot\(\)\.AutoHeight\(\)\.HAlign\(HAlign_Left\)\.Padding\(0\.0f, 5\.0f, 0\.0f, 0\.0f\)\[CardGoButton\(Fix\)\];/);
    // (the buttons the controller gives: two short, two that name a town)
    for (const label of ['OPEN RESEARCH', 'BUY ABROAD']) {
      expect(pc).toContain(`Fix.Button = TEXT("${label}");`);
      expect(label.length).toBeLessThanOrEqual(16);
    }
    expect(pc).toContain('Fix.Button = FString::Printf(TEXT("RAISE IT IN %s")');
    expect(pc).toContain('Fix.Button = FString::Printf(TEXT("BUILD A FACTORY WORKS IN %s');
  });

  it('puts the ORDER AGAIN box away while there is nothing to repeat, through the BUILD door only', () => {
    expect(hud).toContain('SNew(SBox).Visibility(bDoor && !Board.bAgain ? EVisibility::Collapsed : EVisibility::Visible)[Again]');
    expect(hud.split('[Again]').length - 1).toBe(1);
  });

  it('has its pictures asked for: the list on the Mac, and the two towns whose tags met an airfield\'s badge', () => {
    expect(steps).toContain('no ORDER AGAIN box while nothing has been raised');
    expect(steps).toContain('the four army cards and THE ARMY\'s head stand whole in the list without scrolling');
    expect(standing).toContain('look-at\tVienna near');
    expect(standing).toContain('look-at\tNorthumbria near');
  });
});
