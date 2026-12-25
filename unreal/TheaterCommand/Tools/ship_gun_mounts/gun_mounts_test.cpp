// The light guns on the ships' models that turn after the aircraft they fire at (Battle/ShipGunMounts, Battle/ShipGunPlaces,
// Battle/ShipFineCore's SetApart and Without; rows seagunsturn and flyShipGunsTurn; the owner, 25 December 2026: "how about the
// machine gun fire from the ships"), on the game's own code and the game's own ship models, no engine. Run by run.sh.
//
//   1. Every Ships/Mounts/<Name>.json reads, was measured on the near form the game has, and gives each gun the place and the number
//      of a light gun of hers; no point is two guns' own.
//   2. Her pieces set apart: her hull whole is what it was, triangle for triangle; with some of them left out, what is left and
//      what is out make up the whole.
//   3. A gun as built lies where it was built; turned to starboard it points to starboard, and lifted, up; its pieces and its
//      muzzle go the same way.
//   4. A gun that follows a plane swings no faster than its crew can, is on it soon and stays on it, never dips its barrels into
//      what stands about it for longer than it takes to lift them, and is home again after a while, exactly as built.
//   5. A whole attack, through the gunnery and the chooser as the game does it: every round leaves a gun that points where it
//      goes, or nearly; few wait for their barrels; two mounts do not pull one gun to and fro; and the gunnery fires what it
//      fired before.
//   6. Which guns may turn: the nearest, no more than so many, and none flickers at the edge.

#include "Battle/LandJson.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipGunMounts.h"
#include "Battle/ShipGunPlaces.h"
#include "Battle/ShipGuns.h"

#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace
{
	int Checks = 0, Failed = 0;
	constexpr double Pi = 3.14159265358979323846, Degrees = 180.0 / Pi;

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

	std::string Folder;                          // (Content/Models/Ships/Fine/)
	const std::string Mounts = "../Mounts/";     // (her measured guns, from there)

	std::string Text(const std::string& File)
	{
		std::ifstream In(Folder + File, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
	}

	bool NearOf(const std::string& Name, ShipFineCore::Mesh& Out)
	{
		const std::string Packed = Text(Name + ".near.shp");
		const uint8_t* Bytes = reinterpret_cast<const uint8_t*>(Packed.data());
		uint32_t Unpacked = 0;
		const size_t From = ShipFineCore::PackedHead(Bytes, Packed.size(), Unpacked);
		std::vector<uint8_t> Raw(Unpacked);
		uLongf Long = Unpacked;
		return From > 0 && uncompress(Raw.data(), &Long, Bytes + From, static_cast<uLong>(Packed.size() - From)) == Z_OK && ShipFineCore::Read(Raw.data(), Raw.size(), Out);
	}

	struct Model
	{
		std::string Name;
		double Long = 0.0, Beam = 0.0;
		std::vector<ShipGunPlaces::Place> Places;
		ShipGunMounts::File File;
	};

	std::vector<Model> Models()
	{
		std::vector<Model> Out;
		std::set<std::string> Names;
		for (const auto& Entry : std::filesystem::directory_iterator(Folder + Mounts))
		{
			if (Entry.path().extension() == ".json")
			{
				Names.insert(Entry.path().stem().string());
			}
		}
		for (const std::string& Name : Names)
		{
			Model& M = Out.emplace_back();
			M.Name = Name;
			LandJson::Json Told;
			std::string Error;
			if (!LandJson::Parse(Text(Name + ".json"), Told, Error))
			{
				continue;
			}
			M.Long = Told["length"].Num();
			M.Beam = Told["beam"].Num();
			for (const LandJson::Json& One : Told["sockets"].Items)
			{
				const LandJson::Json &Called = One["name"], &At = One["at"], &Way = One["facing"];
				if (Called.Text.rfind("aa.", 0) == 0 && At.Items.size() == 3)
				{
					ShipGunPlaces::Place& P = M.Places.emplace_back();
					P.Fore = At.Items[0].Num();
					P.Right = At.Items[1].Num();
					P.Up = At.Items[2].Num();
					P.WayFore = Way.At(0).Num();
					P.WayRight = Way.At(1).Num();
					P.N = std::atoi(Called.Text.c_str() + 3);
				}
			}
		}
		return Out;
	}

	double ShortOf(double Angle)
	{
		return std::remainder(Angle, 360.0);
	}

	/** (1.) */
	void Files(std::vector<Model>& All)
	{
		std::printf("the measured files:\n");
		int Unread = 0, OtherForm = 0, NoSocket = 0, TwoOwners = 0, Guns = 0, Round = 0, NoneOf = 0;
		double Furthest = 0.0, WayOff = 0.0, Aside = 0.0;
		std::string Worst;
		for (Model& M : All)
		{
			ShipFineCore::Mesh Near;
			if (!ShipGunMounts::Read(Text(Mounts + M.Name + ".json"), M.File) || !NearOf(M.Name, Near))
			{
				++Unread;
				std::printf("       %s does not read\n", M.Name.c_str());
				continue;
			}
			OtherForm += Near.Points == M.File.Near ? 0 : 1;
			NoneOf += M.File.Mounts.empty() ? 1 : 0;
			std::vector<int> Owner(Near.Points, 0);
			for (const ShipGunMounts::Mount& Of : M.File.Mounts)
			{
				++Guns;
				Round += Of.bRound ? 1 : 0;
				double F = 0.0, R = 0.0, U = 0.0, Best = 1.0e9;
				ShipGunMounts::Muzzle(ShipGunMounts::Lay(), Of, 0.0, F, R, U);
				for (const ShipGunPlaces::Place& P : M.Places)
				{
					if (P.N == Of.N)
					{
						// (of a mount with four barrels the socket may be the outer pair's: beside the middle, no nearer and no farther)
						const double Turn = Of.Bearing / Degrees, Beside = std::cos(Turn) * (P.Right - R) - std::sin(Turn) * (P.Fore - F);
						Best = std::hypot(std::cos(Turn) * (P.Fore - F) + std::sin(Turn) * (P.Right - R), P.Up - U);
						Aside = std::max(Aside, std::fabs(Beside));
						WayOff = std::max(WayOff, std::fabs(ShortOf(std::atan2(P.WayRight, P.WayFore) * Degrees - Of.Bearing)));
					}
				}
				NoSocket += Best > 1.0e8 ? 1 : 0;
				if (Best < 1.0e8 && Best > Furthest)
				{
					Furthest = Best;
					Worst = M.Name + " aa." + std::to_string(Of.N);
				}
				for (const ShipGunMounts::Runs* Runs : { &Of.Turns, &Of.Lifts })
				{
					for (const std::pair<uint32_t, uint32_t>& Run : *Runs)
					{
						for (uint32_t K = Run.first; K < Run.first + Run.second; ++K)
						{
							TwoOwners += ++Owner[K] > 1 ? 1 : 0;
						}
					}
				}
			}
		}
		Check(All.size() >= 40 && Unread == 0 && OtherForm == 0, "every ship's file reads, and was measured on the near form the game has", Fmt("%.0f ships, %.0f unread, %.0f of another form", static_cast<double>(All.size()), Unread, OtherForm));
		Check(Guns >= 480 && NoSocket == 0, "each of its guns is one of her light guns by its number", Fmt("%.0f guns (%.0f go all the way round), %.0f without a socket; %.0f ships with none", Guns, Round, NoSocket, NoneOf));
		Check(Furthest < 0.12 && Aside < 0.8, "and its muzzle is where the game has that gun's", Fmt("%.3f m at most, %.2f m beside, ", Furthest, Aside) + Worst);
		Check(WayOff < 3.0, "pointing the same way", Fmt("%.2f degrees at most", WayOff));
		Check(TwoOwners == 0, "no point of hers is two guns' own", Fmt("%.0f", TwoOwners));
	}

	using Three = std::array<uint32_t, 3>;

	std::vector<Three> Triangles(const ShipFineCore::Mesh& Of, const ShipFineCore::Range& Run)
	{
		std::vector<Three> Out;
		for (size_t K = Run.FirstIndex; K + 2 < static_cast<size_t>(Run.FirstIndex) + Run.Indices; K += 3)
		{
			Out.push_back({ Of.Index[K], Of.Index[K + 1], Of.Index[K + 2] });
		}
		return Out;
	}

	/** (2.) */
	void Apart(const std::vector<Model>& All)
	{
		std::printf("her guns' pieces set apart:\n");
		int Changed = 0, Empty = 0, Lost = 0, Strange = 0, Pieces = 0, MostRuns = 0;
		double Most = 0.0;
		for (const Model& M : All)
		{
			ShipFineCore::Mesh Near;
			if (!NearOf(M.Name, Near) || M.File.Mounts.empty())
			{
				continue;
			}
			std::vector<Three> Before = Triangles(Near, Near.Groups[0]);
			const std::vector<uint32_t> Index = Near.Index;
			std::vector<ShipGunMounts::Runs> Runs;
			for (const ShipGunMounts::Mount& Of : M.File.Mounts)
			{
				Runs.push_back(Of.Turns);
				Runs.push_back(Of.Lifts);
			}
			const std::vector<ShipFineCore::Range> Out = ShipFineCore::SetApart(Near, Runs);
			std::vector<Three> After = Triangles(Near, Near.Groups[0]);
			std::sort(Before.begin(), Before.end());
			std::vector<Three> Sorted = After;
			std::sort(Sorted.begin(), Sorted.end());
			const size_t Past = Near.Groups[0].FirstIndex + static_cast<size_t>(Near.Groups[0].Indices);
			Changed += Before == Sorted && std::equal(Index.begin() + static_cast<std::ptrdiff_t>(Past), Index.end(), Near.Index.begin() + static_cast<std::ptrdiff_t>(Past)) ? 0 : 1;
			size_t Taken = 0;
			for (size_t K = 0; K < Out.size(); ++K)
			{
				++Pieces;
				// (a mount's guns always have something to them; what only turns may be nothing, a gun on a bare post)
				Empty += K % 2 == 1 && Out[K].Indices == 0 ? 1 : 0;
				Taken += Out[K].Indices;
				for (const Three& One : Triangles(Near, Out[K]))
				{
					for (const uint32_t P : One)
					{
						const bool bHers = std::any_of(Runs[K].begin(), Runs[K].end(), [P](const std::pair<uint32_t, uint32_t>& Run) { return P >= Run.first && P < Run.first + Run.second; });
						Strange += bHers && P >= Out[K].LeastPoint && P <= Out[K].MostPoint ? 0 : 1;
					}
				}
			}
			Most = std::max(Most, static_cast<double>(Taken) / Near.Groups[0].Indices);
			// (every other gun out, then all of them, then a few by chance)
			for (int Way = 0; Way < 3; ++Way)
			{
				std::vector<int> Left;
				for (int K = 0; K < static_cast<int>(M.File.Mounts.size()); ++K)
				{
					if (Way == 1 || (Way == 0 && K % 2 == 0) || (Way == 2 && (K * 7919) % 5 < 2))
					{
						Left.push_back(2 * K + 1);
						Left.push_back(2 * K);
					}
				}
				std::vector<Three> Whole;
				const std::vector<ShipFineCore::Range> Rest = ShipFineCore::Without(Near.Groups[0], Out, Left);
				for (const ShipFineCore::Range& Run : Rest)
				{
					const std::vector<Three> Part = Triangles(Near, Run);
					Whole.insert(Whole.end(), Part.begin(), Part.end());
				}
				MostRuns = std::max(MostRuns, static_cast<int>(Rest.size()));
				for (const int K : Left)
				{
					const std::vector<Three> Part = Triangles(Near, Out[static_cast<size_t>(K)]);
					Whole.insert(Whole.end(), Part.begin(), Part.end());
				}
				std::sort(Whole.begin(), Whole.end());
				Lost += Whole == Before ? 0 : 1;
			}
			Lost += ShipFineCore::Without(Near.Groups[0], Out, {}).size() == 1 ? 0 : 1;
		}
		Check(Changed == 0 && Pieces > 900, "her hull whole is what it was, triangle for triangle, and nothing after it moved", Fmt("%.0f pieces, %.0f ships changed", Pieces, Changed));
		Check(Empty == 0 && Strange == 0, "each piece has triangles, all on its own gun's points", Fmt("%.0f empty, %.0f strange", Empty, Strange));
		Check(Lost == 0, "her hull without some of them, and those, make up the whole", Fmt("%.0f do not; %.0f runs at most; the guns are %.0f %% of a hull at most", Lost, MostRuns, 100.0 * Most));
	}

	/** A point of the drawn frame moved by a stance. */
	std::array<double, 3> Moved(const ShipGunMounts::Stance& By, const std::array<double, 3>& P)
	{
		const double Tx = 2.0 * (By.QY * P[2] - By.QZ * P[1]), Ty = 2.0 * (By.QZ * P[0] - By.QX * P[2]), Tz = 2.0 * (By.QX * P[1] - By.QY * P[0]);
		return { By.X + P[0] + By.QW * Tx + By.QY * Tz - By.QZ * Ty, By.Y + P[1] + By.QW * Ty + By.QZ * Tx - By.QX * Tz, By.Z + P[2] + By.QW * Tz + By.QX * Ty - By.QY * Tx };
	}

	/** (3.) */
	void Poses(const std::vector<Model>& All)
	{
		std::printf("how a gun lies as it turns:\n");
		double AsBuilt = 0.0, Apart = 0.0, AxisOff = 0.0, WrongWay = 0.0;
		for (const Model& M : All)
		{
			for (const ShipGunMounts::Mount& Of : M.File.Mounts)
			{
				double F = 0.0, R = 0.0, U = 0.0;
				ShipGunMounts::Muzzle(ShipGunMounts::Lay(), Of, 0.0, F, R, U);
				const std::array<double, 3> Built{ -F, -R, U };
				for (const bool bGuns : { false, true })
				{
					const std::array<double, 3> At = Moved(ShipGunMounts::Stands(ShipGunMounts::Lay(), Of, bGuns), Built);
					AsBuilt = std::max(AsBuilt, std::fabs(At[0] - Built[0]) + std::fabs(At[1] - Built[1]) + std::fabs(At[2] - Built[2]));
				}
				for (const std::pair<double, double>& To : { std::pair<double, double>(35.0, 0.0), { -140.0, 25.0 }, { 0.0, 40.0 }, { 88.0, -8.0 }, { 179.0, 60.0 } })
				{
					ShipGunMounts::Lay It;
					It.Turn = To.first;
					It.Raise = std::min(To.second, 85.0 - Of.Lift);
					ShipGunMounts::Muzzle(It, Of, 0.0, F, R, U);
					const std::array<double, 3> At = Moved(ShipGunMounts::Stands(It, Of, true), Built);
					Apart = std::max(Apart, std::fabs(At[0] + F) + std::fabs(At[1] + R) + std::fabs(At[2] - U));
					// (what it turns about stays where it is, and so do the trunnions' heights)
					const std::array<double, 3> Axis{ -Of.AxisFore, -Of.AxisRight, Of.Up }, Still = Moved(ShipGunMounts::Stands(It, Of, false), Axis);
					AxisOff = std::max(AxisOff, std::fabs(Still[0] - Axis[0]) + std::fabs(Still[1] - Axis[1]) + std::fabs(Still[2] - Axis[2]));
					double Fore = 0.0, Right = 0.0, Up = 0.0;
					ShipGunMounts::Way(It, Of, Fore, Right, Up);
					WrongWay = std::max({ WrongWay, std::fabs(ShortOf(std::atan2(Right, Fore) * Degrees - Of.Bearing - To.first)), std::fabs(std::asin(Up) * Degrees - Of.Lift - It.Raise) });
				}
			}
		}
		Check(AsBuilt < 1.0e-9, "as built, its pieces lie where they were built", Fmt("%.1e m", AsBuilt));
		Check(Apart < 1.0e-6, "turned and lifted, the drawn guns' muzzle is where the tracer leaves", Fmt("%.1e m", Apart));
		Check(AxisOff < 1.0e-9, "and it turns about its own middle", Fmt("%.1e m", AxisOff));
		Check(WrongWay < 1.0e-6, "a turn is to starboard, a lift is up", Fmt("%.1e degrees", WrongWay));
	}

	/** (4.) */
	void Following(const std::vector<Model>& All)
	{
		std::printf("a gun that follows a plane:\n");
		double Fastest = 0.0, FastestUp = 0.0, Dip = 0.0, Longest = 0.0, StillOff = 0.0, Jerk = 0.0;
		long Frames = 0, On = 0, Under = 0;
		int NotHome = 0, Guns = 0, Late = 0, Asked = 0;
		std::string Slowest;
		const double Dt = 1.0 / 60.0;
		for (const Model& M : All)
		{
			for (const ShipGunMounts::Mount& Of : M.File.Mounts)
			{
				++Guns;
				// (a plane that comes in from 1,500 m at 110 m/s, 80 m up, passes 60 m ahead of the gun and goes away; from the
				// beam, from ahead, from the quarter)
				for (int Pass = 0; Pass < 3; ++Pass)
				{
					ShipGunMounts::Lay It;
					const double From = (Pass == 0 ? 90.0 : Pass == 1 ? 10.0 : 215.0) / Degrees;
					double OnAt = -1.0, Last = 0.0, LastUp = 0.0, LastRate = 0.0;
					for (int K = 0; K < 60 * 62; ++K)
					{
						const double Now = K * Dt, Along = 1500.0 - 110.0 * Now;
						const double Fore = std::cos(From) * Along - std::sin(From) * 60.0, Right = std::sin(From) * Along + std::cos(From) * 60.0;
						const bool bSeen = Now < 25.0;
						if (bSeen)
						{
							ShipGunMounts::Follow(It, Of, Fore, Right, 80.0, Now);
						}
						ShipGunMounts::Move(It, Of, Dt, Now);
						const double Rate = ShortOf(It.Turn - Last) / Dt, RateUp = (It.Raise - LastUp) / Dt;
						Fastest = std::max(Fastest, std::fabs(Rate));
						FastestUp = std::max(FastestUp, std::fabs(RateUp));
						Jerk = std::max(Jerk, std::fabs(Rate - LastRate));
						Last = It.Turn;
						LastUp = It.Raise;
						LastRate = Rate;
						if (It.bAway)
						{
							const double Low = ShipGunMounts::LeastLift(Of, It.Turn) - (Of.Lift + It.Raise);
							// (one built under its own sill, laid along a rail, starts there)
							if (Low > 3.0 && std::fabs(It.Turn) > 1.0)
							{
								++Under;
								Dip = std::max(Dip, Low);
							}
						}
						if (bSeen && Along > -1000.0)
						{
							const double Off = ShipGunMounts::Off(It, Of);
							OnAt = OnAt < 0.0 && Off < ShipGunMounts::OnIt ? Now : OnAt;
							// (level with it and close by it goes past at 105 degrees a second: no crew stays on that)
							if (OnAt >= 0.0 && std::fabs(Along) > 200.0)
							{
								++Frames;
								On += Off < ShipGunMounts::OffIt ? 1 : 0;
								StillOff += Off;
							}
						}
					}
					// (at 200 m or more it stands 3 to 20 degrees up: a gun behind a mast or a funnel from there is not asked)
					const bool bCan = ShipGunMounts::Beyond(Of, From * Degrees, 4.0) <= 0.0;
					Late += bCan && (OnAt < 0.0 || OnAt > 9.0) ? 1 : 0;
					Asked += bCan ? 1 : 0;
					if (bCan && OnAt > Longest)
					{
						Longest = OnAt;
						Slowest = M.Name + " aa." + std::to_string(Of.N) + " " + Of.Kind;
					}
					NotHome += It.bAway || It.Turn != 0.0 || It.Raise != 0.0 ? 1 : 0;
				}
			}
		}
		Check(Fastest <= 85.5 && FastestUp <= 60.5, "no faster than a crew swings such a gun", Fmt("%.0f and %.0f degrees a second at most", Fastest, FastestUp));
		Check(Jerk < 9.0, "gathering way and slowing, with no jerk", Fmt("%.1f degrees a second from one picture to the next at most", Jerk));
		Check(Late == 0 && Asked > 1000, "it is on the plane within nine seconds from any way it was built", Fmt("%.1f s at most, ", Longest) + Slowest + Fmt("; %.0f asked", Asked));
		Check(static_cast<double>(On) > 0.96 * static_cast<double>(Frames) && StillOff / static_cast<double>(Frames) < 2.5, "and stays on it", Fmt("%.1f %% of the time, %.2f degrees off on average", 100.0 * static_cast<double>(On) / static_cast<double>(Frames), StillOff / static_cast<double>(Frames)));
		Check(static_cast<double>(Under) < 0.004 * static_cast<double>(Frames), "its barrels are over what stands about it", Fmt("%.2f %% of the time not yet, %.0f degrees at most", 100.0 * static_cast<double>(Under) / static_cast<double>(Frames), Dip));
		Check(NotHome == 0, "left alone it is home again, exactly as built", Fmt("%.0f of %.0f are not", NotHome, 3.0 * Guns));
	}

	const Model* Find(const std::vector<Model>& All, const std::string& Name)
	{
		const auto At = std::find_if(All.begin(), All.end(), [&Name](const Model& M) { return M.Name == Name; });
		return At == All.end() ? nullptr : &*At;
	}

	/** (5.) */
	void Attack(const std::vector<Model>& All)
	{
		std::printf("an attack, from the gunnery to the barrels:\n");
		struct Case
		{
			const char *Name, *Class, *Nation;
		};
		for (const Case& Of : { Case{ "Carrier", "cv", "USA" }, Case{ "Battleship", "bb", "USA" }, Case{ "Destroyer", "dd", "USA" }, Case{ "Akagi", "cv", "JAP" }, Case{ "Yamato", "bb", "JAP" }, Case{ "Cruiser_UK", "ca", "UK" } })
		{
			const Model* M = Find(All, Of.Name);
			if (!M || M->File.Mounts.empty())
			{
				Check(false, "the ship is there", Of.Name);
				continue;
			}
			ShipGuns::Hull Her;
			Her.Id = 7;
			Her.Face = 0.6;
			Her.Class = Of.Class;
			Her.Nation = Of.Nation;
			Her.Long = M->Long;
			Her.Beam = M->Beam;
			auto Planes = [](double T)
			{
				// (eight in turn, one every six seconds, from all round, low; and a pair that circles)
				std::vector<ShipGuns::Plane> Out;
				for (int K = 0; K < 10; ++K)
				{
					ShipGuns::Plane P;
					P.Key = 100 + K;
					P.Side = 0;
					if (K < 8)
					{
						const double From = K * 2.399, Along = 3800.0 - 95.0 * (T - 6.0 * K), Aside = 90.0 * (K % 2 ? 1.0 : -1.0);
						if (std::fabs(Along) > 3800.0)
						{
							continue;
						}
						P.P = ShipGuns::Vec(std::cos(From) * Along - std::sin(From) * Aside, std::sin(From) * Along + std::cos(From) * Aside, 60.0 + 0.1 * std::fabs(Along));
						P.V = ShipGuns::Vec(-95.0 * std::cos(From), -95.0 * std::sin(From), 0.0);
					}
					else
					{
						const double Round = T * 0.09 + K * Pi;
						P.P = ShipGuns::Vec(std::cos(Round) * 1100.0, std::sin(Round) * 1100.0, 420.0);
						P.V = ShipGuns::Vec(-std::sin(Round) * 99.0, std::cos(Round) * 99.0, 0.0);
					}
					Out.push_back(P);
				}
				return Out;
			};
			ShipGuns::Gunnery Plain(239), Told(239);
			Told.LaysOn = { 7 };
			ShipGunPlaces::Ship Guns(M->Places);
			std::vector<ShipGunMounts::Lay> Lays(M->File.Mounts.size());
			std::vector<size_t> MountOf(M->Places.size(), M->File.Mounts.size());
			for (size_t G = 0; G < M->Places.size(); ++G)
			{
				for (size_t K = 0; K < M->File.Mounts.size(); ++K)
				{
					if (M->File.Mounts[K].N == M->Places[G].N)
					{
						MountOf[G] = K;
						Guns.SetTurns(G, &M->File.Mounts[K]);
					}
				}
			}
			const double Dt = 1.0 / 60.0;
			long Streams = 0, Held = 0, Still = 0, Lain = 0, Other = 0, Both = 0, Along = 0;
			double Off = 0.0, Worst = 0.0;
			for (int F = 0; F < 60 * 80; ++F)
			{
				const double Now = F * Dt;
				const std::vector<ShipGuns::Plane> Up = Planes(Now);
				std::vector<ShipGuns::Shot> Without, With;
				Plain.Fire(Now, Dt, { Her }, Up, Without);
				Told.Fire(Now, Dt, { Her }, Up, With);
				size_t Same = 0;
				for (const ShipGuns::Shot& S : With)
				{
					if (S.Kind != ShipGuns::ShotKind::Lay)
					{
						Other += Same < Without.size() && Without[Same].Kind == S.Kind && Without[Same].Key == S.Key && Without[Same].At.X == S.At.X && Without[Same].Aim.X == S.Aim.X && Without[Same].Aim.Z == S.Aim.Z ? 0 : 1;
						++Same;
					}
					if (S.Kind != ShipGuns::ShotKind::Lay && S.Kind != ShipGuns::ShotKind::Stream)
					{
						continue;
					}
					// (her frame: fore along her heading as the gunnery has it, starboard to the right of it)
					const ShipGuns::Vec Ahead(std::cos(Her.Face), std::sin(Her.Face), 0.0);
					const ShipGuns::Vec Beside(-std::sin(Her.Face), std::cos(Her.Face), 0.0);
					auto Fore = [&Ahead](const ShipGuns::Vec& V) { return V.Dot(Ahead); };
					auto Right = [&Beside](const ShipGuns::Vec& V) { return V.Dot(Beside); };
					const ShipGuns::Vec Way = S.Aim - S.At;
					const bool bFires = S.Kind == ShipGuns::ShotKind::Stream;
					const int Stream = S.Key & 63;
					const int Gun = Guns.Of(Stream / 2, Fore(S.At), Right(S.At), Fore(Way), Right(Way), Now, Way.Z, bFires);
					Lain += bFires ? 0 : 1;
					const size_t K = Gun < 0 ? M->File.Mounts.size() : MountOf[static_cast<size_t>(Gun)];
					if (K == M->File.Mounts.size())
					{
						Still += bFires ? 1 : 0;
						continue;
					}
					const ShipGunMounts::Mount& Mount = M->File.Mounts[K];
					Streams += bFires ? 1 : 0;
					if (!ShipGunMounts::Claims(Lays[K], Stream / 2, bFires, Now))
					{
						Both += bFires ? 1 : 0; // (another mount's gun)
						continue;
					}
					ShipGunMounts::Follow(Lays[K], Mount, Fore(S.Aim) - Mount.Fore, Right(S.Aim) - Mount.Right, S.Aim.Z - Mount.Up, Now);
					const bool bOpen = ShipGunMounts::Fires(Lays[K], Mount);
					if (bFires)
					{
						Held += bOpen ? 0 : 1;
						if (bOpen)
						{
							// (how far the barrels are from where the rounds go, all told)
							double BF = 0.0, BR = 0.0, BU = 0.0, MF = 0.0, MR = 0.0, MU = 0.0;
							ShipGunMounts::Way(Lays[K], Mount, BF, BR, BU);
							ShipGunMounts::Muzzle(Lays[K], Mount, 0.0, MF, MR, MU);
							ShipGuns::Vec To(Fore(S.Aim) - MF, Right(S.Aim) - MR, S.Aim.Z - MU);
							ShipGunMounts::Goes(Lays[K], Mount, To.X, To.Y, To.Z);
							Along += ShipGunMounts::Off(Lays[K], Mount) > ShipGunMounts::OnIt ? 1 : 0;
							const double Angle = std::acos(std::clamp((BF * To.X + BR * To.Y + BU * To.Z) / std::sqrt(To.Dot(To)), -1.0, 1.0)) * Degrees;
							Off += Angle;
							Worst = std::max(Worst, Angle);
						}
					}
				}
				Other += Same == Without.size() ? 0 : 1;
				for (size_t K = 0; K < Lays.size(); ++K)
				{
					ShipGunMounts::Move(Lays[K], M->File.Mounts[K], Dt, Now);
				}
			}
			const double Shown = static_cast<double>(std::max(1L, Streams - Held - Both));
			std::printf("       %s: %ld stream frames on guns that turn, %ld on guns that do not, %ld wait for their barrels, %ld for another mount, %ld walk onto the plane; %ld told while not firing\n",
				Of.Name, Streams, Still, Held, Both, Along, Lain);
			Check(Other == 0 && Lain > 0, "the gunnery fires what it fired before", Fmt("%.0f shots differ", static_cast<double>(Other)));
			// (a plane every six seconds from another side is as hard as it gets: nearly all that waits is a gun on its way from
			// one to the next, up to half a circle round; a carrier's galleries, with the fewest guns to a side, wait the most)
			Check(Streams > 1000 && static_cast<double>(Held) < 0.25 * static_cast<double>(Streams), "few rounds wait for the barrels", Fmt("%.1f %% of the fire", 100.0 * static_cast<double>(Held) / static_cast<double>(std::max(1L, Streams))));
			Check(Off / Shown < 6.0, "the barrels point where the rounds go", Fmt("%.1f degrees off on average, %.0f at most", Off / Shown, Worst));
			Check(static_cast<double>(Both) < 0.2 * static_cast<double>(Streams), "most mounts have a gun of their own", Fmt("%.1f %% of the fire has none", 100.0 * static_cast<double>(Both) / static_cast<double>(std::max(1L, Streams))));
		}
	}

	/** (6.) */
	void Choosing()
	{
		std::printf("which guns may turn:\n");
		std::vector<bool> May(60, false);
		int Most = 0, Flickers = 0, TooFar = 0;
		std::vector<int> Changes(60, 0);
		for (int F = 0; F < 1200; ++F)
		{
			// (the eye goes along sixty guns, trembling)
			const double Eye = 0.05 * F + 2.0 * std::sin(F * 1.7);
			std::vector<ShipGunMounts::Near> Guns;
			for (int K = 0; K < 60; ++K)
			{
				ShipGunMounts::Near& One = Guns.emplace_back();
				One.Key = K;
				One.Away = std::hypot(Eye - K * 6.0, 25.0);
				One.bNow = May[static_cast<size_t>(K)];
			}
			ShipGunMounts::Choose(Guns, 20, 300.0);
			Most = std::max(Most, static_cast<int>(Guns.size()));
			std::vector<bool> Next(60, false);
			for (const ShipGunMounts::Near& One : Guns)
			{
				Next[static_cast<size_t>(One.Key)] = true;
				TooFar += One.Away > 360.0 ? 1 : 0;
			}
			for (size_t K = 0; K < 60; ++K)
			{
				Changes[K] += Next[K] != May[K] ? 1 : 0;
			}
			May = Next;
		}
		for (const int Many : Changes)
		{
			Flickers = std::max(Flickers, Many);
		}
		Check(Most == 20 && TooFar == 0, "no more than so many, and none far off", Fmt("%.0f", Most));
		Check(Flickers <= 2, "none comes and goes at the edge", Fmt("%.0f changes at most", Flickers));
		std::vector<ShipGunMounts::Near> None{ { 1, 400.0, false }, { 2, 340.0, true }, { 3, std::nan(""), true } };
		ShipGunMounts::Choose(None, 20, 300.0);
		Check(None.size() == 1 && None[0].Key == 2, "past its reach only one that turned already stays, for a while", Fmt("%.0f", static_cast<double>(None.size())));
	}

	/** Broken files. */
	void Broken(const std::vector<Model>& All)
	{
		std::printf("a file that is broken:\n");
		const std::string Good = Text(Mounts + All.front().Name + ".json");
		int Bad = 0, Read = 0;
		for (size_t Cut = 0; Cut < Good.size(); Cut += 37)
		{
			ShipGunMounts::File Out;
			Read += ShipGunMounts::Read(Good.substr(0, Cut), Out) ? 1 : 0;
			Bad += Out.Mounts.empty() ? 0 : 1;
		}
		ShipGunMounts::File Out;
		Read += ShipGunMounts::Read("{\"near\":100,\"mounts\":[{\"n\":1,\"kind\":\"aa\",\"at\":[0,0,0],\"axis\":[0,0],\"sill\":[],\"turns\":[],\"lifts\":[[90,20]]}]}", Out) ? 1 : 0;
		Check(Read == 0 && Bad == 0, "is not taken for one", Fmt("%.0f read, %.0f left something", Read, Bad));
	}
}

int main(int Count, char** Said)
{
	if (Count != 2)
	{
		std::fprintf(stderr, "gun_mounts_test <Content/Models/Ships/Fine/>\n");
		return 2;
	}
	Folder = Said[1];
	std::vector<Model> All = Models();
	if (All.empty())
	{
		std::fprintf(stderr, "no measured ships in %s\n", Folder.c_str());
		return 2;
	}
	Files(All);
	Apart(All);
	Poses(All);
	Following(All);
	Attack(All);
	Choosing();
	Broken(All);
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
