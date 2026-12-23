// The tight combat box (Brian, 27 November 2026 01:22:39Z, with a picture of the Bremen B-17 raid: "why are all the
// bombers skattered like this? was this normal?"). The Battle rules card's "Bombers fly a tight combat box"
// (FLandLive's rule flyTightBox; AirShow::Show::SetTightBox): on, a day bomber box is laid at the real spacing of the
// 8th Air Force's combat box instead of from the rules' own w and d (AirShow::TightSlotOf); off, as it was, to the byte.
// This plays a recorded air battle through the game's own flight core, as a recording plays in the game, and measures
// each bomber box as the eye sees it, once an air second:
//  - the nearest bomber to each bomber of the box (centre to centre, and level), and against that nearest one the
//    wingtip gap (how far apart they are across the box's heading, less a span) and the nose-to-tail gap (ahead or
//    behind, less a length), and how far above or below;
//  - the box's width (across, tip to tip), depth (front to back, nose to tail) and height (the highest to the lowest);
//  - how far each bomber flying her place is from her slot (AirShow::Checks::SlotGap);
// and every frame, every two bombers of a box flying (not falling, not on the ground; a straggler and one closing up
// too) within 50 feet of each other's height: how close they come level, in spans. And for the fighters, whether they
// still find their lanes through and past the box: the passes flown and the bursts, and how close an enemy fighter
// comes to a bomber of the box, every quarter of an air second.
//
// Usage: air_tight_box_test <recording.json> <box keep: 0|1> <tight box: 0|1> [frames a second, 30] [x speed, 1] [show seed]
//        air_tight_box_test --slots     (the tight box's slots alone, every bomber model and box state)
// "box keep" is the card's "Each bomber keeps her place in her box" (flyBoxKeep, AirShow::Show::SetBoxKeep). With the
// tight box on it is a check (exit 1 on a failure); off, it only reports, and run.sh holds that report to the byte with
// what bd9c59553's own Battle files gave (data/tight-box-off-bd9c59553.txt). Built against Battle files from before the
// row (AIR_PROBE_NO_TIGHT_ROW), the tight box is never set. "show seed" plays the show on dice of its own instead of
// the recording's (the battle's events are the recording's either way): which bomber falls out, which is made in her
// place and when, and so where a straggler and one joining the box meet, are the show's.
//
// The real figures (each the source's own words; AIR-SCENE.md item 81 has them all):
//  - the B-17 Pilot Training Manual (Headquarters AAF, Office of Flying Safety, 1943; "Formation Flying"): wing
//    positions "far enough to the side to ensure 50 feet clearance between the wingtip of the lead airplane and the
//    wing airplane", "far enough to the rear to ensure 50 feet clearance between the tail of the lead airplane and the
//    nose of the wing airplane", "vertically: on the level of the lead airplane"; "maintain this horizontal clearance
//    whenever vertical clearance is less than 50 feet"; "the high squadron flies 150 feet above and 100 feet behind the
//    lead squadron", the low squadron "150 feet below and 100 feet behind";
//  - the 303rd Bomb Group's own formation SOP of 15 October 1944 (303rdbg.com): a 12-aircraft squadron of four flights,
//    the high flight "high (approximately 75 feet) and to the right of the Lead Flight", the third "low (approximately
//    75 feet) and to the left", the fourth "low (approximately 75 feet)" again; "as shallow as possible";
//  - Roger Freeman, The Mighty Eighth War Manual (1991), pp. 42-43 (as the Wikipedia article "Combat box" quotes it):
//    the 27-plane box of 1945 "stacked 750 ft vertically, 650 ft from front to back, and 1,170 ft laterally"; the early
//    group of 1942 "600 ft high, 500 ft deep, and nearly 2,500 ft across".

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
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
	constexpr double Feet = 0.3048;
	constexpr double LevelWithin = 50.0 * Feet; // (the manual: horizontal clearance kept whenever vertical clearance is less than 50 feet)
	constexpr double LeastSpans = 1.2;          // (the coordinator's gate: never two closer than about 1.2 spans level)

	struct Spread
	{
		std::vector<double> V;
		void Add(double X) { V.push_back(X); }
		double Q(double At) const
		{
			if (V.empty()) return 0.0;
			std::vector<double> S = V;
			std::sort(S.begin(), S.end());
			const double I = At * static_cast<double>(S.size() - 1);
			const size_t Lo = static_cast<size_t>(std::floor(I)), Hi = std::min(S.size() - 1, Lo + 1);
			return S[Lo] + (S[Hi] - S[Lo]) * (I - static_cast<double>(Lo));
		}
	};

	/** One bomber group's box as read. */
	struct Read
	{
		std::string Name, Model, Nation, Strike;
		double Span = 0.0, Long = 0.0;
		Spread Near, NearLevel, Tip, NoseTail, Above, Wide, Deep, High, Gap;
		Spread NearOn[2], WideOn[2], HighOn[2]; // (on the way in, and once the group is in the fight)
		int Samples = 0;
		double LevelLeast = 1e9, LevelLeastT = 0.0; // spans, the closest two came within 50 ft of each other's height
		int LevelLeastA = 0, LevelLeastB = 0;
		long LevelClose = 0, LevelFrames = 0;      // frames with two under LeastSpans level (in the box, or any flying)
		long LevelCloseAny = 0;
		double FighterLeast = 1e9;                 // metres, the closest an enemy fighter came to a bomber of the box
		long FighterNear = 0, FighterThrough = 0;  // quarter-second samples of an enemy fighter within 600 m, and inside the box's own bounds
		long FighterOneSpan = 0;                   // (and within one of the bomber's spans of one)
		long FighterInside = 0;                    // (and drawn through one: its middle in her airframe, grown by its half span)
		long GapSeconds = 0, GapSampled = 0;       // (AIR_BOX_ROWS: the box's gaps, Checks::Gaps, summed an air second; the seconds read)
		long GapOpen = 0;                          // (and the seconds it flew with one or more)
	};
}

namespace
{
	/** The tight box's slots alone: every bomber model the show knows, in each state the rules give a box (tight,
	 * loose, broken) and routing, laid for 24 and for 48 aircraft (two boxes in trail): every two within 50 feet of each
	 * other's height at least 1.2 spans apart level, and the box's width, depth and height. */
	int Slots()
	{
		int Failed = 0;
#ifndef AIR_PROBE_NO_TIGHT_ROW
		const char* Models[] = { "B17", "Lancaster", "He111", "G4M", "G3M", "Wellington", "Pe2", "LeO451", "SM79", "B5N", "D3A", "SBD", "TBF", "Stuka", "B24" };
		const char* Boxes[] = { "tight", "loose", "broken", "rout" };
		for (const char* M : Models)
			for (const char* B : Boxes)
				for (const int Fill : { 12, 24, 48 })
				{
					AirShow::Group G;
					G.bFighter = false;
					G.Model = M;
					G.Nation = "USA";
					G.Box = std::string(B) == "rout" ? "tight" : B;
					G.Doing = std::string(B) == "rout" ? AirShow::Act::Rout : AirShow::Act::March;
					G.Figures = G.Figures0 = Fill;
					G.X = 50000.0; G.Y = 50000.0; G.Alt = 6000.0; G.Face = 0.7;
					const AirShow::Shape S = AirShow::ShapeOf(M, false);
					std::vector<AirShow::Vec> P;
					for (int K = 0; K < Fill; ++K) P.push_back(AirShow::TightSlotOf(G, K));
					double Least = 1e9;
					const double Fx = std::sin(G.Face), Fy = std::cos(G.Face);
					double Lo[3] = { 1e9, 1e9, 1e9 }, Hi[3] = { -1e9, -1e9, -1e9 };
					for (size_t I = 0; I < P.size(); ++I)
					{
						const double Dx = P[I].X - G.X, Dy = P[I].Y - G.Y;
						const double Ax[3] = { Dx * Fy - Dy * Fx, Dx * Fx + Dy * Fy, P[I].Z - G.Alt };
						for (int A = 0; A < 3; ++A) { Lo[A] = std::min(Lo[A], Ax[A]); Hi[A] = std::max(Hi[A], Ax[A]); }
						for (size_t J = I + 1; J < P.size(); ++J)
							if (std::fabs(P[I].Z - P[J].Z) < LevelWithin) Least = std::min(Least, std::hypot(P[I].X - P[J].X, P[I].Y - P[J].Y) / S.Span);
					}
					const bool bOk = Least >= LeastSpans;
					Failed += bOk ? 0 : 1;
					if (!bOk || (std::string(M) == "B17" && Fill != 48))
						std::printf("  %s %-10s %-6s %2d: closest two level %.2f spans; %4.0f ft wide, %4.0f ft deep, %3.0f ft high\n", bOk ? "ok  " : "FAIL", M, B, Fill,
							Least, (Hi[0] - Lo[0] + S.Span) / Feet, (Hi[1] - Lo[1] + S.Long) / Feet, (Hi[2] - Lo[2]) / Feet);
				}
		std::printf("%s: the tight box's slots, every bomber model, tight, loose, broken and routing, 12, 24 and 48 aircraft: never two within 50 ft of each other's height closer than %.1f spans level\n",
			Failed ? "FAIL" : "pass", LeastSpans);
#endif
		return Failed ? 1 : 0;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc > 1 && std::string(Argv[1]) == "--slots") return Slots();
	if (Argc < 4)
	{
		std::fprintf(stderr, "usage: air_tight_box_test <recording.json> <box keep 0|1> <tight box 0|1> [fps] [speed] [show seed]\n       air_tight_box_test --slots\n");
		return 2;
	}
	const std::string Path = Argv[1];
	const bool bKeep = std::string(Argv[2]) == "1", bTight = std::string(Argv[3]) == "1";
	const double Fps = Argc > 4 ? std::atof(Argv[4]) : 30.0;
	const double Speed = Argc > 5 ? std::atof(Argv[5]) : 1.0;
	const uint64_t SeedGiven = Argc > 6 ? std::strtoull(Argv[6], nullptr, 10) : 0;

	std::ifstream In(Path, std::ios::binary);
	if (!In) { std::fprintf(stderr, "cannot read %s\n", Path.c_str()); return 2; }
	std::stringstream Buffer;
	Buffer << In.rdbuf();
	AirFeed::Recording Rec;
	std::string Error;
	if (!AirFeed::ReadRecording(Buffer.str(), Rec, Error)) { std::fprintf(stderr, "%s: %s\n", Path.c_str(), Error.c_str()); return 2; }

	AirShow::Show Show(SeedGiven ? SeedGiven : Rec.Seed ? Rec.Seed : 238);
	AirFeed::Apply(Rec.Board, Show);
	Show.SetSmooth(true);
	Show.SetBoxKeep(bKeep);
	// (the air formation thread's rows, 11 December 2026: "The box closes up after a loss", AIR_BOX_CLOSE=1, and "A bomber
	// with an engine out loses her place", AIR_STRAG_FALL=1 (AirShow::Show::SetBoxClose, SetStragFall); either set, its
	// lines and gates are added to the report, which is otherwise as it was)
	const bool bRows = std::getenv("AIR_BOX_CLOSE") || std::getenv("AIR_STRAG_FALL");
	const bool bCloseUp = std::getenv("AIR_BOX_CLOSE") && std::string(std::getenv("AIR_BOX_CLOSE")) == "1";
	const bool bSag = std::getenv("AIR_STRAG_FALL") && std::string(std::getenv("AIR_STRAG_FALL")) == "1";
#ifndef AIR_PROBE_NO_TIGHT_ROW
	Show.SetTightBox(bTight);
	// (the gunners' hold for a friend in the line, on for everyone since 11 December 2026, a fault mended: on with the
	// tight box, as the game flies them; off with it off, whose report run.sh holds to the byte as bd9c59553 gave it,
	// before the hold)
	Show.SetGunLine(bTight);
#endif
#ifndef AIR_PROBE_NO_FORMATION_ROWS
	Show.SetBoxClose(bCloseUp);
	Show.SetStragFall(bSag);
#else
	(void)bCloseUp;
	(void)bSag;
#endif
	// (pass 2 of 11 December 2026: "Bombers never drawn through one another", AIR_BOX_APART=1, AirShow::Show::SetBoxApart;
	// every gate as it is, to hold the box as tight with it on; unset, the report as it was)
	if (const char* Apart = std::getenv("AIR_BOX_APART")) Show.SetBoxApart(std::string(Apart) == "1");
	// (23 December 2026: "An engine dies where you can see it", AIR_ENGINE_OUT=1, AirShow::Show::SetEngineOut; every gate
	// as it is, to hold the box as tight while one staggers back down her lane; unset, the report as it was)
	if (const char* Engine = std::getenv("AIR_ENGINE_OUT")) Show.SetEngineOut(std::string(Engine) == "1");
	Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
	const std::shared_ptr<const AirGround::BoardLand> BoardGround =
		Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
	if (BoardGround && !BoardGround->IsEmpty()) Show.Ground = [BoardGround](double X, double Y) { return BoardGround->At(X, Y); };

	const double Scale = std::max(0.1, Rec.Board.Scale);
	const double Real = 1.0 / Fps;
	const double Run = Real * Speed / Scale;
	size_t Taken = 0;
	auto TakeNext = [&]()
	{
		const AirFeed::Frame& F = Rec.Views[Taken++];
		Show.Take(F.Head.T, F.Groups, F.Events, F.Ships);
	};
	TakeNext();
	double T = Rec.Views.front().Head.T;
	const double EndT = Rec.Views.back().Head.T;
	std::map<int, Read> Reads;
	double NextRead = 0.0, NextFighters = 0.0;
	long Frames = 0;
	struct Episode { int A = 0, B = 0; double From = -1.0, To = -1.0, Least = 1e9, Dz = 0.0, GapA = 0.0, GapB = 0.0; std::string What; };
	std::map<std::pair<int, int>, Episode> Episodes;
	std::vector<Episode> Told;
	const bool bTell = std::getenv("AIR_BOX_TELL") != nullptr;
	// (AIR_BOX_ROWS: the box as many as the battle has it, each air second: the battle's bombers of it the show has not
	// flying, summed; the seconds under half of them flying, the battle's four or more; the most short at once)
	struct Shown { long Short = 0, Figures = 0, UnderHalf = 0; int Most = 0; };
	std::map<int, Shown> Shortfall;
	while (T < EndT - 1e-9)
	{
		T = std::min(EndT, T + Run);
		while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		++Frames;
		const double Air = Show.AirNow();
		const bool bRead = Air >= NextRead, bFighters = Air >= NextFighters;
		if (bRead) NextRead = Air + 1.0;
		if (bFighters) NextFighters = Air + 0.25;
		const AirShow::Checks& Ck = Show.Checked();
		for (const auto& [Id, G] : Show.Groups())
		{
			if (G.bFighter || G.Doing == AirShow::Act::Idle || G.Doing == AirShow::Act::Down) continue;
			std::vector<const AirShow::PlaneOut*> Box, Flying;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (P.Group != Id || P.bFighter || !P.bShown || P.bFalling || P.bOnGround) continue;
				Flying.push_back(&P);
				if (!Ck.NotInBox.count(P.Key)) Box.push_back(&P);
			}
			if (bRead && bRows && G.Figures > 0)
			{
				Shown& Sh = Shortfall[Id];
				const int Short = std::max(0, G.Figures - static_cast<int>(Flying.size()));
				Sh.Short += Short;
				Sh.Figures += G.Figures;
				Sh.UnderHalf += G.Figures >= 4 && static_cast<int>(Flying.size()) * 2 < G.Figures ? 1 : 0;
				Sh.Most = std::max(Sh.Most, Short);
			}
			if (Flying.size() < 2) continue;
			Read& R = Reads[Id];
			if (R.Name.empty())
			{
				const AirShow::Shape S = AirShow::ShapeOf(G.Model, false);
				R.Name = G.Name; R.Model = G.Model; R.Nation = G.Nation; R.Strike = G.Strike; R.Span = S.Span; R.Long = S.Long;
			}
			// (every frame: any two flying within 50 ft of each other's height, how close level)
			bool bClose = false, bCloseAny = false;
			for (size_t I = 0; I < Flying.size(); ++I)
				for (size_t J = I + 1; J < Flying.size(); ++J)
				{
					const AirShow::PlaneOut& A = *Flying[I];
					const AirShow::PlaneOut& B = *Flying[J];
					if (std::fabs(A.At.Z - B.At.Z) >= LevelWithin) continue;
					const double Level = std::hypot(A.At.X - B.At.X, A.At.Y - B.At.Y) / R.Span;
					const bool bInBox = !Ck.NotInBox.count(A.Key) && !Ck.NotInBox.count(B.Key);
					if (Level < LeastSpans) { bCloseAny = true; bClose = bClose || bInBox; }
					if (Level < LeastSpans && (bInBox || std::getenv("AIR_BOX_TELL_ALL")) && bTell)
					{
						// (AIR_BOX_TELL: each time two come close, when, how close, how far apart in height, and how far
						// each is from her own slot then)
						Episode& E = Episodes[{ std::min(A.Key, B.Key), std::max(A.Key, B.Key) }];
						if (E.From < 0.0 || Air - E.To > 2.0) { if (E.From >= 0.0) Told.push_back(E); E = Episode(); E.From = Air; E.A = std::min(A.Key, B.Key); E.B = std::max(A.Key, B.Key); }
						E.To = Air;
						if (Level < E.Least)
						{
							E.Least = Level; E.Dz = std::fabs(A.At.Z - B.At.Z);
							const auto Ga = Ck.SlotGap.find(A.Key), Gb = Ck.SlotGap.find(B.Key);
							E.GapA = Ga == Ck.SlotGap.end() ? -1.0 : Ga->second; E.GapB = Gb == Ck.SlotGap.end() ? -1.0 : Gb->second;
							E.What.clear();
							std::istringstream Lines(Show.Describe());
							for (std::string Line; std::getline(Lines, Line);)
								if (Line.rfind(std::to_string(A.Key) + " ", 0) == 0 || Line.rfind(std::to_string(B.Key) + " ", 0) == 0) E.What += "\n    " + Line.substr(0, 40) + (Ck.NotInBox.count(std::atoi(Line.c_str())) ? " (out of the box)" : "");
						}
					}
					if (Level < R.LevelLeast) { R.LevelLeast = Level; R.LevelLeastT = Air; R.LevelLeastA = A.Key; R.LevelLeastB = B.Key; }
				}
			++R.LevelFrames;
			R.LevelClose += bClose ? 1 : 0;
			R.LevelCloseAny += bCloseAny ? 1 : 0;
			if (Box.size() < 3) continue;
			// (the box's own heading and middle, from its bombers: on the rally a box flies on its lead, its frame his,
			// never the battle's own already turned for home, Show::RallyFrame)
			double Sx = 0.0, Sy = 0.0, Mx = 0.0, My = 0.0;
			for (const AirShow::PlaneOut* P : Box)
			{
				Sx += std::sin(P->Heading * 3.14159265358979 / 180.0);
				Sy += std::cos(P->Heading * 3.14159265358979 / 180.0);
				Mx += P->At.X / static_cast<double>(Box.size());
				My += P->At.Y / static_cast<double>(Box.size());
			}
			const double Face = std::atan2(Sx, Sy);
			const double Fx = std::sin(Face), Fy = std::cos(Face);
			const bool bOnMiddle = std::hypot(Mx - G.X, My - G.Y) < 1500.0;
			if (bFighters)
			{
				double Lo[3] = { 1e9, 1e9, 1e9 }, Hi[3] = { -1e9, -1e9, -1e9 };
				for (const AirShow::PlaneOut* P : Box)
				{
					const double Dx = P->At.X - Mx, Dy = P->At.Y - My;
					const double Ax[3] = { Dx * Fy - Dy * Fx, Dx * Fx + Dy * Fy, P->At.Z };
					for (int A = 0; A < 3; ++A) { Lo[A] = std::min(Lo[A], Ax[A]); Hi[A] = std::max(Hi[A], Ax[A]); }
				}
				for (const AirShow::PlaneOut& Fp : Show.Planes())
				{
					if (!Fp.bFighter || Fp.Side == G.Side || !Fp.bShown || Fp.bFalling || Fp.bOnGround) continue;
					double Least = 1e9, LeastSpan = 1.0;
					bool bInside = false;
					for (const AirShow::PlaneOut* P : Box)
					{
						const double D = std::sqrt((Fp.At.X - P->At.X) * (Fp.At.X - P->At.X) + (Fp.At.Y - P->At.Y) * (Fp.At.Y - P->At.Y) + (Fp.At.Z - P->At.Z) * (Fp.At.Z - P->At.Z));
						if (D < Least) { Least = D; LeastSpan = P->Span; }
						// (the fighter's middle inside the bomber's airframe, grown by the fighter's own half span: the two
						// drawn through each other; the bomber's frame from her heading, she flies near level)
						if (D < P->Span)
						{
							const double H = P->Heading * 3.14159265358979 / 180.0;
							const double Ox = Fp.At.X - P->At.X, Oy = Fp.At.Y - P->At.Y;
							const AirShow::Vec Own(Ox * std::sin(H) + Oy * std::cos(H), Ox * std::cos(H) - Oy * std::sin(H), Fp.At.Z - P->At.Z);
							bInside = bInside || AirShow::InAirframe(AirShow::ShapeOf(P->Model, false), Own, Fp.Span * 0.5);
						}
					}
					if (bInside) ++R.FighterInside;
					if (bInside && bTell)
					{
						std::istringstream Lines(Show.Describe());
						for (std::string Line; std::getline(Lines, Line);)
							if (Line.rfind(std::to_string(Fp.Key) + " ", 0) == 0) std::fprintf(stderr, "air %.2f: fighter through a bomber's airframe: %s\n", Air, Line.c_str());
					}
					R.FighterLeast = std::min(R.FighterLeast, Least);
					if (Least < 600.0) ++R.FighterNear;
					if (Least < LeastSpan) ++R.FighterOneSpan;
					const double Dx = Fp.At.X - Mx, Dy = Fp.At.Y - My;
					const double Ax[3] = { Dx * Fy - Dy * Fx, Dx * Fx + Dy * Fy, Fp.At.Z };
					bool bIn = true;
					for (int A = 0; A < 3; ++A) bIn = bIn && Ax[A] >= Lo[A] && Ax[A] <= Hi[A];
					if (bIn) ++R.FighterThrough;
				}
			}
			if (!bRead) continue;
			if (bRows)
			{
				const auto Gp = Ck.Gaps.find(Id);
				const int Gaps = Gp == Ck.Gaps.end() ? 0 : Gp->second;
				R.GapSeconds += Gaps;
				R.GapOpen += Gaps > 0 ? 1 : 0;
				++R.GapSampled;
			}
			++R.Samples;
			double Lo[3] = { 1e9, 1e9, 1e9 }, Hi[3] = { -1e9, -1e9, -1e9 };
			for (size_t I = 0; I < Box.size(); ++I)
			{
				const AirShow::PlaneOut& A = *Box[I];
				const double Dx = A.At.X - Mx, Dy = A.At.Y - My;
				const double Ax[3] = { Dx * Fy - Dy * Fx, Dx * Fx + Dy * Fy, A.At.Z };
				for (int K = 0; K < 3; ++K) { Lo[K] = std::min(Lo[K], Ax[K]); Hi[K] = std::max(Hi[K], Ax[K]); }
				double Least = 1e9, LeastLevel = 1e9;
				const AirShow::PlaneOut* Nearest = nullptr;
				const AirShow::PlaneOut* Beside = nullptr; // (the nearest within 50 ft of her height: her flight's)
				for (size_t J = 0; J < Box.size(); ++J)
				{
					if (J == I) continue;
					const AirShow::PlaneOut& B = *Box[J];
					const double D = std::sqrt((A.At.X - B.At.X) * (A.At.X - B.At.X) + (A.At.Y - B.At.Y) * (A.At.Y - B.At.Y) + (A.At.Z - B.At.Z) * (A.At.Z - B.At.Z));
					if (D < Least) { Least = D; Nearest = &B; }
					if (std::fabs(A.At.Z - B.At.Z) < LevelWithin)
					{
						const double L = std::hypot(A.At.X - B.At.X, A.At.Y - B.At.Y);
						if (L < LeastLevel) { LeastLevel = L; Beside = &B; }
					}
				}
				R.Near.Add(Least);
				R.Above.Add(std::fabs(Nearest->At.Z - A.At.Z));
				if (!Beside) continue;
				R.NearLevel.Add(LeastLevel);
				R.NearOn[G.Doing == AirShow::Act::March ? 0 : 1].Add(LeastLevel);
				const double Ex = Beside->At.X - A.At.X, Ey = Beside->At.Y - A.At.Y;
				R.Tip.Add(std::fabs(Ex * Fy - Ey * Fx) - R.Span);
				R.NoseTail.Add(std::fabs(Ex * Fx + Ey * Fy) - R.Long);
				const auto Gap = Ck.SlotGap.find(A.Key);
				if (Gap != Ck.SlotGap.end() && bOnMiddle) R.Gap.Add(Gap->second);
			}
			R.Wide.Add(Hi[0] - Lo[0] + R.Span);
			R.WideOn[G.Doing == AirShow::Act::March ? 0 : 1].Add(Hi[0] - Lo[0] + R.Span);
			R.HighOn[G.Doing == AirShow::Act::March ? 0 : 1].Add(Hi[2] - Lo[2]);
			R.Deep.Add(Hi[1] - Lo[1] + R.Long);
			R.High.Add(Hi[2] - Lo[2]);
		}
	}
	for (const auto& [Pair, E] : Episodes) if (E.From >= 0.0) Told.push_back(E);
	std::sort(Told.begin(), Told.end(), [](const Episode& X, const Episode& Y) { return X.From < Y.From; });
	for (const Episode& E : Told)
		std::fprintf(stderr, "air %.1f to %.1f: %d and %d, %.2f spans level at the closest, %.1f m apart in height, %.0f and %.0f m from their slots%s\n", E.From, E.To, E.A, E.B, E.Least, E.Dz, E.GapA, E.GapB, E.What.c_str());
	const AirShow::Checks& C = Show.Checked();
	std::printf("%s, flyBoxKeep %s, flyTightBox %s, %.0f frames a second x%.0f%s: %ld frames to battle %.1f s\n", Rec.Key.c_str(), bKeep ? "on" : "off", bTight ? "on" : "off", Fps, Speed,
		SeedGiven ? (", show seed " + std::to_string(SeedGiven)).c_str() : "", Frames, EndT);
	std::printf("  counted: falls %d, told and not shown %d, parachutes %d, hits survived shown %d, fires out %d, back in formation %d, sticks %d, bombs %d\n",
		C.Falls, C.LostUnshown, C.Chutes, C.HitsShown, C.FiresOut, C.Regained, C.Sticks, C.Bombs);
	std::printf("  the fighters: passes %d, waves opened on a box %d, fighters' bursts %d (%d struck), gunners' bursts %d (%d struck), falls to fighters %d (%d under their guns)\n",
		C.Passes, C.Waves, C.Bursts, C.BurstsOn, C.GunnerBursts, C.GunnerBurstsOn, C.FallsByFighters, C.FallsUnderFire);
	int Failed = 0;
	for (const auto& [Id, R] : Reads)
	{
		if (R.Samples == 0) continue;
		auto Ft = [](double M) { return M / Feet; };
		std::printf("  group %d %s (%s, %s; span %.1f m, length %.1f m), %d air seconds read:\n", Id, R.Name.c_str(), R.Model.c_str(), R.Nation.c_str(), R.Span, R.Long, R.Samples);
		std::printf("    nearest bomber at her own height (within 50 ft): %.0f m (%.0f ft, %.1f spans) half the time, a tenth under %.0f m; against her, the wingtip gap %.0f ft, nose to tail %.0f ft (the middles)\n",
			R.NearLevel.Q(0.5), Ft(R.NearLevel.Q(0.5)), R.NearLevel.Q(0.5) / R.Span, R.NearLevel.Q(0.1), Ft(R.Tip.Q(0.5)), Ft(R.NoseTail.Q(0.5)));
		std::printf("    nearest bomber at any height, centre to centre: %.0f m (%.0f ft), %.0f ft above or below her (the middles)\n", R.Near.Q(0.5), Ft(R.Near.Q(0.5)), Ft(R.Above.Q(0.5)));
		std::printf("    the box: %.0f ft wide (%.0f m; a tenth over %.0f ft), %.0f ft deep (%.0f m), %.0f ft high (%.0f m)\n",
			Ft(R.Wide.Q(0.5)), R.Wide.Q(0.5), Ft(R.Wide.Q(0.9)), Ft(R.Deep.Q(0.5)), R.Deep.Q(0.5), Ft(R.High.Q(0.5)), R.High.Q(0.5));
		std::printf("    on the way in: nearest %.0f m, %.0f ft wide, %.0f ft high (%zu bomber-seconds); in the fight: nearest %.0f m, %.0f ft wide, %.0f ft high (%zu)\n",
			R.NearOn[0].Q(0.5), Ft(R.WideOn[0].Q(0.5)), Ft(R.HighOn[0].Q(0.5)), R.NearOn[0].V.size(), R.NearOn[1].Q(0.5), Ft(R.WideOn[1].Q(0.5)), Ft(R.HighOn[1].Q(0.5)), R.NearOn[1].V.size());
		std::printf("    from her own slot (not on the rally): %.0f m half the time, a tenth over %.0f m\n", R.Gap.Q(0.5), R.Gap.Q(0.9));
		std::printf("    within 50 ft of height: the closest two %.2f spans level (keys %d and %d, air %.0f s); frames with two under %.1f spans: %ld in the box, %ld of any flying, of %ld\n",
			R.LevelLeast, R.LevelLeastA, R.LevelLeastB, R.LevelLeastT, LeastSpans, R.LevelClose, R.LevelCloseAny, R.LevelFrames);
		std::printf("    enemy fighters: the closest %.0f m; %ld quarter seconds within 600 m, %ld inside the box's bounds, %ld within a span of a bomber, %ld through a bomber's airframe\n",
			R.FighterLeast, R.FighterNear, R.FighterThrough, R.FighterOneSpan, R.FighterInside);
		if (bRows)
			std::printf("    its gaps (places none of it holds ahead of the last it holds): %.2f on average a second, one or more %ld of %ld air seconds\n",
				R.GapSampled ? static_cast<double>(R.GapSeconds) / static_cast<double>(R.GapSampled) : 0.0, R.GapOpen, R.GapSampled);
		const Shown Sh = Shortfall.count(Id) ? Shortfall.at(Id) : Shown();
		if (bRows)
			std::printf("    as many as the battle has: %.1f%% of the battle's bomber-seconds not flying, the most short at once %d, under half flying %ld air seconds\n",
				Sh.Figures ? 100.0 * static_cast<double>(Sh.Short) / static_cast<double>(Sh.Figures) : 0.0, Sh.Most, Sh.UnderHalf);
		if (!bTight) continue;
		// (a torpedo or dive bombers' group is no combat box: laid as it was, TightSlotOf)
		if (R.Strike == "torpedo" || R.Strike == "dive")
		{
			std::printf("    (a %s group: no combat box, laid as it was)\n", R.Strike.c_str());
			continue;
		}
		// The gates, the tight box on: never two within 50 ft of height closer than 1.2 spans level in the box; the box
		// at the real spacing (the nearest bomber within a third of the manual's wing position, 50 ft off her wingtip and
		// tail; no wider than the early group's 2,500 ft, no shallower than half of the 1945 box's 650 ft is not asked:
		// as shallow as possible, the 303rd's own SOP); and the fighters still flying their passes on it.
		const double Wing = std::hypot(R.Span + 50.0 * Feet, R.Long + 50.0 * Feet);
		const bool bLevel = R.LevelClose == 0;
		// (and with each bomber keeping her place, SetBoxKeep, which the tight box wants on with it: never two of it
		// flying that close, a straggler going out of it and one joining it too. Those two are what StragInBox, a
		// straggler's level drop back to behind the last row (Craft::bStragOut) and the joiner's lane (TightJoin) keep
		// apart; counted in the box alone, a straggler and a joiner that met level in its lanes were never seen)
		const bool bLevelAny = !bKeep || R.LevelCloseAny == 0;
		const bool bNear = R.NearLevel.Q(0.5) <= Wing * 1.34 && R.NearLevel.Q(0.5) >= Wing * 0.66;
		const bool bWide = Ft(R.Wide.Q(0.5)) <= 2500.0;
		std::printf("    %s: in her box, never two within 50 ft of height closer than %.1f spans level (%ld frames)\n", bLevel ? "pass" : "FAIL", LeastSpans, R.LevelClose);
		if (bKeep)
			std::printf("    %s: nor any two of it flying, a straggler going out and one joining too (%ld frames)\n", bLevelAny ? "pass" : "FAIL", R.LevelCloseAny);
		std::printf("    %s: the nearest bomber at her height at the manual's wing position, %.0f m, within a third (%.0f m)\n", bNear ? "pass" : "FAIL", Wing, R.NearLevel.Q(0.5));
		std::printf("    %s: the box no wider than the early group's 2,500 ft (%.0f ft)\n", bWide ? "pass" : "FAIL", Ft(R.Wide.Q(0.5)));
		Failed += (bLevel ? 0 : 1) + (bLevelAny ? 0 : 1) + (bNear ? 0 : 1) + (bWide ? 0 : 1);
		// (both rows on, as the game ships them: the box as many as the battle has it, near enough. Its replacements held
		// for the whole box while one of it was out of her place, Bremen's box flew 1 of the battle's 9 on its run, 275 air
		// seconds under half of them, and let 1 stick go of 6; now each waits only for its own lane, LaneBusy)
		if (bRows && bCloseUp && bSag && bKeep)
		{
			const bool bShown = Sh.Short * 10 <= Sh.Figures && Sh.UnderHalf <= 30;
			std::printf("    %s: as many as the battle has, the battle's bomber-seconds not flying at most 10%% and under half of them flying at most 30 air s (%.1f%%, %ld)\n",
				bShown ? "pass" : "FAIL", Sh.Figures ? 100.0 * static_cast<double>(Sh.Short) / static_cast<double>(Sh.Figures) : 0.0, Sh.UnderHalf);
			Failed += bShown ? 0 : 1;
		}
	}
	if (bRows)
	{
		std::printf("  the box closing up (flyBoxClose %s): moved up from the rear %d, deputies into the lead's place %d, the lead's place given to one joining %d, steps a gap or a replacement waited %ld\n",
			bCloseUp ? "on" : "off", C.BoxMoves, C.DeputyMoves, C.LeadToJoiner, C.CloseHeldSteps);
		std::printf("  an engine out (flyStragFall %s): labouring in their places %d, stragglers out to the side before going down %d\n", bSag ? "on" : "off", C.Sagging, C.StragsOut);
		if (bCloseUp && bTight && bKeep)
		{
			const bool bLead = C.LeadToJoiner == 0;
			std::printf("  %s: the box's lead's place never given to one joining it while one of it flies her place (%d)\n", bLead ? "pass" : "FAIL", C.LeadToJoiner);
			Failed += bLead ? 0 : 1;
		}
	}
	if (bTight)
	{
		const bool bPasses = C.Passes > 0 || C.Waves == 0;
		std::printf("  %s: the fighters still fly their passes on the boxes (%d passes)\n", bPasses ? "pass" : "FAIL", C.Passes);
		Failed += bPasses ? 0 : 1;
		std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	}
	return Failed ? 1 : 0;
}
