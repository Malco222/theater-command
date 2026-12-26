// Where each ship's crew stands (the row "deckcrew"; Battle/ShipCrewCore.h, Battle/DECK-CREW.md). The ship modeller stood
// some sixty to three hundred still figures on every finer ship, each at his work: at a light gun's sights, with a clip in
// his arms behind her breech, on the bridge wing with his glasses. This reads them out of her near form, man by man, into
// Content/Models/Ships/Crew/<Name>.json, so that living men can take their places and the figures be left out.
//
// A figure is a run of points painted in a set order (tools/battle-models/shipfit.py's man, and the older one of the big
// ships): his trunk, his vest, his head and his hat between his limbs. From the middles of those runs come where he stands,
// the way he faces, what he does with his hands and what he holds. With them go her guard rails: the top wire's places, from
// forward aft, for the men who crowd to it when she is lost, and which of her light guns each gunner is at. The places the
// game lays along those rails, and the cells of her deck near them where men wait, are held to her steel here (steel.h),
// since the game knows her decks only by half metres: a man with a wall through his legs stands a little aside, or nowhere.
//
// Usage: stations FOLDER-OF-Fine FOLDER-OF-Crew [NAME ...]     (no names: every ship in the folder)
#include "Battle/LandJson.h"
#include "Battle/ShipDecks.h"
#include "Battle/ShipCrewCore.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipGunMounts.h"
#include "ducks.h"
#include "steel.h"

#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	struct V3
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};
	double Apart(const V3& A, const V3& B) { return std::sqrt((A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y) + (A.Z - B.Z) * (A.Z - B.Z)); }

	struct Run
	{
		std::string Paint;
		size_t First = 0, Many = 0;
		V3 Mid;
		double Low = 0.0, Top = 0.0;
	};

	std::vector<uint8_t> Whole(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::vector<uint8_t>((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}

	bool Mesh(const std::string& Path, ShipFineCore::Mesh& Out)
	{
		const std::vector<uint8_t> Packed = Whole(Path);
		uint32_t Long = 0;
		const size_t Head = Packed.empty() ? 0 : ShipFineCore::PackedHead(Packed.data(), Packed.size(), Long);
		if (Head == 0) return false;
		std::vector<uint8_t> Raw(Long);
		uLongf Got = Long;
		return uncompress(Raw.data(), &Got, Packed.data() + Head, Packed.size() - Head) == Z_OK && ShipFineCore::Read(Raw.data(), Raw.size(), Out);
	}

	/** What he does, by where his seat and his hands are (his own axes over the soles of his feet, metres). */
	const char* Does(double Seat, double FeetAhead, const V3& Left, const V3& Right)
	{
		const double Ahead = 0.5 * (Left.X + Right.X), Wide = 0.5 * std::fabs(Left.Y - Right.Y), Up = 0.5 * (Left.Z + Right.Z);
		if (Seat < 0.70) return FeetAhead > 0.25 ? "sit" : "kneel";
		if (Up > 1.75) return "reach";
		if (Up > 1.48) return "look";
		if (Ahead < 0.0) return "ease";
		if (Seat < 0.93 && Up < 1.12 && Ahead > 0.45) return "haul";
		if (Ahead > 0.44 && Up > 1.12) return "gun";
		if (Up > 1.27 && Wide > 0.20) return "point";
		if (Ahead > 0.36 && Wide > 0.20) return "rail";
		if (Ahead > 0.22) return "load";
		return "stand";
	}

	/** A light gun of hers: her socket "aa.N", which sits at the muzzle, and the way it looks, level, a unit long. */
	struct LightGun
	{
		int N = 0;
		V3 Muzzle, Way;
	};
	std::vector<LightGun> LightGuns(const LandJson::Json& Head)
	{
		std::vector<LightGun> Out;
		for (const LandJson::Json& S : Head["sockets"].Items)
		{
			const std::string Name = S["name"].Str();
			const std::vector<LandJson::Json>& At = S["at"].Items;
			const std::vector<LandJson::Json>& Way = S["facing"].Items;
			if (Name.compare(0, 3, "aa.") != 0 || At.size() != 3 || Way.size() != 3) continue;
			const double Level = std::hypot(Way[0].Num(), Way[1].Num());
			if (Level < 1e-6) continue;
			Out.push_back({ std::atoi(Name.c_str() + 3), { At[0].Num(), At[1].Num(), At[2].Num() }, { Way[0].Num() / Level, Way[1].Num() / Level, 0.0 } });
		}
		return Out;
	}
	/** The light gun whose crew he is of: he stands by its breech, half a metre to five behind the muzzle and under it, and
	 * looks more or less where it does. Of two, the one whose crew's middle he is nearest to. 0: none. */
	int GunOf(const std::vector<LightGun>& Guns, const V3& Sole, const V3& Ahead)
	{
		int Best = 0;
		double Least = 1e9;
		for (const LightGun& G : Guns)
		{
			const double X = Sole.X - G.Muzzle.X, Y = Sole.Y - G.Muzzle.Y, Under = G.Muzzle.Z - Sole.Z;
			const double Behind = -(X * G.Way.X + Y * G.Way.Y), Beside = X * G.Way.Y - Y * G.Way.X;
			if (Behind < 0.4 || Behind > 5.2 || std::fabs(Beside) > 2.2 || Under < 0.4 || Under > 4.0 || Ahead.X * G.Way.X + Ahead.Y * G.Way.Y < 0.26) continue;
			const double Off = std::hypot(Behind - 3.0, Beside);
			if (Off < Least)
			{
				Least = Off;
				Best = G.N;
			}
		}
		return Best;
	}

	/** A man as her modeller stood him. */
	struct Figure
	{
		V3 Sole, Ahead;
		double Seat = 1.0;         // his hips over his soles
		std::string Does, Wears, Holds, Goes;
		bool bVest = false;
		int Group = 0, Gun = 0;
		size_t First = 0, Many = 0; // his points
	};
	bool Has(const ShipGunMounts::Runs& Runs, size_t Point)
	{
		return std::any_of(Runs.begin(), Runs.end(), [Point](const std::pair<uint32_t, uint32_t>& R) { return Point >= R.first && Point < static_cast<size_t>(R.first) + R.second; });
	}
	/** A man whose head her modeller stood through a deck over him (the galleries of a carrier): to the nearest place clear of
	 * it, round the gun he serves, or, where he has none, straight out toward her side. One at a gun that does not turn stays,
	 * hidden behind her as he is, rather than stand before her muzzle; so does a lookout in his hatch. */
	void FromUnder(std::vector<Figure>& Men, size_t Which, const ShipGunMounts::File& Mounts, const ShipCrewSteel::Steel& Hers)
	{
		Figure& Him = Men[Which];
		const ShipCrew::Place Now { Him.Sole.X, Him.Sole.Y, Him.Sole.Z };
		const auto Mount = std::find_if(Mounts.Mounts.begin(), Mounts.Mounts.end(), [&Him](const ShipGunMounts::Mount& M) { return M.N == Him.Gun; });
		const bool bRound = Him.Gun > 0 && Mount != Mounts.Mounts.end(), bOn = bRound && Hers.On(Now, Him.Gun);
		if (Him.Seat < 0.70 || (!bRound && (Him.Gun > 0 || Him.Does == "look")) || !Hers.Low(Now, Him.Gun)) return;
		for (int K = 1; K <= (bRound ? 48 : 16); ++K)
		{
			// (ten degrees at a time to either side, not before the muzzles, and at each a little nearer or farther)
			const double Turn = bRound ? (K / 2 % 2 == 0 ? 1.0 : -1.0) * 10.0 * (K / 4 + 1) / 57.29577951308232 : 0.0;
			const double By = bRound ? (K % 2 == 0 ? 1.0 : 0.85) : 0.0, C = std::cos(Turn), S = std::sin(Turn);
			ShipCrew::Place To { Now.X, Now.Y + (Now.Y > 0.0 ? 0.15 : -0.15) * K, Now.Z };
			if (bRound)
			{
				const double X = Now.X - Mount->AxisFore, Y = Now.Y - Mount->AxisRight;
				To = { Mount->AxisFore + By * (X * C - Y * S), Mount->AxisRight + By * (X * S + Y * C), Now.Z };
				if (std::cos(std::atan2(To.Y - Mount->AxisRight, To.X - Mount->AxisFore) - Mount->Bearing / 57.29577951308232) > 0.3) continue;
			}
			double Z = 0.0;
			if (!Hers.Room(To, 1, false, Z, bOn ? 0 : Him.Gun)) continue;
			if (std::any_of(Men.begin(), Men.end(), [&](const Figure& O) { return &O != &Him && std::hypot(O.Sole.X - To.X, O.Sole.Y - To.Y) < 0.55 && std::fabs(O.Sole.Z - To.Z) < 1.5; })) continue;
			Him.Sole = { To.X, To.Y, Z };
			Him.Ahead = { Him.Ahead.X * C - Him.Ahead.Y * S, Him.Ahead.X * S + Him.Ahead.Y * C, 0.0 };
			return;
		}
	}

	/** How he goes with his gun as she turns (Figure::Goes, and her file's word): "with" where he is on her; else by the way
	 * she has turned from how she was built, every ten degrees to starboard, how many times 15 cm nearer to her he has to step
	 * there to have room, x where he cannot come. Nothing where he does not serve a gun that turns. */
	std::string GoesWith(const Figure& Him, const ShipGunMounts::File& Mounts, const ShipCrewSteel::Steel& Hers)
	{
		const auto Mount = std::find_if(Mounts.Mounts.begin(), Mounts.Mounts.end(), [&Him](const ShipGunMounts::Mount& M) { return M.N == Him.Gun; });
		if (Him.Gun <= 0 || Mount == Mounts.Mounts.end()) return "";
		const double X = Him.Sole.X - Mount->AxisFore, Y = Him.Sole.Y - Mount->AxisRight, Off = std::hypot(X, Y);
		const bool bHers = Has(Mount->Turns, Him.First);
		if (!bHers && Off > 2.6) return "";
		if (Him.Seat < 0.70 || Hers.On({ Him.Sole.X, Him.Sole.Y, Him.Sole.Z }, Mount->N)) return "with";
		auto Clear = [&](double Round, double Step)
		{
			const double A = Round / 57.29577951308232, C = std::cos(A), S = std::sin(A);
			// (the man at her shoulder rests comes in 18 cm under her as she points up: Crew::Stood)
			for (const double In : { 0.0, Him.Does == "gun" ? 0.18 : 0.0 })
			{
				const double By = std::min(1.0, std::max(Off - 0.15 * Step - In, std::min(0.62, Off - 0.15 * Step)) / Off);
				const ShipCrew::Place To { Mount->AxisFore + By * (X * C - Y * S), Mount->AxisRight + By * (X * S + Y * C), Him.Sole.Z };
				double Z = 0.0;
				if (!Hers.Room(To, 1, false, Z, Mount->N) || std::fabs(Z - To.Z) > 0.15 || Hers.Touches(To, 0.16, Mount->N)) return false;
			}
			return true;
		};
		// (room there, and a hand's breadth to either side)
		auto Has = [&](int At, int Step) { return (Step == 0 || Off - 0.15 * Step >= 0.62) && Clear(At * 10.0, Step) && Clear(At * 10.0 + 3.4, Step) && Clear(At * 10.0 - 3.4, Step); };
		std::string Out(36, 'x');
		Out[0] = '0';
		for (const int Way : { 1, -1 })
		{
			for (int K = 1; K < 36; ++K)
			{
				const int At = Way > 0 ? K : 36 - K;
				if (Out[static_cast<size_t>(At)] != 'x') break;
				int Step = 0;
				while (Step <= 4 && !Has(At, Step)) ++Step;
				if (Step > 4) break;
				Out[static_cast<size_t>(At)] = static_cast<char>('0' + Step);
			}
		}
		// (and no more than a hand nearer from one place to the next, where he can come in earlier)
		for (int Pass = 0; Pass < 4; ++Pass)
		{
			for (int At = 1; At < 36; ++At)
			{
				char& Here = Out[static_cast<size_t>(At)];
				const char Beside = std::max(Out[static_cast<size_t>(At - 1)] == 'x' ? '0' : Out[static_cast<size_t>(At - 1)], Out[static_cast<size_t>((At + 1) % 36)] == 'x' ? '0' : Out[static_cast<size_t>((At + 1) % 36)]);
				if (Here != 'x' && Beside > Here + 1 && Has(At, Beside - '1')) Here = static_cast<char>(Beside - 1);
			}
		}
		// (between two of them he is as much nearer as he is on his way from the one to the other)
		for (int At = 0; At < 36; ++At)
		{
			char &A = Out[static_cast<size_t>(At)], &B = Out[static_cast<size_t>((At + 1) % 36)];
			auto Between = [&](int Sa, int Sb)
			{
				for (double On = 0.125; On < 1.0; On += 0.125)
				{
					if (!Clear((At + On) * 10.0, Sa + On * (Sb - Sa))) return false;
				}
				return true;
			};
			if (A == 'x' || B == 'x' || Between(A - '0', B - '0')) continue;
			for (const int More : { 1, 2, 3 })
			{
				const int Sa = A - '0' + (At > 0 ? More & 1 : 0), Sb = B - '0' + (At < 35 ? More >> 1 : 0);
				if (std::max(Sa, Sb) > 5 || !Between(Sa, Sb) || !Has(At, Sa) || !Has((At + 1) % 36, Sb)) continue;
				A = static_cast<char>('0' + Sa);
				B = static_cast<char>('0' + Sb);
				break;
			}
		}
		return Out;
	}

	/** Her file's words on the places at her rails and the deck behind them: where no man has room, by her near form's steel.
	 * P: by her file without them. */
	std::string Aside(ShipCrew::Plan P, const ShipCrewSteel::Steel& Hers)
	{
		char Line[120];
		std::string Out = "\"aside\": {";
		for (const int S : { 0, 1 })
		{
			const int Side = S == 1 ? 1 : -1;
			std::vector<ShipCrew::RailPlace>& Rail = P.Rails[S];
			std::string Words;
			std::vector<ShipCrew::Place> Kept;
			int Shut = -1; // the column nobody has room at the head of: nor behind it
			for (const ShipCrew::RailPlace& R : Rail)
			{
				auto Good = [&](const ShipCrew::Place& At, double& Z)
				{
					return Hers.Room(At, Side, !R.bWire && R.Row == 0, Z) && std::none_of(Kept.begin(), Kept.end(), [&At](const ShipCrew::Place& K) { return std::hypot(K.X - At.X, K.Y - At.Y) < 0.42 && std::fabs(K.Z - At.Z) < 1.0; });
				};
				ShipCrew::Place Best = R.At;
				double Z = R.At.Z;
				bool bGood = R.Column != Shut && Good(R.At, Z) && std::fabs(Z - R.At.Z) < 0.08, bMoved = false;
				for (const double In : { 0.0, 0.15, 0.30 })
				{
					for (const double Along : { 0.0, 0.2, -0.2, 0.4, -0.4 })
					{
						if (bGood || R.Column == Shut) continue;
						// (to the centimetre, as the file has it)
						const ShipCrew::Place To { std::round((R.At.X + Along) * 100.0) / 100.0, std::round((R.At.Y - Side * In) * 100.0) / 100.0, R.At.Z };
						if (!Good(To, Z)) continue;
						const ShipCrew::Place On { To.X, To.Y, std::round(Z * 100.0) / 100.0 };
						if (!Good(On, Z) || std::fabs(Z - On.Z) > 0.08 || (R.Row == 0 && !P.Deck.Falls(On, Side))) continue;
						// (on his own deck by its cells too, or he finds no way there; without a guard rail, with deck beside him)
						auto Level = [&](double Y)
						{
							const int Cell = P.Deck.At(On.X, Y);
							return P.Deck.Stands(Cell) && std::fabs(static_cast<double>(P.Deck.Up[static_cast<size_t>(Cell)]) - On.Z) < 0.5;
						};
						if (!Level(On.Y) || (!R.bWire && !Level(On.Y - 0.5) && !Level(On.Y + 0.5))) continue;
						Best = On;
						bGood = bMoved = true;
					}
				}
				if (bGood) Kept.push_back(Best);
				else Shut = R.Column;
				if (bGood && !bMoved) continue;
				if (bGood) std::snprintf(Line, sizeof(Line), "%s[%.2f, %.2f, %.2f, %.2f, %.2f]", Words.empty() ? "" : ", ", R.At.X, R.At.Y, Best.X, Best.Y, Best.Z);
				else std::snprintf(Line, sizeof(Line), "%s[%.2f, %.2f]", Words.empty() ? "" : ", ", R.At.X, R.At.Y);
				Words += Line;
			}
			Out += (S == 1 ? "\n\"starboard\": [" : "\"port\": [") + Words + (S == 1 ? "]},\n" : "],");
		}
		// (all her decks: where men wait to go over the side, walk their beats and run)
		const ShipCrew::Floor& F = P.Deck;
		std::string Runs;
		size_t Run = 0;
		bool bWas = false;
		for (int C = 0; C < F.Cols * F.Rows; ++C)
		{
			bool bTight = false;
			if (F.Stands(C))
			{
				const ShipCrew::Place At = F.Middle(C);
				double Z = 0.0;
				bTight = !Hers.Room(At, At.Y > 0.0 ? 1 : -1, false, Z) || Hers.Touches({ At.X, At.Y, Z }, 0.26);
			}
			if (bTight != bWas)
			{
				Runs += (Runs.empty() ? "" : ", ") + std::to_string(Run);
				Run = 0;
				bWas = bTight;
			}
			++Run;
		}
		Out += "\"tight\": {\"of\": " + std::to_string(F.Up.size()) + ", \"runs\": [" + Runs + (bWas ? ", " + std::to_string(Run) : "") + "]},\n";
		return Out;
	}

	/** Where each of her men goes down when he ducks: where he stands if he has room there, else beside it, or turned another way,
	 * the least that gives him room; and whether he has none, and only hunches. To every man his words for her file. */
	std::vector<std::string> Ducks(const ShipCrew::Plan& P, const ShipCrewSteel::Steel& Hers, const ShipCrewSteel::Crouched& Down)
	{
		constexpr double Degree = 1.0 / 57.29577951308232;
		struct Way
		{
			double Ahead = 0.0, Right = 0.0, Turn = 0.0;
			int Costs = 0; // what it has to be better by, in lines of his body that steel goes through
		};
		std::vector<Way> Ways;
		for (int Turn = 0; Turn <= 180; Turn += 30)
		{
			for (const int Side : { 1, -1 })
			{
				if (Side < 0 && Turn % 180 == 0) continue;
				for (int Step = 0; Step <= 4; ++Step)
				{
					// (a longer step to eight sides, a short one to four)
					const int Sides = Step == 0 ? 1 : Step == 1 ? 4 : 8;
					for (int K = 0; K < Sides; ++K)
					{
						// (to the centimetre, as the file has it)
						const double To = 2.0 * 3.14159265358979 * K / Sides;
						Ways.push_back({ std::round(10.0 * Step * std::cos(To)) / 100.0, std::round(10.0 * Step * std::sin(To)) / 100.0, 1.0 * Side * Turn, Step + (Turn + 15) / 45 });
					}
				}
			}
		}
		std::stable_sort(Ways.begin(), Ways.end(), [](const Way& A, const Way& B) { return A.Costs < B.Costs; });
		std::vector<std::string> Out;
		std::vector<std::pair<ShipCrew::Place, double>> Gone; // where those before him have gone down, and the way they face
		std::vector<ShipCrewSteel::Piece> Ship, Gun;
		for (const ShipCrew::Post& M : P.Posts)
		{
			ShipCrewSteel::Crouched::Steels(P, M, Hers, Ship, Gun);
			for (const auto& [His, Faces] : Gone)
			{
				if (std::hypot(His.X - M.At.X, His.Y - M.At.Y) < 1.6 && std::fabs(His.Z - M.At.Z) < 1.2) Down.Beside(His, Faces, M, Gun);
			}
			// (his gun moves up and down besides, and the others may stay on their feet: half of that is forgiven)
			auto Through = [&](const Way& W, int Most)
			{
				const int Hers1 = Down.Through(Ship, W.Ahead, W.Right, W.Turn * Degree, Most);
				return Hers1 > Most ? Hers1 : Hers1 + Down.Through(Gun, W.Ahead, W.Right, W.Turn * Degree, 2 * (Most - Hers1) + 1) / 2;
			};
			// (and struck down he goes to his knees all the same)
			auto Hunched = [&](const Way& W, int Most)
			{
				const int Hers1 = Down.Hunched(Ship, W.Ahead, W.Right, W.Turn * Degree, Most);
				return Hers1 > Most ? Hers1 : Hers1 + Down.Hunched(Gun, W.Ahead, W.Right, W.Turn * Degree, 2 * (Most - Hers1) + 1) / 2 + Through(W, 4 * Most) / 4;
			};
			const double C = std::cos(M.Facing), S = std::sin(M.Facing);
			auto At = [&](const Way& W) { return ShipCrew::Place { M.At.X + W.Ahead * C - W.Right * S, M.At.Y + W.Ahead * S + W.Right * C, M.At.Z }; };
			auto Free = [&](const ShipCrew::Place& To)
			{
				double Z = 0.0;
				const bool bFloor = Hers.Floor(M.At, Z);
				if (bFloor ? !Hers.Floor(To, Z) || std::fabs(Z - M.At.Z) > 0.1 : std::hypot(To.X - M.At.X, To.Y - M.At.Y) > 0.25) return false;
				// (nor through a wall to get there, nor onto the feet of one of the others)
				for (size_t K = 0; K < P.Posts.size(); ++K)
				{
					const ShipCrew::Place& His = K < Gone.size() ? Gone[K].first : P.Posts[K].At;
					const double Was = std::hypot(His.X - M.At.X, His.Y - M.At.Y), Now = std::hypot(His.X - To.X, His.Y - To.Y);
					if (&P.Posts[K] != &M && std::fabs(His.Z - To.Z) < 1.2 && Now < 0.42 && Now < Was - 0.01) return false;
				}
				return Hers.Open(M.At, To);
			};
			constexpr int Lets = 2, Room = 15; // (a finger, or the edge of his vest; and what still passes for room)
			auto Finds = [&](const auto& Cuts, int& Costs)
			{
				Way Best = Ways.front();
				Costs = Cuts(Best, 1 << 20);
				for (size_t K = 1; K < Ways.size() && Costs > Lets && Ways[K].Costs < Costs - Lets; ++K)
				{
					const Way& W = Ways[K];
					if ((W.Ahead != 0.0 || W.Right != 0.0) && !Free(At(W))) continue;
					const int Now = Cuts(W, Costs - W.Costs - 1) + W.Costs;
					if (Now >= Costs - (Best.Costs == 0 ? Lets : 0)) continue;
					Best = W;
					Costs = Now;
				}
				return Best;
			};
			int Costs = 0, Else = 0;
			Way Best = Finds(Through, Costs);
			bool bDucks = true;
			if (Costs > Room && M.Does == ShipCrew::Move::Sit) bDucks = Down.Seated(Ship, Costs) >= Costs / 2;
			else if (Costs > Room)
			{
				const Way Up = Finds(Hunched, Else);
				bDucks = Else >= Costs / 2;
				Best = bDucks ? Best : Up;
			}
			Gone.emplace_back(At(Best), M.Facing + Best.Turn * Degree);
			char Word[80] = "";
			if (Best.Costs > 0 || !bDucks) std::snprintf(Word, sizeof(Word), "\"ducks\": [%.2f, %.2f, %.0f%s], ", Best.Ahead + 0.0, Best.Right + 0.0, Best.Turn, bDucks ? "" : ", 0");
			Out.push_back(Word);
		}
		return Out;
	}

	bool One(const std::string& From, const std::string& Into, const std::string& Name, const ShipCrewSteel::Crouched& Down)
	{
		ShipFineCore::Mesh M;
		const std::vector<uint8_t> Told = Whole(From + "/" + Name + ".json");
		LandJson::Json Head;
		std::string Error;
		if (!Mesh(From + "/" + Name + ".near.shp", M) || !LandJson::Parse(std::string(Told.begin(), Told.end()), Head, Error))
		{
			std::printf("%s: cannot be read\n", Name.c_str());
			return false;
		}
		ShipGunMounts::File Mounts;
		const std::vector<uint8_t> Measured = Whole(From + "/../Mounts/" + Name + ".json");
		if (!ShipGunMounts::Read(std::string(Measured.begin(), Measured.end()), Mounts) || Mounts.Near != M.Points)
		{
			std::printf("%s: no measure of her gun mounts, or of another model (tools/battle-models/gunmounts.py)\n", Name.c_str());
			return false;
		}
		std::vector<std::string> Paints;
		for (const LandJson::Json& P : Head["paint_names"].Items) Paints.push_back(P.Str());
		std::vector<int> Group(M.Points, 0);
		for (size_t G = 0; G < M.Groups.size(); ++G)
		{
			for (uint32_t I = 0; I < M.Groups[G].Indices; ++I) Group[M.Index[M.Groups[G].FirstIndex + I]] = static_cast<int>(G);
		}
		// (the file's own axes, as its sockets have them: ahead, starboard, up)
		auto At = [&M](size_t I) { return V3{ -static_cast<double>(M.At[I * 3]), -static_cast<double>(M.At[I * 3 + 1]), static_cast<double>(M.At[I * 3 + 2]) }; };
		std::vector<Run> Runs;
		for (size_t I = 0; I < M.Points; ++I)
		{
			const std::string& P = Paints[M.Paint[I]];
			if (Runs.empty() || Runs.back().Paint != P) Runs.push_back({ P, I, 0, {}, 1e9, -1e9 });
			Run& R = Runs.back();
			const V3 Here = At(I);
			++R.Many;
			R.Mid = { R.Mid.X + Here.X, R.Mid.Y + Here.Y, R.Mid.Z + Here.Z };
			R.Low = std::min(R.Low, Here.Z);
			R.Top = std::max(R.Top, Here.Z);
		}
		for (Run& R : Runs)
		{
			const double By = 1.0 / static_cast<double>(R.Many);
			R.Mid = { R.Mid.X * By, R.Mid.Y * By, R.Mid.Z * By };
		}
		auto Is = [&Runs](size_t I, std::initializer_list<const char*> Any) { return I < Runs.size() && std::any_of(Any.begin(), Any.end(), [&](const char* W) { return Runs[I].Paint == W; }); };
		std::vector<size_t> Heads;
		for (size_t I = 2; I + 1 < Runs.size(); ++I)
		{
			if (Is(I, { "skin" }) && Is(I - 1, { "vest", "shirt" }) && Is(I - 2, { "suit" }) && Is(I + 1, { "helmet", "flash", "gunmetal", "hair" }) && Apart(Runs[I].Mid, Runs[I - 1].Mid) < 0.6
				&& Runs[I].Mid.Z > Runs[I - 1].Mid.Z + 0.1 && Runs[I].Top - Runs[I].Low > 0.08)
			{
				Heads.push_back(I);
			}
		}
		const std::vector<LightGun> Guns = LightGuns(Head);
		std::vector<Figure> Men;
		size_t Broken = 0;
		for (size_t Q = 0; Q < Heads.size(); ++Q)
		{
			const size_t H = Heads[Q], Trunk = H - 2, Stop = Q + 1 < Heads.size() ? Heads[Q + 1] - 2 : Runs.size();
			// (the older figures have their legs before the trunk and their arms after it; the newer a leg and an arm, twice, after)
			const bool bOlder = Is(H + 2, { "shirt", "skin" });
			size_t First = Trunk, Last = H + 1;
			while (bOlder && First > 0 && Trunk - First < 4 && Is(First - 1, { "suit", "gunmetal" })) --First;
			while (Last + 1 < Stop && Last - H - 1 < (bOlder ? 4u : 8u) && Is(Last + 1, { "suit", "gunmetal", "shirt", "skin" })) ++Last;
			std::vector<size_t> Legs, Feet, Arms, Hands;
			for (size_t I = First; I <= Last; ++I)
			{
				if (I >= Trunk && I <= H + 1) continue;
				(Runs[I].Paint == "suit" ? Legs : Runs[I].Paint == "gunmetal" ? Feet : Runs[I].Paint == "shirt" ? Arms : Hands).push_back(I);
			}
			if (Legs.size() != 2 || Arms.size() != 2)
			{
				++Broken;
				continue;
			}
			const char* Holds = "";
			// (before his chest, or in his hands over his head)
			const V3 &HandA = Runs[Hands.empty() ? Arms[0] : Hands[0]].Mid, &HandB = Runs[Hands.size() > 1 ? Hands[1] : Arms[1]].Mid;
			const V3 Between{ 0.5 * (HandA.X + HandB.X), 0.5 * (HandA.Y + HandB.Y), 0.5 * (HandA.Z + HandB.Z) };
			if (Last + 1 < Stop && Is(Last + 1, { "ammo", "gunmetal", "brass" }) && (Apart(Runs[Last + 1].Mid, Runs[H - 1].Mid) < 0.75 || Apart(Runs[Last + 1].Mid, Between) < 0.45))
			{
				++Last;
				Holds = Is(Last, { "gunmetal" }) ? "drum" : "round";
			}
			// (his left side's limbs come first)
			V3 Side{ Runs[Arms[1]].Mid.X - Runs[Arms[0]].Mid.X + Runs[Legs[1]].Mid.X - Runs[Legs[0]].Mid.X, Runs[Arms[1]].Mid.Y - Runs[Arms[0]].Mid.Y + Runs[Legs[1]].Mid.Y - Runs[Legs[0]].Mid.Y, 0.0 };
			const double Long = std::hypot(Side.X, Side.Y);
			if (Long < 1e-3)
			{
				++Broken;
				continue;
			}
			Side = { Side.X / Long, Side.Y / Long, 0.0 };
			const V3 Ahead{ Side.Y, -Side.X, 0.0 }, Seat = Runs[Trunk].Mid;
			double Sole = 1e9;
			for (const size_t F : Feet.empty() ? Legs : Feet) Sole = std::min(Sole, Runs[F].Low);
			auto Own = [&](const V3& P) { return V3{ (P.X - Seat.X) * Ahead.X + (P.Y - Seat.Y) * Ahead.Y, (P.X - Seat.X) * Side.X + (P.Y - Seat.Y) * Side.Y, P.Z - Sole }; };
			V3 Hand[2] = { Own(Runs[Hands.empty() ? Arms[0] : Hands[0]].Mid), Own(Runs[Hands.size() > 1 ? Hands[1] : Arms[1]].Mid) };
			const V3 Foot = Feet.empty() ? V3() : Own(Runs[Feet[0]].Mid);
			const bool bCap = Is(H + 1, { "flash" });
			const char* Wears = Is(H + 1, { "helmet" }) ? "helmet" : bCap ? (Runs[H + 1].Top - Runs[H + 1].Low > 0.2 ? "hood" : "cap") : "bare";
			Figure Him;
			Him.Sole = { Seat.X, Seat.Y, Sole };
			Him.Ahead = Ahead;
			Him.Seat = Seat.Z - Sole;
			Him.Does = Does(Him.Seat, Foot.X, Hand[0], Hand[1]);
			Him.Wears = Wears;
			Him.Holds = Holds;
			Him.bVest = Is(H - 1, { "vest" });
			Him.First = Runs[First].First;
			Him.Many = Runs[Last].First + Runs[Last].Many - Him.First;
			Him.Group = Group[Him.First];
			Him.Gun = GunOf(Guns, Him.Sole, Ahead);
			for (const ShipGunMounts::Mount& Of : Mounts.Mounts) Him.Gun = Has(Of.Turns, Him.First) ? Of.N : Him.Gun;
			Men.push_back(Him);
		}
		// Her rails: the wires are painted as rope, the topmost about a metre over the deck beside it; of those abreast of one
		// another the outermost counts.
		const ShipDecks::Grid Decks = ShipDecks::Of(M.At.data(), M.Points, M.Index.data(), M.Index.size());
		std::string Rails[2];
		for (const int S : { 0, 1 })
		{
			const double Side = S == 1 ? 1.0 : -1.0;
			std::vector<V3> Best(static_cast<size_t>(std::max(0, Decks.Cols)), V3{ 0.0, 0.0, -1.0 });
			for (size_t I = 0; I < M.Points; ++I)
			{
				const V3 P = At(I);
				if (Paints[M.Paint[I]] != "rope" || P.Y * Side < 0.5) continue;
				const int C = static_cast<int>(std::floor((-P.X - Decks.X0) / Decks.Cell));
				if (C < 0 || C >= Decks.Cols) continue;
				bool bRail = false;
				for (const double In : { 0.3, 0.8 })
				{
					double Deck = 0.0;
					bRail = bRail || (ShipDecks::DeckAt(Decks, -P.X, -(P.Y - In * Side), Deck) && P.Z - Deck > 0.88 && P.Z - Deck < 1.25);
				}
				// (nothing of a deck farther out than a metre: else it is a rail within her)
				double Deck = 0.0;
				if (!bRail || (ShipDecks::DeckAt(Decks, -P.X, -(P.Y + 1.2 * Side), Deck) && std::fabs(P.Z - Deck) < 2.0)) continue;
				V3& B = Best[static_cast<size_t>(C)];
				if (B.Z < 0.0 || P.Y * Side > B.Y * Side) B = P;
			}
			double Last = 1e9;
			for (const V3& P : Best)
			{
				if (P.Z < 0.0 || Last - P.X < 0.6) continue;
				Last = P.X;
				char Line[64];
				std::snprintf(Line, sizeof(Line), "%s[%.2f, %.2f, %.2f]", Rails[S].empty() ? "" : ", ", P.X, P.Y, P.Z);
				Rails[S] += Line;
			}
		}
		// What is left of her without them: the floor they stand on, and the way round their guns.
		std::vector<std::pair<uint32_t, uint32_t>> Figures;
		for (const Figure& Him : Men) Figures.emplace_back(static_cast<uint32_t>(Him.First), static_cast<uint32_t>(Him.Many));
		ShipFineCore::LeaveOut(M, Figures);
		std::vector<int> Owner(M.Points, 0);
		for (const ShipGunMounts::Mount& Of : Mounts.Mounts)
		{
			for (const ShipGunMounts::Runs* R : { &Of.Turns, &Of.Lifts })
			{
				for (const std::pair<uint32_t, uint32_t>& Each : *R) std::fill_n(Owner.begin() + Each.first, Each.second, Of.N);
			}
		}
		const ShipCrewSteel::Steel Hers(M, Owner);
		std::vector<std::pair<std::string, std::string>> Lines; // each man's, without where he ducks
		size_t AtGuns = 0, Rides = 0, Walks = 0, Shut = 0;
		for (Figure& Him : Men)
		{
			// (her modeller stood some a hand over the deck, at the height of the gun's platform beside them, or a hand in it)
			double Z = 0.0;
			if (Him.Seat >= 0.70 && Hers.Floor({ Him.Sole.X, Him.Sole.Y, Him.Sole.Z }, Z) && std::fabs(Z - Him.Sole.Z) < 0.35) Him.Sole.Z = Z;
			FromUnder(Men, static_cast<size_t>(&Him - Men.data()), Mounts, Hers);
			Him.Goes = GoesWith(Him, Mounts, Hers);
			AtGuns += Him.Gun > 0 ? 1 : 0;
			Rides += Him.Goes == "with" ? 1 : 0;
			Walks += Him.Goes.size() == 36 ? 1 : 0;
			Shut += Him.Goes.size() == 36 && Him.Goes.find('x') != std::string::npos ? 1 : 0;
			char Line[400];
			std::snprintf(Line, sizeof(Line), "\n  {\"at\": [%.2f, %.2f, %.2f], \"yaw\": %.0f, \"does\": \"%s\", \"seat\": %.2f, \"wears\": \"%s\", \"vest\": %s, \"holds\": \"%s\", \"group\": %d, %s%s",
				Him.Sole.X, Him.Sole.Y, Him.Sole.Z, std::atan2(Him.Ahead.Y, Him.Ahead.X) * 57.29577951308232, Him.Does.c_str(), Him.Seat, Him.Wears.c_str(), Him.bVest ? "true" : "false", Him.Holds.c_str(),
				Him.Group, Him.Gun > 0 ? ("\"gun\": " + std::to_string(Him.Gun) + ", ").c_str() : "", Him.Goes.empty() ? "" : ("\"goes\": \"" + Him.Goes + "\", ").c_str());
			Lines.emplace_back(Line, "\"points\": [" + std::to_string(Him.First) + ", " + std::to_string(Him.Many) + "]}");
		}
		std::string Turning;
		for (const ShipGunMounts::Mount& Of : Mounts.Mounts)
		{
			if (std::none_of(Men.begin(), Men.end(), [&Of](const Figure& Him) { return Him.Gun == Of.N && !Him.Goes.empty(); })) continue;
			char Line[80];
			std::snprintf(Line, sizeof(Line), "%s[%d, %.3f, %.3f, %.0f]", Turning.empty() ? "" : ", ", Of.N, Of.AxisFore, Of.AxisRight, Of.Lift);
			Turning += Line;
		}
		auto Written = [&](const std::string& Asides, const std::vector<std::string>& Down1)
		{
			std::string Told1;
			for (size_t K = 0; K < Lines.size(); ++K) Told1 += (K > 0 ? "," : "") + Lines[K].first + (K < Down1.size() ? Down1[K] : "") + Lines[K].second;
			std::ostringstream Text;
			Text << "{\"name\": \"" << Name << "\", \"about\": \"Made by Tools/ship_crew (stations): the men her modeller stood on her, read off her near form. Metres; x ahead, y starboard, z up from her waterline; yaw degrees from her bow toward starboard; "
				<< "seat, his hips over his soles; group, the part of her he stands on (0 her hull, 1 + 2K a turret's house); gun, the N of the light gun aa.N he serves, where he serves one; goes, how he goes with her as she turns: with, on her; or on his feet, by the way she has turned, every ten degrees to starboard, how often 15 cm nearer to her he steps to have room, x where he has none; ducks, where he has room to go down on bent knees, where that is not as he stands: metres ahead of his post and to its right, degrees he turns to the right there, and a nought where he has none there either and only hunches on his feet, or stays in his seat; points, the figure's in her near form. Rails: places of the top wire, from forward aft. Aside: places the game lays there where a man has no room, and where he stands instead, if anywhere. Tight: cells of her decks without room for a man, by runs: free, not, free. Mounts: a gun that turns: N, what she turns about (ahead, starboard), the degrees she was built pointing up.\", \"near_points\": " << M.Points << ",\n\"mounts\": [" << Turning << "],\n\"rails\": {\"port\": [" << Rails[0] << "],\n\"starboard\": [" << Rails[1] << "]},\n" << Asides << "\"men\": [" << Told1 << "\n]}\n";
			return Text.str();
		};
		std::printf("%-18s %3zu men, %zu of them at %zu light guns: %zu ride, %zu walk round (%zu not all the way); %zu + %zu places of rail%s\n", Name.c_str(), Men.size(), AtGuns, Guns.size(), Rides, Walks, Shut, static_cast<size_t>(std::count(Rails[0].begin(), Rails[0].end(), '[')), static_cast<size_t>(std::count(Rails[1].begin(), Rails[1].end(), '[')), Broken > 0 ? (", " + std::to_string(Broken) + " figures not whole, left as they are").c_str() : "");
		// (as the game reads it, for the places it lays itself)
		ShipFineCore::Mesh Mid;
		ShipCrew::Plan P;
		if (!Mesh(From + "/" + Name + ".mid.shp", Mid) || !ShipCrew::ReadPlan(Written("", {}), ShipDecks::Of(Mid.At.data(), Mid.At.size() / 3, Mid.Index.data(), Mid.Index.size()), P, Error))
		{
			std::printf("%s: no middle form, or no plan %s\n", Name.c_str(), Error.c_str());
			return false;
		}
		std::ofstream File(Into + "/" + Name + ".json");
		File << Written(Aside(P, Hers), Ducks(P, Hers, Down));
		return File.good() && !Men.empty();
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("stations FOLDER-OF-Fine FOLDER-OF-Crew [NAME ...]\n");
		return 2;
	}
	std::vector<std::string> Names(Argv + 3, Argv + Argc);
	if (Names.empty())
	{
		for (const auto& E : std::filesystem::directory_iterator(Argv[1]))
		{
			const std::string File = E.path().filename().string();
			const std::string Ends = ".near.shp";
			if (File.size() > Ends.size() && File.compare(File.size() - Ends.size(), Ends.size(), Ends) == 0) Names.push_back(File.substr(0, File.size() - Ends.size()));
		}
		std::sort(Names.begin(), Names.end());
	}
	// (the sailors lie beside the ships, in Content/Models)
	ShipCrewSteel::Crouched Down;
	std::string Error;
	auto Read = [&](const char* File) { const std::vector<uint8_t> Told = Whole(std::string(Argv[1]) + "/../../Soldiers/" + File); return std::string(Told.begin(), Told.end()); };
	if (!Down.Make(Read("soldier_USA_sailor.json"), Read("sailor_helmets.json"), Error))
	{
		std::printf("no sailor: %s\n", Error.c_str());
		return 1;
	}
	bool bGood = true;
	for (const std::string& N : Names) bGood = One(Argv[1], Argv[2], N, Down) && bGood;
	return bGood ? 0 : 1;
}
