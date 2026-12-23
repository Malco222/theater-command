// The crew radio (release 2; Brian, 15 December 2026: "if you get close to a plane can we hear their radio conversation
// between the men on the plane?", "have the bombidear say 2 minutes to bomb run when 2 minutes out. then bomb bay doors
// open when its time and then bombs away when dropping bombs", "if one of the bombers in their formation go down they
// call it out ... depending if any one bailed out"). This plays recorded air battles through the game's own flight core
// and the game's own radio director (Battle/AirRadio), every row as the Play build ships it, the eye riding beside the
// aircraft listened to, and writes each listener's transcript: battle time, air time, seat, cue and words.
//
// Bremen: the lead B-17 of the first box (whoever leads its run, AirShow::Show::RunLead), a B-17 of that box that is
// shot down in her place (the first with chutes, found by a first run of the same battle, which the radio never
// changes), a Mustang of the escort (the first whose guns bring one down), and an eye roaming the box (no lock: the
// radio follows the nearest bomber). Oahu: the Japanese crews and flights (the ja pack): the level bombers' lead (a
// light crew of three), a dive bomber, a Zero, and a defending Warhawk (enus). The nose art raid (nose_art_raid.json's
// seats): each box's lead, where named bombers fall in the formation.
//
// The checks (exit 1 on a failure):
//  - nobody talks over anybody: each listener's line begins only once the last has ended;
//  - no cue is said again by the same crew inside its rest (AirRadio::Rest);
//  - every clock call's clock and height are the enemy's true place from the speaker's nose as it begins (worked out
//    here on its own), the enemy flying, of the other side and within reach;
//  - pos.* at most one in three clock calls, never the same picture twice running;
//  - the bomb run of each bomber whose crew is heard through it: "two minutes" 100 to 140 air s before her own first
//    bomb, the doors called before "bombs away", "bombs away" within 0.5 s of her first bomb, and no other line still
//    speaking as it goes; the lead's listener must hear all three;
//  - named calls only for named bombers (PlaneOut::NamedArt) of the listener's own box that have just begun to fall
//    within FormationM, and their chutes, where called, the number the battle gave that loss (clamped to the pack's most).
//
// Usage: air_radio_test <crew-radio.json> <bremen-b17.json> <oahu.json> <nose_art_raid.json> <out dir> [fps, 30] [x, 1]
//    or: air_radio_test --source <Source/TheaterCommand>   (the row's Unreal side, from its text)

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirRadio.h"
#include "Battle/AirShow.h"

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
	using AirShow::Vec;
	constexpr double Deg = 3.14159265358979323846 / 180.0;

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Text;
		Text << In.rdbuf();
		Out = Text.str();
		return true;
	}

	/** A battle to play: a recording, or the nose art raid's seats. */
	struct Source
	{
		std::string Key;
		uint64_t Seed = 238;
		AirFeed::Sky Board;
		std::vector<AirFeed::Frame> Views;
	};

	bool ReadRecorded(const std::string& Path, Source& Out)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error)) return false;
		Out.Key = Rec.Key;
		Out.Seed = Rec.Seed ? Rec.Seed : 238;
		Out.Board = Rec.Board;
		Out.Views = std::move(Rec.Views);
		return !Out.Views.empty();
	}

	bool ReadRaid(const std::string& Path, Source& Out)
	{
		std::string Text, Error;
		AirFeed::Json J;
		if (!ReadText(Path, Text) || !AirFeed::Parse(Text, J, Error)) return false;
		const AirFeed::Json& R = J["seats"];
		if (!R.IsObject() || !AirFeed::ReadSky(R["sky"], Out.Board)) return false;
		for (const AirFeed::Json& V : R["views"].Items)
		{
			AirFeed::Frame F;
			if (!AirFeed::ReadView(V, Out.Board, F)) return false;
			Out.Views.push_back(std::move(F));
		}
		Out.Key = "nose-art-raid";
		Out.Seed = 1211;
		return !Out.Views.empty();
	}

	/** A listener: a director and whose radio it is. */
	struct Ear
	{
		std::string Name, What;
		std::string Mode = "lock"; // lock (Key), lead (Group's run lead), roam (no lock: the eye circles Group's lead)
		int Key = -1, Group = -1;
		std::unique_ptr<AirRadio::Director> Radio;
		struct Row
		{
			double T = 0.0;
			AirRadio::Say S;
		};
		std::vector<Row> Rows;
		std::vector<std::string> Faults;
		std::map<std::string, int> Tally;
		int Spots = 0, Pictures = 0;
		std::string LastPicture;
		double LastEnd = -1e9;
		std::map<std::pair<int, std::string>, double> SaidAt;
		struct Named
		{
			int About = -1, Expect = -1;
			std::string Seat;
			bool bCounted = false;
		};
		std::map<int, Named> Names;
		int NamedOk = 0, CountsOk = 0;
		std::set<int> Focused;
		std::vector<std::pair<double, int>> Spans; // (air time, the aircraft listened to from then)
		int FocusAt(double Air) const
		{
			int K = -1;
			for (const auto& S : Spans) if (S.first <= Air + 1e-9) K = S.second;
			return K;
		}
		Vec Eye;
		void Fault(const std::string& Why)
		{
			if (Faults.size() < 40) Faults.push_back(Why);
			else if (Faults.size() == 40) Faults.push_back("(and more)");
		}
	};

	/** What the test sees of the battle on its own, frame by frame. */
	struct World
	{
		std::map<int, double> FirstBomb, FellAt, OpenAt;
		std::map<int, int> ChutesOut;        // chutes seen out of each falling aircraft
		std::map<int, bool> InBoxAtFall;     // flying her place in her box (not straggling) as she began to fall
		std::map<int, AirShow::PlaneOut> AsFell; // each aircraft as she began to fall
		std::map<int, double> KillAt;        // each fighter's first kill (air time)
		std::map<int, const AirShow::PlaneOut*> Now;
		std::map<int, std::string> ModelOf;
		std::map<int, int> GroupOf, SideOf;
		std::set<int> WasFalling;
	};

	std::string Words(const AirRadio::Say& S)
	{
		std::string T = S.Text;
		return "\"" + T + "\"";
	}

	/** A clock call's own clock and height, worked out here on its own from where the two are. */
	void TrueClock(const AirShow::PlaneOut& From, const AirShow::PlaneOut& To, int& OutClock, std::string& OutHeight)
	{
		const double Dx = To.At.X - From.At.X, Dy = To.At.Y - From.At.Y, Dz = To.At.Z - From.At.Z;
		double Rel = std::atan2(Dx, Dy) / Deg - From.Heading;
		while (Rel < 0.0) Rel += 360.0;
		while (Rel >= 360.0) Rel -= 360.0;
		int C = static_cast<int>(std::floor((Rel + 15.0) / 30.0)) % 12;
		OutClock = C == 0 ? 12 : C;
		const double Elev = std::atan2(Dz, std::hypot(Dx, Dy)) / Deg;
		OutHeight = Elev > 15.0 ? "hi" : Elev < -15.0 ? "lo" : "lv";
	}

	/** The air:lost the battle told for a named bomber (her unit, her art): its chutes; -1 none. */
	int ChutesTold(const Source& Src, int Unit, int Art)
	{
		for (const AirFeed::Frame& F : Src.Views)
			for (const AirShow::Event& E : F.Events)
				if (E.What == "air:lost" && E.Unit == Unit && E.BomberArt == Art && E.Models >= 1) return E.Chutes;
		return -1;
	}

	/** Plays a battle through the flight core as the game does (every row as shipped), the listeners hearing it. */
	void Play(const Source& Src, const std::shared_ptr<const AirRadio::Book>& Book, std::vector<Ear>& Ears, double Fps, double Speed, World& W)
	{
		AirShow::SetFineB17(true);
		AirShow::Show Show(Src.Seed);
		AirFeed::Apply(Src.Board, Show);
		Show.SetSmooth(true);
		Show.SetBoxKeep(true);
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetStragFall(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		Show.SetHitRun(true);
		Show.SetGoHome(true);
		Show.SetFallLooks(true);
		Show.SetFlakHits(true);
		Show.SetNoStall(true);
		Show.SetBoxApart(true);
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Src.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Src.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		// (the show's own eye held still: the listeners' eyes are their own, so every run of a battle flies the same)
		Show.Eye = Vec(Src.Board.TargetX, Src.Board.TargetY - 6000.0, 5000.0);
		// (the game's sun with no stage's: FRotator(30, 150, 0) turned onto the board)
		const Vec Sun(std::cos(30.0 * Deg) * std::sin(150.0 * Deg), std::cos(30.0 * Deg) * std::cos(150.0 * Deg), std::sin(30.0 * Deg));
		uint64_t Seed = Src.Seed;
		for (Ear& E : Ears)
		{
			E.Radio = std::make_unique<AirRadio::Director>(Book, Seed++);
			E.Radio->SetBoard(Src.Board.TargetX, Src.Board.TargetY, Src.Board.TargetR);
			E.Radio->SetSun(Sun);
		}
		const double Scale = std::max(0.1, Src.Board.Scale);
		// (a frame of real time at Speed air seconds a real second)
		const double Step = Speed / Fps / Scale;
		size_t Taken = 0;
		auto TakeNext = [&]()
		{
			const AirFeed::Frame& F = Src.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			for (Ear& E : Ears) E.Radio->Take(F.Events);
		};
		TakeNext();
		double T = Src.Views.front().Head.T;
		const double EndT = Src.Views.back().Head.T;
		double LastAir = Show.AirNow();
		while (T < EndT - 1e-9)
		{
			T = std::min(EndT, T + Step);
			while (Taken < Src.Views.size() && Src.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			const double Air = Show.AirNow();
			const double DAir = Air - LastAir;
			LastAir = Air;
			// The battle as the test sees it
			W.Now.clear();
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				W.Now[P.Key] = &P;
				W.ModelOf[P.Key] = P.Model;
				W.GroupOf[P.Key] = P.Group;
				W.SideOf[P.Key] = P.Side;
				if (P.Bay > 0.0 && !W.OpenAt.count(P.Key)) W.OpenAt[P.Key] = Air;
				if (P.bFalling && !W.WasFalling.count(P.Key))
				{
					W.WasFalling.insert(P.Key);
					W.FellAt[P.Key] = Air;
					W.AsFell[P.Key] = P;
					W.InBoxAtFall[P.Key] = Show.Checked().SlotGap.count(P.Key) > 0 || !Show.Checked().NotInBox.count(P.Key);
				}
			}
			for (const AirShow::Thing& Th : Show.Things())
			{
				if (Th.Kind == AirShow::ThingKind::Bomb && Th.Key > 0 && !W.FirstBomb.count(Th.Key)) W.FirstBomb[Th.Key] = Air;
				if (Th.Kind != AirShow::ThingKind::Chute || Th.Age > DAir + 1e-6 || DAir <= 0.0) continue;
				int Best = -1;
				double BestD = 80.0;
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (!P.bFalling) continue;
					const double D = (P.At - Th.At).Length();
					if (D < BestD) { BestD = D; Best = P.Key; }
				}
				if (Best >= 0) W.ChutesOut[Best]++;
			}
			for (const auto& Mo : Show.Moments())
				if (Mo.Kind == "kill" && Mo.Stage == 2 && !W.KillAt.count(Mo.Shooter)) W.KillAt[Mo.Shooter] = Air;
			// Each listener
			for (Ear& E : Ears)
			{
				int Locked = -1;
				if (E.Mode == "lead")
				{
					const int Lead = Show.RunLead(E.Group);
					if (Lead >= 0) E.Key = Lead;
				}
				const auto Me = W.Now.find(E.Key);
				if (E.Mode != "roam" && Me != W.Now.end())
				{
					Locked = E.Key;
					// (the eye a little off her wing, as the close camera rides)
					E.Eye = Me->second->At + Vec(30.0, -25.0, 12.0);
				}
				else if (E.Mode == "roam")
				{
					const auto L = W.Now.find(Show.RunLead(E.Group));
					if (L != W.Now.end())
					{
						const double A = Air * 2.0 * 3.14159265358979323846 / 90.0;
						E.Eye = L->second->At + Vec(160.0 * std::cos(A), 160.0 * std::sin(A), 15.0);
					}
				}
				const std::vector<AirRadio::Say> Said = E.Radio->Step(Show, Show.Effects, E.Eye, Locked, -1, DAir / Speed);
				if (E.Radio->Focus() >= 0) E.Focused.insert(E.Radio->Focus());
				if (E.Spans.empty() || E.Spans.back().second != E.Radio->Focus()) E.Spans.emplace_back(Air, E.Radio->Focus());
				for (const AirRadio::Say& S : Said)
				{
					E.Rows.push_back({ T, S });
					E.Tally[S.Cue]++;
					char Buf[256];
					// Nobody over anybody
					if (S.Real < E.LastEnd - 1e-9)
					{
						std::snprintf(Buf, sizeof Buf, "air %.2f: %s begins %.2f s before the last line ends", S.Air, S.Cue.c_str(), E.LastEnd - S.Real);
						E.Fault(Buf);
					}
					E.LastEnd = S.Real + S.Secs;
					// Its rest
					const double Rest = AirRadio::Rest(S.Cue);
					const auto Key = std::make_pair(S.Plane, S.Cue);
					const auto Was = E.SaidAt.find(Key);
					if (Rest > 0.0 && Was != E.SaidAt.end() && S.Real - Was->second < Rest - 1e-9)
					{
						std::snprintf(Buf, sizeof Buf, "air %.2f: %s again after %.1f s (its rest %.0f s)", S.Air, S.Cue.c_str(), S.Real - Was->second, Rest);
						E.Fault(Buf);
					}
					E.SaidAt[Key] = S.Real;
					// A clock call: the enemy's true place
					const bool bSpot = S.Cue.rfind("spot.", 0) == 0 || S.Cue.rfind("spotb.", 0) == 0;
					if (bSpot || S.Cue.rfind("pos.sun.", 0) == 0)
					{
						const auto F = W.Now.find(S.From), A = W.Now.find(S.About);
						if (F == W.Now.end() || A == W.Now.end())
						{
							std::snprintf(Buf, sizeof Buf, "air %.2f: %s with no speaker or no enemy", S.Air, S.Cue.c_str());
							E.Fault(Buf);
						}
						else
						{
							int Clock = 0;
							std::string Height;
							TrueClock(*F->second, *A->second, Clock, Height);
							const std::string Want = bSpot ? S.Cue.substr(0, S.Cue.find('.') + 1) + (Clock < 10 ? "0" : "") + std::to_string(Clock) + "." + Height
							                               : "pos.sun." + std::string(Clock < 10 ? "0" : "") + std::to_string(Clock);
							const double D = (F->second->At - A->second->At).Length();
							const double Reach = !F->second->bFighter ? 1200.0 : A->second->bFighter ? 2500.0 : 3500.0;
							if (Want != S.Cue || A->second->Side == F->second->Side || !A->second->bShown || A->second->bFalling || D > Reach * 1.25)
							{
								std::snprintf(Buf, sizeof Buf, "air %.2f: %s but the enemy (%d) is at %s, %.0f m%s", S.Air, S.Cue.c_str(), S.About, Want.c_str(), D,
									A->second->bFalling ? ", falling" : "");
								E.Fault(Buf);
							}
						}
					}
					if (S.Cue.rfind("spot.", 0) == 0) ++E.Spots;
					if (S.Cue.rfind("pos.", 0) == 0)
					{
						++E.Pictures;
						const std::string Base = S.Cue.rfind("pos.sun.", 0) == 0 ? "pos.sun" : S.Cue;
						if (Base == E.LastPicture)
						{
							std::snprintf(Buf, sizeof Buf, "air %.2f: %s twice running", S.Air, S.Cue.c_str());
							E.Fault(Buf);
						}
						E.LastPicture = Base;
						if (E.Pictures * 3 > E.Spots)
						{
							std::snprintf(Buf, sizeof Buf, "air %.2f: %s makes %d pictures to %d clock calls", S.Air, S.Cue.c_str(), E.Pictures, E.Spots);
							E.Fault(Buf);
						}
					}
					// A named bomber down
					if (S.Cue.rfind("named.", 0) == 0)
					{
						// (as she was when she began to fall: she may be gone from sight by the time her name is called)
						const int Art = std::atoi(S.Cue.c_str() + 6);
						const auto B = W.AsFell.find(S.About);
						const auto Me2 = W.Now.find(S.Plane);
						const auto Fell = W.FellAt.find(S.About);
						const bool bOk = B != W.AsFell.end() && Me2 != W.Now.end() && B->second.NamedArt == Art && Fell != W.FellAt.end()
						                 && S.Air - Fell->second <= 6.0 * std::max(1.0, Speed) && B->second.Group == Me2->second->Group && B->second.Side == Me2->second->Side
						                 && (B->second.At - Me2->second->At).Length() <= 1500.0 + 6.0 * std::max(1.0, Speed) * 120.0;
						if (!bOk)
						{
							std::snprintf(Buf, sizeof Buf, "air %.2f: %s for %d, not a named bomber of her box just fallen near her (art %d, fell %.1f s before, groups %d and %d, %.0f m)",
								S.Air, S.Cue.c_str(), S.About, B != W.AsFell.end() ? B->second.NamedArt : -1, Fell != W.FellAt.end() ? S.Air - Fell->second : -1.0,
								B != W.AsFell.end() ? B->second.Group : -1, Me2 != W.Now.end() ? Me2->second->Group : -1,
								B != W.AsFell.end() && Me2 != W.Now.end() ? (B->second.At - Me2->second->At).Length() : -1.0);
							E.Fault(Buf);
						}
						else ++E.NamedOk;
						Ear::Named N;
						N.About = S.About;
						N.Seat = S.Seat;
						N.Expect = B != W.AsFell.end() ? ChutesTold(Src, B->second.Group, Art) : -1;
						E.Names[S.About] = N;
					}
					if ((S.Cue.rfind("chutes.", 0) == 0 || S.Cue == "nochutes") && E.Names.count(S.About))
					{
						Ear::Named& N = E.Names[S.About];
						const AirRadio::Pack* P = Book->PackOf(W.Now.count(S.Plane) ? W.Now[S.Plane]->Nation : std::string());
						const int Most = P ? std::max(1, P->MostChutes) : 10;
						const int Want = N.Expect <= 0 ? 0 : std::min(N.Expect, Most);
						N.bCounted = true;
						if (S.Chutes != Want)
						{
							std::snprintf(Buf, sizeof Buf, "air %.2f: %s for %d, but the battle gave her loss %d chutes", S.Air, S.Cue.c_str(), S.About, N.Expect);
							E.Fault(Buf);
						}
						else ++E.CountsOk;
						if (P && P->HasBy(S.Cue, N.Seat) && S.Seat != N.Seat)
						{
							std::snprintf(Buf, sizeof Buf, "air %.2f: %s said by %s, not by %s who called her down", S.Air, S.Cue.c_str(), S.Seat.c_str(), N.Seat.c_str());
							E.Fault(Buf);
						}
					}
				}
			}
			Show.Effects.clear();
		}
	}

	/** The bomb run of each bomber heard through it (after the battle: her own first bomb is known then). */
	void JudgeRuns(Ear& E, const World& W, bool bMustHear, double Speed)
	{
		std::map<int, std::map<std::string, double>> Of;
		for (const Ear::Row& R : E.Rows)
			if (!Of[R.S.Plane].count(R.S.Cue)) Of[R.S.Plane][R.S.Cue] = R.S.Air;
		char Buf[256];
		bool bHeard = false;
		for (const auto& [Key, Cues] : Of)
		{
			const auto First = W.FirstBomb.find(Key);
			const auto Away = Cues.find("away");
			if (Away == Cues.end()) continue;
			bHeard = true;
			if (First == W.FirstBomb.end()) { std::snprintf(Buf, sizeof Buf, "%d: \"bombs away\" and no bomb", Key); E.Fault(Buf); continue; }
			const double Late = Away->second - First->second;
			if (Late < -1e-6 || Late > 0.5) { std::snprintf(Buf, sizeof Buf, "%d: \"bombs away\" %.2f s from her first bomb", Key, Late); E.Fault(Buf); }
			// (the doors, where she has them and her crew were heard as they opened)
			const auto Doors = Cues.find("doors");
			const auto Open = W.OpenAt.find(Key);
			const bool bHeardOpen = Open != W.OpenAt.end() && E.FocusAt(Open->second + 2.6) == Key && E.FocusAt(Open->second) == Key;
			if (bHeardOpen && (Doors == Cues.end() || Doors->second > Away->second))
			{
				std::string Spans;
				for (const auto& Sp : E.Spans)
					if (Sp.first > Open->second - 20.0 && Sp.first < First->second + 2.0) Spans += " " + std::to_string(Sp.second) + "@" + std::to_string(static_cast<int>(Sp.first));
				std::snprintf(Buf, sizeof Buf, "%d: no doors called before \"bombs away\" (doors from air %.2f; listened to:%s)", Key, Open->second, Spans.c_str());
				E.Fault(Buf);
			}
			const auto Two = Cues.find("twomin");
			if (Two != Cues.end())
			{
				const double Ahead = First->second - Two->second;
				if (Ahead < 100.0 || Ahead > 140.0) { std::snprintf(Buf, sizeof Buf, "%d: \"two minutes\" %.1f air s before her first bomb", Key, Ahead); E.Fault(Buf); }
			}
			// (nothing else still speaking as her bombs go: a line's real seconds are Speed air seconds each)
			for (const Ear::Row& R : E.Rows)
			{
				if (R.S.Plane != Key || R.S.Cue == "away") continue;
				if (R.S.Air < First->second - 1e-6 && R.S.Air + R.S.Secs * Speed > First->second + 1e-6)
				{
					std::snprintf(Buf, sizeof Buf, "%d: %s still speaking as her first bomb goes (air %.2f)", Key, R.S.Cue.c_str(), First->second);
					E.Fault(Buf);
				}
			}
		}
		if (bMustHear && (!bHeard || E.Tally["twomin"] == 0 || E.Tally["doors"] == 0))
			E.Fault("the lead's bomb run was not heard whole (two minutes, the doors, bombs away)");
	}

	void Write(const Ear& E, const std::string& Path)
	{
		std::ofstream Out(Path);
		Out << "# " << E.Name << ": " << E.What << "\n";
		Out << "# " << E.Rows.size() << " lines; aircraft listened to:";
		for (int K : E.Focused) Out << " " << K;
		Out << "\n#  battle t    air t  seat         cue                text\n";
		char Buf[512];
		for (const Ear::Row& R : E.Rows)
		{
			std::snprintf(Buf, sizeof Buf, "%10.2f %8.2f  %-12s %-18s %s\n", R.T, R.S.Air, R.S.Seat.c_str(), R.S.Cue.c_str(), Words(R.S).c_str());
			Out << Buf;
		}
	}

	int Report(std::vector<Ear>& Ears, const World& W, const std::string& Dir, const std::string& Battle, double Speed)
	{
		int Failed = 0;
		for (Ear& E : Ears)
		{
			// (the lead's run heard whole at x2 and under: run faster, a line is longer than the run has room for)
			JudgeRuns(E, W, E.Mode == "lead" && Battle == "bremen" && Speed <= 2.0, Speed);
			const std::string Path = Dir + "/radio-" + E.Name + ".txt";
			Write(E, Path);
			std::map<std::string, int> Families;
			for (const auto& [Cue, N] : E.Tally) Families[Cue.substr(0, Cue.find('.'))] += N;
			std::string List;
			for (const auto& [F, N] : Families) List += " " + F + " " + std::to_string(N);
			std::printf("  %s (%s): %zu lines, %d clock calls, %d pictures, %d named calls checked, %d of their chute counts; %zu aircraft listened to (%s)\n",
				E.Name.c_str(), E.What.c_str(), E.Rows.size(), E.Spots, E.Pictures, E.NamedOk, E.CountsOk, E.Focused.size(), Path.c_str());
			std::printf("    cues:%s\n", List.c_str());
			if (E.Rows.empty()) E.Fault("not a word said");
			std::printf("    %s: nobody over anybody, no cue inside its rest, every clock call true, pictures one in three at most, the run on time, the named and their chutes\n",
				E.Faults.empty() ? "pass" : "FAIL");
			for (const std::string& F : E.Faults) std::printf("      %s\n", F.c_str());
			Failed += E.Faults.empty() ? 0 : 1;
		}
		return Failed;
	}

	// ---- The row's Unreal side, from its text (it cannot be built here): these count lines, they do not run them ----

	size_t Count(const std::string& Text, const std::string& Word)
	{
		size_t N = 0;
		for (size_t P = Text.find(Word); P != std::string::npos; P = Text.find(Word, P + Word.size())) ++N;
		return N;
	}

	int SourceChecks(const std::string& Src)
	{
		std::string Rules, Ship, Battle, State, Mix, Build;
		const bool bRead = ReadText(Src + "/Battle/LandLive.cpp", Rules) && ReadText(Src + "/Release2Ship.cpp", Ship) && ReadText(Src + "/Battle/AirBattle.cpp", Battle)
		                   && ReadText(Src + "/Battle/AirBattleState.h", State) && ReadText(Src + "/../../Content/Data/Sound/mix.json", Mix)
		                   && ReadText(Src + "/../../Tools/build_sounds.py", Build);
		std::printf("the crew radio's row on the Unreal side, from its source (%s)\n", Src.c_str());
		int Failed = 0;
		auto Judge = [&Failed](bool bOk, const char* What)
		{
			std::printf("  %s: %s\n", bOk ? "pass" : "FAIL", What);
			if (!bOk) ++Failed;
		};
		Judge(bRead, "LandLive.cpp, Release2Ship.cpp, AirBattle.cpp, AirBattleState.h, mix.json and build_sounds.py read");
		if (!bRead) return Failed;
		Judge(Count(Rules, "TEXT(\"flyCrewRadio\"), TEXT(\"Crew radio chatter\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoCrewRadio\"), false, TEXT(\"TheaterAirCrewRadio\")") == 1,
			"the row on the Battle rules card, off at first unless shipped, its switches -TheaterAirCrewRadio and -TheaterAirNoCrewRadio");
		Judge(Count(Ship, "{ TEXT(\"flyCrewRadio\"), EKind::LandRule,") == 1 && Count(Ship, "TEXT(\"flyCrewRadio\"), true,") == 1, "shipped on in Release 2 (Release2Ship)");
		Judge(Count(Battle, "RuleNow(TEXT(\"flyCrewRadio\"))") == 1, "the air battle reads the row once (RuleNow)");
		Judge(Count(Battle, "S.Radio.reset();") >= 1 && Count(Battle, "if (S.Radio)") >= 3 && Count(State, "std::unique_ptr<AirRadio::Director> Radio;") == 1,
			"off: no director is built (S.Radio stays null), and every use of it asks first");
		Judge(Count(Battle, "S.Radio->Take(View.Events);") == 1 && Count(Battle, "S.Radio->Step(S.Show, S.Show.Effects,") == 1,
			"on: it is told each view's events and steps each frame on the show's effects before they are played and cleared");
		Judge(Count(Battle, "/Game/Campaign/Sounds/Radio/%s.%s") == 1 && Count(Battle, "TEXT(\"air.radio.gain\")") == 1, "its takes from /Game/Campaign/Sounds/Radio, at the mix's air.radio.gain");
		Judge(Count(Mix, "\"radio\": {") == 1, "the mix has its air.radio block");
		Judge(Count(Build, "\"Sounds\", \"Radio\"") == 1 && Count(Build, "\"destination_path\", \"/Game/Campaign/Sounds/Radio\"") == 1, "build_sounds.py imports Sounds/Radio to /Game/Campaign/Sounds/Radio");
		std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
		return Failed;
	}
}

int main(int argc, char** argv)
{
	if (argc == 3 && std::string(argv[1]) == "--source") return SourceChecks(argv[2]) ? 1 : 0;
	if (argc < 6)
	{
		std::fprintf(stderr, "usage: air_radio_test <crew-radio.json> <bremen-b17.json> <oahu.json> <nose_art_raid.json> <out dir> [fps] [x]\n");
		return 2;
	}
	const std::string Dir = argv[5];
	const double Fps = argc > 6 ? std::max(5.0, std::atof(argv[6])) : 30.0;
	const double Speed = argc > 7 ? std::max(0.25, std::atof(argv[7])) : 1.0;
	std::string Text, Error;
	auto Book = std::make_shared<AirRadio::Book>();
	if (!ReadText(argv[1], Text) || !Book->Read(Text, Error)) { std::fprintf(stderr, "%s: %s\n", argv[1], Error.c_str()); return 2; }
	std::printf("the crew radio: the book %s, %zu packs, %zu lines; %.0f frames a second, x%g (air seconds a real second)\n", argv[1], Book->Packs.size(), Book->LineCount(), Fps, Speed);
	Source Bremen, Oahu, Raid;
	if (!ReadRecorded(argv[2], Bremen) || !ReadRecorded(argv[3], Oahu) || !ReadRaid(argv[4], Raid)) { std::fprintf(stderr, "a battle not read\n"); return 2; }
	int Failed = 0;

	// ---- Bremen: a first run to find who is shot down and who fights; the radio never changes the battle ----
	{
		World First;
		std::vector<Ear> None;
		Play(Bremen, Book, None, Fps, Speed, First);
		int BoxGroup = -1;
		for (const AirShow::Group& G : Bremen.Views.front().Groups)
			if (!G.bFighter && G.Side == 0 && G.Strike != "dive" && G.Strike != "torpedo" && BoxGroup < 0) BoxGroup = G.Id;
		int Down = -1, DownChutes = -1;
		double DownAt = 1e18;
		for (const auto& [Key, At] : First.FellAt)
		{
			if (First.GroupOf[Key] != BoxGroup || !First.InBoxAtFall[Key]) continue;
			const int C = First.ChutesOut.count(Key) ? First.ChutesOut.at(Key) : 0;
			if (C > 0 && At < DownAt) { DownAt = At; Down = Key; DownChutes = C; }
		}
		int Mustang = -1;
		double KillAt = 1e18;
		for (const auto& [Key, At] : First.KillAt)
			if (First.SideOf[Key] == 0 && First.ModelOf[Key].find("Mustang") != std::string::npos && At < KillAt) { KillAt = At; Mustang = Key; }
		std::printf("bremen (%s): the first box is group %d; shot down in it with chutes first: %d at air %.1f (%d chutes); the first Mustang to bring one down: %d at air %.1f\n",
			Bremen.Key.c_str(), BoxGroup, Down, DownAt, DownChutes, Mustang, KillAt);
		std::vector<Ear> Ears(4);
		Ears[0].Name = "bremen-lead";
		Ears[0].What = "the lead B-17 of the first box (its run's lead)";
		Ears[0].Mode = "lead";
		Ears[0].Group = BoxGroup;
		Ears[1].Name = "bremen-down";
		Ears[1].What = "a B-17 of the box shot down (" + std::to_string(Down) + ")";
		Ears[1].Key = Down;
		Ears[2].Name = "bremen-mustang";
		Ears[2].What = "a Mustang of the escort (" + std::to_string(Mustang) + ")";
		Ears[2].Key = Mustang;
		Ears[3].Name = "bremen-roam";
		Ears[3].What = "an eye circling the box's lead 160 m out, no lock";
		Ears[3].Mode = "roam";
		Ears[3].Group = BoxGroup;
		World W;
		Play(Bremen, Book, Ears, Fps, Speed, W);
		// (the two runs flew the same battle)
		const bool bSame = W.FellAt == First.FellAt && W.FirstBomb == First.FirstBomb;
		std::printf("  %s: the radio's run flew the same battle as the first (the same falls and bombs, to the frame)\n", bSame ? "pass" : "FAIL");
		Failed += bSame ? 0 : 1;
		// (the doors to the first bomb, of the box: how long the quiet before "bombs away" has)
		double Least = 1e9, Most = -1e9;
		for (const auto& [Key, At] : W.FirstBomb)
		{
			const auto O = W.OpenAt.find(Key);
			if (O == W.OpenAt.end() || W.GroupOf[Key] != BoxGroup) continue;
			Least = std::min(Least, At - O->second);
			Most = std::max(Most, At - O->second);
		}
		std::printf("  the box's doors begin to open %.2f to %.2f air s before each bomber's first bomb\n", Least, Most);
		Failed += Report(Ears, W, Dir, "bremen", Speed);
	}

	// ---- Oahu: the Japanese crews (ja: light crews, a flight of Zeros), a Warhawk's flight (enus) ----
	{
		std::map<std::string, int> GroupOf;
		for (const AirFeed::Frame& F : Oahu.Views)
			for (const AirShow::Group& G : F.Groups)
			{
				const std::string Kind = G.bFighter ? (G.Side == 0 ? "zero" : "warhawk") : G.Strike == "dive" ? "dive" : G.Strike == "torpedo" ? "torpedo" : "level";
				if (!GroupOf.count(Kind)) GroupOf[Kind] = G.Id;
			}
		World First;
		std::vector<Ear> None;
		Play(Oahu, Book, None, Fps, Speed, First);
		auto Earliest = [&First](int Group)
		{
			int Best = -1;
			for (const auto& [Key, G] : First.GroupOf)
				if (G == Group && (Best < 0 || Key < Best)) Best = Key;
			return Best;
		};
		auto Killer = [&First](int Group)
		{
			int Best = -1;
			double At = 1e18;
			for (const auto& [Key, T] : First.KillAt)
				if (First.GroupOf.at(Key) == Group && T < At) { At = T; Best = Key; }
			return Best;
		};
		std::vector<Ear> Ears(4);
		Ears[0].Name = "oahu-level";
		Ears[0].What = "the level B5Ns' run lead (ja, a light crew)";
		Ears[0].Mode = "lead";
		Ears[0].Group = GroupOf.count("level") ? GroupOf["level"] : -1;
		Ears[1].Name = "oahu-dive";
		Ears[1].What = "a D3A dive bomber (ja, a light crew)";
		Ears[1].Key = GroupOf.count("dive") ? Earliest(GroupOf["dive"]) : -1;
		Ears[2].Name = "oahu-zero";
		Ears[2].What = "a Zero (ja, a flight)";
		Ears[2].Key = GroupOf.count("zero") ? (Killer(GroupOf["zero"]) >= 0 ? Killer(GroupOf["zero"]) : Earliest(GroupOf["zero"])) : -1;
		Ears[3].Name = "oahu-warhawk";
		Ears[3].What = "a defending Warhawk (enus, a flight)";
		Ears[3].Key = GroupOf.count("warhawk") ? (Killer(GroupOf["warhawk"]) >= 0 ? Killer(GroupOf["warhawk"]) : Earliest(GroupOf["warhawk"])) : -1;
		World W;
		Play(Oahu, Book, Ears, Fps, Speed, W);
		std::printf("oahu (%s): level group %d, dive %d (%d), Zero %d, Warhawk %d\n", Oahu.Key.c_str(), Ears[0].Group, GroupOf.count("dive") ? GroupOf["dive"] : -1,
			Ears[1].Key, Ears[2].Key, Ears[3].Key);
		Failed += Report(Ears, W, Dir, "oahu", Speed);
	}

	// ---- The nose art raid: each box's lead, the named bombers falling about her ----
	{
		std::vector<Ear> Ears;
		for (const AirShow::Group& G : Raid.Views.front().Groups)
		{
			if (G.bFighter || G.Side != 0) continue;
			Ear E;
			E.Name = "raid-box" + std::to_string(G.Id);
			E.What = "the run lead of " + G.Name;
			E.Mode = "lead";
			E.Group = G.Id;
			Ears.push_back(std::move(E));
		}
		World W;
		Play(Raid, Book, Ears, Fps, Speed, W);
		int Named = 0;
		for (const Ear& E : Ears) Named += E.NamedOk;
		std::printf("the nose art raid: %zu boxes' leads listened to; %d named calls in all\n", Ears.size(), Named);
		Failed += Report(Ears, W, Dir, "raid", Speed);
		const bool bAny = Named > 0;
		std::printf("  %s: named bombers falling in the formation are called by name\n", bAny ? "pass" : "FAIL");
		Failed += bAny ? 0 : 1;
	}
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
