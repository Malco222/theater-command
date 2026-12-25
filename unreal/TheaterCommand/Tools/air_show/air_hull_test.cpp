// An aircraft with painted pictures on her skin, drawn close to (release 2, 22 December 2026; the row flyB17New,
// Battle/AirHullPack.h, AIR-SCENE.md item 120). Usage:
//   air_hull_test <Content> <Source/TheaterCommand>
//   K1 her file (Content/Models/Hull/B17New.hull): read whole, its parts and pivots her model file's by name, every
//      triangle and every sheet place facing the right way, and a file cut, changed or of another making refused;
//   K2 her levels: each no further from the first than the paint on it is lifted, so no star sinks into her;
//   K3 her country's stars and her number laid on her: on her skin, as big as they were, cut fine, their places on the
//      sheet running with her own;
//   K4 a group's earned colours the same, every scheme of hers at its full step;
//   K5 her nose art's panel (Content/Data/NoseArt/panels-new.json): clear of her skin at all three levels, and over no glass;
//   K6 her guns: the finer one's to the name and the place, their travel what the show's table (Battle/AirTurretLaws.h,
//      made from the finer one's file) lets them fire in, within a few degrees, but her tail guns';
//   K7 the Unreal side read from its source: the row in the ship list, and nothing drawn or read with it off.
//   K8 what each bomber of a raid wears of her own (Battle/AirHullOwn.h): her group's letter on its square, her letters, her
//      number, her tally and her mended panels: on her skin, over no glass, none of them alike, and clear of one another.
//   K9 her body torn apart (Battle/AirHullTear.h): her parts are all of her once, each torn end at its break, what goes with
//      a wing, how it tumbles, her marks cut with her, and a dead engine's soot.
//   K10 any other aircraft in painted sheets (Battle/AirHullKinds.h, AirBattleSkins.inl): the finish and the dirt each wears,
//      its sheets' names, and from the source that the new B-17's code is as it was and nothing of it runs switched off.
//   K11 each pack of theirs in Content/Models/Hull (tools/plane-skins): its points its json's, whole at every level, and its
//      country's marks and a group's colours laid on it as on her, a marking on its own side of her alone, whole.
//   air_hull_test --lay <Content> <level> <scheme> <out> [<group> <nth> [<name>]]   her stars and a group's colours (scheme, -1 none)
//      as they are laid on her at that level, and what the nth bomber of a group wears, for a picture (tools/b17-next/look.py)
#include "Battle/AirHullPack.h"
#include "Battle/AirHullTear.h"
#include "Battle/AirHullKinds.h"
#include "Battle/AirHullOwn.h"
#include "Battle/AirFeed.h"
#include "Battle/AirLooks.h"
#include "Battle/AirNoseArt.h"
#include "Battle/AirTurret.h"
#include "Battle/AirTurretLaws.h"
#include "Battle/AirUnitColours.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace AirHullPack;

namespace
{
	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Got = "")
	{
		if (!bOk) ++Bad;
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.empty() ? "" : ": ", Got.c_str());
	}

	bool ReadAll(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Buf;
		Buf << In.rdbuf();
		Out = Buf.str();
		return true;
	}

	std::string Said(const char* Form, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Text[256];
		std::snprintf(Text, sizeof(Text), Form, A, B, C, D);
		return Text;
	}

	V3 At3(const std::vector<float>& L, size_t K) { return { L[K * 3], L[K * 3 + 1], L[K * 3 + 2] }; }
	V3 Dir(const std::vector<int16_t>& L, size_t K) { return { L[K * 4] / 32767.0, L[K * 4 + 1] / 32767.0, L[K * 4 + 2] / 32767.0 }; }
	V3 Near3(const std::vector<double>& L, size_t K) { return { L[K * 3], L[K * 3 + 1], L[K * 3 + 2] }; }

	/** How the ways a triangle's sheet place runs agree with the directions its corners carry. */
	struct Turned
	{
		double Faces = 0, FacesWrong = 0, Runs = 0, RunsWrong = 0;
	};

	void Measure(const Piece& P, Turned& T, const Hull& H, bool bB)
	{
		for (size_t K = 0; K + 2 < P.Corners.size(); K += 3)
		{
			const size_t I[3] = { P.Corners[K], P.Corners[K + 1], P.Corners[K + 2] };
			const V3 A = At3(P.At, I[0]), Ab = At3(P.At, I[1]) - A, Ac = At3(P.At, I[2]) - A;
			const V3 Up = Ab.Cross(Ac);
			const double Area = Up.Size() * 0.5;
			const V3 N = Dir(P.Out, I[0]) + Dir(P.Out, I[1]) + Dir(P.Out, I[2]);
			T.Faces += Area;
			if (Up.Dot(N) < 0.0) T.FacesWrong += Area;
			if (bB && P.Uv[I[0] * 2] < H.SquaresU && P.Uv[I[0] * 2 + 1] < H.SquaresV) continue;
			const double U1 = P.Uv[I[1] * 2] - P.Uv[I[0] * 2], V1 = P.Uv[I[1] * 2 + 1] - P.Uv[I[0] * 2 + 1];
			const double U2 = P.Uv[I[2] * 2] - P.Uv[I[0] * 2], V2 = P.Uv[I[2] * 2 + 1] - P.Uv[I[0] * 2 + 1];
			const double Det = U1 * V2 - U2 * V1;
			if (std::fabs(Det) < 1e-12) continue;
			const V3 Du = (Ab * V2 - Ac * V1) * (1.0 / Det), Dv = (Ac * U1 - Ab * U2) * (1.0 / Det);
			const V3 X = Dir(P.Along, I[0]), Nn = Dir(P.Out, I[0]);
			const V3 Y = Nn.Cross(X) * (P.Along[I[0] * 4 + 3] < 0 ? -1.0 : 1.0);
			T.Runs += Area;
			if (Du.Dot(X) <= 0.0 || Dv.Dot(Y) <= 0.0) T.RunsWrong += Area;
		}
	}

	double AreaOf(const V3& A, const V3& B, const V3& C) { return (B - A).Cross(C - A).Size() * 0.5; }

	/** What the laid paint is like: how far off her skin, how fine, and how truly its sheet places run. */
	struct Laid
	{
		double Area = 0.0, Longest = 0.0, Farthest = 0.0, Aloof = 0.0, Torn = 0.0, Backward = 0.0; // (Aloof: the area more than 2 mm off her)
	};
	Laid Look(const Ink& I, const Skin& S)
	{
		Laid L;
		for (int Kind = 0; Kind < 2; ++Kind)
		{
			const Ink::Laid& P = I.Of[Kind];
			for (size_t K = 0; K + 2 < P.Corners.size(); K += 3)
			{
				const size_t C[3] = { P.Corners[K], P.Corners[K + 1], P.Corners[K + 2] };
				const double Area = AreaOf(P.At[C[0]], P.At[C[1]], P.At[C[2]]);
				const V3 Mid = (P.At[C[0]] + P.At[C[1]] + P.At[C[2]]) * (1.0 / 3.0);
				const V3 Out = (P.Out[C[0]] + P.Out[C[1]] + P.Out[C[2]]).Unit({});
				Skin::Place Here;
				if (!S.On(Mid, Out, 0.1, Here)) continue; // (a boss: off her skin)
				L.Area += Area;
				if (Kind != Here.Kind && Here.Away > 0.01 && (Mid - Here.At).Dot(Here.Out) < 0.0) continue; // (hidden inside her: a hub in its spinner)
				L.Farthest = std::max(L.Farthest, Here.Away);
				L.Aloof += Here.Away > 0.002 ? Area : 0.0;
				for (int E = 0; E < 3; ++E) L.Longest = std::max(L.Longest, (P.At[C[(E + 1) % 3]] - P.At[C[E]]).Size());
				const double U1 = P.Uv[C[1] * 2] - P.Uv[C[0] * 2], V1 = P.Uv[C[1] * 2 + 1] - P.Uv[C[0] * 2 + 1];
				const double U2 = P.Uv[C[2] * 2] - P.Uv[C[0] * 2], V2 = P.Uv[C[2] * 2 + 1] - P.Uv[C[0] * 2 + 1];
				const double Sheet = std::sqrt(std::fabs(U1 * V2 - U2 * V1) * 0.5 / std::max(1e-12, Area));
				if (Area > 1e-6 && (Here.Kind != Kind || Sheet > Here.Sheet * 1.6 + 1e-4 || Sheet < Here.Sheet * 0.4)) L.Torn += Area;
				if ((P.At[C[1]] - P.At[C[0]]).Cross(P.At[C[2]] - P.At[C[0]]).Dot(Out) < 0.0) L.Backward += Area;
			}
		}
		return L;
	}

	/** A marking's disc as the miniatures lay one: rings of triangles on the battle's shape of her. */
	double Disc(const AirUnitColours::Mesh& Near, const V3& At, const V3& Facing, double R, Layer& On, double& AreaGiven)
	{
		const V3 Side = Facing.Cross({ 0.0, 0.0, 1.0 }).Unit({ 1.0, 0.0, 0.0 }), Up = Side.Cross(Facing).Unit({ 0.0, 0.0, 1.0 });
		std::vector<size_t> About;
		for (size_t T = 0; T + 2 < Near.Triangles.size(); T += 3)
		{
			const V3 A = Near3(Near.Points, static_cast<size_t>(Near.Triangles[T])), B = Near3(Near.Points, static_cast<size_t>(Near.Triangles[T + 1])), C = Near3(Near.Points, static_cast<size_t>(Near.Triangles[T + 2]));
			const V3 Way = NearestShares(At, A, B, C);
			if ((A * Way.X + B * Way.Y + C * Way.Z - At).Size() < R + 0.05) About.push_back(T);
		}
		double Off = 0.0;
		const auto Down = [&](double X, double Y)
		{
			const V3 P = At + Side * X + Up * Y;
			double Best = 1e9;
			V3 Found = P;
			for (const size_t T : About)
			{
				const V3 A = Near3(Near.Points, static_cast<size_t>(Near.Triangles[T])), B = Near3(Near.Points, static_cast<size_t>(Near.Triangles[T + 1])), C = Near3(Near.Points, static_cast<size_t>(Near.Triangles[T + 2]));
				if ((B - A).Cross(C - A).Dot(Facing) <= 0.0) continue;
				const V3 S = NearestShares(P, A, B, C);
				const V3 Q = A * S.X + B * S.Y + C * S.Z;
				if ((Q - P).Size() < Best) { Best = (Q - P).Size(); Found = Q; }
			}
			Off = std::max(Off, Best);
			return Painted{ Found + Facing * 0.004, Facing, { 240, 240, 240 } };
		};
		constexpr int Round = 24, Rings = 3;
		std::vector<Painted> P;
		P.push_back(Down(0.0, 0.0));
		for (int Q = 1; Q <= Rings; ++Q)
		{
			for (int K = 0; K < Round; ++K) P.push_back(Down(std::cos(K * 6.283185307 / Round) * R * Q / Rings, std::sin(K * 6.283185307 / Round) * R * Q / Rings));
		}
		const auto Lay = [&](size_t A, size_t B, size_t C)
		{
			AreaGiven += AreaOf(P[A].At, P[B].At, P[C].At);
			On.Lay(P[A], P[B], P[C]);
		};
		for (size_t K = 0; K < Round; ++K)
		{
			const size_t L = (K + 1) % Round;
			Lay(0, 1 + K, 1 + L);
			for (size_t Q = 0; Q + 1 < Rings; ++Q)
			{
				Lay(1 + Q * Round + K, 1 + (Q + 1) * Round + K, 1 + (Q + 1) * Round + L);
				Lay(1 + Q * Round + K, 1 + (Q + 1) * Round + L, 1 + Q * Round + L);
			}
		}
		return Off;
	}

	/** One of a marking's flat pieces as it is painted, seen on its own flat sheet: X up it, Y along it, in its radii. */
	struct Flat
	{
		std::vector<std::pair<double, double>> Outline;
		uint8_t Rgb[3] = { 0, 0, 0 };
		bool Holds(double X, double Y) const
		{
			bool bIn = false;
			for (size_t K = 0, L = Outline.size() - 1; K < Outline.size(); L = K++)
			{
				const auto& A = Outline[K];
				const auto& B = Outline[L];
				if ((A.second > Y) != (B.second > Y) && X < (B.first - A.first) * (Y - A.second) / (B.second - A.second) + A.first) bIn = !bIn;
			}
			return bIn;
		}
		double Edge(double X, double Y) const
		{
			double Best = 1e9;
			for (size_t K = 0, L = Outline.size() - 1; K < Outline.size(); L = K++)
			{
				const double Ax = Outline[L].first, Ay = Outline[L].second, Bx = Outline[K].first - Ax, By = Outline[K].second - Ay;
				const double T = std::clamp(((X - Ax) * Bx + (Y - Ay) * By) / (Bx * Bx + By * By), 0.0, 1.0);
				Best = std::min(Best, std::hypot(X - Ax - Bx * T, Y - Ay - By * T));
			}
			return Best;
		}
	};

	/** The star and bar as the miniatures paint it (Campaign/CampaignMiniatures.cpp, WingMarking's "USA-BAR"). */
	std::vector<Flat> StarAndBar()
	{
		const auto Bar = [](double X, double Y) { return std::vector<std::pair<double, double>>{ { -X, -Y }, { X, -Y }, { X, Y }, { -X, Y } }; };
		std::vector<std::pair<double, double>> Round, Star;
		for (int K = 0; K < 18; ++K) Round.push_back({ std::cos(K * 6.283185307 / 18.0), std::sin(K * 6.283185307 / 18.0) });
		for (int K = 0; K < 10; ++K)
		{
			const double R = K % 2 ? 0.38 : 0.95;
			Star.push_back({ std::cos(K * 3.141592654 / 5.0) * R, std::sin(K * 3.141592654 / 5.0) * R });
		}
		return { { Bar(0.3, 2.05), { 27, 42, 92 } }, { Bar(0.24, 1.98), { 242, 240, 232 } }, { Round, { 27, 42, 92 } }, { Star, { 242, 240, 232 } } };
	}

	/** Where a star and bar is, and its own axes. */
	struct Set
	{
		V3 At, Out, Up, Along;
		double R = 0.0;
	};

	/** Every star and bar of hers handed over as the game does (Battle/AirBattleHull.inl): thin slabs one on another, each
	 * with its top, its underside and its rim, every triangle facing its own way; three corners each, in the order painted.
	 * (or slabs of other shapes, and in the places of her numbers and a group's squares too) */
	std::vector<Painted> StarsGiven(const AirUnitColours::Model& M, std::vector<Set>& Sets, const std::vector<Flat>& Coats = StarAndBar(), bool bEveryPlace = false)
	{
		std::vector<Painted> All;
		std::vector<AirLooks::Vec3> Points, Facings;
		for (size_t K = 0; K < M.Near.Count(); ++K)
		{
			const V3 P = Near3(M.Near.Points, K), F = Near3(M.Near.Facings, K);
			Points.push_back({ P.X, P.Y, P.Z });
			Facings.push_back({ F.X, F.Y, F.Z });
		}
		for (const AirUnitColours::MarkPlace& K : M.Marks)
		{
			if (!bEveryPlace && (K.Tag == "#" || K.Tag == "USA-GROUP")) continue;
			for (int Way = 0; Way < (K.bBoth ? 2 : 1); ++Way)
			{
				const double Hand = Way == 0 ? 1.0 : -1.0;
				Set Q;
				Q.At = { K.At[0], K.At[1] * Hand, K.At[2] };
				Q.Out = V3{ K.Facing[0], K.Facing[1] * Hand, K.Facing[2] }.Unit({ 0.0, 1.0, 0.0 });
				Q.R = K.Radius;
				const V3 Top = std::fabs(Q.Out.Z) > 0.8 ? V3{ 1.0, 0.0, 0.0 } : V3{ 0.0, 0.0, 1.0 };
				Q.Up = (Top - Q.Out * Top.Dot(Q.Out)).Unit({ 1.0, 0.0, 0.0 });
				Q.Along = Q.Up.Cross(Q.Out);
				Sets.push_back(Q);
				// (laid flat, each coat a hair above the last, then draped on the battle's shape of her: AirLooks::Drape)
				std::vector<AirLooks::Vec3> Flats;
				const auto Put = [&](double X, double Y, double Up)
				{
					const V3 P = Q.At + Q.Up * (X * Q.R) + Q.Along * (Y * Q.R) + Q.Out * Up;
					Flats.push_back({ P.X, P.Y, P.Z });
				};
				for (size_t C = 0; C < Coats.size(); ++C)
				{
					for (size_t Side = 0; Side < 2; ++Side)
					{
						const double Up = static_cast<double>(C + Side) * 0.012 * Q.R;
						Put(0.0, 0.0, Up);
						for (const auto& P : Coats[C].Outline) Put(P.first, P.second, Up);
					}
				}
				AirLooks::Drape(Flats, 0, { Q.At.X, Q.At.Y, Q.At.Z }, { Q.Out.X, Q.Out.Y, Q.Out.Z }, Q.R, Points, M.Near.Triangles, &Facings);
				size_t Next = 0;
				const auto Take = [&]()
				{
					const AirLooks::Vec3& P = Flats[Next++];
					return V3{ P.X, P.Y, P.Z };
				};
				for (const Flat& F : Coats)
				{
					const auto Lay = [&](const V3& A, const V3& B, const V3& C, const V3& Facing)
					{
						const V3 Face = (B - A).Cross(C - A).Unit({});
						const V3 Out = Face * (Face.Dot(Facing) < 0.0 ? -1.0 : 1.0);
						for (const V3& P : { A, B, C }) All.push_back({ P, Out, { F.Rgb[0], F.Rgb[1], F.Rgb[2] } });
					};
					std::vector<V3> Lower, Upper;
					const V3 MidLow = Take();
					for (size_t K0 = 0; K0 < F.Outline.size(); ++K0) Lower.push_back(Take());
					const V3 MidHigh = Take();
					for (size_t K0 = 0; K0 < F.Outline.size(); ++K0) Upper.push_back(Take());
					for (size_t K0 = 0; K0 < Upper.size(); ++K0)
					{
						const size_t K1 = (K0 + 1) % Upper.size();
						Lay(MidLow, Lower[K0], Lower[K1], Q.Out * -1.0);
						Lay(MidHigh, Upper[K0], Upper[K1], Q.Out);
						const V3 Away = ((Upper[K0] + Upper[K1]) * 0.5 - MidHigh).Unit(Q.Up);
						Lay(Lower[K0], Lower[K1], Upper[K1], Away);
						Lay(Lower[K0], Upper[K1], Upper[K0], Away);
					}
				}
			}
		}
		WaysOf(All);
		return All;
	}

	/** In each place a type is marked (her port side's where both are), a disc and a bar laid as the game lays a marking, slabs
	 * with an inner face and a rim (a number's radius is its whole height, as PaintedNumerals has it, so the disc there has half
	 * of it): how much of what lies over her skin there is laid on it at the worst (Kept, of one), and how much is laid on skin
	 * that faces the other way (Ghost, square metres), and where. */
	void OwnSideAlone(const AirUnitColours::Model& M, const Hull& H, const Skin& S, const std::vector<AirUnitColours::MarkPlace>& Places, double& Kept, double& Ghost, std::string& Where)
	{
		std::vector<Flat> Coats = StarAndBar();
		Coats = { Coats[0], Coats[2] };
		AirUnitColours::Model One = M;
		Kept = 1.0;
		Ghost = 0.0;
		for (const AirUnitColours::MarkPlace& K : Places)
		{
			One.Marks = { K };
			One.Marks[0].bBoth = false;
			if (K.Tag == "#") One.Marks[0].Radius *= 0.5;
			std::vector<Set> Sets;
			const std::vector<Painted> All = StarsGiven(One, Sets, Coats, true);
			double Due = 0.0, Own = 0.0, Other = 0.0;
			Ink I;
			{
				Layer On(H, S, I);
				for (size_t T = 0; T + 2 < All.size(); T += 3)
				{
					On.LayMark(All[T], All[T + 1], All[T + 2], 0);
					if (All[T].Out.Dot(Sets[0].Out) < 0.5) continue;
					constexpr int Fine = 9;
					for (int A = 0; A < Fine; ++A)
					{
						for (int B = 0; B < Fine - A; ++B)
						{
							const double Sb = (A + 1.0 / 3.0) / Fine, Sc = (B + 1.0 / 3.0) / Fine;
							const V3 P = All[T].At * (1.0 - Sb - Sc) + All[T + 1].At * Sb + All[T + 2].At * Sc;
							Skin::Place Here;
							if (S.On(P, All[T].Out, 0.04, Here) && Here.Out.Dot(All[T].Out) > 0.5) Due += AreaOf(All[T].At, All[T + 1].At, All[T + 2].At) / (Fine * (Fine + 1) * 0.5);
						}
					}
				}
			}
			for (int G = 0; G < Glass; ++G)
			{
				const Ink::Laid& P = I.Of[G];
				for (size_t C = 0; C + 2 < P.Corners.size(); C += 3)
				{
					const V3 A = P.At[P.Corners[C]], B = P.At[P.Corners[C + 1]], D = P.At[P.Corners[C + 2]];
					const double Faces = (B - A).Cross(D - A).Unit({}).Dot(Sets[0].Out);
					(Faces < -0.35 ? Other : Own) += AreaOf(A, B, D);
				}
			}
			const double Share = Own / std::max(1e-9, Due);
			if (Share < Kept || Other > Ghost) Where = K.Tag + Said(" at %.2f, %.2f", K.At[0], K.At[2]);
			Kept = std::min(Kept, Share);
			Ghost = std::max(Ghost, Other);
		}
	}

	/** Each of them looked at from outside, at every level, point by point: the coat seen is the coat painted last there,
	 * and clear of the one under it. */
	void StarsSeen(const AirUnitColours::Model& M, const Hull& H, const Skin& S, double& Wrong, double& Seen, double& Closest, double& FarShare, size_t& Low, size_t& High, size_t& Given)
	{
		const std::vector<Flat> Coats = StarAndBar();
		std::vector<Set> Sets;
		const std::vector<Painted> All = StarsGiven(M, Sets);
		const std::vector<uint8_t> Under = CoatsUnder(All);
		Low = 99;
		High = 0;
		Given = Under.size();
		Ink Near, Far;
		{
			Layer On(H, S, Near), Off(H, S, Far, FarInkBend, FarInkEdge);
			for (size_t T = 0; T < Under.size(); ++T)
			{
				Low = std::min<size_t>(Low, Under[T]);
				High = std::max<size_t>(High, Under[T]);
				On.LayMark(All[T * 3], All[T * 3 + 1], All[T * 3 + 2], Under[T]);
				Off.LayMark(All[T * 3], All[T * 3 + 1], All[T * 3 + 2], Under[T]);
			}
		}
		FarShare = static_cast<double>(Far.Triangles()) / static_cast<double>(Near.Triangles());
		for (int Level = 0; Level < Levels; ++Level)
		{
			for (const Set& Q : Sets)
			{
				constexpr int Wide = 96, Tall = 48;
				struct Hit
				{
					double Up = -1e9;
					const uint8_t* Rgb = nullptr;
				};
				std::vector<std::vector<Hit>> Hits(static_cast<size_t>(Wide * Tall));
				const auto Spot = [&](int A, int B) { return std::pair<double, double>{ ((B + 0.5) / Tall * 2.0 - 1.0) * 1.05, ((A + 0.5) / Wide * 2.0 - 1.0) * 2.1 }; };
				for (const Ink::Laid& L : (Level == 0 ? Near : Far).Of)
				{
					for (size_t T = 0; T + 2 < L.Corners.size(); T += 3)
					{
						double X[3], Y[3], Z[3];
						bool bNear = true;
						for (size_t C = 0; C < 3; ++C)
						{
							const size_t K = L.Corners[T + C];
							const V3 P = L.At[K] + L.Out[K] * LiftOf(Level, L.Over[K]) - Q.At;
							X[C] = P.Dot(Q.Up) / Q.R;
							Y[C] = P.Dot(Q.Along) / Q.R;
							Z[C] = P.Dot(Q.Out);
							bNear = bNear && P.Size() < 2.5 * Q.R && L.Out[K].Dot(Q.Out) > 0.2;
						}
						const double Area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
						if (!bNear || std::fabs(Area) < 1e-12) continue;
						const int A0 = std::max(0, static_cast<int>((std::min({ Y[0], Y[1], Y[2] }) / 2.1 + 1.0) * 0.5 * Wide - 1.0)), A1 = std::min(Wide - 1, static_cast<int>((std::max({ Y[0], Y[1], Y[2] }) / 2.1 + 1.0) * 0.5 * Wide + 1.0));
						const int B0 = std::max(0, static_cast<int>((std::min({ X[0], X[1], X[2] }) / 1.05 + 1.0) * 0.5 * Tall - 1.0)), B1 = std::min(Tall - 1, static_cast<int>((std::max({ X[0], X[1], X[2] }) / 1.05 + 1.0) * 0.5 * Tall + 1.0));
						for (int B = B0; B <= B1; ++B)
						{
							for (int A = A0; A <= A1; ++A)
							{
								const auto P = Spot(A, B);
								const double W1 = ((P.first - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (P.second - Y[0])) / Area, W2 = ((X[1] - X[0]) * (P.second - Y[0]) - (P.first - X[0]) * (Y[1] - Y[0])) / Area;
								if (W1 < 0.0 || W2 < 0.0 || W1 + W2 > 1.0) continue;
								Hits[static_cast<size_t>(B * Wide + A)].push_back({ Z[0] + (Z[1] - Z[0]) * W1 + (Z[2] - Z[0]) * W2, &L.Colour[static_cast<size_t>(L.Corners[T]) * 3] });
							}
						}
					}
				}
				for (int B = 0; B < Tall; ++B)
				{
					for (int A = 0; A < Wide; ++A)
					{
						const auto P = Spot(A, B);
						const Flat* Last = nullptr;
						bool bEdge = false;
						for (const Flat& F : Coats)
						{
							if (F.Holds(P.first, P.second)) Last = &F;
							bEdge = bEdge || F.Edge(P.first, P.second) < 0.03;
						}
						if (!Last || bEdge) continue; // (within three hundredths of an edge: which side it is on is the drape's)
						Seen += 1.0;
						Hit Best;
						for (const Hit& Each : Hits[static_cast<size_t>(B * Wide + A)])
						{
							if (Each.Up > Best.Up) Best = Each;
						}
						if (!Best.Rgb || std::memcmp(Best.Rgb, Last->Rgb, 3) != 0)
						{
							Wrong += 1.0;
							continue;
						}
						for (const Hit& Each : Hits[static_cast<size_t>(B * Wide + A)])
						{
							if (std::memcmp(Each.Rgb, Best.Rgb, 3) != 0) Closest = std::min(Closest, Best.Up - Each.Up);
						}
					}
				}
			}
		}
	}

	/** How far a lighter level's outer skin stands out of the first level's, on which paint is laid (Worst, metres), and how much of it
	 * stands out farther than paint is lifted there (Over, of All, square metres). */
	void Prouder(const Hull& H, const Skin& S, int L, double& Worst, double& Over, double& All)
	{
		const Group* Body = H.Find("body");
		for (int K = 0; K < Glass; ++K)
		{
			const Piece& P = Body->Of[L][K];
			for (size_t C = 0; C + 2 < P.Corners.size(); C += 3)
			{
				const size_t I[3] = { P.Corners[C], P.Corners[C + 1], P.Corners[C + 2] };
				if (K == 1 && P.Uv[I[0] * 2] < H.SquaresU && P.Uv[I[0] * 2 + 1] < H.SquaresV) continue;
				const V3 Mid = (At3(P.At, I[0]) + At3(P.At, I[1]) + At3(P.At, I[2])) * (1.0 / 3.0);
				const double Area = AreaOf(At3(P.At, I[0]), At3(P.At, I[1]), At3(P.At, I[2]));
				Skin::Place Here;
				const V3 N = (Dir(P.Out, I[0]) + Dir(P.Out, I[1]) + Dir(P.Out, I[2])).Unit({});
				if (!S.On(Mid, N, 0.1, Here)) continue;
				const double Proud = (Mid - Here.At).Dot(Here.Out);
				All += Area;
				Worst = std::max(Worst, Proud);
				Over += Proud > InkLift[L] ? Area : 0.0;
			}
		}
	}

	void EveryMark(const AirUnitColours::Model& M, Layer& On, double& AreaGiven, double& Off)
	{
		for (const AirUnitColours::MarkPlace& K : M.Marks)
		{
			for (int Way = 0; Way < (K.bBoth ? 2 : 1); ++Way)
			{
				const double S = Way == 0 ? 1.0 : -1.0;
				Off = std::max(Off, Disc(M.Near, { K.At[0], K.At[1] * S, K.At[2] }, V3{ K.Facing[0], K.Facing[1] * S, K.Facing[2] }.Unit({ 0.0, 1.0, 0.0 }), K.Radius, On, AreaGiven));
			}
		}
	}

	/** Her group's white squares, or the triangles in their place, as the game hands them over
	 * (Campaign/CampaignMiniatures.cpp, the mark USA-GROUP): each in four by four, draped on the battle's shape of her. */
	size_t Squares(const AirUnitColours::Model& M, Layer& On, bool bTriangle = false, int Under = 0)
	{
		size_t Many = 0;
		for (const AirUnitColours::MarkPlace& K : M.Marks)
		{
			if (K.Tag != "USA-GROUP") continue;
			for (int Way = 0; Way < (K.bBoth ? 2 : 1); ++Way)
			{
				const double Hand = Way == 0 ? 1.0 : -1.0;
				const AirHullOwn::GroupShape Shape({ K.At[0], K.At[1] * Hand, K.At[2] }, { K.Facing[0], K.Facing[1] * Hand, K.Facing[2] }, K.Radius, bTriangle);
				const auto Put = [&Shape](int A, int B) { return Painted{ Shape.Point(A * 0.5 - 1.0, B * 0.25), Shape.Out, { 206, 204, 192 } }; };
				for (int A = 0; A < 4; ++A)
				{
					for (int B = 0; B < 4; ++B)
					{
						On.LayMark(Put(A, B), Put(A + 1, B), Put(A + 1, B + 1), Under);
						On.LayMark(Put(A, B), Put(A + 1, B + 1), Put(A, B + 1), Under);
						Many += 2;
					}
				}
			}
		}
		return Many;
	}

	/** The triangles a look paints, as the game hands them over (Battle/AirBattleHull.inl): all three corners earned. */
	void Earned(const AirUnitColours::Model& M, const AirUnitColours::Coat& Coat, Layer& On, double& AreaGiven, size_t& Many)
	{
		std::vector<Painted> P(M.Near.Count());
		std::vector<bool> bEarned(P.size(), false);
		for (size_t K = 0; K < P.size(); ++K)
		{
			P[K].At = Near3(M.Near.Points, K);
			P[K].Out = Near3(M.Near.Facings, K);
		}
		std::vector<int> After;
		std::vector<std::pair<int, int>> Added;
		AirUnitColours::LayTriangles(Coat, M.Near.Triangles, static_cast<int>(P.size()), static_cast<int>(P.size()), After, Added);
		for (const std::pair<int, int>& Each : Added)
		{
			const AirUnitColours::Corner& C = Coat.Cuts[static_cast<size_t>(Each.first)].Corners[static_cast<size_t>(Each.second)];
			Painted New;
			for (int I = 0; I < 3; ++I)
			{
				New.At = New.At + P[static_cast<size_t>(C.From[I])].At * C.Weight[I];
				New.Out = New.Out + P[static_cast<size_t>(C.From[I])].Out * C.Weight[I];
			}
			New.Out = New.Out.Unit({ 0.0, 0.0, 1.0 });
			New.Rgb[0] = C.Colour.R; New.Rgb[1] = C.Colour.G; New.Rgb[2] = C.Colour.B;
			P.push_back(New);
			bEarned.push_back(C.bEarned);
		}
		for (const std::pair<int, AirUnitColours::Rgb>& Each : Coat.Points)
		{
			const size_t K = static_cast<size_t>(Each.first);
			bEarned[K] = true;
			P[K].Rgb[0] = Each.second.R; P[K].Rgb[1] = Each.second.G; P[K].Rgb[2] = Each.second.B;
		}
		for (size_t T = 0; T + 2 < After.size(); T += 3)
		{
			const size_t C[3] = { static_cast<size_t>(After[T]), static_cast<size_t>(After[T + 1]), static_cast<size_t>(After[T + 2]) };
			if (!bEarned[C[0]] || !bEarned[C[1]] || !bEarned[C[2]]) continue;
			AreaGiven += AreaOf(P[C[0]].At, P[C[1]].At, P[C[2]].At);
			++Many;
			On.Lay(P[C[0]], P[C[1]], P[C[2]]);
		}
	}

	/** Her body at one level as a ray straight out from her axis meets it: such a ray stays at its own length, so her
	 * triangles are kept by the centimetres of her length they reach. */
	class Around
	{
	public:
		Around(const Group& Body, int Level, double From, double To)
		{
			for (int K = 0; K < Kinds; ++K)
			{
				const Piece& P = Body.Of[Level][K];
				for (size_t T = 0; T + 2 < P.Corners.size(); T += 3)
				{
					const Three Q{ { At3(P.At, P.Corners[T]), At3(P.At, P.Corners[T + 1]), At3(P.At, P.Corners[T + 2]) }, K == Glass };
					const double Low = std::min({ Q.P[0].X, Q.P[1].X, Q.P[2].X }), High = std::max({ Q.P[0].X, Q.P[1].X, Q.P[2].X });
					if (High < From || Low > To) continue;
					for (int C = Cut(std::max(Low, From) - 1e-5); C <= Cut(std::min(High, To) + 1e-5); ++C) At[C].push_back(Q);
				}
			}
		}
		/** The farthest out she is along the ray from her axis through P, no farther than her engines; and whether that is glass. */
		double Out(const V3& P, bool& bGlass) const
		{
			const auto Found = At.find(Cut(P.X));
			const V3 O{ P.X, 0.0, 0.0 }, D = (P - O).Unit({});
			double Best = -1.0;
			for (const Three& Q : Found == At.end() ? std::vector<Three>() : Found->second)
			{
				const V3 E1 = Q.P[1] - Q.P[0], E2 = Q.P[2] - Q.P[0], H = D.Cross(E2);
				const double Det = E1.Dot(H);
				if (std::fabs(Det) < 1e-12) continue;
				const V3 S = O - Q.P[0], R = S.Cross(E1);
				const double U = S.Dot(H) / Det, V = D.Dot(R) / Det, T = E2.Dot(R) / Det;
				if (U < -1e-9 || V < -1e-9 || U + V > 1.0 + 1e-9 || T <= 0.0 || T > 1.8 || T <= Best) continue;
				Best = T;
				bGlass = Q.bGlass;
			}
			return Best;
		}

	private:
		struct Three
		{
			V3 P[3];
			bool bGlass = false;
		};
		static int Cut(double X) { return static_cast<int>(std::floor(X * 100.0)); }
		std::map<int, std::vector<Three>> At;
	};

	AirTurret::File GunsOf(const std::string& Text)
	{
		AirTurret::File F = AirTurret::Read(Text);
		AirFeed::Json J;
		std::string Why;
		std::vector<AirTurret::Vec> Points;
		std::vector<int> Triangles;
		if (AirFeed::Parse(Text, J, Why))
		{
			const std::vector<AirFeed::Json>& P = J["near"]["points"].Items;
			for (size_t K = 0; K + 2 < P.size(); K += 3) Points.push_back(AirTurret::Vec(P[K].Num(), P[K + 1].Num(), P[K + 2].Num()));
			for (const AirFeed::Json& Each : J["near"]["triangles"].Items) Triangles.push_back(Each.Int(0));
		}
		AirTurret::Clear(F, Points, Triangles);
		return F;
	}

	int Count(const std::string& Text, const std::string& What)
	{
		int N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + 1)) ++N;
		return N;
	}
}

int main(int Argc, char** Argv)
{
	const bool bInk = (Argc == 6 || Argc == 8 || Argc == 9) && std::string(Argv[1]) == "--lay";
	if (Argc != 3 && !bInk)
	{
		std::printf("usage: air_hull_test <Content> <Source/TheaterCommand>\n");
		return 2;
	}
	const std::string Content = Argv[bInk ? 2 : 1];
	std::string File, Text, Why;
	Hull H;
	AirUnitColours::Model M;
	if (!ReadAll(Content + "/Models/Hull/B17New.hull", File) || !ReadAll(Content + "/Models/Hull/B17New.json", Text))
	{
		std::printf("  FAIL her files are not in %s/Models/Hull\n", Content.c_str());
		return 1;
	}
	const uint8_t* Bytes = reinterpret_cast<const uint8_t*>(File.data());
	const auto Began = std::chrono::steady_clock::now();
	const bool bRead = Read(Bytes, File.size(), H, Why);
	const auto Since = [](const std::chrono::steady_clock::time_point& From) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count(); };
	const double ReadTook = Since(Began);
	if (!bInk) std::printf("K1 her file\n");
	if (!bRead || !AirUnitColours::ReadModel(Text, "Hull/B17New", M, Why))
	{
		std::printf("  FAIL her files do not read: %s\n", Why.c_str());
		return 1;
	}
	const auto Making = std::chrono::steady_clock::now();
	Skin S;
	S.Make(H);
	const double SkinTook = Since(Making);
	std::string PaletteText;
	AirUnitColours::Palette Pal;
	if (!ReadAll(Content + "/Data/Air/unit-colours.json", PaletteText) || !AirUnitColours::ReadPalette(PaletteText, Pal, Why))
	{
		std::printf("  FAIL the palette does not read\n");
		return 1;
	}
	const AirUnitColours::Found F = AirUnitColours::Find(M);
	const auto LookOf = [](int Scheme)
	{
		AirUnitColours::Look L;
		L.Nation = "USA";
		L.Scheme = Scheme;
		L.Tier = 3;
		return L;
	};
	if (bInk)
	{
		const int Level = std::clamp(std::atoi(Argv[3]), 0, Levels - 1);
		Ink I;
		const int Scheme = std::atoi(Argv[4]), Coat = Scheme >= 0 ? 1 : 0; // (a group's colours lie under every mark: AirHull::Lay)
		{
			Layer On(H, S, I, Level == 0 ? InkBend : FarInkBend, Level == 0 ? InkEdge : FarInkEdge);
			double Given = 0.0;
			size_t Many = 0;
			if (Scheme >= 0) Earned(M, AirUnitColours::Paint(M, F, false, Pal, LookOf(Scheme)), On, Given, Many);
			std::vector<Set> Sets;
			const std::vector<Painted> Stars = StarsGiven(M, Sets);
			const std::vector<uint8_t> Under = CoatsUnder(Stars);
			for (size_t K = 0; K < Under.size(); ++K) On.LayMark(Stars[K * 3], Stars[K * 3 + 1], Stars[K * 3 + 2], Coat + Under[K]);
			Squares(M, On, Argc == 9 && AirHullOwn::OnTriangle(Argv[8]), Coat);
		}
		if (Argc >= 8) AirHullOwn::Lay(H, S, AirHullOwn::Of(std::atoi(Argv[6]), std::atoi(Argv[7]), Argc == 9 ? Argv[8] : ""), Coat, I, Level == 0 ? 0.0017 : FarInkBend, Level == 0 ? InkEdge : FarInkEdge);
		std::ofstream Out(Argv[5], std::ios::binary);
		for (int Kind = 0; Kind < 2; ++Kind)
		{
			const Ink::Laid& L = I.Of[Kind];
			const uint32_t Head[2] = { static_cast<uint32_t>(L.At.size()), static_cast<uint32_t>(L.Corners.size()) };
			Out.write(reinterpret_cast<const char*>(Head), sizeof(Head));
			for (size_t K = 0; K < L.At.size(); ++K)
			{
				const V3 P = L.At[K] + L.Out[K] * LiftOf(Level, L.Over[K]);
				const float Row[15] = { static_cast<float>(P.X), static_cast<float>(P.Y), static_cast<float>(P.Z), static_cast<float>(L.Out[K].X), static_cast<float>(L.Out[K].Y), static_cast<float>(L.Out[K].Z),
					static_cast<float>(L.Along[K].X), static_cast<float>(L.Along[K].Y), static_cast<float>(L.Along[K].Z), L.Side[K], L.Uv[K * 2], L.Uv[K * 2 + 1],
					static_cast<float>(L.Colour[K * 3]), static_cast<float>(L.Colour[K * 3 + 1]), static_cast<float>(L.Colour[K * 3 + 2]) };
				Out.write(reinterpret_cast<const char*>(Row), sizeof(Row));
			}
			Out.write(reinterpret_cast<const char*>(L.Corners.data()), static_cast<std::streamsize>(L.Corners.size() * 4));
		}
		return 0;
	}

	size_t Triangles[Levels] = { 0, 0, 0 };
	Turned T[Levels];
	for (const Group& G : H.Groups)
	{
		for (int L = 0; L < Levels; ++L)
		{
			for (int K = 0; K < Kinds; ++K)
			{
				Triangles[L] += G.Of[L][K].Corners.size() / 3;
				if (K != Glass) Measure(G.Of[L][K], T[L], H, K == 1);
			}
		}
	}
	Check(Triangles[0] > 200000 && Triangles[1] < Triangles[0] / 3 && Triangles[2] < Triangles[1] / 2, "three levels, each much lighter than the one before", Said("%.0f, %.0f and %.0f triangles (read in %.0f ms)", static_cast<double>(Triangles[0]), static_cast<double>(Triangles[1]), static_cast<double>(Triangles[2]), ReadTook));
	Check(H.NearPoints == M.Near.Count() && H.FarPoints == M.Far.Count(), "written with the shapes beside it", Said("%.0f and %.0f points", static_cast<double>(H.NearPoints), static_cast<double>(H.FarPoints)));
	int Astray = 0, Parts = 0;
	for (const Group& G : H.Groups)
	{
		if (G.Name == "body") continue;
		const std::string Bare = G.Name.size() > 5 && G.Name.substr(G.Name.size() - 5) == ".guns" ? G.Name : G.Name;
		bool bThere = false;
		for (const AirUnitColours::Part& P : M.Parts)
		{
			if (P.Name != Bare) continue;
			bThere = std::fabs(P.Pivot[0] - G.Pivot[0]) + std::fabs(P.Pivot[1] - G.Pivot[1]) + std::fabs(P.Pivot[2] - G.Pivot[2]) < 1e-4;
		}
		++Parts;
		Astray += bThere ? 0 : 1;
	}
	Check(Parts == 14 && Astray == 0, "two bay doors and twelve gun parts, each turning about her model file's own pivot", Said("%.0f parts, %.0f astray", Parts, Astray));
	for (int L = 0; L < Levels; ++L)
	{
		Check(T[L].FacesWrong <= T[L].Faces * 0.004, "level " + std::to_string(L) + ": her faces face out", Said("%.2f of %.0f square metres do not", T[L].FacesWrong, T[L].Faces));
		Check(T[L].RunsWrong <= T[L].Runs * 0.01, "level " + std::to_string(L) + ": her sheets run the way her corners say", Said("%.2f of %.0f square metres do not", T[L].RunsWrong, T[L].Runs));
	}
	{
		Hull Bad1;
		std::string Cut = File.substr(0, File.size() / 2), Changed = File, Other = File;
		Changed[Changed.size() / 3] = static_cast<char>(Changed[Changed.size() / 3] ^ 1);
		Other[7] = '1';
		const auto Refused = [&Bad1, &Why](const std::string& Given) { return !Read(reinterpret_cast<const uint8_t*>(Given.data()), Given.size(), Bad1, Why) && Bad1.Groups.empty() && !Why.empty(); };
		Check(Refused(Cut) && Refused(Changed) && Refused(Other) && Refused("") && Refused(std::string(100, 'T')), "cut short, changed by one bit, or of another making: refused");
		// (counts that lie, with the sum put right: never read past the file)
		std::string Lying = File;
		const uint32_t Huge = 0x7FFFFFFFu;
		std::memcpy(&Lying[44 + 60], &Huge, 4);
		const uint32_t Sum = Crc(reinterpret_cast<const uint8_t*>(Lying.data()), Lying.size() - 4);
		std::memcpy(&Lying[Lying.size() - 4], &Sum, 4);
		Check(Refused(Lying), "counts past the file's end: refused", Why);
	}

	std::printf("K2 her levels\n");
	Check(S.Count() > 30000, "her painted skin found", Said("%.0f triangles, sorted in %.0f ms", static_cast<double>(S.Count()), SkinTook));
	{
		// (every corner of the battle's shape and of each lighter level that lies on her outer skin)
		for (int L = 1; L < Levels; ++L)
		{
			double Worst = 0.0, Over = 0.0, All = 0.0;
			Prouder(H, S, L, Worst, Over, All);
			Check(Over <= All * 0.002, "level " + std::to_string(L) + " stands no prouder than paint is lifted on it", Said("%.1f mm at most, paint lifted %.1f; %.3f of %.0f square metres over", Worst * 1000.0, InkLift[L] * 1000.0, Over, All));
		}
		double Far = 0.0;
		size_t On = 0, Wide = 0, Off = 0;
		for (size_t K = 0; K < M.Near.Count(); ++K)
		{
			// (her coat's own paints, on what does not move)
			const std::string& Part = M.Parts[static_cast<size_t>(M.Near.Parts[K])].Name;
			if (M.Near.Paints[K] > 2 || H.Find(Part) || Part.rfind("prop", 0) == 0) continue;
			Skin::Place Here;
			if (!S.On(Near3(M.Near.Points, K), Near3(M.Near.Facings, K), InkReach, Here)) { ++Off; continue; }
			++On;
			Wide += Here.Away > 0.006 ? 1 : 0;
			Far = std::max(Far, Here.Away);
		}
		Check(On > 5000 && Off * 15 < On && Wide * 50 < On, "the battle's shape of her lies on the skin that is seen", Said("%.0f of its coat's points, %.0f of them more than 6 mm off (%.1f mm at most) and %.0f, plain fittings in her olive, with none near", static_cast<double>(On), static_cast<double>(Wide), Far * 1000.0, static_cast<double>(Off)));
	}

	std::printf("K3 her stars and her number\n");
	{
		Ink I;
		double Given = 0.0, Off = 0.0;
		{
			Layer On(H, S, I);
			EveryMark(M, On, Given, Off);
		}
		const Laid L = Look(I, S);
		Check(I.Off == 0 && I.OnSkin > 500, "all of them set down on her skin", Said("%.0f triangles, %.0f off it", static_cast<double>(I.OnSkin), static_cast<double>(I.Off)));
		Check(std::fabs(L.Area / Given - 1.0) < 0.01, "as big as they were", Said("%.3f square metres of %.3f", L.Area, Given));
		Check(L.Farthest < 0.0025 && L.Longest < InkEdge * 1.1, "close on her curve", Said("%.2f mm off it at most, longest edge %.3f m", L.Farthest * 1000.0, L.Longest));
		Check(L.Torn < L.Area * 0.002 && L.Backward < L.Area * 0.0002, "her sheet runs through them unbroken", Said("%.3f square metres torn, %.3f backward", L.Torn, L.Backward));
		double Wrong = 0.0, Seen = 0.0, Closest = 1e9, FarShare = 1.0;
		size_t Low = 0, High = 0, Many = 0;
		StarsSeen(M, H, S, Wrong, Seen, Closest, FarShare, Low, High, Many);
		Check(Low == 0 && High == 3, "a star and bar's four coats known for what they are, on each side and wing", Said("%.0f to %.0f under a triangle, %.0f triangles given", static_cast<double>(Low), static_cast<double>(High), static_cast<double>(Many)));
		Check(Seen > 10000.0 && Wrong <= Seen * 0.001, "every point of them the coat painted last there, at all three levels", Said("%.0f of %.0f wrong", Wrong, Seen));
		Check(Closest > 0.0002, "each coat clear of the one under it", Said("%.2f mm at the closest", Closest * 1000.0));
		Check(FarShare < 0.35, "laid coarser for her further levels", Said("%.0f in a hundred of the triangles", FarShare * 100.0));
	}

	std::printf("K4 a group's earned colours\n");
	{
		double WorstArea = 0.0, WorstTorn = 0.0, Farthest = 0.0, Aloof = 0.0, Took = 0.0, Backward = 0.0;
		size_t Most = 0, Least = SIZE_MAX, OffSkin = 0;
		const auto Start = std::chrono::steady_clock::now();
		for (int Scheme = 0; Scheme < 16; ++Scheme)
		{
			Ink I;
			double Given = 0.0;
			size_t Many = 0;
			{
				Layer On(H, S, I);
				Earned(M, AirUnitColours::Paint(M, F, false, Pal, LookOf(Scheme)), On, Given, Many);
			}
			const Laid L = Look(I, S);
			double Bosses = 0.0;
			for (int Kind = 0; Kind < 2; ++Kind)
			{
				const Ink::Laid& P = I.Of[Kind];
				for (size_t K = 0; K + 2 < P.Corners.size(); K += 3) Bosses += AreaOf(P.At[P.Corners[K]], P.At[P.Corners[K + 1]], P.At[P.Corners[K + 2]]);
			}
			WorstArea = std::max(WorstArea, std::fabs(Bosses / std::max(1e-9, Given) - 1.0));
			WorstTorn = std::max(WorstTorn, L.Torn / std::max(1e-9, L.Area));
			Farthest = std::max(Farthest, L.Farthest);
			Aloof = std::max(Aloof, L.Aloof / std::max(1e-9, L.Area));
			Backward = std::max(Backward, L.Backward / std::max(1e-9, L.Area));
			Most = std::max(Most, I.Triangles());
			Least = std::min(Least, I.Triangles());
			OffSkin = std::max(OffSkin, I.Off);
		}
		Took = Since(Start) / 16.0;
		Check(Least > 1000 && WorstArea < 0.03, "every scheme laid whole", Said("%.0f to %.0f triangles, the painted area within %.1f in a hundred", static_cast<double>(Least), static_cast<double>(Most), WorstArea * 100.0));
		Check(WorstTorn < 0.002 && Backward < 0.0002, "her sheet runs through them unbroken", Said("%.3f in a hundred torn at most, %.4f backward", WorstTorn * 100.0, Backward * 100.0));
		Check(Aloof < 0.002 && Farthest < 0.01, "close on her curve", Said("%.3f in a hundred over 2 mm off it, %.2f mm at most; %.0f triangles of her propellers' bosses left where they are; about %.0f ms a scheme here", Aloof * 100.0, Farthest * 1000.0, static_cast<double>(OffSkin), Took));
	}

	std::printf("K5 her nose art\n");
	{
		std::string Panels;
		AirNoseArt::Panel Q, Other;
		const bool bPanel = ReadAll(Content + "/Data/NoseArt/panels-new.json", Panels) && AirNoseArt::ReadPanel(Panels, "Hull/B17New", Q, Why);
		Check(bPanel && !AirNoseArt::ReadPanel(Panels, "B17Fine", Other, Why), "her panel read, and no other's in her file", Why);
		if (bPanel)
		{
			double From = 1e9, To = -1e9;
			for (const AirNoseArt::Point& P : Q.Port.Points)
			{
				From = std::min(From, P.At[0]);
				To = std::max(To, P.At[0]);
			}
			for (int L = 0; L < Levels; ++L)
			{
				const Around Skin3(*H.Find("body"), L, From, To);
				double Least = 1e9, Most = -1e9;
				size_t Many = 0, Panes = 0, None = 0;
				for (const AirNoseArt::Side* Side : { &Q.Port, &Q.Starboard })
				{
					for (size_t K = 0; K + 2 < Side->Triangles.size(); K += 3)
					{
						V3 P[3];
						for (size_t C = 0; C < 3; ++C)
						{
							const AirNoseArt::Point& Of = Side->Points[static_cast<size_t>(Side->Triangles[K + C])];
							P[C] = { Of.At[0], Of.At[1], Of.At[2] };
						}
						for (const V3& Each : { P[0], (P[0] + P[1]) * 0.5, (P[1] + P[2]) * 0.5, (P[2] + P[0]) * 0.5, (P[0] + P[1] + P[2]) * (1.0 / 3.0) })
						{
							bool bGlass = false;
							const double Skin4 = Skin3.Out(Each, bGlass);
							++Many;
							None += Skin4 < 0.0 ? 1 : 0;
							Panes += bGlass ? 1 : 0;
							const double Gap = (Each - V3{ Each.X, 0.0, 0.0 }).Size() - Skin4;
							Least = std::min(Least, Gap);
							Most = std::max(Most, Gap);
						}
					}
				}
				// (never in her; and no farther off than is a hair's breadth on the screen where that level is drawn, from 0, 24 and 75 m)
				constexpr double Loosest[Levels] = { 0.015, 0.025, 0.045 };
				Check(None == 0 && Panes == 0 && Least >= 0.0005 && Most <= Loosest[L], "level " + std::to_string(L) + ": it lies clear of her skin, over no glass", Said("%.1f to %.1f mm off her at %.0f places, %.0f over glass", Least * 1000.0, Most * 1000.0, static_cast<double>(Many), static_cast<double>(Panes)));
			}
		}
	}

	std::printf("K6 her guns\n");
	{
		const AirTurret::File Guns = GunsOf(Text);
		const std::vector<AirTurret::Placed>* const Show = AirTurret::LawsOf("B17");
		Check(Show && Show->size() == Guns.Mounts.size() && Guns.Mounts.size() == 9, "nine mounts, as the show's table has", Said("%.0f", static_cast<double>(Guns.Mounts.size())));
		std::string Off, Tight;
		double Worst = 0.0;
		for (size_t K = 0; Show && K < Guns.Mounts.size() && K < Show->size(); ++K)
		{
			const AirTurret::Mount &A = Guns.Mounts[K], &B = (*Show)[K].Is;
			if (A.Name != B.Name || A.Free() != B.Free() || !H.Find(A.Name) || (!A.Free() && !H.Find(A.Name + ".guns")) || AirTurret::HeldIn(A)) Off += " " + A.Name;
			// (what the show may fire in and the drawn gun does not reach: its barrels stop short, its tracers go on)
			double Short = 0.0;
			if (!A.bRound) Short = std::max({ 0.0, A.TrainLo - B.TrainLo, B.TrainHi - A.TrainHi });
			for (size_t S0 = 0; S0 < A.Low.size() && S0 < B.Low.size() && A.bRound; ++S0) Short = std::max({ Short, A.Low[S0] - B.Low[S0], B.High[S0] - A.High[S0] });
			if (A.Name == "flexgun.2") continue; // (a cheek gun: hers stops at 35 degrees forward, where the older one's nose let it by)
			if (A.Name == "flexgun.6") { Check(Short <= 15.0, "her tail guns stop half way to where the show's may fire", Said("%.0f degrees short", Short)); continue; }
			Worst = std::max(Worst, Short);
			if (Short > 8.0) Tight += " " + A.Name;
		}
		Check(Off.empty(), "each there, in her own meshes too, and none shut in", Off);
		Check(Tight.empty(), "the rest reach wherever the show's may fire, but a few degrees over her own back", Said("%.1f degrees short at most", Worst) + Tight);
	}

	std::printf("K8 what each bomber wears of her own\n");
	{
		// (six groups of 72 of the game's, each counted from its first: a letter a 24, and 48 of one group never one)
		std::map<std::string, int> Worn, Numbers;
		std::string Mixed;
		for (int G = 0; G < 6; ++G)
		{
			for (int N = 0; N < 72; ++N)
			{
				const AirHullOwn::Wear W = AirHullOwn::Of(G, N);
				Worn[std::string(1, W.Group) + W.Squadron + W.Letter] += 1;
				Numbers[W.Serial] += 1;
				if (W.Group != AirHullOwn::Of(G, N / 24 * 24).Group || (N >= 24 && W.Group == AirHullOwn::Of(G, N - 24).Group)) Mixed += " " + std::to_string(G) + "/" + std::to_string(N);
			}
		}
		Check(Worn.size() == 432, "no two of 432 alike in their letters", Said("%.0f, and %.0f numbers", static_cast<double>(Worn.size()), static_cast<double>(Numbers.size())));
		Check(Mixed.empty(), "each 24 under one group's letter, the next 24 under another's", Mixed);
		// (a group of the war: its own letter and its squadrons' codes on every one of 96, none alike, on its division's shape)
		std::map<std::string, int> Real, Codes;
		std::string Wrong;
		for (int N = 0; N < 96; ++N)
		{
			const AirHullOwn::Wear W = AirHullOwn::Of(1, N, "303rd Bomb Group");
			Real[W.Squadron + W.Letter] += 1;
			Codes[W.Squadron] += 1;
			if (W.Group != 'C' || !W.bTriangle || W.Serial != AirHullOwn::Of(1, N).Serial) Wrong += " " + std::to_string(N);
		}
		Check(Real.size() == 96 && Codes.size() == 4 && Codes["VK"] == 24 && Codes["BN"] == 24 && Codes["PU"] == 24 && Codes["GN"] == 24 && Wrong.empty(), "the 303rd's triangle C and its four squadrons, no two of 96 alike", Wrong);
		Check(AirHullOwn::OnTriangle("American 91st Bomb Group") && AirHullOwn::Of(0, 0, "100th Bombardment Group").Group == 'D' && !AirHullOwn::OnTriangle("390th Bomb Group") && !AirHullOwn::Named("1st Bombardment Group")
				&& !AirHullOwn::Named("VIII Bomber Command") && !AirHullOwn::Named("303rd Fighter Group") && !AirHullOwn::Named("") && !AirHullOwn::Named("Eighth Air Force"),
			"known by the number in its name; any other under a square of its own");
		// (Brian, 23 December 2026: "dont have all the planes the same levels of dirty", and of the first dozen "the bombers look
		// to dirty and mismatched now": how worn each is, by her key; no two in a row the same, and one squadron all the same)
		std::string Alike, Askew;
		float Cleanest = 9.0f, Filthiest = -9.0f, Nearest = 9.0f;
		for (int Key = 0; Key < 600; ++Key)
		{
			const AirHullOwn::Dirt& One = AirHullOwn::DirtOf[AirHullOwn::DirtFor(Key)];
			for (int Next = 1; Next <= 3; ++Next)
			{
				if (AirHullOwn::DirtFor(Key) == AirHullOwn::DirtFor(Key + Next)) Alike += " " + std::to_string(Key) + "/" + std::to_string(Key + Next);
			}
			Nearest = std::min(Nearest, std::fabs(One.Worn - AirHullOwn::DirtOf[AirHullOwn::DirtFor(Key + 1)].Worn));
			const AirHullOwn::Wear W = AirHullOwn::Of(0, Key % 72, "", Key);
			if (W.Raids < One.Raids[0] || W.Raids > One.Raids[1]) Askew += " " + std::to_string(Key);
		}
		for (const AirHullOwn::Dirt& One : AirHullOwn::DirtOf)
		{
			Cleanest = std::min(Cleanest, One.Worn);
			Filthiest = std::max(Filthiest, One.Worn);
			// (the more she is worn the more raids she has flown and the greyer her stars; none cleaner than clean; her marks'
			// ink never takes more of the dirt than there is)
			for (const AirHullOwn::Dirt& Other : AirHullOwn::DirtOf)
			{
				if (One.Worn < Other.Worn && (One.Marks <= Other.Marks || One.Raids[1] >= Other.Raids[1] || One.Through > Other.Through)) Askew += Said(" %.2f against", One.Worn) + Said(" %.2f", Other.Worn);
			}
			if (One.Worn - One.Lean < -1.1f || One.Lean < 0.0f || One.Through > 1.0f) Askew += Said(" %.2f", One.Worn);
		}
		Check(Alike.empty() && Nearest >= 0.07f, "no bomber as dirty as any of the three after her", Said("%.2f apart at least, from one to the next", Nearest) + Alike);
		Check(Cleanest >= -0.8f && Filthiest <= -0.25f && Filthiest - Cleanest >= 0.4f && Askew.empty(), "all cleaner than her sheets are painted, none spotless, her tally and her stars to match", Said("%.2f to %.2f", Cleanest, Filthiest) + Askew);
		Check(AirHullOwn::Across(0.0, -15.8) < 60 && AirHullOwn::Across(0.0, 15.8) > 195 && AirHullOwn::Across(7.0, 0.0) > AirHullOwn::Across(-12.0, 0.0) + 40 && AirHullOwn::Across(-99.0, -99.0) == 0 && AirHullOwn::Across(99.0, 99.0) == 255,
			"her place across told from tip to tip and from nose to tail");
		// (a raid of three groups of eighteen)
		size_t Coarse = 0;
		size_t Least = SIZE_MAX, Most = 0, OffSkin = 0;
		double Farthest = 0.0, Torn = 0.0, Backward = 0.0, Area = 0.0, Took = 0.0, FarOff = 0.0, FarArea = 0.0;
		std::map<std::string, int> Letters, Serials;
		for (int G = 0; G < 3; ++G)
		{
			for (int N = 0; N < 18; ++N)
			{
				const AirHullOwn::Wear W = AirHullOwn::Of(G, N);
				Letters[std::string(1, W.Group) + W.Squadron + W.Letter] += 1;
				Serials[W.Serial] += 1;
				if (N % 3 != 0) continue;
				Ink I;
				const auto Start = std::chrono::steady_clock::now();
				AirHullOwn::Lay(H, S, W, 0, I);
				Took = std::max(Took, Since(Start));
				const Laid L = Look(I, S);
				Least = std::min(Least, I.Triangles());
				Most = std::max(Most, I.Triangles());
				OffSkin += I.Off;
				Farthest = std::max(Farthest, L.Farthest);
				Torn += L.Torn;
				Backward += L.Backward;
				Area += L.Area;
				Ink Far;
				AirHullOwn::Lay(H, S, W, 0, Far, FarInkBend, FarInkEdge);
				const Laid Off = Look(Far, S);
				Coarse = std::max(Coarse, Far.Triangles());
				FarOff = std::max(FarOff, Off.Farthest);
				FarArea += Off.Area;
			}
		}
		Check(Letters.size() == 54 && Serials.size() == 54, "no two of a raid of 54 alike in their letters or their numbers", Said("%.0f and %.0f", static_cast<double>(Letters.size()), static_cast<double>(Serials.size())));
		Check(OffSkin == 0 && Least > 1000 && Most < 20000, "all of it set down on her skin", Said("%.0f to %.0f triangles, %.0f off it, %.0f ms at most here", static_cast<double>(Least), static_cast<double>(Most), static_cast<double>(OffSkin), Took));
		Check(Farthest < 0.0035, "close on her curve", Said("%.2f mm off it at most", Farthest * 1000.0));
		Check(Coarse * 4 < Most && std::fabs(FarArea / Area - 1.0) < 0.01 && FarOff < LiftOf(1, 0), "laid coarser for her further levels, no less of it, and nowhere sunk in her", Said("%.0f triangles at most, %.2f mm off her at most, %.4f of the area", static_cast<double>(Coarse), FarOff * 1000.0, FarArea / Area));
		Check(Torn < Area * 0.004 && Backward < Area * 0.0005, "her sheet runs through it unbroken", Said("%.3f square metres of %.1f torn, %.3f backward", Torn, Area, Backward));
		std::string Bare;
		for (const char* Each = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"; *Each; ++Each)
		{
			if (AirHullOwn::StrokesOf(*Each).empty()) Bare += *Each;
		}
		Check(Bare.empty(), "every letter and figure has its strokes", Bare);
		Ink Under;
		size_t Given = 0;
		{
			Layer On(H, S, Under);
			Given = Squares(M, On);
		}
		Check(Given == 96 && Under.Off == 0 && Under.OnSkin >= Given, "her group's squares on both sides of her fin and on her starboard wing", Said("%.0f triangles laid", static_cast<double>(Under.OnSkin)));
		// (Brian, 23 December 2026: "the D on the tail is wrapping around the tail and shouldnt be": all round each shape the
		// skin under it faces nearly its way, and none of it hangs past her edge)
		for (const bool bTriangle : { false, true })
		{
			double Steepest = 0.0, Past = 0.0;
			size_t Lost = 0;
			for (const AirUnitColours::MarkPlace& K : M.Marks)
			{
				if (K.Tag != "USA-GROUP") continue;
				const bool bWing = std::fabs(K.Facing[2]) > 0.8;
				for (const double Hand : { 1.0, -1.0 })
				{
					if (Hand < 0.0 && !K.bBoth) continue;
					const V3 Out = bWing ? V3{ 0.0, 0.0, 1.0 } : V3{ 0.0, Hand, 0.0 };
					const AirHullOwn::GroupShape Shape({ K.At[0], K.At[1] * Hand, K.At[2] }, Out, K.Radius, bTriangle);
					for (int Side = 0; Side < (bTriangle ? 3 : 4); ++Side)
					{
						for (int Step = 0; Step < 24; ++Step)
						{
							const double Go = Step / 24.0, Turn = 2.0 * Go - 1.0;
							const double Square[4][2] = { { Turn, 0.0 }, { 1.0, Go }, { -Turn, 1.0 }, { -1.0, 1.0 - Go } }, Three[3][2] = { { Turn, 0.0 }, { 1.0, Go }, { -1.0, 1.0 - Go } };
							const V3 Want = bTriangle ? Shape.Point(Three[Side % 3][0], Three[Side % 3][1]) : Shape.Point(Square[Side][0], Square[Side][1]);
							Skin::Place Here;
							if (!S.On(Want, Out, 0.6, Here)) { ++Lost; continue; }
							const V3 Off = Here.At - Want;
							Steepest = std::max(Steepest, std::acos(std::clamp(Here.Out.Dot(Out), -1.0, 1.0)) * 57.2958);
							const V3 Aside = Off - Out * Off.Dot(Out);
							Past = std::max(Past, std::sqrt(Aside.Dot(Aside)));
						}
					}
				}
			}
			Check(Lost == 0 && Steepest < 15.0 && Past < 0.03, bTriangle ? "a group's triangle lies flat on her, wrapped round no edge" : "a group's square lies flat on her, wrapped round no edge",
				Said("%.1f degrees at the steepest, %.0f mm past her at most, %.0f lost", Steepest, Past * 1000.0, static_cast<double>(Lost)));
		}
		// (Brian, 24 December 2026: "The C on the bomber isn't centered": every group's letter in the middle of its shape, on
		// both sides of her fin and on her wing: as much white to its left as to its right, and on her fin and on her wing its
		// top the way the triangle points. The shape's middle is the game's own, by the function that lays it.)
		{
			double Aside = 0.0, White = 1.0, Low = 1.0;
			size_t Many = 0;
			for (int Each = 0; Each < 52; ++Each)
			{
				const bool bTriangle = Each >= 26;
				AirHullOwn::Wear W;
				W.Group = static_cast<char>('A' + Each % 26);
				W.bTriangle = bTriangle;
				W.Raids = 0;
				Ink Drawn;
				AirHullOwn::Lay(H, S, W, 0, Drawn);
				for (const AirUnitColours::MarkPlace& K : M.Marks)
				{
					if (K.Tag != "USA-GROUP") continue;
					for (const double Hand : { 1.0, -1.0 })
					{
						if (Hand < 0.0 && !K.bBoth) continue;
						const AirHullOwn::GroupShape Shape({ K.At[0], K.At[1] * Hand, K.At[2] }, { K.Facing[0], K.Facing[1] * Hand, K.Facing[2] }, K.Radius, bTriangle);
						const V3 Foot = Shape.Point(0.0, 0.0);
						const double Tall = (Shape.Point(0.0, 1.0) - Foot).Dot(Shape.Up);
						double Left = 1e9, Right = -1e9, Lowest = 1e9, Highest = -1e9, Edge = 1e9;
						for (const Ink::Laid& P : Drawn.Of)
						{
							for (size_t I = 0; I < P.At.size(); ++I)
							{
								if (P.Colour[I * 3] != AirHullOwn::Dark.R || P.Colour[I * 3 + 1] != AirHullOwn::Dark.G || P.Colour[I * 3 + 2] != AirHullOwn::Dark.B) continue;
								const V3 Off = P.At[I] - Foot;
								const double U = Off.Dot(Shape.Along), V = Off.Dot(Shape.Up);
								if (std::fabs(U) > 1.5 || V < -1.0 || V > Tall + 1.0 || P.Out[I].Dot(Shape.Out) < 0.5) continue;
								Left = std::min(Left, U);
								Right = std::max(Right, U);
								Lowest = std::min(Lowest, V);
								Highest = std::max(Highest, V);
								const double Half = bTriangle ? AirHullOwn::TriHalf * (1.0 - V / Tall) : K.Radius;
								Edge = std::min(Edge, Half - std::fabs(U));
							}
						}
						if (Right < Left) continue;
						++Many;
						Aside = std::max(Aside, std::fabs(Left + Right) * 0.5);
						White = std::min(White, Edge);
						Low = std::min(Low, std::min(Lowest, Tall - Highest));
					}
				}
			}
			Check(Many == 156 && Aside < 0.02 && White > 0.09 && Low > 0.1, "every group's letter in the middle of its square and of its triangle, with white all round it",
				Said("%.0f letters, %.0f mm to one side at most, %.0f mm of white at the least beside one and %.0f over or under it", static_cast<double>(Many), Aside * 1000.0, White * 1000.0, Low * 1000.0));
			// (the game's own lines can't be run here: that they lay the shape by that function, in her file's frame, is read)
			std::string Lays;
			const bool bReads = ReadAll(std::string(Argv[2]) + "/Campaign/CampaignMiniatures.cpp", Lays);
			Check(bReads && Lays.find("AirHullOwn::GroupShape Shape({ -At.X, -At.Y, At.Z }, { -Facing.X, -Facing.Y, Facing.Z }, Mark.Radius, bGroupTriangle);") != std::string::npos
				&& Lays.find("return FVector(-P.X, -P.Y, P.Z);") != std::string::npos && Lays.find("AirHullOwn::Tri") == std::string::npos,
				"the game lays the white shape in the same frame as its letter");
		}
		for (const char* Named : { "303rd Bomb Group", "91st Bomb Group", "384th Bomb Group" })
		{
			Ink Shape, Letter;
			double Covered = 0.0;
			{
				Layer On(H, S, Shape);
				Squares(M, On, true);
			}
			Covered = Look(Shape, S).Area;
			AirHullOwn::Lay(H, S, AirHullOwn::Of(0, 1, Named), 0, Letter);
			const Laid Over = Look(Letter, S);
			const double Whole = 3.0 * AirHullOwn::TriHalf * AirHullOwn::TriTall;
			Check(Shape.Off == 0 && Letter.Off == 0 && Covered > Whole * 0.97 && Covered < Whole * 1.06 && Over.Farthest < 0.0035, std::string(Named) + ": its triangles whole on her fin, her rudder and her wing, its letters on them",
				Said("%.2f of %.2f square metres, %.0f and %.0f triangles off her", Covered, Whole, static_cast<double>(Shape.Off), static_cast<double>(Letter.Off)));
		}
	}

	std::printf("K9 her wings and her tail torn off, and a dead engine's soot\n");
	{
		using namespace AirHullTear;
		AirHullTear::Torn T3;
		const auto Tearing = std::chrono::steady_clock::now();
		Tear(H, T3);
		const double TearTook = Since(Tearing);
		const Group* const Body = H.Find("body");
		const auto AreaIn = [](const Piece& P)
		{
			double A = 0.0;
			for (size_t K = 0; K + 2 < P.Corners.size(); K += 3) A += AreaOf(At3(P.At, P.Corners[K]), At3(P.At, P.Corners[K + 1]), At3(P.At, P.Corners[K + 2]));
			return A;
		};
		for (int L = 0; L < Levels; ++L)
		{
			double WholeArea = 0.0, Together = 0.0, Strays = 0.0;
			size_t Empty = 0;
			for (int Kind = 0; Kind < Kinds; ++Kind)
			{
				WholeArea += AreaIn(Body->Of[L][Kind]);
				for (int K = 0; K < AirHullTear::Parts; ++K)
				{
					const Piece& P = T3.Of[K].Of[L][Kind];
					Together += AreaIn(P);
					for (size_t C = 0; C + 2 < P.Corners.size(); C += 3)
					{
						const V3 Mid = (At3(P.At, P.Corners[C]) + At3(P.At, P.Corners[C + 1]) + At3(P.At, P.Corners[C + 2])) * (1.0 / 3.0);
						if (PartOf(Mid) != K) Strays += AreaOf(At3(P.At, P.Corners[C]), At3(P.At, P.Corners[C + 1]), At3(P.At, P.Corners[C + 2]));
					}
				}
			}
			for (int K = 0; K < AirHullTear::Parts; ++K) Empty += T3.Of[K].Of[L][0].Corners.empty() && T3.Of[K].Of[L][1].Corners.empty() ? 1 : 0;
			for (int B = 0; B < Breaks; ++B) Empty += T3.Shows[B][0].Of[L][1].Corners.empty() || T3.Shows[B][1].Of[L][1].Corners.empty() ? 1 : 0;
			Check(std::fabs(Together / WholeArea - 1.0) < 0.0005, "level " + std::to_string(L) + ": her parts together are all of her, once", Said("%.3f square metres of %.3f", Together, WholeArea));
			Check(Strays < WholeArea * 0.002, "level " + std::to_string(L) + ": each on its own side of a break", Said("%.3f square metres over it", Strays));
			Check(Empty == 0, "level " + std::to_string(L) + ": none of her parts and no torn end empty (the engine would draw no level after it)");
		}
		{
			// (what a torn end shows lies within what was there: nothing hangs in the air beside a whole wing; broken ends and
			// cables reach over the break, no farther than a tall man)
			double Farthest = 0.0;
			size_t Most = 0;
			for (int B = 0; B < Breaks; ++B)
			{
				for (int Goes = 0; Goes < 2; ++Goes)
				{
					size_t Many = 0;
					for (int Kind = 0; Kind < Kinds; ++Kind)
					{
						const Piece& P = T3.Shows[B][Goes].Of[0][Kind];
						Many += P.Corners.size() / 3;
						for (size_t K = 0; K < P.Points(); ++K)
						{
							const V3 Q = At3(P.At, K);
							Farthest = std::max(Farthest, std::fabs((IsWing(B) ? Hand(B) * Q.Y : -Q.X) - LineOf(B)));
						}
					}
					Most = std::max(Most, Many);
				}
			}
			Check(Farthest < 2.6 && Most < 45000, "a torn end is at the break it is of", Said("%.2f m from it at most, %.0f triangles at most, all of her cut in %.0f ms on one core here", Farthest, static_cast<double>(Most), TearTook));
		}
		{
			// (what each way of coming apart takes, and which torn ends then show)
			const int Out = Lost(false, true, false, 0.28), In = Lost(true, false, false, 0.2), Back = Lost(false, false, true, 0.0);
			int Open[2] = { 0, 0 };
			for (int B = 0; B < Breaks; ++B)
			{
				Open[0] += OpenOn(B, AirHullTear::AllParts & ~Out) == 1 && OpenOn(B, Out) == 2 ? 1 : OpenOn(B, Out) != 0 || OpenOn(B, AirHullTear::AllParts & ~Out) != 0 ? 100 : 0;
				Open[1] += OpenOn(B, 1 << Middle) == 1 || B == PortOut || B == StarOut ? 1 : 100;
			}
			Check(Out == 1 << StarTip && In == ((1 << PortMid) | (1 << PortTip)) && Back == 1 << Tail && Lost(false, false, false, 0.2) == 0 && Open[0] == 1 && Open[1] == Breaks,
				"a wing parts outside its outer engine or between the two, her tail behind her waist guns, one torn end on each side");
			Check(PartOfEngine(1) == PartOf({ EngineAt[0][0], EngineAt[0][1], EngineAt[0][2] }) && PartOfEngine(2) == PartOf({ EngineAt[1][0], EngineAt[1][1], EngineAt[1][2] })
					&& PartOfEngine(3) == PartOf({ EngineAt[2][0], EngineAt[2][1], EngineAt[2][2] }) && PartOfEngine(4) == PartOf({ EngineAt[3][0], EngineAt[3][1], EngineAt[3][2] }),
				"each engine goes with the wing it is on");
			const V3 Of = Heart(T3, Out), All = Heart(T3, AirHullTear::AllParts);
			Check(PartOf(Of) == StarTip && std::fabs(All.Y) < 0.05, "a piece's weight is in the piece", Said("%.1f m out on a starboard wing's end", Of.Y));
			// (it goes on from how she stood, no jerk: turned by nothing as it parts, and slowly at first)
			double Jerk = 0.0, Fast = 0.0, Folds = 0.0;
			for (const int Mask : { Out, In, Back, 1 << Middle })
			{
				for (double Spin = 0.0; Spin <= 6.0; Spin += 0.5)
				{
					for (const bool bFlutters : { false, true })
					{
						const Swing At0 = SwingOf(Mask, bFlutters, Spin, 0.0);
						Jerk = std::max({ Jerk, std::fabs(At0.Round), std::fabs(At0.Roll), std::fabs(At0.Over) });
						for (double Age = 0.0; Age < 90.0; Age += 0.25)
						{
							const Swing A = SwingOf(Mask, bFlutters, Spin, Age), C = SwingOf(Mask, bFlutters, Spin, Age + 0.05);
							Fast = std::max({ Fast, std::fabs(C.Round - A.Round) / 0.05, std::fabs(C.Roll - A.Roll) / 0.05, std::fabs(C.Over - A.Over) / 0.05 });
						}
					}
				}
			}
			Folds = SwingOf(Out, true, 3.0, 1.0).Roll;
			Check(Jerk < 1e-9 && Fast < 4.6 && Folds < -0.7 && SwingOf(In, true, 3.0, 1.0).Roll > 0.7, "it leaves her as she stood, its tip folding up, and never turns faster than the eye can follow",
				Said("%.0f degrees a second at most, %.0f degrees up after a second", Fast * 57.2958, -Folds * 57.2958));
		}
		{
			// (the paint laid over her, her stars and her own letters, cut the same way: none lost, none on two)
			Ink I;
			{
				Layer On(H, S, I);
				double Given = 0.0, Off = 0.0;
				EveryMark(M, On, Given, Off);
			}
			AirHullOwn::Lay(H, S, AirHullOwn::Of(0, 3), 0, I);
			std::vector<Ink> Cut(static_cast<size_t>(AirHullTear::Parts));
			TearInk(I, Cut.data());
			const auto InkArea = [](const Ink& Of)
			{
				double A = 0.0;
				for (const Ink::Laid& L : Of.Of)
				{
					for (size_t K = 0; K + 2 < L.Corners.size(); K += 3) A += AreaOf(L.At[L.Corners[K]], L.At[L.Corners[K + 1]], L.At[L.Corners[K + 2]]);
				}
				return A;
			};
			double Together = 0.0;
			Ink Joined;
			for (const Ink& Each : Cut)
			{
				Together += InkArea(Each);
				Join(Joined, Each);
			}
			Check(std::fabs(Together / InkArea(I) - 1.0) < 0.0005 && std::fabs(InkArea(Joined) / InkArea(I) - 1.0) < 0.0005, "her stars and letters cut with her, none lost", Said("%.3f square metres of %.3f", Together, InkArea(I)));
			Check(Cut[Tail].Triangles() > 0 && Cut[PortTip].Triangles() > 0 && Cut[StarTip].Triangles() > 0, "a torn wing and a torn tail carry their own");
		}
		{
			size_t Most[Levels] = { 0, 0, 0 };
			double Wrong = 0.0, Off = 0.0;
			bool bGrows = true;
			for (int E = 1; E <= 4; ++E)
			{
				double Was = 0.0;
				for (const double Share : { 0.35, 0.7, 1.0 })
				{
					Group G;
					Soot(H, E, Share, G);
					double Darker = 0.0;
					for (int L = 0; L < Levels; ++L)
					{
						size_t Many = 0;
						for (int Kind = 0; Kind < Glass; ++Kind)
						{
							const Piece& P = G.Of[L][Kind];
							Many += P.Corners.size() / 3;
							for (size_t K = 0; K < P.Points(); K += 7)
							{
								const V3 Q = At3(P.At, K);
								if (PartOf(Q) != PartOfEngine(E)) Wrong += 1.0;
								Skin::Place Here;
								if (L == 0 && S.On(Q, {}, 0.3, Here)) Off = std::max(Off, Here.Away);
							}
							for (size_t K = 0; L == 0 && K + 2 < P.Corners.size(); K += 3)
							{
								Darker += AreaOf(At3(P.At, P.Corners[K]), At3(P.At, P.Corners[K + 1]), At3(P.At, P.Corners[K + 2])) * (1.0 - P.Colour[static_cast<size_t>(P.Corners[K]) * 4] / 255.0);
							}
						}
						Most[L] = std::max(Most[L], Many);
						bGrows = bGrows && Many > 0;
					}
					bGrows = bGrows && Darker > Was;
					Was = Darker;
				}
			}
			Check(bGrows && Most[0] < 45000 && Most[1] < 12000 && Most[2] < 4000, "a dead engine's soot at every level, darker the longer it has been building", Said("%.0f, %.0f and %.0f triangles at most", static_cast<double>(Most[0]), static_cast<double>(Most[1]), static_cast<double>(Most[2])));
			Check(Wrong == 0.0, "all of it on the part its engine goes with", Said("%.0f places are not", Wrong));
			(void)Off;
		}
		{
			// (the flight core's word for what has gone: each of its falls says it of the aircraft and of the piece)
			std::string Show, ShowHead;
			ReadAll(std::string(Argv[2]) + "/Battle/AirShow.cpp", Show);
			ReadAll(std::string(Argv[2]) + "/Battle/AirShow.h", ShowHead);
			Check(Count(Show, "Small.back().Part = ") == 4 && Count(Show, "Small.back().PartAt = ") == 3 && Count(Show, "C.Gone |= ") == 2 && Count(Show, "P.Gone = C.Gone;") == 1 && Count(ShowHead, "int Gone = 0;") == 2,
				"a wing, a tail and a breaking up say which part it is");
		}
	}

	std::printf("K7 the Unreal side\n");
	{
		const std::string Source = Argv[2];
		std::string Battle, Own, Rules, Ship, Marks, Art, Head;
		const bool bSource = ReadAll(Source + "/Battle/AirBattle.cpp", Battle) && ReadAll(Source + "/Battle/AirBattleHull.inl", Own) && ReadAll(Source + "/Battle/LandLive.cpp", Rules)
			&& ReadAll(Source + "/Release2Ship.cpp", Ship) && ReadAll(Source + "/Battle/AirBattleMarks.cpp", Marks) && ReadAll(Source + "/Battle/AirBattleNoseArt.cpp", Art) && ReadAll(Source + "/Battle/AirBattle.h", Head);
		Check(bSource, "the source read");
		const size_t Shipped = Ship.find("{ TEXT(\"flyB17New\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyB17New\"), true, TEXT(\"ON: ");
		Check(Count(Rules, "TEXT(\"TheaterAirNoB17New\"), false, TEXT(\"TheaterAirB17New\") }") == 1 && Shipped != std::string::npos, "the row shipped ON in the ship list, off on the card without it");
		Check(Count(Own, "if (!FLandLive::RuleNow(TEXT(\"flyB17New\")))") == 1 && Count(Own, "HullInks.Add(") == 2 && Count(Own, "State->B17NewOn = 1;") == 1 && Count(Own, "AirShow::SetNewB17(true);") == 1 && Count(Battle, "SetNewB17(true)") == 0
				&& Own.find("State->B17NewOn = 1;") > Own.find("HullInks.Add(Pane);") && Own.find("AirHull::Read(") > Own.find("RuleNow(TEXT(\"flyB17New\"))"),
			"off: her files not opened, no ink made, and the finer one's file the B-17's");
		Check(Count(Battle, "AirShow::SetNewB17(false);") == 1 && Battle.find("AirShow::SetNewB17(false);") < Battle.find("B17NewRead();"), "an earlier battle's word forgotten before the row is read");
		Check(Count(Battle, "Made->bHull = HullHang(Key, Mesh, *Made);") == 1 && Count(Battle, "if (!Made->bHull)\n") == 1 && Count(Battle, "&& !Made->bHull; ++K)") == 2 && Count(Head, "bool bHull = false;") == 1,
			"her near shape's own sections made wherever her meshes are not hung");
		Check(Count(Marks, "Made.bHull && (Made.bNear || !bSkinMarks) && HullStrikes(Made, Loose)") == 1, "strikes laid on her own skin only where she wears it");
		Check(Count(Art, "const bool bNew = S.B17NewOn == 1;") == 1 && Count(Art, "panels-new.json") == 2, "her nose art's panel read only while she flies");
		const size_t TornShipped = Ship.find("{ TEXT(\"flyTornOff\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyTornOff\"), true, TEXT(\"ON: Brian's card of 23 Dec 2026, ");
		Check(Count(Rules, "TEXT(\"TheaterAirNoTornOff\"), false, TEXT(\"TheaterAirTornOff\") }") == 1 && TornShipped != std::string::npos, "torn wings and tails: the row off in the rules card, ON in the ship list by Brian's card");
		Check(Count(Own, "RuleNow(TEXT(\"flyTornOff\")) ? 1 : 0;") == 1 && Own.find("RuleNow(TEXT(\"flyTornOff\"))") > Own.find("State->B17NewOn = 1;") && Count(Own, "State->TornOffOn = 0;") == 3
				&& Count(Own, "State->TornOffOn != 1") == 3 && Count(Own, "AirHull::TearAside(") == 1 && Count(Battle, "TearAside(") == 0
				&& Own.find("State->TornOffOn != 1 || State->B17NewOn != 1") < Own.find("AirHull::TearAside(") && Count(Own, "HullTearReady();") == 1 && Count(Battle, "HullTearReady();") == 1 && Count(Battle, "HullTearBegin();") == 1
				&& Count(Battle, "HullTorn(*Lit, P)") == 1 && Count(Battle, "if (HullPiece(T, At))") == 1,
			"off: she is not cut, nothing of hers is drawn torn, and every piece is drawn as before");
	}

	std::printf("K10 any other aircraft in painted sheets\n");
	{
		const AirHullKinds::Finish Plain = AirHullKinds::FinishOf("Bf109"), Silver = AirHullKinds::FinishOf("MustangBare");
		std::string Head;
		ReadAll(std::string(Argv[2]) + "/Battle/AirHull.h", Head);
		char Looks[160];
		std::snprintf(Looks, sizeof(Looks), "float Floor = %.2ff, Spec = %.2ff, Tone = %.1ff, Marks = %.2ff, Through = %.1ff;", static_cast<double>(Plain.Floor), static_cast<double>(Plain.Spec), static_cast<double>(Plain.Tone), static_cast<double>(Plain.Marks), static_cast<double>(Plain.Through));
		Check(Count(Head, Looks) == 1, "paint as flat as the new B-17's, by her own numbers", Looks);
		Check(Silver.Floor < Plain.Floor && Silver.Floor > 0.3f && Silver.Spec > Plain.Spec && Silver.Tone == Plain.Tone, "bare metal still shines, dully");
		// (how far across: hers as it was, whatever the other's reach is the same law on its own body)
		const Group* Body = H.Find("body");
		const double Hers = AirHullKinds::HalfOf(Body->Low, Body->High);
		Check(Hers > 23.0 && Hers < 25.0 && AirHullKinds::RunsOf(24.0) == 5.3, "her reach by the law the others' is measured by", Said("%.2f m, 24 by her own", Hers));
		int Off = 0;
		for (double X = -14.0; X <= 10.0; X += 0.37)
		{
			for (double Y = -16.0; Y <= 16.0; Y += 0.41)
			{
				const int Old = static_cast<int>(std::lround(std::clamp((Y + 0.55 * X + 24.0) / 48.0, 0.0, 1.0) * 255.0));
				Off += AirHullOwn::Across(X, Y) == Old && AirHullOwn::Across(X, Y, 24.0) == Old ? 0 : 1;
			}
		}
		Check(Off == 0, "each place on the new B-17 as far across her as before");
		const float Low[3] = { -5.6f, -5.6f, -1.2f }, High[3] = { 3.9f, 5.6f, 2.0f };
		const double Half = AirHullKinds::HalfOf(Low, High);
		Check(std::fabs(Half - 8.4) < 1e-5 && AirHullKinds::RunsOf(Half) > 1.8 && AirHullKinds::RunsOf(Half) < 1.9 && AirHullKinds::RunsOf(3.0) == 1.5
				&& AirHullOwn::Across(0.0, -5.6, Half) < 50 && AirHullOwn::Across(0.0, 5.6, Half) > 205 && AirHullOwn::Across(3.9, 0.0, Half) > AirHullOwn::Across(-5.6, 0.0, Half) + 60,
			"a fighter's dirt comes and goes over as many metres as hers, and is not all on one side", Said("%.2f times over %.1f m", AirHullKinds::RunsOf(Half), Half * 2.0));
		// (the shares of flyPlaneGrit's dirt and the looks that go with them: 0 the most worn, 1 the freshest)
		std::set<int> Used(std::begin(AirHullKinds::LookOf), std::end(AirHullKinds::LookOf));
		bool bOrder = Used.size() == static_cast<size_t>(AirGrit::OwnMany) && *Used.begin() >= 0 && *Used.rbegin() < AirHullOwn::Dirts;
		for (int Share = 0; Share < AirGrit::OwnMany && bOrder; ++Share)
		{
			const AirHullOwn::Dirt& Each = AirHullKinds::DirtOf(Share);
			bOrder = Each.Worn <= AirHullKinds::DirtOf(0).Worn && Each.Worn >= AirHullKinds::DirtOf(1).Worn;
		}
		Check(bOrder && AirHullKinds::DirtOf(0).Worn > AirHullKinds::DirtOf(1).Worn + 0.3f, "five looks of the B-17s' own dozen, the most worn and the freshest where the far shape's are");
		Check(AirHullKinds::SheetName("Bf109", "A", "Colour", "GER") == "T_Bf109_A_Colour_GER" && AirHullKinds::SheetName("MustangBare", "A", "Finish") == "T_MustangBare_A_Finish", "its sheets' names, a nation's own colours too");
		Check(AirHullKinds::MayWear("Bf109") && AirHullKinds::MayWear("DauntlessFine") && !AirHullKinds::MayWear("Hull/B17New") && !AirHullKinds::MayWear("Fighter") && !AirHullKinds::MayWear("Bomber") && !AirHullKinds::MayWear("BomberFine") && !AirHullKinds::MayWear(""),
			"any file but the new B-17's and the stand-ins may wear them");
		Check(AirHullKinds::LaidKey("Bf109:GER|shade80|grit12345|glass|skin") == "Bf109:GER|shade80|glass|skin" && AirHullKinds::LaidKey("Bf109:GER|skin|grit12") == "Bf109:GER|skin" && AirHullKinds::LaidKey("Zero:JPN|skin") == "Zero:JPN|skin",
			"what is laid on its skin laid once for every share of the dirt");
		// (each her own number, item 138: by her own in the battle, whose groups' run on from one another)
		int Twice = 0, Close = 99, Least = 99, Greatest = 0;
		for (int Key = 0; Key < 600; ++Key)
		{
			const int Its = AirHullKinds::NumberFor(Key);
			Least = std::min(Least, Its);
			Greatest = std::max(Greatest, Its);
			for (int Next = 1; Next < 99; ++Next) Twice += AirHullKinds::NumberFor(Key + Next) == Its ? 1 : 0;
			for (int Next = 1; Next < 3; ++Next) Close = std::min(Close, std::abs(AirHullKinds::NumberFor(Key + Next) - Its));
		}
		Check(Twice == 0 && Least == 1 && Greatest == 99 && Close >= 20 && AirHullKinds::NumberFor(-1) == AirHullKinds::NumberFor(0),
			"a number of her own, 1 to 99: no two alike of any 99 aircraft, and those side by side " + std::to_string(Close) + " apart or more");

		const std::string Source = Argv[2];
		std::string Battle, Skins, Own, Lights, Colours, State;
		Check(ReadAll(Source + "/Battle/AirBattle.cpp", Battle) && ReadAll(Source + "/Battle/AirBattleSkins.inl", Skins) && ReadAll(Source + "/Battle/AirBattleHull.inl", Own) && ReadAll(Source + "/Battle/AirBattleUnitColours.cpp", Colours)
				&& ReadAll(Source + "/Battle/AirBattleUnitColours.inl", Lights) && ReadAll(Source + "/Battle/AirBattleState.h", State), "the source read");
		std::string CardRules, ShipList;
		Check(ReadAll(Source + "/Battle/LandLive.cpp", CardRules) && ReadAll(Source + "/Release2Ship.cpp", ShipList) && Count(CardRules, "{ TEXT(\"flyPlaneSkins\"), TEXT(\"Painted aircraft\"), ") == 1 && Count(CardRules, "TEXT(\"TheaterAirNoPlaneSkins\"), false, TEXT(\"TheaterAirPlaneSkins\") }") == 1
				&& Count(ShipList, "{ TEXT(\"flyPlaneSkins\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyPlaneSkins\"), true, TEXT(\"ON: Brian's card of 23 Dec 2026, 'Add the repainted planes'") == 1,
			"the row, off on the card and on in the ship list since Brian's yes");
		const size_t Asks = Skins.find("TSharedPtr<AAirBattle::FSkinSet> AAirBattle::SkinFor(");
		Check(Count(State, "int PlaneSkinsOn = 0;") == 1 && Count(Skins, "State->PlaneSkinsOn != 1 || !Name.Split(") == 1 && Skins.find("State->PlaneSkinsOn != 1 || !Name.Split(") > Asks && Skins.find("State->PlaneSkinsOn != 1 || !Name.Split(") < Skins.find("SkinKindFor(Kind)", Asks)
				&& Count(Skins, "State->PlaneSkinsOn = FLandLive::RuleNow(TEXT(\"flyPlaneSkins\")) ? 1 : 0;") == 1 && Skins.find("RuleNow(TEXT(\"flyPlaneSkins\"))") < Skins.find("if (State->PlaneSkinsOn != 1)"),
			"off: no pack and no sheet of any other aircraft opened");
		Check(Count(Battle, "const bool bSkin = !bStandIn && SkinFor(Name).IsValid();") == 1 && Count(Battle, "ShapeKey += TEXT(\"|skin\");") == 1 && Count(Battle, "Near.Skin = bSkin ? Name : FString();") == 1
				&& Count(Battle, "TGuardValue<bool> Dirtied(FMiniatureMesh::bPlaneGrit, bGrit && !bSkin);") == 1 && Battle.find("TGuardValue<bool> Dirtied(") < Battle.find("Far.Sculpted(Kind, Whose,"),
			"a painted type's shape a key of its own, its near points without the far shape's dirt; any other's as before");
		Check(Battle.find("Made->bHull = Made->bHull || SkinHang(Key, Mesh, *Made);") > Battle.find("Made->bHull = HullHang(Key, Mesh, *Made);") && Count(Battle, "SkinHang(") == 1 && Count(Battle, "SkinFly(*Lit, Mesh, P, Away);") == 1 && Count(Battle, "SkinPaint(") == 2 && Count(Battle, "SkinTick();") == 1
				&& Count(Battle, "if (!Shape.Skin.IsEmpty())\n") == 1 && Count(Lights, "Near.Kind.StartsWith(TEXT(\"Hull/\")) || !Near.Skin.IsEmpty() ? &Near.Earned : nullptr") == 1 && Count(Colours, "!bFar && S.PlaneSkinned.count(S.UnitColoursKind) > 0;") == 1,
			"hung where the new B-17 is not, with its glass, its marks and its group's colours on its own skin");
		std::string Figures;
		Check(ReadAll(Source + "/Campaign/CampaignMiniatures.cpp", Figures) && Count(Figures, "Numbers.Add(FNumberAt{ First, Vertices.Num(), Where, Out, High });") == 1 && Count(Figures, "for (const FNumberAt& Each : Model.Numbers)") == 1
				&& Count(Battle, "for (const FMiniatureMesh::FNumberAt& Each : Made.Numbers)") == 1 && Count(Skins, "Earned, Marks, false);") == 1 && Count(Skins, "AirHullKinds::NumberFor(Key), Number);") == 1
				&& Count(Battle, "SkinAhead(*Lit, P, Away);") == 1 && Count(Own, "SkinNumber(Key, Want);") == 1 && Count(Own, "HullPaintOf(*Near, static_cast<int32>(Pack->Hull.NearPoints), Earned, Marks);") == 1,
			"her own number where the type's stands, the type's left out of what they share, asked for before she comes near");
		// (what only she has stays hers: none of it asks for any other's shape, and hers are asked for by her own file alone)
		Check(Count(Own, "Near->Kind == HullKind && Near->Fit == 1.0") == 1 && Count(Own, "AirHull::MeshOf(this, Part, Frame, Inks);") == 1 && Count(Own, "AirHull::Lay(Pack, AirHull::FFrame{ Near->Middle, UnitsPerMetre }, MoveTemp(Earned), MoveTemp(Marks), State->TornOffOn == 1)") == 1
				&& Count(Own, "SkinShapeOf(") == 5 && Count(Own, "Made.Skin.IsValid() ? AirParts::SkinShapeOf(Made.Shape) : AirParts::HullShapeOf(Made.Shape)") == 4,
			"her letters, her soot and her torn wings the new B-17's alone, and her meshes made as before");
		Check(Count(Skins, "Ink->SetScalarParameterValue(TEXT(\"InkPlain\"), 1.0f);") == 1 && Count(Own, "InkPlain") == 0 && Count(Battle, "InkPlain") == 0 && Count(Skins, "K < AirParts::HullPainted ? Of->Look : Laid") == 1,
			"what is laid on them is flat paint, worn by the sheet's dirt alone; on the new B-17 as before");
		Check(Count(Battle, "if (bSkin && !bHang && !bFighter && Near.Racked.Points.Num() == 0)") == 1 && Count(Battle, "else if ((Near->Doors.Num() == 2 || !Near->Skin.IsEmpty()) && Near->Racked.Triangles.Num() > 0)") == 1 && Count(Battle, "else if (Made->bHull && !Made->bBay && Mesh->GetNumSections() > 4)") == 1,
			"a bomb slung under one is drawn whether or not the row \"flyBombLook\" hangs the real one there");
	}

	std::printf("K11 their packs\n");
	{
		std::vector<std::string> Packs;
		for (const std::filesystem::directory_entry& Each : std::filesystem::directory_iterator(Content + "/Models/Hull"))
		{
			if (Each.path().extension() == ".hull" && Each.path().stem() != "B17New") Packs.push_back(Each.path().stem().string());
		}
		std::sort(Packs.begin(), Packs.end());
		std::printf("       %zu there\n", Packs.size());
		for (const std::string& Kind : Packs)
		{
			std::string Held, Written, Note;
			Hull Its;
			AirUnitColours::Model Json;
			const bool bPack = ReadAll(Content + "/Models/Hull/" + Kind + ".hull", Held) && Read(reinterpret_cast<const uint8_t*>(Held.data()), Held.size(), Its, Note) && ReadAll(Content + "/Models/" + Kind + ".json", Written) && AirUnitColours::ReadModel(Written, Kind, Json, Note);
			const Group* Trunk = bPack ? Its.Find("body") : nullptr;
			Check(bPack && Trunk && AirHullKinds::MayWear(Kind) && Its.NearPoints == Json.Near.Count() && Its.FarPoints == Json.Far.Count(), Kind + ": read, for the file as it is", Note);
			if (!Trunk) continue;
			Skin On;
			On.Make(Its);
			bool bWhole = true;
			for (int L = 0; L < Levels; ++L) bWhole = bWhole && !Trunk->Of[L][0].Corners.empty() && !Trunk->Of[L][Glass].Corners.empty();
			double Proudest = 0.0, Prouds = 0.0;
			for (int L = 1; L < Levels; ++L)
			{
				double Worst = 0.0, Over = 0.0, All = 0.0;
				Prouder(Its, On, L, Worst, Over, All);
				Proudest = std::max(Proudest, Worst / InkLift[L]);
				Prouds = std::max(Prouds, Over / std::max(1e-9, All));
			}
			Check(bWhole && Prouds < 0.002, Kind + ": skin and panes at every level, none prouder than paint is lifted", Said("%.2f of the lift at most", Proudest));
			if (!Json.Marks.empty())
			{
				Ink I;
				double Given = 0.0, Off = 0.0;
				{
					Layer Lay(Its, On, I);
					EveryMark(Json, Lay, Given, Off);
				}
				const Laid L = Look(I, On);
				Check(I.Off == 0 && std::fabs(L.Area / Given - 1.0) < 0.02 && L.Farthest < 0.004 && L.Torn < L.Area * 0.002 && L.Backward < L.Area * 0.0002, Kind + ": its country's marks whole on its skin",
					Said("%.3f square metres of %.3f, %.2f mm off it at most, %.0f triangles off it", L.Area, Given, L.Farthest * 1000.0, static_cast<double>(I.Off)));
			}
			if (!Json.Marks.empty())
			{
				double Kept = 1.0, Ghost = 0.0;
				std::string Where;
				std::vector<AirUnitColours::MarkPlace> At = Json.Marks;
				if (Kind == "Zero")
				{
					// (and where her number was until 24 December 2026: over her tailplane's root, a ledge that once cost a
					// marking beside it a strip)
					for (const AirUnitColours::MarkPlace& K : Json.Marks) if (K.Tag == "#") At.push_back(K);
					At.back().At[0] = -3.35;
					At.back().At[1] = 0.328;
					At.back().At[2] = 0.015;
					At.back().Tag = "the number's old place";
				}
				OwnSideAlone(Json, Its, On, At, Kept, Ghost, Where);
				// (laid at her nearest skin, not straight in, a Wellington's number kept 93.8: a line stayed bare beside each rib)
				Check(Kept > 0.985 && Ghost < 0.0005, Kind + ": each marking laid whole on its own side of her, and none of it on the other", Said("%.1f in a hundred of it at the worst, %.1f square centimetres on the other side; ", Kept * 100.0, Ghost * 1e4) + Where);
			}
			// (one scheme of each pattern: the rest differ in colour alone)
			const AirUnitColours::Found Places = AirUnitColours::Find(Json);
			std::set<std::string> Patterns;
			double WorstArea = 0.0, WorstTorn = 0.0, Farthest = 0.0;
			size_t OffSkin = 0;
			for (int Scheme = 0; Scheme < 16; ++Scheme)
			{
				const AirUnitColours::Look Worn = LookOf(Scheme);
				const AirUnitColours::Scheme* Row = Pal.Of(Worn.Nation, Scheme);
				if (!Row || !Patterns.insert(Row->Pattern).second) continue;
				Ink I;
				double Given = 0.0;
				size_t Many = 0;
				{
					Layer Lay(Its, On, I);
					Earned(Json, AirUnitColours::Paint(Json, Places, false, Pal, Worn), Lay, Given, Many);
				}
				if (Many == 0) continue;
				const Laid L = Look(I, On);
				double All = 0.0;
				for (int K = 0; K < Glass; ++K)
				{
					const Ink::Laid& P = I.Of[K];
					for (size_t C = 0; C + 2 < P.Corners.size(); C += 3) All += AreaOf(P.At[P.Corners[C]], P.At[P.Corners[C + 1]], P.At[P.Corners[C + 2]]);
				}
				WorstArea = std::max(WorstArea, std::fabs(All / Given - 1.0));
				WorstTorn = std::max(WorstTorn, L.Torn / std::max(1e-9, L.Area));
				Farthest = std::max(Farthest, L.Farthest);
				OffSkin = std::max(OffSkin, I.Off);
			}
			Check(WorstArea < 0.03 && WorstTorn < 0.005 && Farthest < 0.01, Kind + ": a group's colours whole on it", Said("the area within %.1f in a hundred, %.2f mm off it at most, %.0f triangles off it", WorstArea * 100.0, Farthest * 1000.0, static_cast<double>(OffSkin)));
		}
	}
	std::printf(Bad == 0 ? "air_hull_test: all well\n" : "air_hull_test: %d FAILED\n", Bad);
	return Bad == 0 ? 0 : 1;
}
