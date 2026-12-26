// A raid by night that the player flies himself (AIR-SCENE.md item 200, the Battle rules card's row "flyNight"; Brian,
// 25 December 2026, "keep going" to the idea "Fly the night raid": "searchlights sweeping, colored target flares falling,
// bombers seen as black shapes against the burning city").
//
// The flying (Battle/AirShow, a recorded raid of Lancasters on Bremen): each in her own place in a loose stream and none near
// another, the circle flown for the green flares, the corkscrew that weaves, every bomber letting go for herself on the flares
// and none long after the rest. The lights (Battle/AirNight): a held bomber has the beams on her within seconds and they stay
// there, let go they leave her; no beam goes through a cloud; the counts the scene has room for are never passed; the
// photographs' flashes keep apart; no burst stands on a bomber; the same raid lights the same twice, whatever the clock does.
// The bomb run's eye (AirDesk::BombEye) through the game's clock: doors for bombs that fall, then the fires of the town.
// The orders' words (Battle/AirDesk), and with --source the scene's hooks, the rows and the switches.
//
// Usage: air_night_test <night-bremen.json> [<a day's recording.json>]
//        air_night_test --source <TheaterCommand, the project's folder>
// Exit 1 on a failure.

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirNight.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Pi = 3.14159265358979323846;
	int Failed = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s: %s%s%s%s\n", bOk ? "pass" : "FAIL", What.c_str(), Detail.empty() ? "" : " (", Detail.c_str(), Detail.empty() ? "" : ")");
		Failed += bOk ? 0 : 1;
	}

	std::string Said(const char* Form, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Line[320];
		std::snprintf(Line, sizeof(Line), Form, A, B, C, D);
		return Line;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In)
		{
			return false;
		}
		Out.assign(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
		return true;
	}

	bool Load(const std::string& Path, AirFeed::Recording& Out)
	{
		std::string Text, Why;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Out, Why))
		{
			std::printf("cannot read %s: %s\n", Path.c_str(), Why.c_str());
			return false;
		}
		return true;
	}

	/** The rooms Battle/AirBattleNight.cpp's six meshes have, in its order (--source holds the two together). */
	constexpr size_t Rooms[6] = { 2400, 4800, 8000, 6000, 8000, 6000 };

	/** What a run is held to, measured as it goes. */
	struct Found
	{
		// The flying.
		double Nearest = 1e9, BankMost = 0.0, SpreadLeast = 1e9;
		int Bombers = 0, ScrewFrames = 0, WeaveBoth = 0;
		std::map<int, double> LetGo;
		std::vector<double> FromFlares;
		// The lights.
		int Holds = 0, Caught = 0;
		double CatchMost = 0.0, OffMost = 0.0, LeaveMost = 0.0, ThroughCloud = 0.0, BurstNearest = 1e9, FlashLeast = 1e9;
		size_t LampsMost = 0, EmbersMost = 0, Pieces[6] = {}, ShaftsMost = 0;
		int CandlesMost = 0, Flashes = 0, Fires = 0, OddLight = 0, Searchlights = 0;
		double StepMost = 0.0, StepSum = 0.0;
		int Steps = 0;
		uint64_t Hash = 1469598103934665603ull;
	};

	/** A number of the lights' lists into the hash, to a thousandth. */
	void Stir(uint64_t& Hash, double Value)
	{
		const int64_t Whole = static_cast<int64_t>(std::llround(Value * 1000.0));
		for (int K = 0; K < 8; ++K)
		{
			Hash = (Hash ^ static_cast<uint8_t>(static_cast<uint64_t>(Whole) >> (8 * K))) * 1099511628211ull;
		}
	}

	bool Odd(const AirNight::Spot& S)
	{
		return !(std::isfinite(S.At.X) && std::isfinite(S.At.Y) && std::isfinite(S.At.Z) && std::isfinite(S.Light) && std::isfinite(S.Across))
			|| S.Light < 0.0 || S.Across <= 0.0 || S.Colour.R < 0.0 || S.Colour.G < 0.0 || S.Colour.B < 0.0;
	}

	struct Run
	{
		double Quick = 300.0;   // battle seconds flown in long steps, before anything happens
		double Till = 1e9;
		double JumpAt = -1.0, JumpBy = 0.0; // the clock hurried once (AirBattleHud's flight under a black frame)
		double Cover = -1.0;    // another sky
		bool bGame = false;     // with every setting the game gives the show, as he flies it (AsTheGame)
		bool bMeshes = false;   // the shapes laid too, for an eye by the bombers
		bool bHash = false;
	};

	/** Every setting the game gives the show in a raid by night, all its rows on (Battle/AirBattle.cpp; --source holds the
	 * two together). */
	void AsTheGame(AirShow::Show& Show)
	{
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
		Show.SetCrashes(true);
		Show.SetGunTrue(true);
		Show.SetPressOn(true);
		Show.SetPassFire(true);
		Show.SetEngineOut(true);
		Show.SetEngineSpent(true);
		Show.SetBail(true, Vec(AirSky::Wind.X, AirSky::Wind.Y, 0.0));
		Show.SetShipStruck(true);
		Show.SetGunsTurn(true);
		Show.SetShipFlak(true);
	}

	void Fly(const AirFeed::Recording& R, const Run& How, Found& F)
	{
		AirShow::Show Show(R.Seed);
		AirFeed::Apply(R.Board, Show);
		Show.SetSmooth(true);
		if (How.bGame)
		{
			AsTheGame(Show);
		}
		Show.Eye = Vec(R.Board.TargetX, R.Board.TargetY - 3000.0, 3000.0);
		// The sky and the night, as the scene begins them.
		AirSky::Placing Place = AirFeed::PlacingOf(R.Board, R.Views.front().Groups, R.Seed);
		AirSky::Day Day = R.Board.Cloud;
		Day.Cover = How.Cover >= 0.0 ? How.Cover : Day.Cover;
		const AirSky::Field Sky = AirSky::Lay(Day, Place);
		AirNight::Scene Night;
		double AirAt = 0.0;
		Night.Clear = [&](const Vec& From, const Vec& To) { return AirNight::ClearTo(Sky, Sky.DriftAt(AirAt), From, To); };
		AirNight::Scene::Place Here;
		Here.X = R.Board.TargetX;
		Here.Y = R.Board.TargetY;
		Here.InX = 0.0;
		Here.InY = 1.0;
		Here.Lamps = R.Board.Dark.Lamps;
		Here.Cover = Day.Cover;
		Here.CloudTop = Sky.DeckTop;
		Here.Seed = R.Seed;
		Night.Begin(Here);
		F.Searchlights = Night.Searchlights();

		size_t Taken = 0;
		double T = R.Views.front().Head.T;
		const double End = std::min(How.Till, R.Views.back().Head.T);
		const auto Take = [&](double At)
		{
			while (Taken < R.Views.size() && R.Views[Taken].Head.T <= At + 1.0)
			{
				const AirFeed::Frame& V = R.Views[Taken++];
				Show.Take(V.Head.T, V.Groups, V.Events, V.Ships);
			}
		};
		Take(T);
		Show.Advance(T);
		struct HeldNow { int Lit = -1; double Since = 0.0; bool bOn = false; };
		std::map<int, HeldNow> Held;
		std::map<int, double> LeftAt, SwayLeft, SwayRight;
		std::map<std::pair<double, double>, double> ThroughSince; // (by where the lamp stands)
		std::vector<Vec> Alight;
		bool bJumped = false;
		while (T < End - 1e-6)
		{
			const double Step = T < How.Quick ? 1.0 / 30.0 : 1.0 / 60.0;
			T = std::min(End, T + Step);
			if (How.JumpAt > 0.0 && !bJumped && T >= How.JumpAt)
			{
				bJumped = true;
				// (many steps of the show, and none of the night's: then one, a minute or more later)
				for (const double Till = std::min(End, T + How.JumpBy); T < Till - 1e-9;)
				{
					T = std::min(Till, T + 1.0 / 30.0);
					Take(T);
					Show.Advance(T);
				}
			}
			Take(T);
			Show.Advance(T);
			const double Air = Show.AirNow();
			AirAt = Air;
			size_t At = Taken;
			while (At > 1 && R.Views[At - 1].Head.T > T)
			{
				--At;
			}
			const AirFeed::Frame& Now = R.Views[At > 0 ? At - 1 : 0];
			const AirFeed::NightNow::Flares* Aim = Now.Night.Of(true) ? Now.Night.Of(true) : Now.Night.Of(false);
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind == AirShow::FxKind::BombHit)
				{
					Night.BombDown(Air, E.At.X, E.At.Y, !E.Text.empty());
					if (Aim)
					{
						F.FromFlares.push_back(std::hypot(E.At.X - Aim->X, E.At.Y - Aim->Y));
					}
					if (Alight.size() < 16 && F.FromFlares.size() % 9 == 0)
					{
						Alight.push_back(Vec(E.At.X, E.At.Y, 0.0));
					}
				}
			}
			Show.Effects.clear();
			Night.SetFires(Alight);
			const auto Before = std::chrono::steady_clock::now();
			Night.Step(Air, Show, Now.Night);
			const double Took = std::chrono::duration<double>(std::chrono::steady_clock::now() - Before).count() * 1000.0;
			F.StepMost = std::max(F.StepMost, Took);
			F.StepSum += Took;
			++F.Steps;
			F.Fires += static_cast<int>(Night.Started(Air).size());

			// ---- The bombers. ----
			std::vector<const AirShow::PlaneOut*> Up;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (!P.bFighter && P.Side == 0 && P.bShown && !P.bFalling && !P.bOnGround)
				{
					Up.push_back(&P);
				}
			}
			F.Bombers = std::max(F.Bombers, static_cast<int>(Up.size()));
			double Wide = 0.0;
			for (size_t A = 0; A < Up.size(); ++A)
			{
				F.BankMost = std::max(F.BankMost, std::fabs(Up[A]->Bank));
				for (size_t B = A + 1; B < Up.size(); ++B)
				{
					const double Far = (Up[A]->At - Up[B]->At).Length();
					F.Nearest = std::min(F.Nearest, Far);
					Wide = std::max(Wide, Far);
				}
				if (Up[A]->StickAway > 0 && F.LetGo.count(Up[A]->Key) == 0)
				{
					F.LetGo[Up[A]->Key] = Air;
				}
				const auto G = Show.Groups().find(Up[A]->Group);
				if (G != Show.Groups().end() && G->second.Dark.Screw > 0.0)
				{
					++F.ScrewFrames;
					double& Left = SwayLeft[Up[A]->Key];
					double& Right = SwayRight[Up[A]->Key];
					Left = std::min(Left, Up[A]->Bank);
					Right = std::max(Right, Up[A]->Bank);
				}
			}
			if (Up.size() > 20)
			{
				F.SpreadLeast = std::min(F.SpreadLeast, Wide);
			}

			// ---- The lights. ----
			for (const auto& Pair : Show.Groups())
			{
				const AirShow::Group& G = Pair.second;
				if (G.bFighter || !G.Dark.bTold)
				{
					continue;
				}
				HeldNow& H = Held[Pair.first];
				if (G.Dark.Lit != H.Lit)
				{
					if (H.Lit >= 0)
					{
						LeftAt[Pair.first] = Air;
					}
					H.Lit = G.Dark.Lit;
					H.Since = Air;
					H.bOn = false;
					F.Holds += H.Lit >= 0 ? 1 : 0;
				}
				double Best = 1e9;
				for (const AirNight::Shaft& S : Night.Shafts())
				{
					if (S.Plane < 0 || S.Light < 0.5)
					{
						continue;
					}
					for (const AirShow::PlaneOut* P : Up)
					{
						if (P->Key == S.Plane && P->Group == Pair.first)
						{
							const Vec Beam = S.To - S.From, Want = P->At - S.From;
							const double Cos = (Beam.X * Want.X + Beam.Y * Want.Y + Beam.Z * Want.Z) / std::max(1e-9, Beam.Length() * Want.Length());
							const double Off = std::acos(std::min(1.0, Cos)) * 180.0 / Pi;
							Best = std::min(Best, Off);
						}
					}
				}
				if (H.Lit >= 0)
				{
					if (!H.bOn && Best < 0.3)
					{
						H.bOn = true;
						++F.Caught;
						F.CatchMost = std::max(F.CatchMost, Air - H.Since);
					}
					else if (H.bOn && Best < 1e8)
					{
						F.OffMost = std::max(F.OffMost, Best);
					}
				}
				else if (LeftAt.count(Pair.first) != 0 && Best < 0.3)
				{
					F.LeaveMost = std::max(F.LeaveMost, Air - LeftAt[Pair.first]);
				}
			}
			std::map<std::pair<double, double>, double> ThroughNow;
			for (const AirNight::Shaft& S : Night.Shafts())
			{
				F.OddLight += std::isfinite(S.To.Z) && S.Light >= 0.0 && S.Light <= 1.0 && S.Fades >= 0.0 && S.Fades <= 1.0 ? 0 : 1;
				// (a beam that sweeps onto a cloud is drawn in to it in a moment, not at once)
				const double Free = AirNight::ClearTo(Sky, Sky.DriftAt(Air), S.From, S.To);
				if ((1.0 - Free) * (S.To - S.From).Length() > 60.0)
				{
					const std::pair<double, double> Lamp(S.From.X, S.From.Y);
					const auto Was = ThroughSince.find(Lamp);
					ThroughNow[Lamp] = Was != ThroughSince.end() ? Was->second : Air;
					F.ThroughCloud = std::max(F.ThroughCloud, Air - ThroughNow[Lamp]);
				}
			}
			ThroughSince.swap(ThroughNow);
			for (const AirNight::Spot& S : Night.Hearts())
			{
				F.OddLight += Odd(S) ? 1 : 0;
				if (S.At.Z > 2600.0 && S.Along.Length() < 0.01 && S.Light > 0.25) // (nothing else shines so high: a heavy gun's burst, while it is seen)
				{
					double Near = 1e9;
					bool bGlint = false; // (on the one the beams hold, or held as she went down)
					for (const AirShow::PlaneOut& P : Show.Planes())
					{
						const double Far = (P.At - S.At).Length();
						bGlint = bGlint || Far < 1.0;
						Near = !P.bFighter && P.Side == 0 && P.bShown && !P.bFalling ? std::min(Near, Far) : Near;
					}
					F.BurstNearest = bGlint ? F.BurstNearest : std::min(F.BurstNearest, Near);
				}
			}
			for (const AirNight::Spot& S : Night.Glows())
			{
				F.OddLight += Odd(S) ? 1 : 0;
			}
			for (const AirNight::Lamp& L : Night.Lamps())
			{
				F.OddLight += std::isfinite(L.Candela) && L.Candela >= 0.0 && L.Reach > 0.0 ? 0 : 1;
			}
			F.ShaftsMost = std::max(F.ShaftsMost, Night.Shafts().size());
			F.LampsMost = std::max(F.LampsMost, Night.Lamps().size());
			F.EmbersMost = std::max(F.EmbersMost, Night.Embers().size());
			F.CandlesMost = std::max(F.CandlesMost, Night.CandlesNow());
			if (How.bMeshes && F.Steps % 12 == 0 && !Up.empty())
			{
				const Vec Eye = Up[Up.size() / 2]->At + Vec(-60.0, -140.0, 30.0);
				const double Pixel = 1.0 / 1600.0, Base = Sky.Base > 0.0 ? Sky.Base : 1e9;
				for (int Which = 0; Which < 6; ++Which)
				{
					AirNight::Laid Out;
					switch (Which)
					{
					case 0: AirNight::LayShafts(Night.Shafts(), Eye, Out); break;
					case 1: AirNight::LaySpots(Night.Embers(), Eye, Pixel, AirNight::HeartTop, Out); break;
					case 2: AirNight::LaySpots(Night.Glows(), Eye, Pixel, AirNight::GlowTop, Out, -1e9, Base); break;
					case 3: AirNight::LaySpots(Night.Hearts(), Eye, Pixel, AirNight::HeartTop, Out, -1e9, Base); break;
					case 4: AirNight::LaySpots(Night.Glows(), Eye, Pixel, AirNight::GlowTop, Out, Base); break;
					default: AirNight::LaySpots(Night.Hearts(), Eye, Pixel, AirNight::HeartTop, Out, Base); break;
					}
					F.Pieces[Which] = std::max(F.Pieces[Which], Out.Pieces());
					F.OddLight += Out.Points.size() % 4 == 0 ? 0 : 1;
					for (const AirNight::Laid::Point& P : Out.Points)
					{
						F.OddLight += std::isfinite(P.X) && std::isfinite(P.Y) && std::isfinite(P.Z) ? 0 : 1;
					}
				}
			}
			if (How.bHash && F.Steps % 20 == 0)
			{
				for (const AirNight::Shaft& S : Night.Shafts())
				{
					Stir(F.Hash, S.To.X);
					Stir(F.Hash, S.To.Z);
				}
				for (const std::vector<AirNight::Spot>* List : { &Night.Glows(), &Night.Hearts(), &Night.Embers() })
				{
					Stir(F.Hash, static_cast<double>(List->size()));
					for (const AirNight::Spot& S : *List)
					{
						Stir(F.Hash, S.At.X + S.Light);
					}
				}
			}
		}
		for (const auto& Pair : SwayLeft)
		{
			F.WeaveBoth += Pair.second < -20.0 && SwayRight[Pair.first] > 20.0 ? 1 : 0;
		}
		const std::vector<double>& When = Night.Flashes();
		F.Flashes = static_cast<int>(When.size());
		for (size_t K = 1; K < When.size(); ++K)
		{
			F.FlashLeast = std::min(F.FlashLeast, When[K] - When[K - 1]);
		}
		std::sort(F.FromFlares.begin(), F.FromFlares.end());
	}

	void Flying(const AirFeed::Recording& R, const Found& F)
	{
		std::printf("The stream over the target:\n");
		Check(R.Board.Dark.bGiven && R.Board.Dark.Lamps > 0, "the recording is a raid by night", Said("%.0f lamps, moon %.2f", R.Board.Dark.Lamps, R.Board.Dark.Moon));
		Check(F.Bombers >= 20, "her bombers are drawn", Said("%.0f at once", F.Bombers));
		Check(F.Nearest > 45.0, "none comes near another", Said("nearest %.0f m", F.Nearest));
		Check(F.SpreadLeast > 900.0, "a stream, not a box", Said("never less than %.0f m from end to end", F.SpreadLeast));
		Check(F.BankMost < 60.0, "no heavy bomber stands on her wing", Said("%.0f degrees at the most", F.BankMost));
		Check(F.ScrewFrames > 0 && F.WeaveBoth >= F.Bombers / 2, "ordered to corkscrew they roll hard to one side and then the other", Said("%.0f of them past 20 degrees both ways", F.WeaveBoth));
		double First = 1e9, Last = -1e9;
		for (const auto& Pair : F.LetGo)
		{
			First = std::min(First, Pair.second);
			Last = std::max(Last, Pair.second);
		}
		Check(static_cast<int>(F.LetGo.size()) >= F.Bombers * 8 / 10, "nearly all of them bomb", Said("%.0f of %.0f", static_cast<double>(F.LetGo.size()), F.Bombers));
		Check(Last - First > 8.0 && Last - First < 150.0, "each lets go in her own time", Said("the last %.0f s after the first", Last - First));
		const size_t N = F.FromFlares.size();
		Check(N > 20 && F.FromFlares[N / 2] < 600.0, "half the bombs land near the flares", N > 0 ? Said("median %.0f m, %.0f bombs", F.FromFlares[N / 2], static_cast<double>(N)) : std::string("none"));
		Check(N > 20 && F.FromFlares[N * 9 / 10] < 1200.0 && F.FromFlares[N / 10] > 40.0, "and they scatter as by night they did", N > 0 ? Said("nine of ten within %.0f m", F.FromFlares[N * 9 / 10]) : std::string("none"));
	}

	void Lights(const Found& F, bool bClosed)
	{
		std::printf(bClosed ? "Its lights under a closed sky:\n" : "Its lights:\n");
		Check(F.Searchlights >= 8 && F.ShaftsMost > 0 && F.ShaftsMost <= static_cast<size_t>(F.Searchlights), "the searchlights are lit", Said("%.0f of %.0f at once", static_cast<double>(F.ShaftsMost), F.Searchlights));
		if (!bClosed)
		{
			Check(F.Holds > 0 && F.Caught == F.Holds, "whoever the rules say is held is seen held", Said("%.0f of %.0f", F.Caught, F.Holds));
			Check(F.CatchMost < 4.0, "the first beam is on her within seconds", Said("%.1f s at the most", F.CatchMost));
			Check(F.OffMost < 0.3, "and stays on her", Said("%.2f degrees off at the most", F.OffMost));
			Check(F.LeaveMost < 8.0, "let go, she flies out of them", Said("%.1f s at the most", F.LeaveMost));
		}
		Check(F.ThroughCloud < 1.0, "a cloud stops a beam", Said("within %.2f s", F.ThroughCloud));
		Check(F.CandlesMost > 40 && F.CandlesMost <= static_cast<int>(AirNight::Scene::MostCandles), "the target flares burn as candles", Said("%.0f at the most", F.CandlesMost));
		Check(F.EmbersMost > 200 && F.EmbersMost <= AirNight::Scene::MostEmbers, "the fire bombs glitter", Said("%.0f at the most", static_cast<double>(F.EmbersMost)));
		Check(F.LampsMost > 0 && F.LampsMost <= AirNight::Scene::MostLamps, "few lamps light the scene", Said("%.0f at the most", static_cast<double>(F.LampsMost)));
		Check(F.Fires > 0 && F.Fires <= 12, "the first crews set the first fires", Said("%.0f", F.Fires));
		Check(F.Flashes > 3 && F.FlashLeast >= 0.5, "the photographs' flashes keep apart", Said("%.0f, the closest two %.2f s", F.Flashes, F.FlashLeast));
		Check(F.BurstNearest >= 130.0 && F.BurstNearest < 1500.0, "bursts among the bombers, none on one", Said("nearest %.0f m", F.BurstNearest));
		Check(F.OddLight == 0, "no light without a place or a size", Said("%.0f", F.OddLight));
		static const char* const Names[6] = { "beams", "fire bombs", "low glows", "low lights", "high glows", "high lights" };
		std::string Told;
		bool bRoom = true;
		for (int K = 0; K < 6; ++K)
		{
			bRoom = bRoom && F.Pieces[K] <= Rooms[K];
			Told += std::string(K > 0 ? ", " : "") + Names[K] + " " + std::to_string(F.Pieces[K]) + " of " + std::to_string(Rooms[K]);
		}
		Check(bRoom, "all of it fits the scene's meshes", Told);
	}

	void Alone(const AirFeed::Recording& R)
	{
		std::printf("Dark nights and bright ones:\n");
		bool bEven = true, bShares = true;
		AirNight::Rig Was = AirNight::LightOf(0.0, 0.3);
		for (int K = 1; K <= 20; ++K)
		{
			const AirNight::Rig Now = AirNight::LightOf(K / 20.0, 0.3);
			bEven = bEven && Now.Key >= Was.Key && Now.Sky >= Was.Sky && Now.Air >= Was.Air && Now.Stops <= Was.Stops;
			Was = Now;
		}
		for (int M = 0; M <= 10; ++M)
		{
			for (int C = 0; C <= 10; ++C)
			{
				const AirNight::Rig Now = AirNight::LightOf(M / 10.0, C / 10.0);
				bShares = bShares && Now.Key > 0.0 && Now.Key < 0.25 && Now.Sky > 0.0 && Now.Sky < 0.3 && Now.Air > 0.0 && Now.Air < 0.1 && Now.Stars >= 0.0 && Now.Stars <= 1.0
					&& Now.Contrast >= 1.0 && Now.Contrast <= 1.42 && Now.Stops >= 0.0 && Now.Stops < 4.0;
			}
		}
		Check(bEven, "the fuller the moon the brighter the night, and the less the lens is opened", std::string());
		Check(bShares, "a night is always a small part of a day's light", std::string());
		const AirNight::Rig Day;
		Check(Day.Key == 1.0 && Day.Fill == 1.0 && Day.Sky == 1.0 && Day.Air == 1.0 && Day.Stops == 0.0 && Day.Kelvin == 6500.0, "a day's rig changes nothing", std::string());
		for (const double Way : { 0.0, 1.0, 2.5, 4.4 })
		{
			const double InX = std::sin(Way), InY = std::cos(Way);
			const Vec Moon = AirNight::TowardMoon(InX, InY);
			Check(std::fabs(Moon.Length() - 1.0) < 1e-6 && Moon.X * InX + Moon.Y * InY > 0.3 && Moon.Z > 0.1 && Moon.Z < 0.8, "the moon stands ahead of the raid, low", Said("%.0f degrees up", std::asin(Moon.Z) * 180.0 / Pi));
		}
		// Nothing without a night: a scene that was never begun, and one with no lamps.
		AirShow::Show Show(R.Seed);
		AirFeed::Apply(R.Board, Show);
		Show.Take(R.Views.front().Head.T, R.Views.front().Groups, R.Views.front().Events, R.Views.front().Ships);
		Show.Advance(R.Views.front().Head.T);
		AirNight::Scene Never;
		Never.Step(1.0, Show, R.Views.back().Night);
		Never.BombDown(1.0, R.Board.TargetX, R.Board.TargetY, true);
		Never.Step(2.0, Show, R.Views.back().Night);
		Check(!Never.IsOn() && Never.Shafts().empty() && Never.Glows().empty() && Never.Hearts().empty() && Never.Embers().empty() && Never.Lamps().empty() && Never.Started(2.0).empty(), "by day nothing of it is there", std::string());
		AirNight::Scene Bare;
		AirNight::Scene::Place None;
		None.X = R.Board.TargetX;
		None.Y = R.Board.TargetY;
		Bare.Begin(None);
		Bare.Step(1.0, Show, AirFeed::NightNow());
		Bare.Step(1.1, Show, AirFeed::NightNow());
		Check(Bare.IsOn() && Bare.Searchlights() == 0 && Bare.Shafts().empty() && Bare.CandlesNow() == 0, "a target without searchlights shows none", std::string());
	}

	void Orders(const AirFeed::Recording& R)
	{
		std::printf("The orders of a night raid:\n");
		AirDesk::Desk Desk;
		Desk.Begin(R.Board, "att");
		std::vector<AirDesk::Tag> Tags;
		const std::map<int, AirShow::Group> Shown = [&]
		{
			std::map<int, AirShow::Group> Out;
			for (const AirShow::Group& G : R.Views.front().Groups)
			{
				Out[G.Id] = G;
			}
			return Out;
		}();
		int Heavy = -1, Fighter = -1;
		for (const auto& Pair : Shown)
		{
			AirDesk::Tag Tag;
			Tag.Id = Pair.first;
			Tag.bMine = Pair.second.Side == 0;
			Tag.bFighter = Pair.second.bFighter;
			Tags.push_back(Tag);
			Heavy = Heavy < 0 && Tag.bMine && !Tag.bFighter ? Pair.first : Heavy;
			Fighter = Fighter < 0 && !Tag.bMine ? Pair.first : Fighter;
		}
		const std::string Id = std::to_string(Heavy);
		Check(Desk.ByNight(), "it is his raid by night", std::string());
		Check(Desk.Flares({ Heavy }, Tags, false) == "{\"do\":\"air:flares\",\"units\":[" + Id + "],\"wait\":false}", "BOMB ON THE RED, as the rules take it", Desk.Flares({ Heavy }, Tags, false));
		Check(Desk.Flares({ Heavy }, Tags, true) == "{\"do\":\"air:flares\",\"units\":[" + Id + "],\"wait\":true}", "WAIT FOR THE GREEN, as the rules take it", Desk.Flares({ Heavy }, Tags, true));
		Check(Desk.Corkscrew({ Heavy }, Tags) == "{\"do\":\"air:corkscrew\",\"units\":[" + Id + "]}", "CORKSCREW, as the rules take it", Desk.Corkscrew({ Heavy }, Tags));
		Check(Fighter < 0 || (Desk.Flares({ Fighter }, Tags, true).empty() && Desk.Corkscrew({ Fighter }, Tags).empty()), "none for the other side's aircraft", std::string());
		AirShow::Group G = Shown.count(Heavy) != 0 ? Shown.at(Heavy) : AirShow::Group();
		G.Dark = AirShow::Group().Dark;
		Check(AirDesk::Desk::CorkscrewNotNow(G).empty(), "crews who have not corkscrewed can", std::string());
		G.Dark.Screw = 0.4;
		const std::string During = AirDesk::Desk::CorkscrewNotNow(G);
		G.Dark.Screw = 0.0;
		G.Dark.Rest = 0.6;
		Check(!During.empty() && !AirDesk::Desk::CorkscrewNotNow(G).empty() && During != AirDesk::Desk::CorkscrewNotNow(G), "and are told why when they cannot", During);
		Desk.Begin(R.Board, "def");
		Check(!Desk.ByNight() && Desk.Flares({ Heavy }, Tags, true).empty() && Desk.Corkscrew({ Heavy }, Tags).empty(), "none of it for the defender", std::string());
		AirFeed::Sky Day = R.Board;
		Day.Dark = AirFeed::Sky().Dark;
		Desk.Begin(Day, "att");
		Check(!Desk.ByNight() && Desk.Flares({ Heavy }, Tags, false).empty() && Desk.Corkscrew({ Heavy }, Tags).empty(), "none of it by day", std::string());
	}

	/** What he sees of the raid through the game's own clock at x1, the quiet flight in cut away (rows flyTimeCut and
	 * flyStraightIn, or the first alone): real seconds from the battle's first frame, -1 where it never came. */
	struct Watched
	{
		double Lifts = -1.0, Red = -1.0, Green = -1.0, Met = -1.0, Home = -1.0, End = 0.0;
		double DarkLate = 0.0;                // black between the first lift and the flight home
		bool bRedSeen = false, bGreenSeen = false; // (whether the picture was there as they fell)
		std::string Tag;                      // the screen's top-left words as the black lifts
	};

	Watched Watch(const AirFeed::Recording& R, bool bStraight, bool bLights)
	{
		Watched Out;
		AirShow::Show Show(R.Seed != 0 ? R.Seed : 238);
		AirFeed::Apply(R.Board, Show);
		Show.SetSmooth(true);
		AsTheGame(Show);
		AirDesk::Desk Desk;
		Desk.Begin(R.Board, R.Views.front().Head.Me);
		AirDesk::Clock Clock;
		Clock.Speed = 1.0;
		Clock.SetRealPace(true);
		AirDesk::TimeCut Cut;
		Cut.SetStraight(bStraight);
		size_t Taken = 0;
		double T = R.Views.front().Head.T;
		const double EndT = R.Views.back().Head.T, Scale = std::max(0.1, R.Board.Scale), Dt = 1.0 / 20.0;
		const auto Go = [&](double To)
		{
			T = std::min(EndT, To);
			for (; Taken < R.Views.size() && R.Views[Taken].Head.T <= T + 1.0 + 1e-9; ++Taken)
			{
				const AirFeed::Frame& F = R.Views[Taken];
				Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
				Desk.Take(F);
			}
			Show.Advance(T);
			Show.Effects.clear();
			Desk.Reach(Show.Shown());
		};
		Go(T);
		while (T < EndT - 1e-9 && Out.End < 3600.0)
		{
			Clock.bStrike = Show.StrikeOn();
			Clock.bLights = bLights && Desk.AtTheLights();
			std::string Tag;
			const double Asked = Clock.Step(Dt, Desk.Head(), Scale, Tag);
			const double Run = Cut.Step(Asked, Clock.PlayerRun(), Clock.FastShare(), Clock.Home(), Dt, Scale);
			if (Run <= 0.0 && Desk.Head().bOver)
			{
				break;
			}
			Go(T + Run);
			// (AAirBattle::StraightOn, so many steps a frame as fit in its time on the Mac)
			for (int K = 0; K < 60 && Cut.Hurries(); ++K)
			{
				const AirFeed::Top& Head = Desk.Head();
				if (Head.bOver || ((Head.Contact >= 0.0 || Clock.bLights || (bLights && Desk.AtTheLights())) && !Head.bWinding) || Show.StrikeOn() || T >= EndT - 1e-9)
				{
					break;
				}
				const double Was = T;
				Go(T + (Head.Contact < 0.0 && Desk.MeetsAt() >= 0.0 ? AirDesk::TimeCut::HurryNear : AirDesk::TimeCut::HurryStep));
				Cut.Flew(T - Was, Scale);
			}
			Out.End += Dt;
			const AirFeed::Top& Head = Desk.Head();
			const bool bDark = Cut.Cover() > 0.0;
			const auto First = [&Out](double& At, bool bNow) { At = At < 0.0 && bNow ? Out.End : At; };
			Out.bRedSeen = Out.bRedSeen || (Out.Red < 0.0 && Head.Night.Of(false) != nullptr && !bDark);
			Out.bGreenSeen = Out.bGreenSeen || (Out.Green < 0.0 && Head.Night.Of(true) != nullptr && !bDark);
			First(Out.Home, Head.bWinding);
			First(Out.Red, Head.Night.Of(false) != nullptr);
			First(Out.Green, Head.Night.Of(true) != nullptr);
			First(Out.Met, Head.Contact >= 0.0);
			if (Out.Lifts < 0.0 && !bDark && !Cut.Running() && (Head.Contact >= 0.0 || Desk.AtTheLights()))
			{
				Out.Lifts = Out.End;
				Out.Tag = Tag;
			}
			Out.DarkLate += bDark && Out.Lifts >= 0.0 && Out.Home < 0.0 ? Dt : 0.0;
		}
		return Out;
	}

	/** The jump past the quiet flight in ends before the target's lights, where his choice is, not at the first fighter. */
	void Clocked(const AirFeed::Recording& R)
	{
		Watched Seen[3];
		std::vector<std::thread> Flights;
		for (int K = 0; K < 3; ++K)
		{
			Flights.emplace_back([&R, &Seen, K] { Seen[K] = Watch(R, K != 1, K != 2); });
		}
		for (std::thread& One : Flights)
		{
			One.join();
		}
		std::printf("Through the game's own clock at x1:\n");
		for (int K = 0; K < 2; ++K)
		{
			const Watched& W = Seen[K];
			const std::string With = K == 0 ? " (straight into the fight)" : " (the cut with its words)";
			std::printf("  the black lifts after %.0f real s; red flares %.0f s, green %.0f s, first fighter %.0f s, homeward %.0f s, over at %.0f s\n", W.Lifts, W.Red, W.Green, W.Met, W.Home, W.End);
			Check(W.Lifts >= 0.0 && W.Red - W.Lifts >= 15.0 && W.Red - W.Lifts <= 45.0, "the black is gone some 15 to 45 seconds before the first flares" + With, Said("%.0f real s before", W.Red - W.Lifts));
			Check(W.DarkLate <= 0.0, "and does not come back before the flight home" + With, Said("%.1f s of it", W.DarkLate));
			Check(W.Tag.rfind("THE TARGET AHEAD", 0) == 0, "the clock says why it slows" + With, W.Tag);
			Check(W.bRedSeen && W.bGreenSeen && W.Green > W.Red, "he sees both flares fall, the choice between them in his hand" + With, std::string());
		}
		Check(!Seen[2].bRedSeen && !Seen[2].bGreenSeen, "without it both flares fell unseen behind the black", std::string());
	}

	/** The bomb run's eye by night: the doors open for the flares the bombers go for, never on the circle while they wait for the
	 * green, so the one shot of the battle is of bombs that fall; and it goes on to the fires while the stream still bombs. */
	void Filmed(const AirFeed::Recording& R)
	{
		AirShow::Show Show(R.Seed != 0 ? R.Seed : 238);
		AirFeed::Apply(R.Board, Show);
		Show.SetSmooth(true);
		AsTheGame(Show);
		AirDesk::Desk Desk;
		Desk.Begin(R.Board, R.Views.front().Head.Me);
		AirDesk::Clock Clock;
		Clock.Speed = 1.0;
		Clock.SetRealPace(true);
		AirDesk::BombEye Eye;
		Eye.SetRide(true);
		Eye.SetCrowd(true);
		std::vector<Vec> Lit;
		size_t Taken = 0;
		double T = R.Views.front().Head.T;
		const double EndT = R.Views.back().Head.T, Scale = std::max(0.1, R.Board.Scale), Dt = 1.0 / 30.0;
		std::map<int, double> Open, Gone;      // by bomber, air seconds: her doors begin to open, her first bomb leaves her
		int OnTheCircle = 0;                   // (doors that opened while her formation circled or waited for the green)
		double Real = 0.0, ShotFrom = -1.0, ShotTill = -1.0, FirstFall = -1.0, FirstBurst = -1.0, LastBurst = -1.0, Fires = 0.0, HomeReal = 0.0;
		while (T < EndT - 1e-9 && Real < 3600.0)
		{
			Clock.bStrike = (Show.StrikeOn() && !Eye.Enough()) || Eye.Stays();
			Clock.bLights = Desk.AtTheLights();
			std::string Tag;
			// (the flight in is passed over, as he sees it: its cut is Clocked's)
			const bool bIn = Desk.Head().Contact < 0.0 && !Clock.bLights;
			const double Step = bIn ? 0.5 : Clock.Step(Dt, Desk.Head(), Scale, Tag) * Eye.Quicken(Clock.AirPace(), Dt);
			if (Step <= 0.0 && Desk.Head().bOver)
			{
				break;
			}
			T = std::min(EndT, T + Step);
			for (; Taken < R.Views.size() && R.Views[Taken].Head.T <= T + 1.0 + 1e-9; ++Taken)
			{
				const AirFeed::Frame& F = R.Views[Taken];
				Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
				Desk.Take(F);
			}
			Show.Advance(T);
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind == AirShow::FxKind::BombHit)
				{
					FirstBurst = FirstBurst < 0.0 ? Show.AirNow() : FirstBurst;
					LastBurst = Show.AirNow();
					if (Lit.size() < 16)
					{
						Lit.push_back(E.At);
					}
				}
			}
			Desk.Reach(Show.Shown());
			Real += bIn ? 0.0 : Dt;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (P.Bay > 0.0 && Open.emplace(P.Key, Show.AirNow()).second)
				{
					const auto G = Show.Groups().find(P.Group);
					OnTheCircle += G != Show.Groups().end() && G->second.Dark.bGreen && !G->second.Dark.bBeen ? 1 : 0;
				}
			}
			for (const AirShow::Thing& One : Show.Things())
			{
				if (One.Kind == AirShow::ThingKind::Bomb)
				{
					Gone.emplace(One.Key, Show.AirNow());
				}
			}
			Eye.Burning(Lit);
			Eye.Watch(Show, Desk.MySideIndex());
			Show.Effects.clear(); // (the bursts among them are the eye's to count)
			if (Eye.Now().What != AirDesk::BombEye::Part::None)
			{
				ShotFrom = ShotFrom < 0.0 ? Real : ShotFrom;
				ShotTill = Real;
				FirstFall = FirstFall < 0.0 && Eye.Now().What == AirDesk::BombEye::Part::Fall ? Real : FirstFall;
				Fires += Eye.Enough() ? Dt : 0.0;
			}
			else if (ShotTill >= 0.0 && !Desk.Head().bOver && Show.StrikeOn())
			{
				HomeReal += Dt; // (bombs still falling, the camera his again)
			}
		}
		std::vector<double> Waits;
		for (const auto& [Key, At] : Gone)
		{
			const auto Doors = Open.find(Key);
			if (Doors != Open.end())
			{
				Waits.push_back(At - Doors->second);
			}
		}
		std::sort(Waits.begin(), Waits.end());
		std::printf("The bomb run filmed, at x1:\n  %zu bombers open their doors, %zu drop; the shot %.0f to %.0f real s, her bombs away at %.0f; bursts for %.0f air s; %.0f s more of falling bombs after it\n",
			Open.size(), Gone.size(), ShotFrom, ShotTill, FirstFall, LastBurst - FirstBurst, HomeReal);
		Check(!Open.empty() && OnTheCircle == 0, "no bomb doors open on the circle for the green flares", Said("%.0f of %.0f", OnTheCircle, static_cast<double>(Open.size())));
		Check(Waits.size() > 20 && Waits.front() > 0.0 && Waits[Waits.size() / 2] < 40.0 && Waits.back() < 70.0, "the doors open a short run before the bombs", Waits.empty() ? std::string("none") : Said("half of them within %.0f air s, %.0f at the most", Waits[Waits.size() / 2], Waits.back()));
		Check(ShotFrom >= 0.0 && FirstFall >= ShotFrom && FirstFall - ShotFrom < 45.0, "the eye's one shot of the battle is of bombs that fall", Said("%.0f real s from the doors to the first bomb", FirstFall - ShotFrom));
		Check(LastBurst - FirstBurst > 2.0 * AirDesk::BombEye::BurstMostS && Eye.Enough(), "the stream bombs for longer than the eye watches the bursts", Said("%.0f air s", LastBurst - FirstBurst));
		Check(Fires > 10.0 && Fires < 40.0, "which goes on to the fires", Said("%.0f real s of them", Fires));
		Check(ShotTill - ShotFrom < 110.0, "and gives the camera back within two minutes", Said("%.0f real s in all", ShotTill - ShotFrom));
	}

	/** Holds the engine's side to what the parts above are given. */
	int Source(const std::string& Root)
	{
		const std::string Src = Root + "/Source/TheaterCommand/";
		std::string Night, Battle, Header, Screen, Rows, Card, Hud, Camera, Law, Own;
		if (!ReadText(Src + "Battle/AirBattleNight.cpp", Night) || !ReadText(Src + "Battle/AirBattle.cpp", Battle) || !ReadText(Src + "Battle/AirBattle.h", Header) || !ReadText(Src + "Battle/AirBattleScreen.cpp", Screen)
			|| !ReadText(Src + "Release2Ship.cpp", Rows) || !ReadText(Src + "Battle/LandLive.cpp", Card) || !ReadText(Src + "Battle/AirBattleHud.cpp", Hud) || !ReadText(Src + "Battle/AirBattleCamera.cpp", Camera)
			|| !ReadText(Root + "/../../data/battle/air-night.json", Law) || !ReadText(Root + "/Tools/air_show/air_night_test.cpp", Own))
		{
			std::printf("cannot read the sources under %s\n", Src.c_str());
			return 1;
		}
		std::printf("The scene's side:\n");
		const auto Has = [](const std::string& In, const std::string& What) { return In.find(What) != std::string::npos; };
		const auto Count = [](const std::string& In, const std::string& What)
		{
			int N = 0;
			for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + What.size()))
			{
				++N;
			}
			return N;
		};
		std::string RoomsSaid;
		for (size_t K = 0; K < 6; ++K)
		{
			RoomsSaid += (K > 0 ? ", " : "{ ") + std::to_string(Rooms[K]);
		}
		Check(Has(Night, RoomsSaid + " }"), "its meshes have the rooms this test counts by", RoomsSaid + " }");
		Check(Count(Battle, "NightRead(") == 2, "both ways a battle opens read whether it is a night", std::string());
		const auto InOrder = [&Battle](const char* A, const char* B) { const size_t X = Battle.find(A), Y = Battle.find(B); return X != std::string::npos && Y != std::string::npos && X < Y; };
		Check(InOrder("	NightStep();", "	NightBuild();") && InOrder("	NightBuild();", "	NightShow();"), "each frame: the lights stepped, laid, then sent", std::string());
		Check(Has(Battle, "NightBomb(Now, E.At.X, E.At.Y, !E.Text.empty());") && Has(Battle, "	NightEnd();"), "bombs are told of, and the stars taken down at the end", std::string());
		Check(Has(Night, "TheaterAirPlainNight") && Has(Night, "bNightLit"), "a switch keeps the old night", std::string());
		Check(Has(Header, "bool bNightLaying = false;"), "a frame knows whether its shapes are being laid", std::string());
		const size_t Row = Rows.find("flyNight");
		Check(Row != std::string::npos && Rows.substr(Row, 120).find("true") != std::string::npos, "the row flyNight stands on the ship's list, on by Brian's pick", std::string());
		Check(Has(Card, "\"flyNight\"") || Has(Card, "TEXT(\"flyNight\")"), "and on the Battle rules card", std::string());
		Check(Has(Screen, "TEXT(\"CORKSCREW\")") && Has(Screen, "TEXT(\"BOMB ON THE RED\")") && Has(Screen, "TEXT(\"WAIT FOR THE GREEN\")"), "the screen has its buttons", std::string());
		Check(InOrder("S.Clock.bLights = S.Desk.AtTheLights();", "double Clocked = S.Clock.Step(Real, S.Desk.Head(), S.Board.Scale, S.ClockTag);"), "the clock is told of the target's lights before its step", std::string());
		Check(Count(Hud, "Head.Contact < 0.0 && !S.Desk.AtTheLights() && !Head.bOver") == 1 && Count(Hud, "((Head.Contact >= 0.0 || S.Desk.AtTheLights()) && !Head.bWinding && !PassGoesOn())") == 1, "and the jump past the flight in stops at them", std::string());
		Check(Count(Hud, "if (!S.bStraightIn || (Head.Contact < 0.0 && !S.Desk.AtTheLights()) || ") == 1, "and N passes quiet stretches over from them on", std::string());
		const size_t Lead = Law.find("\"flares\": { \"lead\": ");
		const double LeadM = Lead == std::string::npos ? -1.0 : std::atof(Law.c_str() + Lead + 20);
		Check(LeadM > 0.0 && AirDesk::Desk::LightsM - LeadM >= 800.0 && AirDesk::Desk::LightsM - LeadM <= 1500.0, "which is a kilometre or so before the rules drop the first flares", Said("%.0f m, the rules %.0f", AirDesk::Desk::LightsM, LeadM));
		// (every setting the scene gives its show is one the flight "As he flies it" has; by night no bursts of black smoke,
		// and the wall of fire's own numbers are for a trial run alone)
		const std::set<std::string> NotHere = { "SetSmooth", "SetFlakField", "SetShipWallMost", "SetGunLays" };
		const std::string Mine = Own.substr(Own.find("void AsTheGame("), Own.find("void Fly(") - Own.find("void AsTheGame("));
		std::string Missing;
		int Settings = 0;
		for (const std::string* From : { &Battle, &Camera })
		{
			for (size_t At = From->find("Show.Set"); At != std::string::npos; At = From->find("Show.Set", At + 8))
			{
				const std::string Name = From->substr(At + 5, From->find('(', At) - At - 5);
				++Settings;
				if (NotHere.count(Name) == 0 && Mine.find("Show." + Name + "(") == std::string::npos)
				{
					Missing += (Missing.empty() ? "" : ", ") + Name;
				}
			}
		}
		Check(Settings > 20 && Missing.empty(), "the test's raid is flown with every setting the game gives", Missing.empty() ? Said("%.0f places", Settings) : Missing);
		return Failed == 0 ? 0 : 1;
	}
}

int main(int Count, char** Args)
{
	if (Count == 3 && std::strcmp(Args[1], "--source") == 0)
	{
		return Source(Args[2]);
	}
	AirFeed::Recording R;
	if (Count < 2 || !Load(Args[1], R))
	{
		std::printf("usage: air_night_test <night-bremen.json> | --source <TheaterCommand>\n");
		return 1;
	}
	// (six flights, none with anything of another's: flown side by side)
	Run Whole;
	Whole.bMeshes = true;
	Whole.bHash = true;
	Run Game = Whole;
	Game.bGame = true;
	Run Short = Whole;
	Short.bMeshes = false;
	Short.Till = 420.0;
	Run Jump = Whole;
	Jump.JumpAt = 330.0;
	Jump.JumpBy = 95.0;
	Run Under;
	Under.Cover = 0.9;
	Under.Quick = 340.0;
	Under.Till = 480.0;
	Under.bMeshes = true;
	Found First, Played, Once, Again, Hurried, Closed;
	std::vector<std::thread> Flights;
	for (const auto& [How, Out] : { std::make_pair(&Whole, &First), std::make_pair(&Game, &Played), std::make_pair(&Short, &Once), std::make_pair(&Short, &Again), std::make_pair(&Jump, &Hurried), std::make_pair(&Under, &Closed) })
	{
		Flights.emplace_back([&R, Flight = *How, Into = Out] { Fly(R, Flight, *Into); });
	}
	for (std::thread& One : Flights)
	{
		One.join();
	}
	Flying(R, First);
	Lights(First, false);
	std::printf("  the lights' step: %.2f ms on average, %.2f ms once\n", First.StepSum / std::max(1, First.Steps), First.StepMost);
	std::printf("As he flies it, with every setting of the game. ");
	Flying(R, Played);
	Lights(Played, false);
	std::printf("The same raid again, and its clock hurried:\n");
	Check(Once.Hash == Again.Hash, "one seed lights one night", std::string());
	Check(Hurried.OddLight == 0 && Hurried.CandlesMost > 40 && Hurried.ShaftsMost > 0 && Hurried.LampsMost <= AirNight::Scene::MostLamps, "a minute and a half passed over in one step does no harm", Said("%.0f candles after it", Hurried.CandlesMost));
	Lights(Closed, true);

	Alone(R);
	Orders(R);
	Clocked(R);
	Filmed(R);
	std::printf(Failed == 0 ? "all pass\n" : "%d FAILED\n", Failed);
	return Failed == 0 ? 0 : 1;
}
