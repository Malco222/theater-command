#pragma once

// The game's own finer ships read for the tests of Battle/SeaAboard, as the stage reads them (AAirStage::LayFine, LightGunAt;
// FShipCrews::Lay): a ship's decks' heights, her crew's posts and rails, her light guns' muzzles
// and how those that turn are mounted.

#include "Battle/LandJson.h"
#include "Battle/SeaAboard.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipTurrets.h"

#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace AboardBench
{
	/** One of her turrets: where it turns, how far, and its muzzles as it lies stowed (her own frame, metres). */
	struct BigGun
	{
		FreeEye::Vec Pivot;
		ShipTurrets::Mount Turns;
		std::vector<FreeEye::Vec> Muzzles;
	};

	struct Hull
	{
		std::string Name;
		double Long = 0.0, Beam = 0.0;
		ShipDecks::Grid Decks;
		ShipCrew::Plan Men;
		std::vector<ShipGunPlaces::Place> Guns;
		ShipGunMounts::File Mounts; // those of them that turn; empty for a ship without a measured file
		std::vector<BigGun> Turrets;
	};

	inline std::string Text(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}

	inline bool Mesh(const std::string& Path, ShipFineCore::Mesh& Out)
	{
		const std::string Packed = Text(Path);
		uint32_t Long = 0;
		const size_t Head = Packed.empty() ? 0 : ShipFineCore::PackedHead(reinterpret_cast<const uint8_t*>(Packed.data()), Packed.size(), Long);
		if (Head == 0) return false;
		std::vector<uint8_t> Raw(Long);
		uLongf Got = Long;
		return uncompress(Raw.data(), &Got, reinterpret_cast<const uint8_t*>(Packed.data()) + Head, static_cast<uLong>(Packed.size() - Head)) == Z_OK && ShipFineCore::Read(Raw.data(), Raw.size(), Out);
	}

	/** Ships: the folder Content/Models/Ships. */
	inline bool Read(const std::string& Ships, const std::string& Name, Hull& Out, std::string& Why)
	{
		ShipFineCore::Mesh Mid;
		LandJson::Json Told;
		Out.Name = Name;
		if (!Mesh(Ships + "/Fine/" + Name + ".mid.shp", Mid) || !LandJson::Parse(Text(Ships + "/Fine/" + Name + ".json"), Told, Why)) return false;
		Out.Decks = ShipDecks::Of(Mid.At.data(), Mid.At.size() / 3, Mid.Index.data(), Mid.Index.size());
		Out.Long = Told["length"].Num();
		Out.Beam = Told["beam"].Num();
		for (const LandJson::Json& One : Told["sockets"].Items)
		{
			const LandJson::Json &Called = One["name"], &At = One["at"], &Way = One["facing"];
			if (Called.Text.rfind("aa.", 0) != 0 || At.Items.size() != 3) continue;
			ShipGunPlaces::Place P;
			P.Fore = At.Items[0].Num();
			P.Right = At.Items[1].Num();
			P.Up = At.Items[2].Num();
			if (Way.Items.size() == 3)
			{
				P.WayFore = Way.Items[0].Num();
				P.WayRight = Way.Items[1].Num();
			}
			P.N = std::atoi(Called.Text.c_str() + 3);
			Out.Guns.push_back(P);
		}
		const auto Place = [](const LandJson::Json& At) { return FreeEye::Vec{ At.Items.at(0).Num(), At.Items.at(1).Num(), At.Items.at(2).Num() }; };
		for (const LandJson::Json& One : Told["turrets"].Items)
		{
			BigGun Gun;
			Gun.Pivot = Place(One["pivot"]);
			Gun.Turns = { One["rest"].Num(), One["limits"].Items.at(0).Num(), One["limits"].Items.at(1).Num() };
			for (const LandJson::Json& Muzzle : One["muzzles"].Items) Gun.Muzzles.push_back(Place(Muzzle));
			Out.Turrets.push_back(Gun);
		}
		ShipGunMounts::Read(Text(Ships + "/Mounts/" + Name + ".json"), Out.Mounts);
		return ShipCrew::ReadPlan(Text(Ships + "/Crew/" + Name + ".json"), Out.Decks, Out.Men, Why);
	}

	/** The barrels of her turrets, all laid on what lies at Bearing off her bow (degrees, clockwise), as far as each can turn;
	 * bAim: whether her guns are laid on anything (else they lie stowed). */
	inline void Barrels(const Hull& Her, double Bearing, bool bAim, std::vector<SeaSoak::Barrel>& Out)
	{
		for (const BigGun& Gun : Her.Turrets)
		{
			bool bBears = false;
			const double Off = (bAim ? ShipTurrets::WantOf(Gun.Turns, Bearing, 0.0, bBears) : 0.0) * 3.14159265 / 180.0, Way = Off + Gun.Turns.Rest * 3.14159265 / 180.0;
			for (const FreeEye::Vec& Muzzle : Gun.Muzzles)
			{
				const FreeEye::Vec Is = Muzzle - Gun.Pivot;
				Out.push_back({ Gun.Pivot + FreeEye::Vec{ Is.X * std::cos(Off) - Is.Y * std::sin(Off), Is.X * std::sin(Off) + Is.Y * std::cos(Off), Is.Z }, { std::cos(Way), std::sin(Way), 0.0 }, std::clamp(0.055 * Her.Long, 4.0, 16.0), Gun.Pivot, Gun.Turns.Rest });
			}
		}
	}

	/** The hull a ship of a battle is drawn with, read once. Null: none of the finer ones. */
	class Yard
	{
	public:
		explicit Yard(std::string InShips) : Ships(std::move(InShips)) {}
		const Hull* Of(const std::string& Class, const std::string& Nation, int Id)
		{
			const std::string Name = ShipFineCore::NameFor(Class, Nation, Id, "", [this](const std::string& Asked) { return std::filesystem::exists(Ships + "/Fine/" + Asked + ".json"); });
			if (Name.empty()) return nullptr;
			std::unique_ptr<Hull>& One = All[Name];
			if (!One)
			{
				One = std::make_unique<Hull>();
				std::string Why;
				if (!Read(Ships, Name, *One, Why)) One->Guns.clear();
			}
			return One.get();
		}

	private:
		std::string Ships;
		std::map<std::string, std::unique_ptr<Hull>> All;
	};

	using FreeEye::Vec;
	inline Vec Cross(const Vec& A, const Vec& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
	inline double Dot(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }

	/** Triangles of hers, sorted into boxes of the air so that a ray is quick. */
	struct Steel
	{
		struct Tri { Vec A, U, V; int Whose = -1; };
		uint32_t Points = 0;
		std::vector<Tri> All;
		/** The pieces of this gun of hers that turns (its place in her Mounts) are left out, and Moved is there instead: they, as it
		 * lies (Turn). */
		int Skip = -1;
		const Steel* Moved = nullptr;

		/** Her finest form without her still figures, of hers in the folder Content/Models/Ships. */
		bool Read(const std::string& Ships, const Hull& Her)
		{
			ShipFineCore::Mesh Near;
			if (!Mesh(Ships + "/Fine/" + Her.Name + ".near.shp", Near)) return false;
			Points = Near.Points;
			std::vector<std::pair<uint32_t, uint32_t>> Figures;
			for (const ShipCrew::Post& Man : Her.Men.Posts) Figures.emplace_back(Man.FirstPoint, Man.Points);
			std::sort(Figures.begin(), Figures.end());
			ShipFineCore::LeaveOut(Near, Figures);
			Take(Near, Her.Mounts);
			return true;
		}
		void Take(const ShipFineCore::Mesh& M, const ShipGunMounts::File& Guns)
		{
			// (a triangle is a gun's where all of its corners are on one of its two pieces, as ShipFineCore::SetApart has it)
			std::vector<int> Piece(M.Points, -1);
			for (size_t G = 0; G < Guns.Mounts.size() && Guns.Near == M.Points; ++G)
				for (const int Lifts : { 0, 1 })
					for (const auto& [From, Count] : Lifts ? Guns.Mounts[G].Lifts : Guns.Mounts[G].Turns)
						for (uint32_t K = From; K < From + Count; ++K) Piece[K] = static_cast<int>(G) * 2 + Lifts;
			const auto Corner = [&M](uint32_t K) { return Vec{ -M.At[K * 3], -M.At[K * 3 + 1], M.At[K * 3 + 2] }; };
			for (size_t K = 0; K + 2 < M.Index.size(); K += 3)
			{
				const Vec A = Corner(M.Index[K]), B = Corner(M.Index[K + 1]), C = Corner(M.Index[K + 2]);
				const int Of = Piece[M.Index[K]];
				All.push_back({ A, B - A, C - A, Of == Piece[M.Index[K + 1]] && Of == Piece[M.Index[K + 2]] ? Of : -1 });
			}
			Sort();
		}
		/** The two pieces of gun Which of hers, turned and lifted so. */
		Steel Turn(int Which, const ShipGunMounts::Mount& Of, const SeaAboard::Laid& As) const
		{
			Steel Out;
			ShipGunMounts::Lay Laid;
			Laid.Turn = As.Turn;
			Laid.Raise = As.Raise;
			for (const bool bLifts : { false, true })
			{
				// (her drawn frame has her bow at -X and her starboard at -Y)
				const ShipGunMounts::Stance S = ShipGunMounts::Stands(Laid, Of, bLifts);
				const Vec Q{ -S.QX, -S.QY, S.QZ }, Off{ -S.X, -S.Y, S.Z };
				const auto Goes = [&](const Vec& P) { const Vec T = Cross(Q, P) * 2.0; return P + T * S.QW + Cross(Q, T); };
				for (const Tri& One : All)
					if (One.Whose == Which * 2 + (bLifts ? 1 : 0)) Out.All.push_back({ Goes(One.A) + Off, Goes(One.U), Goes(One.V), -1 });
			}
			Out.Sort();
			return Out;
		}
		/** Metres along a ray (Way of length 1) to the first steel; Far where there is none nearer. */
		double Hit(const Vec& From, const Vec& Way, double Far) const
		{
			const double Rest = Moved ? Moved->Hit(From, Way, Far) : Far;
			if (All.empty()) return Rest;
			// from box to box along it, as far as the nearest steel met
			double Best = Rest, In = 0.0, Out = Rest;
			const double Start[3] = { From.X, From.Y, From.Z }, Dir[3] = { Way.X, Way.Y, Way.Z };
			for (int K = 0; K < 3; ++K)
			{
				const double Last = Low[K] + Many[K] * Box;
				if (std::fabs(Dir[K]) < 1e-12)
				{
					if (Start[K] < Low[K] || Start[K] > Last) return Best;
					continue;
				}
				const double A = (Low[K] - Start[K]) / Dir[K], B = (Last - Start[K]) / Dir[K];
				In = std::max(In, std::min(A, B));
				Out = std::min(Out, std::max(A, B));
			}
			if (In > Out) return Best;
			int At[3];
			double Next[3], Step[3];
			for (int K = 0; K < 3; ++K)
			{
				At[K] = std::clamp(static_cast<int>(std::floor((Start[K] + Dir[K] * In - Low[K]) / Box)), 0, Many[K] - 1);
				Step[K] = std::fabs(Dir[K]) < 1e-12 ? 1e30 : Box / std::fabs(Dir[K]);
				Next[K] = std::fabs(Dir[K]) < 1e-12 ? 1e30 : (Low[K] + (At[K] + (Dir[K] > 0.0 ? 1 : 0)) * Box - Start[K]) / Dir[K];
			}
			while (true)
			{
				const size_t Of = Place(At[0], At[1], At[2]);
				for (int I = First[Of]; I < First[Of + 1]; ++I)
				{
					const Tri& T = All[static_cast<size_t>(Lies[static_cast<size_t>(I)])];
					if (Skip >= 0 && T.Whose >= 0 && T.Whose / 2 == Skip) continue;
					const Vec Q = Cross(Way, T.V);
					const double D = Dot(T.U, Q);
					if (std::fabs(D) < 1e-12) continue;
					const Vec R = From - T.A;
					const double U = Dot(R, Q) / D;
					if (U < 0.0 || U > 1.0) continue;
					const Vec W = Cross(R, T.U);
					const double V = Dot(Way, W) / D, L = Dot(T.V, W) / D;
					if (V >= 0.0 && U + V <= 1.0 && L > 1e-6 && L < Best) Best = L;
				}
				const int K = Next[0] < Next[1] ? (Next[0] < Next[2] ? 0 : 2) : (Next[1] < Next[2] ? 1 : 2);
				if (Next[K] >= Best || Next[K] > Out) return Best;
				At[K] += Dir[K] > 0.0 ? 1 : -1;
				if (At[K] < 0 || At[K] >= Many[K]) return Best;
				Next[K] += Step[K];
			}
		}
		/** The nearest steel to a camera, metres, by rays every way. */
		double Room(const Vec& Eye) const
		{
			double Least = 3.0;
			for (int I = 0; I < 26; ++I)
			{
				const double Z = 1.0 - 2.0 * (I + 0.5) / 26.0, A = 2.399963 * I, R = std::sqrt(1.0 - Z * Z);
				Least = std::min(Least, Hit(Eye, Vec{ R * std::cos(A), R * std::sin(A), Z }, 3.0));
			}
			return Least;
		}

	private:
		static constexpr double Box = 0.6;
		double Low[3] = { 0.0, 0.0, 0.0 };
		int Many[3] = { 0, 0, 0 };
		std::vector<int> First, Lies; // (by box: where its triangles begin in Lies)
		size_t Place(int X, int Y, int Z) const { return (static_cast<size_t>(X) * static_cast<size_t>(Many[1]) + static_cast<size_t>(Y)) * static_cast<size_t>(Many[2]) + static_cast<size_t>(Z); }

		void Sort()
		{
			if (All.empty()) return;
			const auto Bounds = [](const Tri& T, double (&Least)[3], double (&Most)[3])
			{
				const Vec B = T.A + T.U, C = T.A + T.V;
				const double P[3][3] = { { T.A.X, B.X, C.X }, { T.A.Y, B.Y, C.Y }, { T.A.Z, B.Z, C.Z } };
				for (int K = 0; K < 3; ++K)
				{
					Least[K] = std::min({ P[K][0], P[K][1], P[K][2] }) - 1e-6;
					Most[K] = std::max({ P[K][0], P[K][1], P[K][2] }) + 1e-6;
				}
			};
			double High[3] = { -1e9, -1e9, -1e9 }, Least[3], Most[3];
			for (double& One : Low) One = 1e9;
			for (const Tri& T : All)
			{
				Bounds(T, Least, Most);
				for (int K = 0; K < 3; ++K)
				{
					Low[K] = std::min(Low[K], Least[K] - 0.01);
					High[K] = std::max(High[K], Most[K] + 0.01);
				}
			}
			for (int K = 0; K < 3; ++K) Many[K] = static_cast<int>((High[K] - Low[K]) / Box) + 1;
			const auto Each = [&](const Tri& T, const auto& Do)
			{
				Bounds(T, Least, Most);
				int From[3], To[3];
				for (int K = 0; K < 3; ++K)
				{
					From[K] = std::clamp(static_cast<int>((Least[K] - Low[K]) / Box), 0, Many[K] - 1);
					To[K] = std::clamp(static_cast<int>((Most[K] - Low[K]) / Box), 0, Many[K] - 1);
				}
				for (int X = From[0]; X <= To[0]; ++X)
					for (int Y = From[1]; Y <= To[1]; ++Y)
						for (int Z = From[2]; Z <= To[2]; ++Z) Do(Place(X, Y, Z));
			};
			First.assign(Place(Many[0] - 1, Many[1] - 1, Many[2] - 1) + 2, 0);
			for (const Tri& T : All) Each(T, [&](size_t Of) { ++First[Of + 1]; });
			for (size_t K = 1; K < First.size(); ++K) First[K] += First[K - 1];
			Lies.resize(static_cast<size_t>(First.back()));
			std::vector<int> Next(First.begin(), First.end() - 1);
			for (size_t N = 0; N < All.size(); ++N) Each(All[N], [&](size_t Of) { Lies[static_cast<size_t>(Next[Of]++)] = static_cast<int>(N); });
		}
	};

	/** Whether a man's face is seen from there: no steel before most of it, and no shipmate. */
	inline bool SeesFace(const Steel& Hers, const std::vector<Vec>& Heads, size_t Whose, const Vec& Eye)
	{
		const Vec& Top = Heads[Whose];
		const Vec To = Top - Eye, Way = To.Unit(), Right = Vec{ -Way.Y, Way.X, 0.0 }.Unit();
		for (size_t K = 0; K < Heads.size(); ++K)
		{
			if (K == Whose) continue;
			// (a man is a post half a metre thick up to a hand over his eyes)
			const double S = ((Heads[K].X - Eye.X) * Way.X + (Heads[K].Y - Eye.Y) * Way.Y) / std::max(Way.X * Way.X + Way.Y * Way.Y, 1e-6);
			const Vec P = Eye + Way * S;
			if (S > 0.0 && S < To.Length() - 0.2 && std::hypot(P.X - Heads[K].X, P.Y - Heads[K].Y) < 0.2 && P.Z < Heads[K].Z + 0.15) return false;
		}
		int Clear = 0;
		for (const Vec& Off : { Vec{}, Right * 0.08, Right * -0.08, Vec{ 0.0, 0.0, 0.08 } })
		{
			const Vec One = Top + Off - Eye;
			Clear += Hers.Hit(Eye, One.Unit(), One.Length()) >= One.Length() - 0.2 ? 1 : 0;
		}
		return Clear >= 3;
	}

	/** How many of a gun's men show their faces from a place at it, from the shot's first picture to its last; 0 where the camera
	 * has no room. */
	inline int FacesFrom(const SeaAboard::Her& Ship, const Steel& Hers, const SeaAboard::Crew& Men, const SeaDirector::Aboard::Stand& At)
	{
		if (!SeaAboard::HasRoom(Ship, At)) return 0;
		int Seen = 0;
		for (size_t K = 0; K < Men.Heads.size(); ++K) Seen += SeesFace(Hers, Men.Heads, K, At.Eye0) && SeesFace(Hers, Men.Heads, K, At.Eye1) ? 1 : 0;
		if (Seen == 0) return 0;
		for (const double U : { 0.0, 0.5, 1.0 })
			if (Hers.Room(At.Eye0 + (At.Eye1 - At.Eye0) * U) < 0.45) return 0;
		return std::min(Seen, 9);
	}

	/** What the picture from there is worth, 0 to 1, of which Faces show their faces: her steel close before the camera spoils it,
	 * the gun's muzzle in it and the open sea or sky behind the men make it. */
	inline double WorthOf(const Steel& Hers, const SeaAboard::Crew& Men, const SeaDirector::Aboard::Stand& At, int Faces)
	{
		constexpr int Wide = 12, Tall = 7;
		constexpr double Aspect = 1.7;
		double Close = 0.0, Open = 0.0, Muzzle = 0.0;
		for (const bool bEnd : { false, true })
		{
			const Vec Eye = bEnd ? At.Eye1 : At.Eye0, F = ((bEnd ? At.Look1 : At.Look0) - Eye).Unit(), Right = Vec{ -F.Y, F.X, 0.0 }.Unit(), Up = Cross(F, Right);
			const double Half = std::tan(0.5 * At.Lens * 3.14159265358979 / 180.0);
			double Nearest = 1e9;
			for (const Vec& Top : Men.Heads) Nearest = std::min(Nearest, (Top - Eye).Length());
			for (int I = 0; I < Wide; ++I)
				for (int J = 0; J < Tall; ++J)
				{
					const Vec Way = (F + Right * (Half * (2.0 * (I + 0.5) / Wide - 1.0)) + Up * (Half / Aspect * (2.0 * (J + 0.5) / Tall - 1.0))).Unit();
					const double Off = Hers.Hit(Eye, Way, 25.0);
					Close += Off < Nearest - 1.0 ? 0.5 / (Wide * Tall) : 0.0;
					Open += Off >= 25.0 ? 0.5 / (Wide * Tall) : 0.0;
				}
			const Vec To = Men.Muzzle + Men.Way * 0.15 - Eye;
			const double Deep = Dot(To, F);
			const bool bIn = Deep > 0.5 && std::fabs(Dot(To, Right)) < 0.96 * Half * Deep && std::fabs(Dot(To, Up)) < 0.96 * Half / Aspect * Deep;
			Muzzle += bIn && Hers.Hit(Eye, To.Unit(), To.Length()) >= To.Length() - 0.1 ? 0.5 : 0.0;
		}
		const double Share = static_cast<double>(Faces) / static_cast<double>(Men.Heads.size());
		return 0.22 * std::min(Share, 1.0) + 0.14 * std::min(Faces, 4) / 4.0 + 0.28 * std::max(0.0, 1.0 - Close / 0.30) + 0.14 * std::min(1.0, Open / 0.35) + 0.22 * Muzzle;
	}

	/** Where a ship's men stand at her side on Side half a minute after the word to leave her, as the game's own crew would, a dozen
	 * of them over it by then: from her waist and her stern, or anywhere along her, as SeaShow sends them. */
	inline std::vector<Vec> Crowd(const ShipCrew::Plan& Of, int Side, uint32_t Seed, double List)
	{
		ShipCrew::Crew Men;
		Men.Begin(Of, Seed, 0.0);
		Men.Lose(Side, false);
		Men.FromBelow(30);
		double Next = 14.0;
		for (double T = 0.1; T < 28.0; T += 0.1)
		{
			Men.Step(T, false, { 0.0, Side * std::sin(List), std::cos(List) });
			if (T < Next) continue;
			Next += 1.1;
			Seed = Seed * 1664525u + 1013904223u;
			const double Roll = static_cast<double>(Seed >> 20) / 4096.0;
			const uint32_t Way = Seed >> 8 & 3u;
			const double Along = Way == 0u ? -0.12 + 0.16 * Roll : Way == 1u ? -0.41 + 0.1 * Roll : -0.4 + 0.8 * Roll;
			ShipCrew::Place At;
			uint32_t Whose = 0;
			Men.TakeOver(Along * Of.Long, Side, 5.0, At, Whose);
		}
		std::vector<Vec> Out;
		for (const ShipCrew::Man& One : Men.Men())
			if (One.State == ShipCrew::Man::Is::AtRail && One.Side == Side) Out.push_back({ One.At.X, One.At.Y, One.At.Z });
		return Out;
	}

	/** How she lies afloat and leaning List (radians) away from Side. */
	inline SeaDirector::Aboard::Frame Leans(int Side, double List)
	{
		SeaDirector::Aboard::Frame Out;
		Out.At = Vec{ 0.0, 0.0, -1.0 };
		Out.Ahead = Vec{ 1.0, 0.0, 0.0 };
		Out.Starboard = Vec{ 0.0, std::cos(List), Side * std::sin(List) };
		Out.Up = Vec{ 0.0, -Side * std::sin(List), std::cos(List) };
		return Out;
	}

	/** The picture from off her rail (the director's lens, and level), from one moment of the shot: how many of the men are seen
	 * in it from near (Men: so many crews one after the other, the numbers for one), and what it is worth, 0 to 1. No room for the
	 * camera, or fewer than Few of them near: Near 0. */
	struct AtRail
	{
		double Near = 0.0, Worth = 0.0;
	};
	inline AtRail RailFrom(const Steel& Hers, const std::vector<std::vector<Vec>>& Men, const SeaDirector::Aboard::Frame& Lies, const SeaDirector::Aboard::Rail& Of, double Share, double Few)
	{
		constexpr int Wide = 12, Tall = 7;
		constexpr double Aspect = 1.7, Half = 0.41;
		AtRail Out;
		const Vec Eye = SeaAboard::RailEye(Lies, Of, Share), Look = Of.At + Vec{ Of.Along, 0.0, 0.0 } + Lies.Up * 0.6;
		const Vec F = (Look - Eye).Unit(), Up{ 0.0, Lies.Starboard.Z, Lies.Up.Z }, Right = Cross(Up, F).Unit(), Top = Cross(F, Right);
		// (a man counts for as much as he is large and near the picture's middle)
		double Shown = 0.0;
		for (const std::vector<Vec>& Crew : Men)
			for (const Vec& Man : Crew)
			{
				const Vec To = Man + Vec{ 0.0, 0.0, 1.45 } - Eye;
				const double Deep = Dot(To, F), Long = To.Length();
				if (Deep < 3.0 || Long > 32.0 || std::fabs(Dot(To, Right)) > 0.95 * Half * Deep || std::fabs(Dot(To, Top)) > 0.95 * Half / Aspect * Deep) continue;
				if (Hers.Hit(Eye, To.Unit(), Long) < Long - 0.35) continue;
				const double Aside = Dot(To, Right) / (Half * Deep), One = 1.0 / static_cast<double>(Men.size());
				Out.Near += Long < 17.0 ? One : 0.0;
				Shown += One * std::min(1.0, 81.0 / (Long * Long)) * (1.0 - 0.7 * Aside * Aside);
			}
		if (Out.Near < Few || Hers.Room(Eye) < 0.6) return {};
		double Close = 0.0, Open = 0.0;
		for (int I = 0; I < Wide; ++I)
			for (int J = 0; J < Tall; ++J)
			{
				const double Off = Hers.Hit(Eye, (F + Right * (Half * (2.0 * (I + 0.5) / Wide - 1.0)) + Top * (Half / Aspect * (2.0 * (J + 0.5) / Tall - 1.0))).Unit(), 25.0);
				Close += Off < 5.0 ? 1.0 / (Wide * Tall) : 0.0;
				Open += Off >= 25.0 ? 1.0 / (Wide * Tall) : 0.0;
			}
		Out.Worth = 0.65 * Shown / (Shown + 2.5) + 0.15 * std::max(0.0, 1.0 - Close / 0.25) + 0.20 * std::min(1.0, Open / 0.35);
		return Out;
	}
}
