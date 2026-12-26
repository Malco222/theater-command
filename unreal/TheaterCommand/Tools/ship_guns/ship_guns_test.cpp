// The light guns of a ship seen from near (Battle/ShipGunPlaces.h, Effects/TheaterFxCore's DeckRound,
// Content/Effects/battle-fx-ship-guns.json; rows seaguns and flyShipGuns; the owner, 25 December 2026: "how about the machine gun
// fire from the ships"), on the game's own code and the game's own ship models, no engine. Run by run.sh.
//
//   1. On every ship model with light guns, while a plane goes round her: each mount that fires has a gun of hers, one that looks
//      toward the plane while there is such a gun; two share one only when no other near them is left; and none changes its gun
//      in the middle of a burst unless the plane has gone round behind it. A gun whose crew is gone is taken last.
//   2. An aircraft's guns are drawn as without the file, to the byte; so is a ship's where the filmed smoke is off.
//   3. The flash goes with the ship, and is out in two frames of a film; smoke, brass and rounds in the sea are few, and only as
//      near as the file says; and when the guns are still nothing is left.
//   4. How many of the kit's 3,000 pieces it lays, eight ships firing at once.

#define private public // (the test reads the kit's pieces)
#include "../fx_lamps/fx_lamps_recipe.h"
#undef private

#include "Battle/ShipGunPlaces.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Battle;
	using TheaterFx::Bit;
	using TheaterFx::Vec;

	int Checks = 0, Failed = 0;
	constexpr double Pi = 3.14159265358979323846;

	void Check(bool bOk, const char* What, const std::string& Got)
	{
		++Checks;
		Failed += bOk ? 0 : 1;
		std::printf("  %s %-100s %s\n", bOk ? "ok  " : "FAIL", What, Got.c_str());
	}

	std::string Fmt(const char* F, double A = 0.0, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Buf[256];
		std::snprintf(Buf, sizeof(Buf), F, A, B, C, D);
		return Buf;
	}

	std::string Content;

	bool Read(const std::string& File, LandJson::Json& Out)
	{
		std::ifstream In(Content + File);
		std::stringstream All;
		All << In.rdbuf();
		std::string Error;
		const bool bOk = LandJson::Parse(All.str(), Out, Error);
		if (!bOk)
		{
			std::printf("%s: %s\n", File.c_str(), Error.c_str());
		}
		return bOk;
	}

	/** A ship model's light guns, as AAirStage reads them. */
	struct Model
	{
		std::string Name;
		double Long = 0.0, Beam = 0.0;
		std::vector<ShipGunPlaces::Place> Guns;
	};

	std::vector<Model> Models()
	{
		std::vector<Model> Out;
		std::vector<std::string> Files;
		for (const auto& Entry : std::filesystem::directory_iterator(Content + "Models/Ships/Fine"))
		{
			if (Entry.path().extension() == ".json")
			{
				Files.push_back(Entry.path().filename().string());
			}
		}
		std::sort(Files.begin(), Files.end());
		for (const std::string& File : Files)
		{
			LandJson::Json Told;
			if (!Read("Models/Ships/Fine/" + File, Told) || !Told["sockets"].IsArray())
			{
				continue;
			}
			Model M;
			M.Name = File;
			M.Long = Told["length"].Num();
			M.Beam = Told["beam"].Num();
			for (const LandJson::Json& One : Told["sockets"].Items)
			{
				const LandJson::Json &Name = One["name"], &At = One["at"], &Way = One["facing"];
				if (Name.Text.rfind("aa.", 0) != 0 || At.Items.size() != 3)
				{
					continue;
				}
				ShipGunPlaces::Place P;
				P.Fore = At.Items[0].Num();
				P.Right = At.Items[1].Num();
				P.Up = At.Items[2].Num();
				if (Way.Items.size() == 3)
				{
					P.WayFore = Way.Items[0].Num();
					P.WayRight = Way.Items[1].Num();
				}
				P.N = std::atoi(Name.Text.c_str() + 3);
				M.Guns.push_back(P);
			}
			if (!M.Guns.empty())
			{
				Out.push_back(M);
			}
		}
		return Out;
	}

	/** When any mount but Mo last fired gun Gun. */
	double LastOf(const std::vector<int>& Had, const std::vector<double>& Last, int Mo, int Gun)
	{
		double At = -1.0e9;
		for (size_t K = 0; K < Had.size(); ++K)
		{
			At = static_cast<int>(K) != Mo && Had[K] == Gun ? std::max(At, Last[K]) : At;
		}
		return At;
	}

	/** (1.) */
	void Chooser()
	{
		std::printf("which gun fires:\n");
		const std::vector<Model> All = Models();
		size_t Guns = 0;
		for (const Model& M : All)
		{
			Guns += M.Guns.size();
		}
		Check(All.size() >= 40 && Guns >= 600, "the ships' models carry their light guns' places", Fmt("%.0f ships, %.0f guns", static_cast<double>(All.size()), static_cast<double>(Guns)));

		int Bursts = 0, Fired = 0, None = 0, Behind = 0, Shared = 0, Aside = 0, Changed = 0, BadNumber = 0;
		double Furthest = 0.0, Far = 0.0;
		std::string Worst;
		for (const Model& M : All)
		{
			ShipGunPlaces::Ship Ship(M.Guns);
			const int Mounts = std::min(24, std::max(2, static_cast<int>(M.Guns.size())));
			std::vector<int> Had(static_cast<size_t>(Mounts), -1);
			std::vector<double> Last(static_cast<size_t>(Mounts), -1.0e9);
			std::vector<bool> Firing(static_cast<size_t>(Mounts), false);
			// (a plane that goes round her in 40 seconds, twice; each mount's burst 2.9 s of every 4, its row's side only)
			for (int F = 0; F < 80 * 30; ++F)
			{
				const double Now = F / 30.0, Bears = 2.0 * Pi * Now / 40.0, AimFore = std::cos(Bears), AimRight = std::sin(Bears);
				for (int Mo = 0; Mo < Mounts; ++Mo)
				{
					const double Fore = M.Long * (-0.42 + 0.84 * (Mo + 0.5) / Mounts), Right = (Mo % 2 == 0 ? 0.42 : -0.42) * M.Beam;
					const bool bFires = AimRight * (Mo % 2 == 0 ? 1.0 : -1.0) > -0.3 && std::fmod(Now + 0.62 * Mo, 4.0) < 2.9;
					if (!bFires)
					{
						Firing[static_cast<size_t>(Mo)] = false;
						continue;
					}
					const int Gun = Ship.Of(Mo, Fore, Right, AimFore, AimRight, Now);
					++Fired;
					if (Gun < 0 || Gun >= static_cast<int>(M.Guns.size()))
					{
						++None;
						continue;
					}
					const ShipGunPlaces::Place& P = M.Guns[static_cast<size_t>(Gun)];
					BadNumber += P.N > 0 ? 0 : 1;
					const double Round = ShipGunPlaces::Ship::Round(P, AimFore, AimRight);
					double Least = 180.0;
					for (const ShipGunPlaces::Place& Other : M.Guns)
					{
						Least = std::min(Least, ShipGunPlaces::Ship::Round(Other, AimFore, AimRight));
					}
					Behind += Round > ShipGunPlaces::Ship::MostRound && Least <= ShipGunPlaces::Ship::MostRound ? 1 : 0;
					const bool bBurstGoesOn = Firing[static_cast<size_t>(Mo)];
					if (!bBurstGoesOn)
					{
						++Bursts;
						// (another mount's, while one that looks the plane's way is nobody's)
						bool bTaken = false, bFree = false;
						for (size_t K = 0; K < M.Guns.size(); ++K)
						{
							bool bHeld = false;
							for (int Other = 0; Other < Mounts; ++Other)
							{
								bHeld = bHeld || (Other != Mo && Had[static_cast<size_t>(Other)] == static_cast<int>(K) && Now - Last[static_cast<size_t>(Other)] <= ShipGunPlaces::Ship::HeldS + 0.05);
							}
							bTaken = bTaken || (bHeld && static_cast<int>(K) == Gun && Now - LastOf(Had, Last, Mo, Gun) < 0.02);
							bFree = bFree || (!bHeld && ShipGunPlaces::Ship::Round(M.Guns[K], AimFore, AimRight) <= ShipGunPlaces::Ship::NextRound);
						}
						Shared += bTaken && bFree ? 1 : 0;
						Aside += Round > ShipGunPlaces::Ship::NextRound && bFree ? 1 : 0;
						const double Off = std::hypot(P.Fore - Fore, P.Right - Right);
						Far += Off;
						if (Off > Furthest)
						{
							Furthest = Off;
							Worst = M.Name;
						}
					}
					else if (Gun != Had[static_cast<size_t>(Mo)] && ShipGunPlaces::Ship::Round(M.Guns[static_cast<size_t>(Had[static_cast<size_t>(Mo)])], AimFore, AimRight) <= ShipGunPlaces::Ship::MostRound)
					{
						++Changed;
					}
					Had[static_cast<size_t>(Mo)] = Gun;
					Last[static_cast<size_t>(Mo)] = Now;
					Firing[static_cast<size_t>(Mo)] = true;
				}
			}
			Ship.Served = [](int N) { return N == 1 ? 1 : 0; };
			ShipGunPlaces::Ship Fresh(M.Guns);
			Fresh.Served = Ship.Served;
			const ShipGunPlaces::Place* One = nullptr;
			for (const ShipGunPlaces::Place& P : M.Guns)
			{
				One = P.N == 1 ? &P : One;
			}
			if (One && std::hypot(One->WayFore, One->WayRight) > 0.1)
			{
				const int Gun = Fresh.Of(0, -One->Fore, -One->Right, One->WayFore, One->WayRight, 0.0);
				BadNumber += Gun >= 0 && M.Guns[static_cast<size_t>(Gun)].N == 1 ? 0 : 1;
			}
		}
		Check(None == 0 && BadNumber == 0, "every mount that fires has a gun of hers, by its number, and the one with a crew before all others", Fmt("%.0f bursts, %.0f without", Bursts, None + BadNumber));
		Check(Behind == 0, "none fires over its own crew's heads while another gun looks toward the plane", Fmt("%.0f of %.0f moments", Behind, Fired));
		Check(Changed == 0, "none changes its gun in the middle of a burst, but for a plane that has gone round behind it", Fmt("%.0f", Changed));
		Check(Shared == 0, "none takes a gun that another is firing while one that looks toward the plane is free", Fmt("%.0f of %.0f bursts", Shared, Bursts));
		Check(Aside == 0, "nor one that looks aside", Fmt("%.0f of %.0f bursts", Aside, Bursts));
		Check(Far / std::max(1, Bursts) < 45.0, "the gun is about where the battle has the mount", Fmt("%.1f m off as a rule, %.0f m at most", Far / std::max(1, Bursts), Furthest) + " (" + Worst + ")");

		// (rows seagunsout and flyShipGunsOut; the owner, 26 December 2026: "if a gun is hit it is then out of commission and cant
		// keep shooting": one after another of hers is hit while the plane goes round her)
		int Again = 0, Bad = 0, Spoke = 0, Late = 0, Same = 0, Asked = 0, Quiet = 0, Has = 0;
		for (const Model& M : All)
		{
			if (M.Guns.empty())
			{
				continue;
			}
			ShipGunPlaces::Ship Ship(M.Guns), As(M.Guns);
			const int Mounts = std::min(24, std::max(2, static_cast<int>(M.Guns.size())));
			std::vector<bool> Out(M.Guns.size(), false), Still(static_cast<size_t>(Mounts), false);
			size_t Next = 0;
			for (int F = 0; F < 80 * 30; ++F)
			{
				const double Now = F / 30.0, Bears = 2.0 * Pi * Now / 40.0, AimFore = std::cos(Bears), AimRight = std::sin(Bears);
				for (int Mo = 0; Mo < Mounts; ++Mo)
				{
					const double Fore = M.Long * (-0.42 + 0.84 * (Mo + 0.5) / Mounts), Right = (Mo % 2 == 0 ? 0.42 : -0.42) * M.Beam;
					if (!(AimRight * (Mo % 2 == 0 ? 1.0 : -1.0) > -0.3 && std::fmod(Now + 0.62 * Mo, 4.0) < 2.9))
					{
						continue;
					}
					const int Gun = Ship.Of(Mo, Fore, Right, AimFore, AimRight, Now);
					if (Next == 0)
					{
						++Asked;
						Same += Gun == As.Of(Mo, Fore, Right, AimFore, AimRight, Now) ? 1 : 0;
					}
					Again += Gun >= 0 && Out[static_cast<size_t>(Gun)] ? 1 : 0;
					Bad += Gun < 0 && Gun != ShipGunPlaces::Ship::Silent ? 1 : 0;
					Spoke += Still[static_cast<size_t>(Mo)] && Gun != ShipGunPlaces::Ship::Silent ? 1 : 0;
					// (the first of them hit in the middle of its burst, from the twentieth second on one more every half second)
					if (Now > 20.0 + 0.5 * static_cast<double>(Next) && Gun >= 0 && !Out[static_cast<size_t>(Gun)])
					{
						Ship.PutOut(static_cast<size_t>(Gun));
						Ship.PutOut(static_cast<size_t>(Gun));
						Out[static_cast<size_t>(Gun)] = true;
						Still[static_cast<size_t>(Mo)] = true;
						Late += Ship.Of(Mo, Fore, Right, AimFore, AimRight, Now) == ShipGunPlaces::Ship::Silent ? 0 : 1;
						++Next;
					}
				}
			}
			++Has;
			// (and with none left, no stream at all)
			for (size_t K = 0; K < M.Guns.size(); ++K)
			{
				Ship.PutOut(K);
			}
			bool bQuiet = true;
			for (int Mo = 0; Mo < Mounts + 3; ++Mo)
			{
				bQuiet = bQuiet && Ship.Of(Mo, 0.0, 5.0, 0.0, 1.0, 100.0) == ShipGunPlaces::Ship::Silent;
			}
			Quiet += bQuiet && Ship.AnyOut() ? 1 : 0;
		}
		Check(Same == Asked && Asked > 1000, "until one of hers is hit, as ever", Fmt("%.0f of %.0f", Same, Asked));
		Check(Again == 0 && Late == 0, "a gun that is hit fires no more, from that moment", Fmt("%.0f, %.0f", Again, Late));
		Check(Spoke == 0, "and its own stream takes no other gun", Fmt("%.0f", Spoke));
		Check(Bad == 0 && Quiet == Has, "a ship that has lost them all is silent", Fmt("%.0f of %.0f ships", Quiet, Has));

		ShipGunPlaces::Ship Empty;
		Check(Empty.Of(0, 0.0, 0.0, 1.0, 0.0, 0.0) == -1, "a ship without them has none", "");
		ShipGunPlaces::Ship Two(All.front().Guns);
		Check(Two.Of(-1, 0.0, 0.0, 1.0, 0.0, 0.0) == -1 && Two.Of(0, std::nan(""), 0.0, 1.0, 0.0, 0.0) == -1 && Two.Of(1 << 20, 0.0, 0.0, 1.0, 0.0, 0.0) == -1, "nonsense asked: none", "");
	}

	/** The kit with the recipes of a sea battle's guns. */
	struct Scene
	{
		FxLamps::JsonRecipe Recipe;
		Battle Kit;

		explicit Scene(bool bLaid, bool bFilm = true)
		{
			std::vector<std::string> Files = { "battle-fx.json", "battle-fx-sea-tracers.json", "battle-fx-sea-splashes.json" };
			if (bLaid)
			{
				Files.push_back("battle-fx-ship-guns.json");
			}
			for (const std::string& File : Files)
			{
				LandJson::Json Parsed;
				if (!Read("Effects/" + File, Parsed))
				{
					std::exit(2);
				}
				Recipe.Walk(Parsed, "");
			}
			Kit.Setup(&Recipe, [](void*, double, double) { return 0.0; }, nullptr, 23);
			Kit.SetSrgbBytes(true);
			Kit.SetWind(Vec(5.0, 3.0, 0.0));
			Kit.SetFilm(bFilm, bFilm);
			Kit.SetFilmWater(bFilm);
		}
	};

	Battle::View Eye(double Off)
	{
		Battle::View V;
		V.Eye = Vec(0.0, -Off, 12.0 + 0.06 * Off);
		V.Forward = Vec(0.0, 1.0, 0.0);
		V.Right = Vec(1.0, 0.0, 0.0);
		V.Up = Vec(0.0, 0.0, 1.0);
		V.HalfAcross = 0.6;
		V.HalfUp = 0.34;
		V.PixelsPerRadian = 1600.0;
		V.Sun = Vec(0.4, -0.5, 0.5).Unit();
		return V;
	}

	uint64_t SumOf(const Battle& Kit, int Pieces)
	{
		uint64_t Sum = 1469598103934665603ull;
		const auto Add = [&Sum](const void* What, size_t Bytes)
		{
			const unsigned char* B = static_cast<const unsigned char*>(What);
			for (size_t I = 0; I < Bytes; ++I)
			{
				Sum = (Sum ^ B[I]) * 1099511628211ull;
			}
		};
		const size_t Points = static_cast<size_t>(Pieces) * static_cast<size_t>(Kit.PerPuff());
		Add(Kit.Points().data(), Points * sizeof(Kit.Points()[0]));
		Add(Kit.Colours().data(), Points * 4 * sizeof(Kit.Colours()[0]));
		return Sum;
	}

	struct Told
	{
		uint64_t Sum = 0;
		int Most = 0, MostHeld = 0, Left = 0, Smokes = 0, Cases = 0, Loose = 0;
		double Hottest = 0.0; // the longest life of a piece of burning gas
		std::vector<double> Falls;
	};

	/** So many ships' light guns (24 streams each) for 8 seconds and 9 without, seen from Off metres: at a plane Up degrees up. */
	Told Fire(Scene& In, double Off, double Up, double Way, int Ships, const char* Kind = nullptr, int Frames = 60)
	{
		Told Out;
		std::set<std::pair<double, double>> Fell;
		const double Lift = Up * Pi / 180.0;
		for (int F = 0; F < 17 * Frames; ++F)
		{
			const double Now = 1.0 + static_cast<double>(F) / Frames;
			for (int S = 0; S < Ships; ++S)
			{
				for (int G = 0; G < 24; ++G)
				{
					if (Now > 9.0 || std::fmod(Now + 0.62 * G, 4.0) > 2.9)
					{
						In.Kit.AirGunStop(1000 + S * 64 + G);
						continue;
					}
					const Vec Muzzle(-80.0 + 7.0 * G + Way * (Now - 1.0) + 240.0 * S, 120.0 * S, 12.0);
					const Vec Aim = Muzzle + Vec(0.2, std::cos(Lift), std::sin(Lift)) * 900.0;
					const bool b40 = G % 3 == 0;
					In.Kit.AirGun(Now, 1000 + S * 64 + G, Muzzle, Aim, Vec(Way, 0.0, 0.0), Kind ? Kind : b40 ? "aa40" : "aa25", b40 ? 240.0 : 450.0, b40 ? 881.0 : 830.0, "us");
				}
			}
			const int Pieces = In.Kit.Draw(Now, Eye(Off));
			Out.Sum = Out.Sum * 31 + SumOf(In.Kit, Pieces);
			Out.Most = std::max(Out.Most, Pieces);
			Out.MostHeld = std::max(Out.MostHeld, static_cast<int>(In.Kit.Bits.size()));
			Out.Left = Pieces;
			for (const Bit& B : In.Kit.Bits)
			{
				if (B.Film == 2 && B.FilmHot > 0.0 && !B.bAfloat)
				{
					Out.Hottest = std::max(Out.Hottest, B.Life);
					Out.Loose += std::fabs(B.Vel.X - Way) > 0.35 * std::fabs(B.Vel.Y) + 2.5 ? 1 : 0;
				}
				Out.Smokes += B.Film == 2 && B.FilmHot <= 0.0 && B.bCarried && !B.bAfloat ? 1 : 0;
				Out.Cases += B.Form == Bit::Shape::Plate ? 1 : 0;
				if (B.Film == 5)
				{
					Fell.insert({ B.Born, 0.0 });
				}
			}
		}
		for (const auto& One : Fell)
		{
			Out.Falls.push_back(One.first);
		}
		return Out;
	}
}

int main(int Count, char** Args)
{
	Content = (Count > 1 ? std::string(Args[1]) : std::string("Content")) + "/";
	Chooser();

	std::printf("what is drawn:\n");
	{
		Scene With(true), Without(false);
		const Told A = Fire(With, 120.0, 20.0, 90.0, 1, "hmg", 30), B = Fire(Without, 120.0, 20.0, 90.0, 1, "hmg", 30);
		Check(A.Sum == B.Sum && A.Most > 0, "an aircraft's guns: as without the file, to the byte", Fmt("%.0f pieces at most", A.Most));
		Scene Dry(true, false), DryWithout(false, false);
		const Told C = Fire(Dry, 120.0, 20.0, 13.0, 1, nullptr, 30), D = Fire(DryWithout, 120.0, 20.0, 13.0, 1, nullptr, 30);
		Check(C.Sum == D.Sum && C.Most > 0, "a ship's where the filmed smoke is off: as without the file, to the byte", Fmt("%.0f pieces at most", C.Most));
	}
	{
		Scene Near(true), Was(false);
		const Told A = Fire(Near, 55.0, 20.0, 13.0, 1), B = Fire(Was, 55.0, 20.0, 13.0, 1);
		Check(A.Sum != B.Sum, "a ship's: as the file has it", "");
		Check(A.Hottest > 0.0 && A.Hottest <= 2.5 / 24.0, "the burning gas is out within two frames and a half of a film", Fmt("%.3f s", A.Hottest));
		Check(A.Loose == 0, "and goes with the ship", Fmt("%.0f left behind", A.Loose));
		Check(A.Smokes > 0 && A.Cases > 0, "smoke hangs and brass falls and lies, seen from 55 m", Fmt("%.0f and %.0f pieces a frame", A.Smokes / 1020.0, A.Cases / 1020.0));
		Check(A.Left == 0, "nothing is left nine seconds after the last round", Fmt("%.0f", A.Left));
		Check(A.Most <= 700, "one ship from 55 m", Fmt("%.0f pieces at most (as it was: %.0f)", A.Most, B.Most));
	}
	{
		Scene Mid(true), Far(true), Was(false);
		const Told A = Fire(Mid, 150.0, 20.0, 13.0, 1), B = Fire(Far, 600.0, 20.0, 13.0, 8, nullptr, 30), C = Fire(Was, 600.0, 20.0, 13.0, 8, nullptr, 30);
		Check(A.Cases == 0, "no brass seen from 150 m", Fmt("%.0f", A.Cases));
		Check(B.Smokes == 0, "no gun smoke seen from 600 m", Fmt("%.0f", B.Smokes));
		Check(B.Most <= C.Most * 1.35 + 40.0 && B.MostHeld < 2600, "eight ships from 600 m, hardly more than it was", Fmt("%.0f pieces at most (as it was: %.0f), %.0f held", B.Most, C.Most, B.MostHeld));
	}
	{
		Scene Low(true);
		const Told A = Fire(Low, 200.0, 0.4, 13.0, 1);
		int Most = 0;
		for (size_t K = 0; K < A.Falls.size(); ++K)
		{
			int In = 0;
			for (size_t J = K; J < A.Falls.size() && A.Falls[J] < A.Falls[K] + 1.0; ++J)
			{
				++In;
			}
			Most = std::max(Most, In);
		}
		Check(!A.Falls.empty() && A.Falls.size() <= 54 && Most <= 14, "rounds laid low come down in the sea, a few of them seen", Fmt("%.0f in 8 s, %.0f in the busiest second", static_cast<double>(A.Falls.size()), Most));
		Scene High(true);
		Check(Fire(High, 200.0, 20.0, 13.0, 1, nullptr, 30).Falls.empty(), "none of those fired at a plane high up", "");
	}
	std::printf("ship_guns_test: %d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
