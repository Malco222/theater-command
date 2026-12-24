// tc.Speed.PlainPiece (the 3D game's land battles fought live): a piece's two long lists of plain numbers are read as
// they go, not into a tree (LandFeed::AppendDelta's bQuick). The battle laid from the pieces is the same to the bit only
// while a few things hold, and they are held here: both ways read every number with one reader; nothing of a piece is
// taken before the whole of it is read, and a piece the quick reader does not know is read whole by the tree; a man who
// tells more than his number and his points is taken by the tree's own code; and the game reads the switch once as a
// live battle opens. That the battles are the same is played out on the game's own code, piece by piece, by
// unreal/TheaterCommand/Tools/land_piece/run.sh.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const at = (file: string): string => readFileSync(`${source}/${file}`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b).toBeGreaterThan(a);
  return text.slice(a, b);
};
const flat = (text: string): string => text.replace(/\s+/g, ' ');

describe('a live land battle\'s pieces read as they go lay the battle the tree lays', () => {
  const json = at('Battle/LandJson.cpp');
  const feed = at('Battle/LandFeed.cpp');
  const append = flat(between(feed, 'bool AppendDelta(const std::string& Source, Recording& R, Grown& Out, std::string& OutError, bool bQuick)', 'std::sort(Out.Moved.begin(), Out.Moved.end());'));

  it('both ways read every number with one reader', () => {
    // (the tree's reader and the one handed out are the same arithmetic: one function, called by both)
    expect(json.match(/bool NumberAt\(const char\*& P, const char\* End, double& Out, const char\*& OutWhy\)/g)?.length).toBe(1);
    const tree = flat(between(json, 'bool ReadNumber(double& Out)', 'return true;'));
    expect(tree).toContain('if (!NumberAt(P, End, Out, Why)) return Fail(Why);');
    const handed = flat(between(json, 'bool ReadNumber(const char*& P, const char* End, double& Out)', 'bool Parse('));
    expect(handed).toContain('NumberAt(P, End, Out, Why)');
    // (and the quick reader has no arithmetic of its own: no strtod, no from_chars, every number through LandJson's)
    const quick = between(feed, 'struct QuickScan', 'bool AppendDelta(const std::string& Source');
    expect(quick).toContain('return LandJson::ReadNumber(P, End, Out);');
    expect(quick).not.toMatch(/strtod|from_chars|atof|stod|sscanf/);
    // (a track's number is rounded as the tree rounds one: Json::Int)
    expect(flat(between(json, 'int Json::Int(int Default) const', '}\n\n'))).toContain('return static_cast<int>(std::lround(Value));');
    expect(quick).toContain('const int N = static_cast<int>(std::lround(Mn.N));');
    expect(append).toContain('TakeTail(static_cast<int>(std::lround(Tails[K])), Tails[K + 1], Tails[K + 2], Tails[K + 3])');
  });

  it('nothing is taken before the whole piece is read, and a piece not known is the tree\'s', () => {
    // (the piece is read first, the quick way or whole into a tree; only then is the battle touched)
    const read = append.indexOf('const QuickPiece* const Quick = bQuick && ScanPiece(Source, Scratch, Root) ? &Scratch : nullptr;');
    const whole = append.indexOf('if (!Quick && !LandJson::Parse(Source, Root, OutError)) return false;');
    const first = append.indexOf('Out = Grown();');
    expect(read).toBeGreaterThan(-1);
    expect(whole).toBeGreaterThan(read);
    expect(first).toBeGreaterThan(whole);
    expect(append.slice(0, first)).not.toMatch(/R\.Tracks|R\.Views|R\.Rounds/);
    // (the scan itself is handed the battle nowhere: it cannot change it)
    const scan = between(feed, 'bool ScanPiece(const std::string& Source, QuickPiece& Q, Json& Root)', 'bool TakeQuickMan(');
    expect(scan).not.toMatch(/Recording|Grown/);
    // (one name twice, a name with an escape, text after the end, no men: not the quick reader's)
    expect(flat(scan)).toContain('if (Seen.second == Length && std::equal(Key, Key + Length, Seen.first)) return false;');
    expect(flat(between(feed, 'bool Name(const char*& OutBegin, size_t& OutLength)', 'return Is(\':\');'))).toContain("if (*P == '\\\\') return false;");
    expect(flat(scan)).toContain('if (S.P != S.End || !bMen) return false;');
    // (what is left of the root, and every man who tells more, is read by the tree's own Parse before anything is taken)
    expect(flat(scan)).toContain('return LandJson::Parse(Q.Rest, Root, Why);');
    expect(flat(scan)).toContain('if (!LandJson::Parse(std::string(From, static_cast<size_t>(S.P - From)), Q.Odd.back(), Why)) return false;');
    // (the tree's way is the default: only the game, with its switch, asks for the quick one)
    expect(at('Battle/LandFeed.h')).toContain('bool AppendDelta(const std::string& Source, Recording& InOut, Grown& Out, std::string& OutError, bool bQuick = false);');
  });

  it('a man who tells more than his number and his points is taken by the tree\'s own code', () => {
    const plain = flat(between(feed, 'bool ScanPlainMan(QuickScan& S, QuickPiece& Q, QuickPiece::Man& M)', 'bool ScanPiece('));
    // (only "n" and "at", each once; anything else and he is not plain, and the numbers he left are taken back)
    expect(plain).toContain("if (Length == 1 && Key[0] == 'n' && !bN)");
    expect(plain).toContain("else if (Length == 2 && Key[0] == 'a' && Key[1] == 't' && !bAt)");
    expect(plain).toContain('else { bOk = false; break; }');
    expect(plain).toContain('if (bOk && bN) return true; Q.Points.resize(PointsBefore);');
    const take = flat(between(feed, 'bool TakeQuickMan(', 'bool AppendDelta(const std::string& Source'));
    expect(take).toContain('if (Mn.Odd >= 0) return TakeMan(Q.Odd[static_cast<size_t>(Mn.Odd)], R, Out, OutError);');
    // (a track not known yet, or none: the tree's way, which makes a new one or says what is wrong in its words)
    expect(take).toContain('if (N < 0 || N >= static_cast<int>(R.Tracks.size()))');
    expect(take).toContain('return TakeMan(M, R, Out, OutError);');
    // (and both ways take every man and every tail in the piece's order, the men first)
    expect(append.indexOf('if (!TakeQuickMan(*Quick, Mn, Source, R, Out, OutError)) return false;')).toBeGreaterThan(-1);
    expect(append.indexOf('if (!TakeMan(M, R, Out, OutError)) return false;')).toBeGreaterThan(-1);
    expect(append.indexOf('auto TakeTail = ')).toBeGreaterThan(append.indexOf('if (!TakeMan(M, R, Out, OutError)) return false;'));
    // (the kept points of a plain man are laid as the tree's code lays them: the provisional last point gives way)
    const tree = flat(between(feed, 'bool TakeMan(const Json& M, Recording& R, Grown& Out, std::string& OutError)', 'if (M["ch"].Count() > 0)'));
    for (const line of [
      'const bool bHadTail = T.bTail && !T.At.empty();',
      'if (bHadTail) { Tail = T.At.back(); T.At.pop_back(); T.bTail = false; }',
      'if (bHadTail && Tail.T > T.At.back().T) { T.At.push_back(Tail); T.bTail = true; }',
      'Note(Out.Moved, N);',
    ]) {
      expect(tree).toContain(line);
      expect(take).toContain(line);
    }
  });

  it('the game reads the switch once as a live battle opens, and says what it read', () => {
    const speed = flat(at('Campaign/TheaterSpeed.cpp'));
    expect(speed).toContain('TAutoConsoleVariable<int32> CVarPlainPiece( TEXT("tc.Speed.PlainPiece"), 1,');
    expect(speed).toContain('bool PlainPiece() { return CVarPlainPiece.GetValueOnGameThread() != 0; }');
    expect(at('Campaign/TheaterSpeed.h')).toContain('tc.Speed.PlainPiece   1 (default');
    const live = at('Battle/LandBattleLive.cpp');
    expect(live.match(/TheaterSpeed::PlainPiece\(\)/g)?.length).toBe(1);
    expect(live).toContain('bLivePlain = TheaterSpeed::PlainPiece();');
    expect(live).toContain('if (!LandFeed::AppendDelta(Delta, S.Rec, G, Error, bLivePlain))');
    expect(live).toContain('LivePlain += G.bPlain ? 1 : 0;');
    expect(flat(live)).toContain('(tc.Speed.PlainPiece %d)');
    expect(flat(feed)).toContain('Out = Grown(); Out.bPlain = Quick != nullptr;');
  });
});
