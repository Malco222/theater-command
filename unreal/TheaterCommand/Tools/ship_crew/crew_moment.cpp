// A ship's crew at a moment of a fight, for the cloud's drawing tool (Tools/fleet_sea/look: men=, swimmers=, without=): the
// crew of Battle/ShipCrewCore stepped as the game steps it, dressed and posed by Battle/ShipCrewMen, on one ship that is
// struck, burns and goes down when it is told to.
//
// Usage (from unreal/TheaterCommand):
//   crew_moment ship=Destroyer_USA nation=USA from=0 to=20 every=0.5 out=/tmp/crew fights=1
//     strike=SECOND:ALONG:SIDE:HARD   (ALONG a share of her length, SIDE +1 starboard; as often as wanted)
//     lose=SECOND:SIDE:QUICK          blow=SECOND:ALONG
//     lean=SECOND:LIST:TRIM:SUNK      (keys; list starboard down, trim bow down, degrees; metres)
//     roll=DEGREES:SECONDS            (she rolls in the swell, so far to each side in so long from side to side and back)
//     gun=SECOND:N:TURN:RAISE         (keys; her light gun "aa.N", 0 all that turn: degrees to starboard and up from as built)
//     over=SECOND:A_SECOND            (men go over the side from then on, so many a second)
// Writes out/without, and for each moment out/men.NNNN, out/swim.NNNN, out/guns.NNNN (look: laid=) and a line of out/moments: number, second, list, trim, sunk, and
// where men have just gone into the sea.
#include "Battle/LandMen.h"
#include "Battle/ShipCrewCore.h"
#include "Battle/ShipFineCore.h"

#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

using namespace ShipCrew;

namespace
{
	constexpr double Deg = 3.14159265358979 / 180.0;
	std::string Text(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}
	std::vector<double> Numbers(const std::string& Of)
	{
		std::vector<double> Out;
		std::string Part;
		for (std::stringstream In(Of); std::getline(In, Part, ':');) Out.push_back(std::atof(Part.c_str()));
		Out.resize(std::max<size_t>(Out.size(), 5), 0.0);
		return Out;
	}
	float Linear(uint8_t B)
	{
		const double S = B / 255.0;
		return static_cast<float>(S <= 0.04045 ? S / 12.92 : std::pow((S + 0.055) / 1.055, 2.4));
	}

	/** What is drawn: points (place, facing, linear colour) and corners, as look's men= has it. */
	struct Drawn
	{
		std::vector<float> Points;
		std::vector<uint32_t> Corners;
		uint32_t Count() const { return static_cast<uint32_t>(Points.size() / 9); }
		void Point(const Place& At, const Place& Way, const float* Rgb)
		{
			const float P[9] = { static_cast<float>(At.X), static_cast<float>(At.Y), static_cast<float>(At.Z), static_cast<float>(Way.X), static_cast<float>(Way.Y), static_cast<float>(Way.Z), Rgb[0], Rgb[1], Rgb[2] };
			Points.insert(Points.end(), P, P + 9);
		}
		/** A round bar through the places given, R0 thick at its first end and R1 at its last. */
		void Bar(const std::vector<Place>& Line, double R0, double R1, uint32_t Rgb, int Sides = 5)
		{
			const float C[3] = { Linear(static_cast<uint8_t>(Rgb >> 16)), Linear(static_cast<uint8_t>(Rgb >> 8 & 255)), Linear(static_cast<uint8_t>(Rgb & 255)) };
			for (size_t K = 0; K + 1 < Line.size(); ++K)
			{
				const Place &A = Line[K], &B = Line[K + 1];
				Place D { B.X - A.X, B.Y - A.Y, B.Z - A.Z };
				const double L = std::sqrt(D.X * D.X + D.Y * D.Y + D.Z * D.Z);
				if (L < 1e-6) continue;
				D = { D.X / L, D.Y / L, D.Z / L };
				const Place H = std::fabs(D.Z) > 0.9 ? Place { 1.0, 0.0, 0.0 } : Place { 0.0, 0.0, 1.0 };
				Place U { D.Y * H.Z - D.Z * H.Y, D.Z * H.X - D.X * H.Z, D.X * H.Y - D.Y * H.X };
				const double Lu = std::sqrt(U.X * U.X + U.Y * U.Y + U.Z * U.Z);
				U = { U.X / Lu, U.Y / Lu, U.Z / Lu };
				const Place V { D.Y * U.Z - D.Z * U.Y, D.Z * U.X - D.X * U.Z, D.X * U.Y - D.Y * U.X };
				const uint32_t First = Count();
				for (int End = 0; End < 2; ++End)
				{
					const Place& P = End ? B : A;
					const double W = (static_cast<double>(K) + End) / static_cast<double>(Line.size() - 1), R = R0 + (R1 - R0) * W;
					for (int S = 0; S < Sides; ++S)
					{
						const double T = 360.0 * Deg * S / Sides, Cs = std::cos(T), Sn = std::sin(T);
						const Place N { U.X * Cs + V.X * Sn, U.Y * Cs + V.Y * Sn, U.Z * Cs + V.Z * Sn };
						Point({ P.X + N.X * R, P.Y + N.Y * R, P.Z + N.Z * R }, N, C);
					}
				}
				const uint32_t N = static_cast<uint32_t>(Sides);
				for (uint32_t S = 0; S < N; ++S)
				{
					const uint32_t A0 = First + S, B0 = First + (S + 1) % N;
					Corners.insert(Corners.end(), { A0, B0, A0 + N, B0, B0 + N, A0 + N });
				}
			}
		}
		bool Write(const std::string& Path) const
		{
			std::ofstream Out(Path, std::ios::binary);
			const uint32_t H[2] = { Count(), static_cast<uint32_t>(Corners.size()) };
			Out.write("TCM1", 4);
			Out.write(reinterpret_cast<const char*>(H), 8);
			Out.write(reinterpret_cast<const char*>(Points.data()), static_cast<std::streamsize>(Points.size() * 4));
			Out.write(reinterpret_cast<const char*>(Corners.data()), static_cast<std::streamsize>(Corners.size() * 4));
			return Out.good();
		}
	};

	/** A man's points laid where he stands: Ahead and Up his own ways, his right hand by them. */
	struct Stance
	{
		Place At, Ahead, Right, Up;
		static Stance Of(const Place& At, double Facing, const Place& Up)
		{
			Stance S;
			S.At = At;
			S.Up = Up;
			Place F { std::cos(Facing), std::sin(Facing), 0.0 };
			const double D = F.X * Up.X + F.Y * Up.Y;
			F = { F.X - Up.X * D, F.Y - Up.Y * D, -Up.Z * D };
			const double L = std::sqrt(F.X * F.X + F.Y * F.Y + F.Z * F.Z);
			S.Ahead = { F.X / L, F.Y / L, F.Z / L };
			S.Right = { Up.Y * S.Ahead.Z - Up.Z * S.Ahead.Y, Up.Z * S.Ahead.X - Up.X * S.Ahead.Z, Up.X * S.Ahead.Y - Up.Y * S.Ahead.X };
			return S;
		}
		Place Way(double X, double Y, double Z) const { return { Ahead.X * X + Right.X * Y + Up.X * Z, Ahead.Y * X + Right.Y * Y + Up.Y * Z, Ahead.Z * X + Right.Z * Y + Up.Z * Z }; }
		Place Point(double X, double Y, double Z) const
		{
			const Place W = Way(X, Y, Z);
			return { At.X + W.X, At.Y + W.Y, At.Z + W.Z };
		}
	};

	struct Lean
	{
		double List = 0.0, Trim = 0.0, Sunk = 0.0;
		Place Up() const { return { -std::sin(Trim * Deg), -std::sin(List * Deg) * std::cos(Trim * Deg), std::cos(List * Deg) * std::cos(Trim * Deg) }; }
		/** A place on her on the still sea about her, as look lays her. */
		Place World(Place P) const
		{
			auto Turned = [](double& A, double& B, double By) { const double A0 = A; A = A0 * std::cos(By) - B * std::sin(By); B = A0 * std::sin(By) + B * std::cos(By); };
			Turned(P.Y, P.Z, -List * Deg);
			Turned(P.X, P.Z, -Trim * Deg);
			P.Z -= Sunk;
			return P;
		}
	};
	double SeaAt(const void* With, const Place& P)
	{
		const Lean& L = *static_cast<const Lean*>(With);
		const Place U = L.Up();
		return (L.Sunk - P.X * U.X - P.Y * U.Y) / std::max(0.05, U.Z);
	}

	/** A man in the water, or on his way into it, with the sailor files' own clips. */
	struct Swimmer
	{
		uint32_t Seed = 0;
		size_t Look = 0;
		Place At, Goes;
		double Facing = 0.0, Tall = 1.0, Since = 0.0, Drop = 0.0;
		enum { Falls, Enters, Swims, Treads, Holds } Doing = Falls;
		int Raft = -1;
		double Bearing = 0.0;
	};
	struct Raft
	{
		Place At, Goes;
		double Facing = 0.0;
		int Held = 0;
	};
}

int main(int Argc, char** Argv)
{
	std::map<std::string, std::string> Said;
	std::vector<std::vector<double>> Strikes, Leans, Turns;
	for (int A = 1; A < Argc; ++A)
	{
		const std::string One = Argv[A];
		const size_t E = One.find('=');
		if (E == std::string::npos) return 2;
		const std::string Name = One.substr(0, E), Value = One.substr(E + 1);
		if (Name == "strike") Strikes.push_back(Numbers(Value));
		else if (Name == "lean") Leans.push_back(Numbers(Value));
		else if (Name == "gun") Turns.push_back(Numbers(Value));
		else Said[Name] = Value;
	}
	auto Number = [&Said](const char* Name, double Else) { const auto It = Said.find(Name); return It == Said.end() ? Else : std::atof(It->second.c_str()); };
	const std::string Ship = Said.count("ship") ? Said["ship"] : "Destroyer_USA", Nation = Said.count("nation") ? Said["nation"] : "USA", Out = Said.count("out") ? Said["out"] : "/tmp/crew";
	const std::string Fine = "Content/Models/Ships/Fine/" + Ship, Men = "Content/Models/Soldiers/";
	std::string Error;

	ShipFineCore::Mesh Her;
	{
		const std::string Packed = Text(Fine + ".mid.shp");
		uint32_t Long = 0;
		const size_t Head = ShipFineCore::PackedHead(reinterpret_cast<const uint8_t*>(Packed.data()), Packed.size(), Long);
		std::vector<uint8_t> Raw(Long);
		uLongf Got = Long;
		if (Head == 0 || uncompress(Raw.data(), &Got, reinterpret_cast<const uint8_t*>(Packed.data()) + Head, Packed.size() - Head) != Z_OK || !ShipFineCore::Read(Raw.data(), Raw.size(), Her))
		{
			std::printf("no ship %s\n", Fine.c_str());
			return 1;
		}
	}
	Plan Hers;
	if (!ReadPlan(Text("Content/Models/Ships/Crew/" + Ship + ".json"), ShipDecks::Of(Her.At.data(), Her.Points, Her.Index.data(), Her.Index.size()), Hers, Error))
	{
		std::printf("%s: %s\n", Ship.c_str(), Error.c_str());
		return 1;
	}
	LandMen::Soldier File;
	Body Bodies;
	if (!File.Load(Text(Men + "soldier_" + FileOf(Nation) + "_sailor.json"), Error) || !Bodies.Make(File, Text(Men + "sailor_helmets.json"), HelmetOf(Nation), Error))
	{
		std::printf("%s\n", Error.c_str());
		return 1;
	}
	const std::vector<LookRow> Looks = LooksOf(Nation, Hers.bCarrier, Number("whites", 0.0) > 0.5);
	const Size How = static_cast<Size>(static_cast<int>(Number("size", 0.0)));
	std::vector<std::vector<uint32_t>> Corners(Looks.size());
	std::vector<std::vector<uint8_t>> Colours(Looks.size());
	for (size_t L = 0; L < Looks.size(); ++L) Bodies.Dressed(How, Looks[L], Corners[L], Colours[L]);
	{
		std::ofstream Without(Out + "/without");
		for (const Post& P : Hers.Posts) Without << P.FirstPoint << " " << P.Points << "\n";
	}
	std::printf("%s: %zu posts, %zu beats, %zu + %zu places at her rails, %zu doors%s, floor %dx%d in %zu stretches\n", Ship.c_str(), Hers.Posts.size(), Hers.Beats.size(), Hers.Rails[0].size(), Hers.Rails[1].size(), Hers.Doors.size(),
		Hers.bCarrier ? ", a carrier" : "", Hers.Deck.Cols, Hers.Deck.Rows, Hers.Deck.Rooms.size());

	Crew All;
	All.Begin(Hers, static_cast<uint32_t>(Number("seed", 7.0)), 0.0);
	if (Said.count("below")) All.FromBelow(static_cast<int>(Number("below", 0.0)));
	std::vector<double> Lose = Numbers(Said.count("lose") ? Said["lose"] : "1e9"), Blow = Numbers(Said.count("blow") ? Said["blow"] : "1e9"), Over = Numbers(Said.count("over") ? Said["over"] : "1e9");
	auto LeanAt = [&Leans, &Said](double T)
	{
		Lean L;
		for (size_t K = 0; K < Leans.size(); ++K)
		{
			const std::vector<double>& B = Leans[K];
			if (T >= B[0] || K == 0)
			{
				L = { B[1], B[2], B[3] };
				if (K + 1 < Leans.size() && T > B[0])
				{
					const std::vector<double>& N = Leans[K + 1];
					double W = std::clamp((T - B[0]) / std::max(1e-6, N[0] - B[0]), 0.0, 1.0);
					W = W * W * (3.0 - 2.0 * W);
					L = { B[1] + (N[1] - B[1]) * W, B[2] + (N[2] - B[2]) * W, B[3] + (N[3] - B[3]) * W };
				}
			}
		}
		if (Said.count("roll"))
		{
			const std::vector<double> Roll = Numbers(Said["roll"]);
			L.List += Roll[0] * std::sin(360.0 * Deg * T / std::max(1.0, Roll[1]));
			L.Trim += 0.22 * Roll[0] * std::sin(360.0 * Deg * T / std::max(1.0, 0.63 * Roll[1]) + 1.0);
		}
		return L;
	};
	auto GunsAt = [&Turns, &Hers](double T)
	{
		std::vector<Laid> Lies;
		for (const Turner& Gun : Hers.Turning)
		{
			const std::vector<double>*Last = nullptr, *Next = nullptr;
			for (const std::vector<double>& Key : Turns)
			{
				if (Key[1] != 0.0 && static_cast<int>(Key[1]) != Gun.N) continue;
				if (Key[0] <= T) Last = &Key;
				else if (!Next) Next = &Key;
			}
			if (!Last) continue;
			const double W = Next ? (T - (*Last)[0]) / ((*Next)[0] - (*Last)[0]) : 0.0;
			Lies.push_back({ Gun.N, (*Last)[2] + (Next ? ((*Next)[2] - (*Last)[2]) * W : 0.0), (*Last)[3] + (Next ? ((*Next)[3] - (*Last)[3]) * W : 0.0) });
		}
		return Lies;
	};
	std::vector<Swimmer> Water;
	std::vector<std::pair<Place, double>> Plunges; // (where men went in, and when)
	std::vector<Raft> Rafts;
	uint32_t Dice = 12345;
	auto Roll = [&Dice]() { Dice = Dice * 1664525u + 1013904223u; return static_cast<double>(Dice >> 8) / 16777216.0; };
	const double From = Number("from", 0.0), To = Number("to", 10.0), Every = Number("every", 1.0), Dt = 1.0 / 30.0;
	std::ofstream Moments(Out + "/moments");
	int Frame = 0;
	double Due = From, Owed = 0.0;
	std::vector<bool> Struck(Strikes.size(), false);
	bool bLost = false, bBlown = false;
	int Side = 1;
	for (double T = 0.0; T <= To + 1e-6; T += Dt)
	{
		const Lean Now = LeanAt(T);
		for (size_t K = 0; K < Strikes.size(); ++K)
		{
			if (Struck[K] || T < Strikes[K][0]) continue;
			Struck[K] = true;
			All.Strike(Strikes[K][1], static_cast<int>(Strikes[K][2]), Strikes[K][3]);
		}
		if (!bBlown && T >= Blow[0])
		{
			bBlown = true;
			All.BlowUp(Blow[1]);
		}
		if (!bLost && T >= Lose[0])
		{
			bLost = true;
			Side = Lose[1] >= 0.0 ? 1 : -1;
			All.Lose(Side, Lose[2] > 0.5);
			for (int K = 0; K < 5; ++K) Rafts.push_back({ { (-0.33 + 0.15 * K) * Hers.Long, Side * (0.5 * Hers.Beam + 4.0 + 6.0 * Roll()), 0.0 }, { 0.0, Side * 0.12, 0.0 }, 360.0 * Deg * Roll(), 0 });
		}
		const std::vector<Laid> Guns = GunsAt(T);
		All.Lay(Guns);
		All.Step(T, Number("fights", 1.0) > 0.5, Now.Up(), &SeaAt, &Now);
		// Over the side, as SeaShow has them go.
		if (T >= Over[0]) Owed += Over[1] * Dt;
		while (Owed >= 1.0)
		{
			Owed -= 1.0;
			Place At;
			uint32_t Seed = 0;
			const int S = Lose[2] > 0.5 && Roll() < 0.5 ? -Side : Side;
			if (!All.TakeOver((Roll() - 0.5) * 0.8 * Hers.Long, S, 0.4 * Hers.Long, At, Seed)) continue;
			Swimmer W;
			W.Seed = Seed;
			W.At = Now.World(At);
			W.Facing = S * 90.0 * Deg + (Roll() - 0.5) * 0.5;
			const double Fall = (1.6 + std::sqrt(1.6 * 1.6 + 2.0 * 9.81 * std::max(0.3, W.At.Z))) / 9.81;
			W.Goes = { std::cos(W.Facing) * 2.6 / std::max(0.6, Fall), std::sin(W.Facing) * std::max(1.8, 3.4 / std::max(0.6, Fall)), 1.6 };
			W.Drop = W.At.Z;
			W.Look = Seed % Looks.size();
			W.Tall = 0.955 + 0.09 * Roll();
			W.Bearing = W.Facing + (Roll() - 0.5) * 0.9;
			Water.push_back(W);
		}
		for (Raft& R : Rafts)
		{
			R.At.X += R.Goes.X * Dt;
			R.At.Y += R.Goes.Y * Dt;
		}
		for (Swimmer& W : Water)
		{
			W.Since += Dt;
			if (W.Doing == Swimmer::Falls)
			{
				W.At = { W.At.X + W.Goes.X * Dt, W.At.Y + W.Goes.Y * Dt, W.At.Z + W.Goes.Z * Dt };
				W.Goes.Z -= 9.81 * Dt;
				if (W.At.Z <= 0.0)
				{
					W.At.Z = 0.0;
					W.Doing = Swimmer::Enters;
					W.Since = 0.0;
					Plunges.push_back({ W.At, T });
				}
			}
			else if (W.Doing == Swimmer::Enters && W.Since > 1.45)
			{
				W.Doing = Swimmer::Swims;
				W.Since = Roll();
				double Least = 45.0;
				for (size_t K = 0; K < Rafts.size(); ++K)
				{
					const double D = std::hypot(Rafts[K].At.X - W.At.X, Rafts[K].At.Y - W.At.Y);
					if (Rafts[K].Held < 14 && D < Least)
					{
						Least = D;
						W.Raft = static_cast<int>(K);
					}
				}
				if (W.Raft >= 0) W.Bearing = 360.0 * Deg * (Rafts[static_cast<size_t>(W.Raft)].Held++ / 14.0);
			}
			else if (W.Doing == Swimmer::Swims)
			{
				Place Goal { W.At.X + 9.0 * std::cos(W.Bearing), W.At.Y + 9.0 * std::sin(W.Bearing), 0.0 };
				if (W.Raft >= 0)
				{
					const Raft& R = Rafts[static_cast<size_t>(W.Raft)];
					const double Cx = std::cos(R.Facing), Sx = std::sin(R.Facing), U = 1.95 * std::cos(W.Bearing), V = 1.25 * std::sin(W.Bearing);
					Goal = { R.At.X + U * Cx - V * Sx, R.At.Y + U * Sx + V * Cx, 0.0 };
				}
				const double Far = std::hypot(Goal.X - W.At.X, Goal.Y - W.At.Y);
				if (W.Raft >= 0 && Far < 0.4)
				{
					W.Doing = Swimmer::Holds;
					continue;
				}
				double Turn = std::atan2(Goal.Y - W.At.Y, Goal.X - W.At.X) - W.Facing;
				Turn = std::remainder(Turn, 360.0 * Deg);
				W.Facing += std::clamp(Turn, -1.5 * Dt, 1.5 * Dt);
				W.At.X += std::cos(W.Facing) * 0.8 * Dt;
				W.At.Y += std::sin(W.Facing) * 0.8 * Dt;
				if (W.Raft < 0 && W.Since > 9.0) W.Doing = Swimmer::Treads;
			}
			else if (W.Doing == Swimmer::Holds)
			{
				const Raft& R = Rafts[static_cast<size_t>(W.Raft)];
				const double Cx = std::cos(R.Facing), Sx = std::sin(R.Facing), U = 1.95 * std::cos(W.Bearing), V = 1.25 * std::sin(W.Bearing);
				W.At = { R.At.X + U * Cx - V * Sx, R.At.Y + U * Sx + V * Cx, 0.0 };
				W.Facing = std::atan2(R.At.Y - W.At.Y, R.At.X - W.At.X);
			}
		}
		if (T + 1e-6 < Due) continue;
		Due += Every;

		{
			char Name[32];
			std::snprintf(Name, sizeof(Name), "/guns.%04d", Frame);
			std::ofstream Lay(Out + Name);
			for (const Laid& G : Guns) Lay << G.N << " " << G.Turn << " " << G.Raise << "\n";
		}
		// ---- Her men, and what they hold run out, in her own frame.
		Drawn Hers2;
		const Shape& Sh = Bodies.Of(How);
		std::map<int, int> Doing;
		for (const Man& M : All.Men())
		{
			++Doing[static_cast<int>(M.State)];
			if (M.State == Man::Is::Away) continue;
			std::vector<size_t> Fits;
			for (size_t L = 0; L < Looks.size(); ++L)
			{
				if (Looks[L].For == M.For) Fits.insert(Fits.end(), static_cast<size_t>(Looks[L].Share), L);
			}
			const size_t Look = Fits.empty() ? 0 : Fits[(M.Seed >> 4) % Fits.size()];
			int A = 0, B = 0;
			float W = 0.f;
			Shown(M, A, B, W);
			const size_t N = static_cast<size_t>(Sh.Points) * 3;
			const float *Pa = &Bodies.At(How)[static_cast<size_t>(A) * N], *Pb = &Bodies.At(How)[static_cast<size_t>(B) * N], *Na = &Bodies.Facing(How)[static_cast<size_t>(A) * N], *Nb = &Bodies.Facing(How)[static_cast<size_t>(B) * N];
			const Stance S = Stance::Of(M.At, M.Facing, Upright(M, Now.Up()));
			const uint32_t First = Hers2.Count();
			const double Tall = static_cast<double>(M.Tall);
			for (size_t P = 0; P < N; P += 3)
			{
				auto Mix = [&](const float* Q, const float* R, size_t K) { return static_cast<double>(Q[P + K] + (R[P + K] - Q[P + K]) * W); };
				const float Rgb[3] = { Linear(Colours[Look][P]), Linear(Colours[Look][P + 1]), Linear(Colours[Look][P + 2]) };
				Hers2.Point(S.Point(Mix(Pa, Pb, 0) * Tall, Mix(Pa, Pb, 1) * Tall, Mix(Pa, Pb, 2) * Tall), S.Way(Mix(Na, Nb, 0), Mix(Na, Nb, 1), Mix(Na, Nb, 2)), Rgb);
			}
			for (const uint32_t C : Corners[Look]) Hers2.Corners.push_back(First + C);
		}
		for (const Hose& H : All.Hoses())
		{
			Hers2.Bar(H.Line, 0.04, 0.04, 0x9C9684u, 6);
			std::vector<Jet> Wet;
			Stream(H, T, 0.0, Wet);
			for (const Jet& J : Wet) Hers2.Bar({ J.From, J.To }, J.Thick, J.Thick, 0xD4DCDEu, 5);
		}
		for (const Rope& R : All.Ropes())
		{
			const Place D = Hangs(Now.Up(), R.Side);
			const double Down = (R.Edge.Z - SeaAt(&Now, R.Edge)) / std::max(0.3, -D.Z) + 1.0;
			if (Down < 0.5) continue;
			Hers2.Bar({ R.Top, R.Edge, { R.Edge.X + D.X * Down, R.Edge.Y + D.Y * Down, R.Edge.Z + D.Z * Down } }, 0.02, 0.02, 0xA89B78u, 5);
		}

		// ---- The men in the water, their rafts, on the still sea.
		Drawn Swim;
		const LandMen::Mesh& Skin = File.Meshes[LandMen::Mid];
		std::vector<float> At(static_cast<size_t>(Skin.Points) * 3), Way(At.size());
		for (const Swimmer& W : Water)
		{
			const char* Clip = W.Doing == Swimmer::Falls ? "fall_loop" : W.Doing == Swimmer::Enters ? "enter_water" : W.Doing == Swimmer::Swims ? "swim_breast" : W.Doing == Swimmer::Holds ? "cling" : W.Seed % 4 == 0 ? "wave" : "tread";
			LandMen::Pose P;
			LandMen::RestPose(P);
			LandMen::Sample(File.Clips[static_cast<size_t>(File.ClipIndex(Clip))], static_cast<float>(W.Since), P);
			LandMen::Xform Bones[LandMen::MaxBones];
			LandMen::BoneFrames(File, P, Bones);
			LandMen::SkinMesh(Skin, Bones, At.data(), Way.data());
			const Stance S = Stance::Of(W.At, W.Facing, { 0.0, 0.0, 1.0 });
			const uint32_t First = Swim.Count();
			// (a look with a cap: the helmets go before a man jumps)
			std::vector<uint8_t> Rgb;
			std::vector<uint32_t> Not;
			LookRow Look = Looks[W.Look];
			Look.Helmet = 0;
			Bodies.Dressed(Size::Near, Look, Not, Rgb);
			const float Wet = W.Doing == Swimmer::Falls ? 1.f : 0.55f;
			for (size_t K = 0; K < At.size(); K += 3)
			{
				const float C[3] = { Linear(Rgb[K]) * Wet, Linear(Rgb[K + 1]) * Wet, Linear(Rgb[K + 2]) * Wet };
				Swim.Point(S.Point(static_cast<double>(At[K]), static_cast<double>(At[K + 1]), static_cast<double>(At[K + 2])), S.Way(static_cast<double>(Way[K]), static_cast<double>(Way[K + 1]), static_cast<double>(Way[K + 2])), C);
			}
			for (const uint32_t C : Skin.Triangles) Swim.Corners.push_back(First + C);
		}
		for (const Raft& R : Rafts)
		{
			// (a Carley float: an oval tube, its net and its ropes)
			std::vector<Place> Ring, Net;
			for (int K = 0; K <= 20; ++K)
			{
				const double A = 360.0 * Deg * K / 20.0, U = 1.45 * std::cos(A), V = 0.80 * std::sin(A), Cx = std::cos(R.Facing), Sx = std::sin(R.Facing);
				Ring.push_back({ R.At.X + U * Cx - V * Sx, R.At.Y + U * Sx + V * Cx, 0.12 });
			}
			Swim.Bar(Ring, 0.21, 0.21, 0x7F8588u, 8);
			for (int K = 2; K < 9; ++K) Swim.Bar({ Ring[static_cast<size_t>(K)], Ring[static_cast<size_t>(20 - K)] }, 0.03, 0.03, 0x8C8468u, 4);
		}
		char Name[32];
		std::snprintf(Name, sizeof(Name), "%04d", Frame);
		if (!Hers2.Write(Out + "/men." + Name) || !Swim.Write(Out + "/swim." + Name)) return 1;
		Moments << Name << " " << T << " " << Now.List << " " << Now.Trim << " " << Now.Sunk << " ";
		// (for look's shells=: each man's splash of the last six seconds, X:Y:AGE from amidships, or - where there is none)
		const char* Between = "";
		for (const auto& [Where, When] : Plunges)
		{
			if (T - When > 6.0) continue;
			Moments << Between << Where.X << ":" << Where.Y << ":" << T - When;
			Between = ",";
		}
		Moments << (*Between ? "" : "-") << "\n";
		if (Number("say", 1.0) > 0.5)
		{
			const char* Names[] = { "at posts", "on beats", "down", "going", "at the fire", "coming back", "leaving", "at the rail", "on ropes", "dead", "gone" };
			std::printf("%6.2f s:", T);
			for (const auto& D : Doing) std::printf(" %d %s,", D.second, Names[D.first]);
			std::printf(" %zu in the water, %zu hoses, %zu ropes\n", Water.size(), All.Hoses().size(), All.Ropes().size());
			for (const Hose& H : All.Hoses()) std::printf("          a nozzle at %.1f %.1f %.1f, water %.1f onto %.1f %.1f %.1f\n", H.Nozzle.X, H.Nozzle.Y, H.Nozzle.Z, H.Water, H.Onto.X, H.Onto.Y, H.Onto.Z);
		}
		++Frame;
	}
	return 0;
}
