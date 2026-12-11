// The raids' pace (AIR-SCENE.md item 84, the Battle rules card's "Raids fly at the slower, real pace", row airRealPace;
// Brian, 27 November 2026 01:19:44Z: "the bombers look like they are going to fast past the clouds", and 01:19:53Z:
// "lets try making the 1/2 speed the normal speed of their flight"; 26 November 04:15:36Z: "i still think it runs better
// at 1/2 speed visually"). With the row on, the x1 he sees runs what x1/2 runs today, and every other button scales from
// it (x1/2 a quarter of today's x1, x2 today's x1, x4 today's x2); the run-up's and the run home's x10 is the battle's own
// (ten battle seconds a real second) and stays; the labels stay. Battle/AirDesk's Clock::SetRealPace.
//
// What it measures, from the code the game runs (Battle/AirDesk's clock, Battle/AirShow's flight, Battle/AirSky's clouds):
// - the clock: every button, the meeting, the strike held, the run-up and the run home, the flyover, a question and the
//   end, the row off against the row on; the row off is the clock as it was, the row on half of it wherever the
//   player's pace runs, and the same wherever it does not (held, a question, the end, the x10 run once eased in);
// - each recording given, played at 60 frames a second through that clock as AAirBattle::Tick plays it (a view a battle
//   second ahead, the strike holding the player's pace), at x1 with the row off, at x1/2 with the row off and at x1 with
//   the row on:
//   * the bombers' speed in the scene, metres a real second, by type, against the real cruise;
//   * the clouds as laid (how many in the reach, their widths, the nearest one's spacing, base and top, their drift);
//   * how fast the clouds go past the box in the picture: degrees a real second of every cloud in the frame of the
//     strategy view's eye (the 55 degree lens, 12 degrees down, the box framed at its type's width, as AimEye sets it)
//     looking along the course, abeam and back at the box, and of the close view's (a bomber ridden from behind her
//     tail, the 62 degree lens); and the seconds a cloud takes to cross the picture at that speed;
//   * what is counted, the same with the row on as off (ruling 217): a model falls for every aircraft lost (within 2 of
//     the battle's models, none told falling that the battle did not), the same aircraft fall, the hits shown, the
//     parachutes; and the same battle seconds flown.
// - and, for the films' look, the same picture of a B-17 box at 25,000 feet (7,620 m) at a true 270 km/h over the
//   day's own clouds where the weather put them (the deck not moved up under the box), as the wartime films have it.
//
// It passes when the row off is the clock as it was, the row on runs every player's button at half and nothing else
// differently, a raid with the row on at x1 flies exactly as the row off at x1/2 (the same picture frame by frame), and
// the counted results are the same in all three plays.
//
// Usage: air_real_pace_test <Source/TheaterCommand> <recording.json ...>  (AIR_REAL_PACE_BASE, a compile-time word: built
// on a base without the row, so the row-off numbers can be compared byte for byte; the row-on play is then x1/2 itself,
// and the clock's and the source's checks are left out.)

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	using Vec = AirShow::Vec;

	double Pct(std::vector<double> V, double P)
	{
		if (V.empty()) return 0.0;
		std::sort(V.begin(), V.end());
		const size_t K = std::min(V.size() - 1, static_cast<size_t>(std::lround(P * static_cast<double>(V.size() - 1))));
		return V[K];
	}

	/** An eye's picture: where it stands, the way it looks, and the half-widths of its frame (16:9, the lens across). */
	struct Picture
	{
		Vec Eye, Ahead, Right, Up;
		double TanW = 0.0, TanH = 0.0;
	};

	Picture LookFrom(const Vec& Eye, const Vec& Look, double LensDeg)
	{
		Picture P;
		P.Eye = Eye;
		P.Ahead = (Look - Eye).Unit(Vec(0.0, 1.0, 0.0));
		P.Right = P.Ahead.Cross(Vec(0.0, 0.0, 1.0)).Unit(Vec(1.0, 0.0, 0.0));
		P.Up = P.Right.Cross(P.Ahead);
		P.TanW = std::tan(LensDeg * 0.5 * Pi / 180.0);
		P.TanH = P.TanW * 9.0 / 16.0;
		return P;
	}

	/** The way an Unreal facing of so many degrees down and a compass heading looks (board axes: X east, Y north). */
	Vec Facing(double DownDeg, double HeadingDeg)
	{
		const double D = DownDeg * Pi / 180.0, H = HeadingDeg * Pi / 180.0;
		return Vec(std::cos(D) * std::sin(H), std::cos(D) * std::cos(H), std::sin(D));
	}

	/** Every cloud in the picture, its middle where the scene draws it: how fast it crosses the eye's sight, degrees a
	 * real second, the eye moving at EyeVel and the clouds at CloudVel (metres a real second). */
	void CloudsSeen(const AirSky::Field& Sky, const Vec& Drift, const Picture& P, const Vec& EyeVel, const Vec& CloudVel, std::vector<double>& Out, std::vector<double>* Far = nullptr)
	{
		const double LX = P.Eye.X - Drift.X, LY = P.Eye.Y - Drift.Y;
		for (size_t K = 0; K < Sky.Clouds.size(); ++K)
		{
			const AirSky::Cloud& C = Sky.Clouds[K];
			const AirSky::Placed Pl = Sky.Place(static_cast<int>(K), LX, LY, Drift);
			if (Pl.Show < 0.5 || Pl.Squash <= 0.0) continue;
			const Vec M(C.At.X + Pl.Shift.X + Drift.X, C.At.Y + Pl.Shift.Y + Drift.Y, C.At.Z + Pl.Lift + 0.5 * C.H * Pl.Squash);
			const Vec D = M - P.Eye;
			const double Dist = D.Length();
			if (Dist > AirSky::Reach || Dist < 1.0) continue;
			const Vec U = D * (1.0 / Dist);
			const double F = U.Dot(P.Ahead);
			if (F <= 0.0 || std::fabs(U.Dot(P.Right) / F) > P.TanW || std::fabs(U.Dot(P.Up) / F) > P.TanH) continue;
			const Vec Rel = CloudVel - EyeVel;
			const Vec Across = Rel - U * Rel.Dot(U);
			Out.push_back(Across.Length() / Dist * 180.0 / Pi);
			if (Far) Far->push_back(Dist);
		}
	}

	/** What the clouds' passing looks like from one eye over a play: degrees a real second, every cloud in the frame at
	 * every sample. */
	struct Seen
	{
		std::vector<double> Deg;
		std::vector<double> Far;
		long Pictures = 0;
		std::string Line(double LensDeg) const
		{
			char B[256];
			const double Mid = Pct(Deg, 0.5);
			const double Near = Pct(Deg, 0.9);
			std::snprintf(B, sizeof B, "%.2f deg/s middle, %.2f the fastest tenth (a tenth of them within %.1f km), %ld pictures, %zu clouds seen; the fastest tenth cross the picture in %.0f s",
				Mid, Near, Pct(Far, 0.1) / 1000.0, Pictures, Deg.size(), Near > 0.0 ? LensDeg / Near : 0.0);
			return B;
		}
	};

	/** One play of a recording through the clock as AAirBattle::Tick plays it. */
	struct Play
	{
		std::string Name;
		double RealS = 0.0, PlayerS = 0.0, FastS = 0.0, BattleS = 0.0;
		long Frames = 0;
		std::map<std::string, std::vector<double>> SpeedOf; // bombers in their box, metres a real second, at the player's pace
		Seen Along, Abeam, Back, Close;
		AirShow::Checks C;
		std::map<int, double> FellAt;                       // key: the battle second its fall was first drawn
		std::map<int, int> FallsOf;                         // group: its models drawn falling
		std::map<int, int> HeldOf;                          // group: its losses still held for the guns at the end (Show::LossesHeld)
		int Held = 0;                                       // those, all groups
		std::string Digest;                                 // every 600th frame's places, to the millimetre
		std::set<std::string> Tags;
	};

	struct Battle
	{
		AirFeed::Recording Rec;
		std::shared_ptr<const AirGround::BoardLand> Land;
		AirSky::Field Sky;
		int EventsLost = 0, EventsNoModel = 0, EventsHits = 0, EventsChutes = 0;
	};

	Play Fly(const Battle& B, const std::string& Name, double Button, bool bRow)
	{
		const AirFeed::Recording& Rec = B.Rec;
		Play Out;
		Out.Name = Name;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		if (B.Land && !B.Land->IsEmpty())
		{
			const auto Land = B.Land;
			Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		}
		Show.CloudTop = B.Sky.DeckTop;
		if (B.Sky.DeckTop > 0.0)
		{
			const AirSky::Field* Sky = &B.Sky;
			Show.DeckAt = [Sky](double X, double Y)
			{
				AirShow::DeckSpan Here;
				Here.Hide = Sky->DeckAt(X, Y, &Here.Foot);
				return Here;
			};
			Show.DeckReach = AirSky::Reach * 5.0 / 6.0;
		}
		AirDesk::Clock Clock;
		Clock.Speed = Button;
#ifndef AIR_REAL_PACE_BASE
		Clock.SetRealPace(bRow);
#else
		(void)bRow;
#endif
		const double Real = 1.0 / 60.0, Scale = std::max(0.1, Rec.Board.Scale);
		size_t Taken = 0, HeadAt = 0;
		auto TakeNext = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
		};
		double T = Rec.Views.front().Head.T;
		const double EndT = Rec.Views.back().Head.T;
		while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		// (the raider's biggest bomber group: the box the eyes are on, and the bomber the close view rides)
		int Box = -1, MostN = -1;
		for (const AirShow::Group& G : Rec.Views.front().Groups)
			if (!G.bFighter && G.Side == 0 && G.Figures > MostN) { MostN = G.Figures; Box = G.Id; }
		int Rider = -1;
		Vec LastFocus, LastRider;
		bool bLastFocus = false, bLastRider = false;
		std::map<int, Vec> Was;
		double NextLook = 0.0;
		while (T < EndT - 1e-9)
		{
			while (HeadAt + 1 < Rec.Views.size() && Rec.Views[HeadAt + 1].Head.T <= T + 1e-9) ++HeadAt;
			const AirFeed::Top& Head = Rec.Views[HeadAt].Head;
			Clock.bStrike = Show.StrikeOn();
			std::string Tag;
			const double Run = Clock.Step(Real, Head, Scale, Tag);
			Out.Tags.insert(Tag);
			if (Run <= 0.0 && Head.bOver) break;
			T = std::min(EndT, T + Run);
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Show.Effects.clear();
			Out.RealS += Real;
			++Out.Frames;
			const bool bPlayer = !Clock.Fast() && Run > 0.0 && Run < Real * 5.0;
			(bPlayer ? Out.PlayerS : Out.FastS) += Real;
			const std::vector<AirShow::PlaneOut>& Planes = Show.Planes();
			for (const AirShow::PlaneOut& P : Planes)
			{
				if (P.bFalling && !Out.FellAt.count(P.Key)) { Out.FellAt[P.Key] = T; ++Out.FallsOf[P.Group]; }
				const auto It = Was.find(P.Key);
				if (bPlayer && It != Was.end() && !P.bFighter && P.bShown && !P.bFalling && !P.bOnGround && !Show.Checked().NotInBox.count(P.Key))
					Out.SpeedOf[P.Model].push_back((P.At - It->second).Length() / Real);
				Was[P.Key] = P.At;
			}
			if (Out.Frames % 600 == 0)
			{
				char D[96];
				double Sx = 0.0, Sy = 0.0, Sz = 0.0;
				for (const AirShow::PlaneOut& P : Planes) { Sx += P.At.X; Sy += P.At.Y; Sz += P.At.Z; }
				std::snprintf(D, sizeof D, "%.3f:%zu:%.3f,%.3f,%.3f;", T, Planes.size(), Sx, Sy, Sz);
				Out.Digest += D;
			}
			// The pictures: the box's middle, as the strategy view frames it (AimEye: the crowd's tight middle; here the
			// middle of the box's bombers in their shape), at its type's width through the 55 degree lens.
			Vec Sum;
			int N = 0;
			double Span = 0.0;
			const AirShow::PlaneOut* Ridden = nullptr;
			for (const AirShow::PlaneOut& P : Planes)
			{
				if (P.Group != Box || !P.bShown || P.bFalling || P.bOnGround || Show.Checked().NotInBox.count(P.Key)) continue;
				Sum = Sum + P.At;
				++N;
				Span = P.Span > 1.0 ? P.Span : 12.0;
				if (P.Key == Rider) Ridden = &P;
			}
			if (N == 0) { bLastFocus = bLastRider = false; continue; }
			const Vec Focus = Sum * (1.0 / N);
			if (!Ridden)
			{
				double Best = 1e18;
				for (const AirShow::PlaneOut& P : Planes)
				{
					if (P.Group != Box || !P.bShown || P.bFalling || P.bOnGround) continue;
					const double D2 = (P.At - Focus).Dot(P.At - Focus);
					if (D2 < Best) { Best = D2; Rider = P.Key; Ridden = &P; }
				}
				bLastRider = false;
			}
			const bool bLook = bPlayer && Out.RealS >= NextLook && bLastFocus;
			const Vec EyeVel = bLastFocus ? (Focus - LastFocus) * (1.0 / Real) : Vec();
			const Vec RiderVel = bLastRider && Ridden ? (Ridden->At - LastRider) * (1.0 / Real) : Vec();
			LastFocus = Focus;
			bLastFocus = true;
			if (Ridden) { LastRider = Ridden->At; bLastRider = true; }
			if (!bLook) continue;
			NextLook = Out.RealS + 0.5;
			const double AirRate = Run * Scale / Real; // (air seconds a real second, this frame)
			const Vec Drift = B.Sky.DriftAt(Show.AirNow());
			const Vec CloudVel = B.Sky.Sky.bDeck ? Vec() : AirSky::Wind * AirRate;
			const double Away = std::clamp(Span * 1920.0 / ((Span >= 25.0 ? 70.0 : 45.0) * 2.0 * std::tan(27.5 * Pi / 180.0)), 250.0, 1500.0);
			const double Course = std::atan2(EyeVel.X, EyeVel.Y) * 180.0 / Pi;
			auto Strategy = [&](double Turn, Seen& Into)
			{
				const Vec Way = Facing(-12.0, Course + Turn);
				const Picture P = LookFrom(Focus - Way * Away, Focus, 55.0);
				CloudsSeen(B.Sky, Drift, P, EyeVel, CloudVel, Into.Deg, &Into.Far);
				++Into.Pictures;
			};
			Strategy(0.0, Out.Along);
			Strategy(90.0, Out.Abeam);
			Strategy(180.0, Out.Back);
			if (Ridden && bLastRider)
			{
				const double H = Ridden->Heading * Pi / 180.0;
				const Vec Ahead(std::sin(H), std::cos(H), 0.0), Right(std::cos(H), -std::sin(H), 0.0);
				const double Size = std::max(12.0, Ridden->Span);
				const Vec EyeAt = Ridden->At - Ahead * (Size * 1.8) + Right * (Size * 0.55) + Vec(0.0, 0.0, Size * 0.45);
				const Picture P = LookFrom(EyeAt, Ridden->At + Ahead * (Size * 1.2), 62.0);
				CloudsSeen(B.Sky, Drift, P, RiderVel, CloudVel, Out.Close.Deg, &Out.Close.Far);
				++Out.Close.Pictures;
			}
		}
		Out.BattleS = T - Rec.Views.front().Head.T;
		Out.C = Show.Checked();
#ifndef AIR_REAL_PACE_BASE
		Out.HeldOf = Show.LossesHeld();
		for (const auto& [Id, N] : Out.HeldOf) Out.Held += N;
#endif
		return Out;
	}

	/** The films' look: a B-17 box at 25,000 feet at a true 270 km/h flying north over the day's clouds where the weather
	 * put them, seen from the strategy view's eye as above. */
	Seen Film(const AirFeed::Recording& Rec, const std::shared_ptr<const AirGround::BoardLand>& Land, double LookTurn)
	{
		AirSky::Placing At = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
		At.Band = 0.0; // (no bombers over 2,000 m to move a deck up under: it lies where the day put it)
		At.LowBand = 0.0;
		if (Land && !Land->IsEmpty())
		{
			At.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
			At.GroundTop = AirGround::BoardLand::LandHigh;
		}
		const AirSky::Field Sky = AirSky::Lay(Rec.Board.Cloud, At);
		Seen Out;
		const double V = 270.0 / 3.6, Alt = 7620.0, Span = 31.6;
		const double Away = std::clamp(Span * 1920.0 / (70.0 * 2.0 * std::tan(27.5 * Pi / 180.0)), 250.0, 1500.0);
		for (double S = 0.0; S < 600.0; S += 0.5)
		{
			const Vec Focus(Rec.Board.TargetX, Rec.Board.TargetY - 50000.0 + V * S, Alt);
			const Vec Drift = Sky.DriftAt(S);
			const Vec Way = Facing(-12.0, LookTurn);
			const Picture P = LookFrom(Focus - Way * Away, Focus, 55.0);
			CloudsSeen(Sky, Drift, P, Vec(0.0, V, 0.0), Sky.Sky.bDeck ? Vec() : AirSky::Wind, Out.Deg, &Out.Far);
			++Out.Pictures;
		}
		return Out;
	}

	struct Check
	{
		std::string Name;
		bool bPass = false;
		std::string Got, Want;
	};

	/** The clock, every button and every phase, the row off against the clock as it was and the row on against it. */
	std::vector<Check> ClockChecks()
	{
		std::vector<Check> Out;
#ifndef AIR_REAL_PACE_BASE
		// (each phase as the clock runs it: P the player's pace, F the x10 run eased all the way in, Y the flyover's x1, 0
		// held; a button of 0 holds wherever the player's pace or the x10 would run)
		struct Phase
		{
			const char* Name;
			double Contact;
			bool bWinding, bOver, bQuestion, bFlyover, bStrike;
			int Steps; // real steps run in the phase, the last one read (the meeting's 3 s, the strike's hold and ease)
			char Kind;
		};
		const Phase Phases[] = {
			{ "before the meeting", -1.0, false, false, false, false, false, 1, 'F' },
			{ "the strike before the meeting", -1.0, false, false, false, false, true, 1, 'P' },
			{ "the strike's hold before the meeting", -1.0, false, false, false, false, true, 30, 'P' },
			{ "the meeting's first 3 s", 10.0, false, false, false, false, false, 1, 'P' },
			{ "the fight", 10.0, false, false, false, false, false, 400, 'P' },
			{ "the run home", 10.0, true, false, false, false, false, 400, 'F' },
			{ "the run home, the strike just over", 10.0, true, false, false, false, true, 1, 'P' },
			{ "the flyover", -1.0, false, false, false, true, false, 1, 'Y' },
			{ "a question standing", 10.0, false, false, true, false, false, 1, '0' },
			{ "the end", 10.0, false, true, false, false, false, 1, '0' },
		};
		const double Buttons[] = { 0.0, 0.5, 1.0, 2.0, 4.0 };
		int Same = 0, Half = 0, Wrong = 0, TagsOff = 0, Cases = 0;
		std::string Odd;
		for (const Phase& Ph : Phases)
			for (const double Button : Buttons)
				for (const double Real : { 1.0 / 60.0, 1.0 / 30.0, 0.1 })
					for (const double Scale : { 2.0, 1.0, 3.0 })
					{
						AirFeed::Top Head;
						Head.Contact = Ph.Contact;
						Head.bWinding = Ph.bWinding;
						Head.bOver = Ph.bOver;
						AirDesk::Clock Off, On;
						On.SetRealPace(true);
						for (AirDesk::Clock* K : { &Off, &On })
						{
							K->Speed = Button;
							K->bQuestion = Ph.bQuestion;
							K->bFlyover = Ph.bFlyover;
						}
						double A = 0.0, B = 0.0;
						std::string TagA, TagB;
						for (int S = 0; S < Ph.Steps; ++S)
						{
							Off.bStrike = On.bStrike = Ph.bStrike && S == 0;
							A = Off.Step(Real, Head, Scale, TagA);
							B = On.Step(Real, Head, Scale, TagB);
						}
						++Cases;
						const char Kind = Ph.Kind == 'Y' || Ph.Kind == '0' || Button > 0.0 ? Ph.Kind : '0';
						bool bRight = false;
						if (Kind == 'P') bRight = A == Real * Button / Scale && B == A * 0.5;
						else if (Kind == 'Y') bRight = A == Real / Scale && B == A * 0.5;
						else if (Kind == 'F') bRight = std::fabs(A - Real * 10.0) <= 1e-12 * Real * 10.0 && std::fabs(B - Real * 10.0) <= 1e-12 * Real * 10.0;
						else bRight = A == 0.0 && B == 0.0;
						if (bRight) (Kind == 'P' || Kind == 'Y' ? Half : Same) += 1;
						else
						{
							++Wrong;
							if (Odd.size() < 300) Odd += std::string(Ph.Name) + " x" + std::to_string(Button) + ": " + std::to_string(A) + " and " + std::to_string(B) + "; ";
						}
						TagsOff += TagA != TagB ? 1 : 0;
					}
		Out.push_back({ "the clock: the row off runs as it did; on, the player's pace halved and nothing else", Wrong == 0,
			std::to_string(Half) + " cases at half, " + std::to_string(Same) + " the same, " + std::to_string(Wrong) + " wrong of " + std::to_string(Cases) + (Odd.empty() ? "" : " (" + Odd + ")"),
			"every case: off as it was; on, half where the player's pace runs (the flyover with it), the same where it is held or runs x10" });
		Out.push_back({ "the clock: the top-left tag the same, row on or off", TagsOff == 0, std::to_string(TagsOff) + " differ of " + std::to_string(Cases), "0: the labels stay" });
		// (the bomb's rush near the eye is timed for real time: played only where the clock runs at it)
		int RushWrong = 0;
		for (const double Button : Buttons)
		{
			AirDesk::Clock Off, On;
			On.SetRealPace(true);
			Off.Speed = On.Speed = Button;
			RushWrong += Off.AtRealTime() != (Button == 1.0) ? 1 : 0;
			RushWrong += On.AtRealTime() != (Button == 2.0) ? 1 : 0;
			RushWrong += Off.RealPace() || !On.RealPace() ? 1 : 0;
		}
		Out.push_back({ "the clock: at real time only where it runs at it (the bomb's rush)", RushWrong == 0, std::to_string(RushWrong) + " wrong",
			"off: the x1 button; on: the x2 button" });
#endif
		return Out;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: air_real_pace_test <Source/TheaterCommand> <recording.json ...>\n");
		return 2;
	}
	std::vector<Check> Checks = ClockChecks();
#ifndef AIR_REAL_PACE_BASE
	// ---- The Unreal side, from its source (it cannot be built here). These count lines of text: they show the lines are
	// there, not that the code behaves, and a harmless reformat breaks them (then mend the text here). The proof for the
	// Unreal side is a raid flown on the Mac with -TheaterAirNoRealPace against the base, and one with -TheaterAirRealPace.
	{
		const std::string Source = Argv[1];
		auto ReadText = [](const std::string& File, std::string& Out)
		{
			std::ifstream F(File, std::ios::binary);
			if (!F) return false;
			std::stringstream T;
			T << F.rdbuf();
			Out = T.str();
			return true;
		};
		auto Count = [](const std::string& Text, const std::string& What)
		{
			int N = 0;
			for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + What.size())) ++N;
			return N;
		};
		std::string Battle, Rules, Screen;
		const bool bSource = ReadText(Source + "/Battle/AirBattle.cpp", Battle) && ReadText(Source + "/Battle/LandLive.cpp", Rules) && ReadText(Source + "/Battle/AirBattleScreen.cpp", Screen);
		Checks.push_back({ "the source read", bSource, Source, "AirBattle.cpp, LandLive.cpp and AirBattleScreen.cpp" });
		if (bSource)
		{
			Checks.push_back({ "the row read as each battle begins (a recording's and a live one's), and only there", Count(Battle, "RealPaceRead();") == 2 && Count(Battle, "SetRealPace(") == 1
				&& Count(Battle, "State->Clock.SetRealPace(bRow && !bTimed);") == 1 && Count(Battle, "FLandLive::RuleNow(TEXT(\"airRealPace\"))") == 1,
				std::to_string(Count(Battle, "RealPaceRead();")) + " reads, " + std::to_string(Count(Battle, "SetRealPace(")) + " set", "2 reads, the clock set once" });
			// (a run of fixed steps is two engine flags: FApp::IsBenchmarking for -benchmark, which steps fixed without
			// setting UseFixedTimeStep, and FApp::UseFixedTimeStep for -UseFixedTimeStep and -Deterministic; the review of
			// a4b52c1: the first was missed, so a -benchmark run with the row on ran x1 at half of real time)
			Checks.push_back({ "a picture run, the timing eye and a run of fixed steps (-benchmark as well as -UseFixedTimeStep) keep x1 at real time",
				Count(Battle, "!ShotFolder.IsEmpty() || TimeEyeAsked() != 0 || FApp::IsBenchmarking() || FApp::UseFixedTimeStep()") == 1,
				std::to_string(Count(Battle, "!ShotFolder.IsEmpty() || TimeEyeAsked() != 0 || FApp::IsBenchmarking() || FApp::UseFixedTimeStep()")), "1" });
			Checks.push_back({ "the bomb's rush at real time only (AtRealTime: the x1 button off, the x2 on)", Count(Battle, "(!S.Clock.AtRealTime() || S.Clock.Fast() || S.bFlying)") == 1 && Count(Battle, "S.Clock.Speed != 1.0") == 0,
				std::to_string(Count(Battle, "S.Clock.Speed != 1.0")) + " left reading the button as real time", "0" });
			Checks.push_back({ "the buttons' words and what they set kept (x1/2, x1, x2, x4: the speed the clock is given)", Count(Screen, "{ TEXT(\"\xC3\x97\xC2\xBD\"), 0.5, TEXT(\"speed:0.5\") }, { TEXT(\"\xC3\x97" "1\"), 1.0, TEXT(\"speed:1\") }") == 1,
				"the speeds' row", "the base's" });
			Checks.push_back({ "the row on the card, off unless asked (-TheaterAirRealPace), and never sent to the land rules",
				Count(Rules, "TEXT(\"airRealPace\"), TEXT(\"Raids fly at the slower, real pace\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoRealPace\"), false, TEXT(\"TheaterAirRealPace\")") == 1
					&& Count(Rules, "RuleKey.Equals(TEXT(\"airRealPace\"), ESearchCase::CaseSensitive))") == 1,
				"LandLive.cpp's table and its skip", "one row, off; skipped by the land rules" });
		}
		// (the step player's air-wait, Campaign/CampaignStepPlayer.cpp: with the slower pace on a raid takes twice as long
		// to watch at x1, Pearl Harbor 915 real seconds, past the 15 minutes a wait was let run; the review of a4b52c1.
		// Its cap doubles only where the battle's clock runs the slower pace, and the land-wait's 15 minutes stay)
		std::string Steps;
		const bool bSteps = ReadText(Source + "/Campaign/CampaignStepPlayer.cpp", Steps);
		const int WaitMost = Count(Steps, "return S && S->Clock.RealPace() ? 1800.0f : 900.0f;"), AirCap = Count(Steps, "(!AirWait.IsEmpty() && Clock < AirWaitMost() && AirWaiting())"),
			AirFlat = Count(Steps, "Clock < 900.0f && AirWaiting()"), LandCap = Count(Steps, "(!LandWait.IsEmpty() && Clock < 900.0f && LandWaiting())"),
			AirSaid = Count(Steps, "FString(AirWaitMost() > 900.0f ? TEXT(\"waited 30 minutes: \") : TEXT(\"waited 15 minutes: \"))");
		Checks.push_back({ "the step player's air-wait: 30 minutes where the clock runs the slower pace, 15 as before otherwise (the land-wait's kept)",
			bSteps && WaitMost == 1 && AirCap == 1 && AirFlat == 0 && LandCap == 1 && AirSaid == 1,
			!bSteps ? "CampaignStepPlayer.cpp not read" : std::to_string(WaitMost) + " cap by the pace, " + std::to_string(AirCap) + " air-wait reading it, " + std::to_string(AirFlat) + " air-wait at a flat 900, "
				+ std::to_string(LandCap) + " land-wait at 900, " + std::to_string(AirSaid) + " note saying which",
			"1, 1, 0, 1 and 1" });
	}
#endif
	for (int A = 2; A < Argc; ++A)
	{
		const std::string Path = Argv[A];
		std::ifstream In(Path, std::ios::binary);
		if (!In) { std::fprintf(stderr, "cannot read %s\n", Path.c_str()); return 2; }
		std::stringstream Buffer;
		Buffer << In.rdbuf();
		Battle B;
		std::string Error;
		if (!AirFeed::ReadRecording(Buffer.str(), B.Rec, Error)) { std::fprintf(stderr, "%s: %s\n", Path.c_str(), Error.c_str()); return 2; }
		const AirFeed::Recording& Rec = B.Rec;
		if (Rec.Board.StageKey.empty()) B.Land = std::make_shared<const AirGround::BoardLand>(Rec.Board.Land);
		AirSky::Placing At = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
		if (B.Land && !B.Land->IsEmpty())
		{
			const auto Land = B.Land;
			At.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
			At.GroundTop = AirGround::BoardLand::LandHigh;
		}
		B.Sky = AirSky::Lay(Rec.Board.Cloud, At);
		for (const AirFeed::Frame& F : Rec.Views)
			for (const AirShow::Event& E : F.Events)
			{
				if (E.What == "air:lost") { B.EventsLost += std::max(0, E.Models); B.EventsNoModel += E.Models <= 0 ? 1 : 0; B.EventsChutes += E.Models > 0 ? E.Chutes : 0; }
				if (E.What == "air:hit") ++B.EventsHits;
			}

		std::printf("%s: %s, scale %.1f (a battle second is %.1f air seconds; x1 with the row off is real time)\n", Rec.Key.c_str(), Rec.Board.Title.c_str(), Rec.Board.Scale, Rec.Board.Scale);
		// The clouds as laid.
		{
			std::vector<double> W, Gap;
			for (size_t K = 0; K < B.Sky.Clouds.size(); ++K)
			{
				const AirSky::Cloud& C = B.Sky.Clouds[K];
				if (C.bScrap) continue;
				W.push_back(C.W);
			}
			// (the nearest other cloud's middle, over a sample of the square: every 7th)
			for (size_t K = 0; K < B.Sky.Clouds.size(); K += 7)
			{
				double Best = 1e18;
				for (size_t J = 0; J < B.Sky.Clouds.size(); ++J)
				{
					if (J == K) continue;
					double Dx = std::fabs(B.Sky.Clouds[J].At.X - B.Sky.Clouds[K].At.X), Dy = std::fabs(B.Sky.Clouds[J].At.Y - B.Sky.Clouds[K].At.Y);
					Dx = std::min(Dx, AirSky::Period - Dx);
					Dy = std::min(Dy, AirSky::Period - Dy);
					Best = std::min(Best, std::sqrt(Dx * Dx + Dy * Dy));
				}
				Gap.push_back(Best);
			}
			const double Drift = B.Sky.Sky.bDeck ? 0.0 : AirSky::Wind.Length();
			std::printf("  the clouds: %s, %zu on the %.0f km square (%.0f a 20 km reach), base %.0f m and top %.0f m as laid%s; widths %.0f / %.0f / %.0f m (10th, middle, 90th), the nearest other cloud's middle %.0f m off (middle); drift %.1f m/s%s\n",
				B.Sky.Sky.bDeck ? "a deck" : "cumulus", B.Sky.Clouds.size(), AirSky::Period / 1000.0, static_cast<double>(B.Sky.Clouds.size()) * Pi * AirSky::Reach * AirSky::Reach / (AirSky::Period * AirSky::Period),
				B.Sky.Base, B.Sky.Top, B.Sky.MovedWhy.empty() ? "" : (" (moved " + std::to_string(static_cast<int>(B.Sky.Moved)) + " m, " + B.Sky.MovedWhy + ")").c_str(),
				Pct(W, 0.1), Pct(W, 0.5), Pct(W, 0.9), Pct(Gap, 0.5), Drift, B.Sky.Sky.bDeck ? " (a deck stays where it is laid)" : " (the battle's wind, toward the south-east)");
		}

		const Play Off1 = Fly(B, "x1, the row off", 1.0, false);
		const Play OffHalf = Fly(B, "x1/2, the row off", 0.5, false);
#ifndef AIR_REAL_PACE_BASE
		const Play On1 = Fly(B, "x1, the row on", 1.0, true);
#else
		const Play On1 = Fly(B, "x1, the row on (x1/2 on the base)", 0.5, false);
#endif
		for (const Play* P : { &Off1, &OffHalf, &On1 })
		{
			std::printf("  %s: %.0f real seconds for %.0f battle seconds (%.0f at the player's pace, %.0f running x10), %ld frames\n", P->Name.c_str(), P->RealS, P->BattleS, P->PlayerS, P->FastS, P->Frames);
			for (const auto& [Model, V] : P->SpeedOf)
				std::printf("    %s in her box: %.1f m a real second (%.0f km/h, %.0f mph) middle, %.1f to %.1f (10th to 90th)\n", Model.c_str(), Pct(V, 0.5), Pct(V, 0.5) * 3.6, Pct(V, 0.5) * 3.6 / 1.609344, Pct(V, 0.1), Pct(V, 0.9));
			std::printf("    the clouds past the box, the strategy view along the course: %s\n", P->Along.Line(55.0).c_str());
			std::printf("    the strategy view abeam: %s\n", P->Abeam.Line(55.0).c_str());
			std::printf("    the strategy view back at the box (its course toward the eye): %s\n", P->Back.Line(55.0).c_str());
			std::printf("    the close view: %s\n", P->Close.Line(62.0).c_str());
			std::printf("    counted: %d falls (the battle's models %d), %d told with no model falling (the battle's %d), %d hits shown (the battle's %d), %d parachutes (the battle's %d), %d fires out, %d to guns, %d gunners' kills\n",
				P->C.Falls, B.EventsLost, P->C.LostUnshown, B.EventsNoModel, P->C.HitsShown, B.EventsHits, P->C.Chutes, B.EventsChutes, P->C.FiresOut, P->C.ToGuns, P->C.GunnerKills);
			std::printf("    drawn (not counted): %d passes, %d bursts (%d struck), %d gunners' bursts, %d strikes, %d sticks of %d bombs, %d falls held for the guns\n",
				P->C.Passes, P->C.Bursts, P->C.BurstsOn, P->C.GunnerBursts, P->C.Strikes, P->C.Sticks, P->C.StickBombs, P->C.FallsHeld);
		}
		// The films' look, over the same day's clouds.
		{
			const Seen Along = Film(Rec, B.Land, 0.0), Abeam = Film(Rec, B.Land, 90.0);
			std::printf("  the films' look (a B-17 box at 25,000 ft, a true 270 km/h, over this day's clouds where the weather put them): along the course %s\n", Along.Line(55.0).c_str());
			std::printf("    abeam: %s\n", Abeam.Line(55.0).c_str());
		}

		// The checks.
		const std::string Key = Rec.Key + ": ";
		// (against the battle's own count where the recording runs to its end; a window of a raid, as raid-steps' minute,
		// ends with losses still to be drawn falling, and is held to the row off's count alone)
		const bool bWhole = Rec.Views.back().Head.bOver;
		auto Counted = [&](const Play& P)
		{
			return !bWhole || (P.C.Falls >= B.EventsLost - 2 && P.C.Falls <= B.EventsLost + 2 && P.C.LostUnshown == B.EventsNoModel && P.C.HitsShown >= B.EventsHits * 9 / 10 && P.C.Chutes >= B.EventsChutes * 8 / 10);
		};
		// (which model of a formation falls for its group's loss is the show's to choose, as she flies: the group's count of
		// them is the battle's. A loss is drawn falling, or at the end still held for the guns to bear, Show::LossesHeld:
		// a window cut before the battle's end, raid-steps' minute, can end with one told in its last seconds drawn
		// falling at one pace and held a moment past the cut at another; with box keep on, x1 held one of group 6's
		// there that x1/2 had drawn falling at 258.7 s, and this check failed falls 6, 7, 7 though nothing counted
		// differed. A held loss has opened no parachutes yet: those may differ by up to a crew of ten, a B-17's, for
		// each loss held at one pace and not the other. Where nothing is held at the end, as before to the letter.)
		auto Owed = [](const Play& P)
		{
			std::map<int, int> All = P.FallsOf;
			for (const auto& [Id, N] : P.HeldOf) All[Id] += N;
			return All;
		};
		const bool bSameFalls = Owed(Off1) == Owed(On1) && Owed(Off1) == Owed(OffHalf);
		const int HeldApart = std::abs(Off1.Held - On1.Held);
		const bool bSameChutes = std::abs(Off1.C.Chutes - On1.C.Chutes) <= 10 * HeldApart;
		Checks.push_back({ Key + "the counted results kept at every pace (ruling 217)", Counted(Off1) && Counted(OffHalf) && Counted(On1) && bSameFalls
			&& Off1.C.Falls + Off1.Held == On1.C.Falls + On1.Held && Off1.C.LostUnshown == On1.C.LostUnshown && Off1.C.HitsShown == On1.C.HitsShown && bSameChutes,
			"falls " + std::to_string(Off1.C.Falls) + ", " + std::to_string(OffHalf.C.Falls) + ", " + std::to_string(On1.C.Falls) + " (the battle's " + std::to_string(B.EventsLost) + (bWhole ? "" : ", the window not run to the battle's end") + "); still held for the guns at the end " +
				std::to_string(Off1.Held) + ", " + std::to_string(OffHalf.Held) + ", " + std::to_string(On1.Held) + "; hits shown " +
				std::to_string(Off1.C.HitsShown) + ", " + std::to_string(OffHalf.C.HitsShown) + ", " + std::to_string(On1.C.HitsShown) + "; parachutes " + std::to_string(Off1.C.Chutes) + ", " +
				std::to_string(OffHalf.C.Chutes) + ", " + std::to_string(On1.C.Chutes) + "; each group's falls, drawn or held, the same: " + (bSameFalls ? "yes" : "no"),
			"a model falls for every aircraft lost (within 2), 9 hits in 10 shown, 8 parachutes in 10, as many falling or held from each group, row on as off" });
		Checks.push_back({ Key + "the whole battle flown, at every pace", std::fabs(Off1.BattleS - On1.BattleS) < 1e-6 && std::fabs(Off1.BattleS - OffHalf.BattleS) < 1e-6,
			std::to_string(Off1.BattleS) + ", " + std::to_string(OffHalf.BattleS) + ", " + std::to_string(On1.BattleS) + " battle seconds", "the same" });
		Checks.push_back({ Key + "x1 with the row on is today's x1/2, frame for frame", On1.Digest == OffHalf.Digest && On1.Frames == OffHalf.Frames && On1.FellAt == OffHalf.FellAt,
			std::to_string(On1.Frames) + " and " + std::to_string(OffHalf.Frames) + " frames, the places " + (On1.Digest == OffHalf.Digest ? "the same" : "not the same"), "the same picture" });
		std::vector<double> AllOff, AllOn;
		for (const auto& [Model, V] : Off1.SpeedOf) AllOff.insert(AllOff.end(), V.begin(), V.end());
		for (const auto& [Model, V] : On1.SpeedOf) AllOn.insert(AllOn.end(), V.begin(), V.end());
		const double SpeedOff = Pct(AllOff, 0.5), SpeedOn = Pct(AllOn, 0.5);
		Checks.push_back({ Key + "the bombers at half their speed a real second at x1, row on", SpeedOff > 0.0 && std::fabs(SpeedOn / SpeedOff - 0.5) < 0.02,
			std::to_string(SpeedOn) + " m/s against " + std::to_string(SpeedOff), "half, within 2%" });
	}
	int Failed = 0;
	std::printf("air real pace checks:\n");
	for (const Check& C : Checks)
	{
		std::printf("  %s: %s: %s (want %s)\n", C.bPass ? "pass" : "FAIL", C.Name.c_str(), C.Got.c_str(), C.Want.c_str());
		Failed += C.bPass ? 0 : 1;
	}
	return Failed ? 1 : 0;
}
