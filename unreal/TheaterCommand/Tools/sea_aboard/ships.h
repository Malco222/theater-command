#pragma once

// The game's own finer ships read for the tests of Battle/SeaAboard, as the stage reads them (AAirStage::LayFine, LightGunAt;
// FShipCrews::Lay): a ship's decks' heights, her crew's posts and rails, and her light guns' muzzles.

#include "Battle/LandJson.h"
#include "Battle/SeaAboard.h"
#include "Battle/ShipFineCore.h"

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
	struct Hull
	{
		std::string Name;
		double Long = 0.0, Beam = 0.0;
		ShipDecks::Grid Decks;
		ShipCrew::Plan Men;
		std::vector<ShipGunPlaces::Place> Guns;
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
		return ShipCrew::ReadPlan(Text(Ships + "/Crew/" + Name + ".json"), Out.Decks, Out.Men, Why);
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

	/** Her finest form without her still figures: her steel, sorted into squares of the deck so that a ray is quick. */
	struct Steel
	{
		Steel() = default;
		/** Of hers in the folder Content/Models/Ships. */
		bool Read(const std::string& Ships, const Hull& Her)
		{
			ShipFineCore::Mesh Near;
			if (!Mesh(Ships + "/Fine/" + Her.Name + ".near.shp", Near)) return false;
			Points = Near.Points;
			std::vector<std::pair<uint32_t, uint32_t>> Figures;
			for (const ShipCrew::Post& Man : Her.Men.Posts) Figures.emplace_back(Man.FirstPoint, Man.Points);
			std::sort(Figures.begin(), Figures.end());
			ShipFineCore::LeaveOut(Near, Figures);
			Take(Near);
			return true;
		}
		uint32_t Points = 0;
		struct Tri { Vec A, U, V; };
		std::vector<Tri> All;
		std::map<std::pair<int, int>, std::vector<int>> At; // by squares of a metre
		static int Of(double X) { return static_cast<int>(std::floor(X)); }

		void Take(const ShipFineCore::Mesh& M)
		{
			const auto Corner = [&M](uint32_t K) { return Vec{ -M.At[K * 3], -M.At[K * 3 + 1], M.At[K * 3 + 2] }; };
			for (size_t K = 0; K + 2 < M.Index.size(); K += 3)
			{
				const Vec A = Corner(M.Index[K]), B = Corner(M.Index[K + 1]), C = Corner(M.Index[K + 2]);
				const int N = static_cast<int>(All.size());
				All.push_back({ A, B - A, C - A });
				for (int X = Of(std::min({ A.X, B.X, C.X })); X <= Of(std::max({ A.X, B.X, C.X })); ++X)
					for (int Y = Of(std::min({ A.Y, B.Y, C.Y })); Y <= Of(std::max({ A.Y, B.Y, C.Y })); ++Y) At[{ X, Y }].push_back(N);
			}
		}
		/** Metres along a ray (Way of length 1) to the first steel; Far where there is none nearer. */
		double Hit(const Vec& From, const Vec& Way, double Far) const
		{
			double Best = Far;
			std::pair<int, int> Was{ 1 << 30, 0 };
			for (double S = 0.0; S <= Far + 0.1; S += 0.1)
			{
				const Vec P = From + Way * S;
				const std::pair<int, int> Now{ Of(P.X), Of(P.Y) };
				if (Now == Was) continue;
				Was = Now;
				const auto Found = At.find(Now);
				if (Found == At.end()) continue;
				for (const int K : Found->second)
				{
					const Tri& T = All[static_cast<size_t>(K)];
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
			}
			return Best;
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

	/** Metres of her that lie outside a place at a rail: next to nothing at her side, more at a rail up on her superstructure. */
	inline double Inside(const ShipCrew::RailPlace& At) { return At.Edge - std::fabs(At.At.Y); }

	/** Where a ship's men stand at her side on Side half a minute after the word to leave her, before any has gone over: as the
	 * game's own crew would. Those at the rails of her superstructure, with deck still outside them, are not among these. */
	inline std::vector<Vec> Crowd(const ShipCrew::Plan& Of, int Side, uint32_t Seed, double List)
	{
		ShipCrew::Crew Men;
		Men.Begin(Of, Seed, 0.0);
		Men.Lose(Side, false);
		Men.FromBelow(30);
		for (double T = 0.1; T < 25.0; T += 0.1) Men.Step(T, false, { 0.0, Side * std::sin(List), std::cos(List) });
		std::vector<Vec> Out;
		const std::vector<ShipCrew::RailPlace>& Rail = Of.Rails[Side > 0 ? 1 : 0];
		for (const ShipCrew::Man& One : Men.Men())
			if (One.State == ShipCrew::Man::Is::AtRail && One.Side == Side
				&& std::any_of(Rail.begin(), Rail.end(), [&One](const ShipCrew::RailPlace& R) { return R.Row == 0 && Inside(R) < 1.2 && std::hypot(R.At.X - One.At.X, R.At.Y - One.At.Y) < 1.6 && std::fabs(R.At.Z - One.At.Z) < 0.5; }))
				Out.push_back({ One.At.X, One.At.Y, One.At.Z });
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
				Shown += One * std::min(1.0, 10.0 / Long) * (1.0 - 0.7 * Aside * Aside);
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
		Out.Worth = 0.65 * std::min(1.0, Shown / 11.0) + 0.15 * std::max(0.0, 1.0 - Close / 0.25) + 0.20 * std::min(1.0, Open / 0.35);
		return Out;
	}
}
