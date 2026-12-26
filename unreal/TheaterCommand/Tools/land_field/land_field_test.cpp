// The land battle's ground in the cloud (Battle/LandField, no engine): builds the ground of a recorded land battle as
// the game will, times it, counts what it laid, checks that what is drawn and what At() answers agree, and (with a
// folder for pictures) paints it with the small software painter in land_field_picture.cpp: a soldier's eye in a hedged
// field toward the village, 30 m up over the bocage toward the village, and the whole field from above.
//
// Usage: land_field_test <recording.json> [picture folder]
// The recording's men are its ways: tanks 2 m either side, guns and lorries 1.6 m, men half a metre.

#include "Battle/LandCarpet.h"
#include "Battle/LandShade.h"
#include "Battle/LandCrater.h"
#include "Battle/LandField.h"
#include "Battle/LandDay.h"
#include "Battle/LandGrass.h"
#include "Battle/LandScape.h"
#include "Battle/LandTrench.h"
#include "Battle/LandTree.h"
#include "land_field_picture.h"
#include "Battle/LandWeather.h"
#include "weather_fall_picture.h"

#include <array>
#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

namespace
{
	// ------------------------------------------------------------------ a small JSON reader (the recording only)

	struct Json
	{
		enum Kind
		{
			Null,
			Bool,
			Number,
			String,
			Array,
			Object
		} K = Null;
		double N = 0.0;
		bool B = false;
		std::string S;
		std::vector<Json> A;
		std::vector<std::string> Names; // an object's keys, and beside them its values (a vector of pairs of an incomplete type fails under clang)
		std::vector<Json> Values;

		const Json* Get(const std::string& Key) const
		{
			for (size_t I = 0; I < Names.size(); ++I)
				if (Names[I] == Key) return &Values[I];
			return nullptr;
		}
		double Num(const std::string& Key, double Else) const
		{
			const Json* J = Get(Key);
			return J && J->K == Number ? J->N : Else;
		}
	};

	struct Reader
	{
		const std::string& T;
		size_t P = 0;
		void Space()
		{
			while (P < T.size() && (T[P] == ' ' || T[P] == '\n' || T[P] == '\r' || T[P] == '\t')) ++P;
		}
		bool Value(Json& Out)
		{
			Space();
			if (P >= T.size()) return false;
			const char C = T[P];
			if (C == '{')
			{
				Out.K = Json::Object;
				++P;
				Space();
				if (P < T.size() && T[P] == '}')
				{
					++P;
					return true;
				}
				for (;;)
				{
					Json Key;
					Space();
					if (!Text(Key.S)) return false;
					Space();
					if (P >= T.size() || T[P] != ':') return false;
					++P;
					Out.Names.push_back(Key.S);
					Out.Values.emplace_back();
					if (!Value(Out.Values.back())) return false;
					Space();
					if (P < T.size() && T[P] == ',')
					{
						++P;
						continue;
					}
					if (P < T.size() && T[P] == '}')
					{
						++P;
						return true;
					}
					return false;
				}
			}
			if (C == '[')
			{
				Out.K = Json::Array;
				++P;
				Space();
				if (P < T.size() && T[P] == ']')
				{
					++P;
					return true;
				}
				for (;;)
				{
					Out.A.emplace_back();
					if (!Value(Out.A.back())) return false;
					Space();
					if (P < T.size() && T[P] == ',')
					{
						++P;
						continue;
					}
					if (P < T.size() && T[P] == ']')
					{
						++P;
						return true;
					}
					return false;
				}
			}
			if (C == '"')
			{
				Out.K = Json::String;
				return Text(Out.S);
			}
			if (T.compare(P, 4, "true") == 0)
			{
				Out.K = Json::Bool;
				Out.B = true;
				P += 4;
				return true;
			}
			if (T.compare(P, 5, "false") == 0)
			{
				Out.K = Json::Bool;
				P += 5;
				return true;
			}
			if (T.compare(P, 4, "null") == 0)
			{
				P += 4;
				return true;
			}
			char* End = nullptr;
			Out.N = std::strtod(T.c_str() + P, &End);
			if (End == T.c_str() + P) return false;
			Out.K = Json::Number;
			P = static_cast<size_t>(End - T.c_str());
			return true;
		}
		bool Text(std::string& Out)
		{
			if (P >= T.size() || T[P] != '"') return false;
			++P;
			while (P < T.size() && T[P] != '"')
			{
				if (T[P] == '\\' && P + 1 < T.size())
				{
					++P;
					const char E = T[P];
					Out += E == 'n' ? '\n' : E == 't' ? '\t' : E == 'u' ? '?' : E;
					if (E == 'u') P += 4;
					++P;
					continue;
				}
				Out += T[P++];
			}
			++P;
			return true;
		}
	};

	double Seconds(std::chrono::steady_clock::time_point Since)
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now() - Since).count();
	}

	int Failures = 0;
	void Check(bool bOk, const char* What, const std::string& Detail)
	{
		std::printf("  %s  %s%s%s\n", bOk ? "ok  " : "FAIL", What, Detail.empty() ? "" : ": ", Detail.c_str());
		if (!bOk) ++Failures;
	}
	std::string Fmt(const char* F, double A = 0.0, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Buf[256];
		std::snprintf(Buf, sizeof(Buf), F, A, B, C, D);
		return Buf;
	}

	const char* const BaseNames[] = { "ShrubA", "ShrubB", "ShrubC", "Bramble", "Oak", "Elm", "Ash", "Beech", "Pollard", "Apple", "Gate", "Well", "Cart", "Khata", "Chimney", "Pole", "Wattle", "Sweep", "Haystack", "Birch", "Kit0", "Kit1", "Kit2", "Kit3", "Kit4", "Kit5", "Kit6", "Kit7", "Kit8", "Kit9", "Kit10", "Kit11", "Kit12", "Kit13", "Kit14", "Kit15", "Kit16", "Kit17", "Kit18", "Kit19", "Kit20", "Kit21", "Kit22", "Kit23", "Kit24", "Kit25", "Kit26", "Kit27", "Kit28", "Kit29", "Kit30", "Kit31", "Kit32", "Kit33", "Kit34", "Kit35", "Kit36", "Kit37", "Kit38", "Kit39", "Kit40", "Kit41", "Kit42", "Kit43", "Kit44", "Kit45", "Kit46", "Kit47", "Kit48", "Kit49", "Kit50", "Kit51", "Kit52", "Kit53", "Kit54", "Kit55", "Kit56", "Kit57", "Kit58", "Kit59", "Kit60", "Kit61", "Kit62", "Kit63", "Haycock", "Tuft", "TallGrass", "Wheat", "Poppies", "Flowers", "Stone", "Fern", "Stubble", "Sward", "Trodden", "Stalks", "Rosette", "Reed", "Beet", "Clut0", "Clut1", "Clut2", "Clut3", "Clut4", "Clut5", "Clut6", "Clut7", "Clut8", "Clut9", "Clut10", "Clut11", "Clut12", "Clut13", "Clut14" };
	static_assert(sizeof(BaseNames) / sizeof(BaseNames[0]) == static_cast<size_t>(LandField::Base::Count), "a name for every base");
	const char* const DrawnNames[] = { "pasture", "crop", "woods", "rough", "works", "village", "yard", "lane", "bank", "floor", "wall", "water", "marsh", "beyond" };

	/** The highest triangle of a mesh over a place, seen from above (NaN where none). */
	double MeshTop(const LandField::Mesh& M, double X, double Y)
	{
		double Best = std::nan("");
		for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3)
		{
			const float* A = &M.Positions[M.Triangles[T] * 3];
			const float* B = &M.Positions[M.Triangles[T + 1] * 3];
			const float* C = &M.Positions[M.Triangles[T + 2] * 3];
			const double Den = (B[1] - C[1]) * (A[0] - C[0]) + (C[0] - B[0]) * (A[1] - C[1]);
			if (std::fabs(Den) < 1e-9) continue;
			const double L1 = ((B[1] - C[1]) * (X - C[0]) + (C[0] - B[0]) * (Y - C[1])) / Den;
			const double L2 = ((C[1] - A[1]) * (X - C[0]) + (A[0] - C[0]) * (Y - C[1])) / Den;
			const double L3 = 1.0 - L1 - L2;
			if (L1 < -1e-7 || L2 < -1e-7 || L3 < -1e-7) continue;
			const double Z = L1 * A[2] + L2 * B[2] + L3 * C[2];
			if (std::isnan(Best) || Z > Best) Best = Z;
		}
		return Best;
	}

	/** The normal the drawn mesh is lit by at a place, seen from above: its highest triangle's points' normals, mixed by
	 * where the place is in it (as the card draws it); false where no triangle is. */
	bool MeshUp(const LandField::Mesh& M, double X, double Y, double& OutZ, double Out[3])
	{
		bool bFound = false;
		for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3)
		{
			const uint32_t Ia = M.Triangles[T], Ib = M.Triangles[T + 1], Ic = M.Triangles[T + 2];
			const float* A = &M.Positions[Ia * 3];
			const float* B = &M.Positions[Ib * 3];
			const float* C = &M.Positions[Ic * 3];
			const double Den = (B[1] - C[1]) * (A[0] - C[0]) + (C[0] - B[0]) * (A[1] - C[1]);
			if (std::fabs(Den) < 1e-9) continue;
			const double L1 = ((B[1] - C[1]) * (X - C[0]) + (C[0] - B[0]) * (Y - C[1])) / Den;
			const double L2 = ((C[1] - A[1]) * (X - C[0]) + (A[0] - C[0]) * (Y - C[1])) / Den;
			const double L3 = 1.0 - L1 - L2;
			if (L1 < -1e-7 || L2 < -1e-7 || L3 < -1e-7) continue;
			const double Z = L1 * A[2] + L2 * B[2] + L3 * C[2];
			if (bFound && Z <= OutZ) continue;
			bFound = true;
			OutZ = Z;
			double Len = 0.0;
			for (int K = 0; K < 3; ++K)
			{
				Out[K] = L1 * M.Normals[Ia * 3 + K] + L2 * M.Normals[Ib * 3 + K] + L3 * M.Normals[Ic * 3 + K];
				Len += Out[K] * Out[K];
			}
			Len = std::sqrt(std::max(Len, 1e-12));
			for (int K = 0; K < 3; ++K) Out[K] /= Len;
		}
		return bFound;
	}
	/** The angle, degrees, between a point's normal (unit) in a mesh and a unit normal. */
	double DegreesOff(const LandField::Mesh& M, size_t I, const double Up[3])
	{
		const double D = M.Normals[I * 3] * Up[0] + M.Normals[I * 3 + 1] * Up[1] + M.Normals[I * 3 + 2] * Up[2];
		return std::acos(std::clamp(D, -1.0, 1.0)) * 57.29577951308232;
	}

	double Pctl(std::vector<double> V, double Q)
	{
		if (V.empty()) return 0.0;
		std::sort(V.begin(), V.end());
		return V[std::min(V.size() - 1, static_cast<size_t>(Q * static_cast<double>(V.size())))];
	}

	/** The inland Balkans' villages are the west's, whitewashed under red tile: no izba and no khata. */
	bool BalkanVillage(const LandField::Field& F) { return F.Tried("climate") && LandScape::InlandBalkans(F.Lat, F.Lon); }

	/** What the buildings, walls and bridges are made of (the trial "wallwork"): said of every point of theirs, and only with
	 * the word. And beside the lanes ("worndown") the ground a man sees is the one the marks and paths are laid on: their
	 * verges, no groove. */
	void CheckWalls(const LandField::Field& F, const LandField::Ground& G)
	{
		size_t Points = 0, Said = 0, Odd = 0, Unsaid = 0;
		double Where[3] = { 0.0, 0.0, 0.0 }; // (the first point of no stuff)
		for (const LandField::Tile& Ti : G.Tiles())
		{
			const LandField::Mesh& M = Ti.Built;
			Points += M.Points();
			Said += M.Marks.size();
			for (size_t I = 0; I < M.Marks.size(); ++I)
			{
				const uint8_t Of = M.Marks[I];
				if (Of == LandField::OfNone)
				{
					if (Unsaid++ == 0)
						for (size_t K = 0; K < 3; ++K) Where[K] = static_cast<double>(M.Positions[I * 3 + K]);
				}
				else if (Of % 8 != 4 || Of > LandField::OfWattle) ++Odd;
			}
		}
		// (a house's zinc gutters, pipes and dark window panes are of none: 24 points in a thousand in the Ardennes' stone villages)
		if (F.Tried("wallwork") && !F.bNoWalls)
			Check(Said == Points && Odd == 0 && Unsaid * 33 <= Points, "every point built is of a stuff the walls' surface knows",
			      Fmt("%.0f points, %.0f of none, %.0f odd", static_cast<double>(Points), static_cast<double>(Unsaid), static_cast<double>(Odd))
			          + (Unsaid > 0 ? Fmt("; the first at %.1f %.1f %.1f", Where[0], Where[1], Where[2]) : std::string()));
		else Check(Said == 0, "no stuff said of what is built: the word is off", "");
		// (and what stands on the field a copy at a time: every house, and whatever else its kit says men built)
		int Houses = 0, Dumb = 0, Told = 0, Broken = 0;
		size_t Near = 0;
		for (int K = 0; K < static_cast<int>(LandField::Base::Count); ++K)
		{
			const LandField::Base B = static_cast<LandField::Base>(K);
			const LandField::BaseMesh& M = G.BaseOf(B);
			if (G.Instances(B).empty() || M.Near.Empty()) continue;
			const bool bHouse = M.Class == LandField::BaseMesh::Draw::House;
			Houses += bHouse ? 1 : 0;
			Dumb += bHouse && M.Near.Marks.empty() ? 1 : 0;
			if (bHouse && M.Near.Marks.empty() && F.Tried("wallwork")) std::printf("    %s says nothing of what it is made of\n", M.Name.c_str());
			Told += M.Near.Marks.empty() ? 0 : 1;
			for (const LandField::Mesh* One : { &M.Near, &M.Mid, &M.Far })
			{
				Near += One == &M.Near && bHouse ? One->Tris() * G.Instances(B).size() : 0;
				if (One->Marks.empty()) continue;
				if (One->Marks.size() != One->Points()) ++Broken;
				for (const uint8_t Of : One->Marks) Broken += Of != LandField::OfNone && (Of % 8 != 4 || Of > LandField::OfWattle) ? 1 : 0;
			}
		}
		if (F.Tried("wallwork") && !F.bNoWalls)
			Check(Dumb == 0 && Broken == 0, "every house says what it is made of, point by point",
			      Fmt("%.0f kinds of house, %.0f that say nothing, %.0f faults", static_cast<double>(Houses), static_cast<double>(Dumb), static_cast<double>(Broken)) + Fmt("; %.0f triangles near, all of them", static_cast<double>(Near)));
		else Check(Told == 0, "no house says what it is made of: the word is off", "");
		if (!F.Tried("worndown") || G.SnowLying() > 0.0) return;
		int Asked = 0, Apart = 0;
		double Worst = 0.0;
		for (const std::vector<std::pair<double, double>>& L : G.Lanes())
		{
			for (size_t K = 5; K + 1 < L.size() && Asked < 600; K += 23)
			{
				const double DX = L[K + 1].first - L[K].first, DY = L[K + 1].second - L[K].second, Long = std::max(1e-6, std::hypot(DX, DY));
				for (const double Off : { -8.0, -6.5, -5.3, 5.3, 6.5, 8.0 })
				{
					const double X = L[K].first - DY / Long * Off, Y = L[K].second + DX / Long * Off;
					if (X < 1.0 || Y < 1.0 || X > F.Width() - 1.0 || Y > F.Depth() - 1.0) continue;
					LandField::Drawn What = LandField::Drawn::Beyond;
					G.HeightAt(X, Y, &What);
					if (What != LandField::Drawn::Pasture && What != LandField::Drawn::Crop) continue;
					// (the highest that is drawn there; a verge along a tile's edge lies in the tile beside it)
					double Z = -1e9;
					for (const LandField::Tile& Ti : G.Tiles())
					{
						double Here = 0.0, Up[3];
						if (X > Ti.X0 - 12.0 && Y > Ti.Y0 - 12.0 && X < Ti.X1 + 12.0 && Y < Ti.Y1 + 12.0 && MeshUp(Ti.Near, X, Y, Here, Up)) Z = std::max(Z, Here);
					}
					if (Z < -1e8) continue;
					++Asked;
					const double Over = Z - G.DrawnZ(X, Y);
					// (a cattle path lies up to 4 cm over it; a wall's or a bank's foot, higher, is not this one's to say)
					// (nor an avenue's own shoulder: marks and paths take the higher of the lattice and the ground that is walked on)
					const bool bApart = Over < -0.03 || (Over > 0.06 && Over < 0.4 && std::fabs(Z - G.HeightAt(X, Y, &What)) > 0.04);
					Apart += bApart ? 1 : 0;
					if (bApart && std::getenv("LAND_FIELD_LANES")) std::printf("    %.2f m apart at %.1f, %.1f, %.1f m from a lane's middle\n", Over, X, Y, Off);
					if (Over < 0.4 && (bApart || Over < 0.06)) Worst = std::max(Worst, std::fabs(Over));
				}
			}
		}
		Check(Asked == 0 || Apart * 40 <= Asked, "beside the lanes the ground drawn is the one that marks and paths are laid on, no groove between",
		      Fmt("%.0f places, %.0f apart, ", static_cast<double>(Asked), static_cast<double>(Apart)) + Fmt("%.3f m the most", Worst));
	}

	// A river with water in it (the trial "riverwater": LandRiver; Brian, 23 December: "the tanks are driving in the water",
	// 24 December: "Make it look great"): the water stands level between its banks and hides its bed; no square the rules
	// call dry is under it; nothing but reeds grows in it; the bridges clear it; and its pictures say what is there.
	void CheckRiver(const LandField::Field& F, const LandField::Ground& G)
	{
		if (!F.Tried("riverwater")) return;
		const LandField::Mesh& Sheet = G.WaterSheet();
		auto WordOf = [&F](double X, double Y) -> std::string {
			const int I = std::clamp(static_cast<int>(X / F.Cell), 0, F.Cols - 1), J = std::clamp(static_cast<int>(Y / F.Cell), 0, F.Rows - 1);
			const int K = F.Ground[static_cast<size_t>(J) * static_cast<size_t>(F.Cols) + static_cast<size_t>(I)];
			return K >= 0 && static_cast<size_t>(K) < F.Grounds.size() ? F.Grounds[static_cast<size_t>(K)] : std::string();
		};
		auto WetWord = [](const std::string& W) { return W == "water" || W == "blown" || W == "bridge"; };
		int Wet = 0;
		for (const int K : F.Ground) Wet += K >= 0 && static_cast<size_t>(K) < F.Grounds.size() && WetWord(F.Grounds[static_cast<size_t>(K)]) ? 1 : 0;
		if (Sheet.Empty())
		{
			std::printf("  river: no water laid (%d wet squares)\n", Wet);
			return;
		}
		const LandField::Ground::RiverMap Map = G.MapRiver();
		// (the water's edge, the depth and the height over it at a place, as the paint reads them)
		auto Read = [&Map](double X, double Y, int C) -> double {
			const int I = static_cast<int>(std::floor((X - Map.X0) / Map.Metre)), J = static_cast<int>(std::floor((Y - Map.Y0) / Map.Metre));
			if (I < 0 || J < 0 || I >= Map.W || J >= Map.H) return -1.0;
			return Map.Lies[(static_cast<size_t>(J) * static_cast<size_t>(Map.W) + static_cast<size_t>(I)) * 4 + static_cast<size_t>(C)];
		};
		// The sheet from above: each triangle in the field, its level, and the ground under it.
		// (the rice country's flooded plots lie in the same sheet, told by their points' marks: each follows its own terrace and
		// dips under the ground at its rim, so there only the way over the ground counts)
		long Seen = 0, Tilted = 0, Bare = 0, DryUnder = 0, DrySquares = 0, Flooded = 0, Aloft = 0, Inner = 0, Sinks = 0, Mud = 0;
		double Steepest = 0.0;
		for (size_t K = 0; K + 2 < Sheet.Triangles.size(); K += 3)
		{
			double P[3][3], Mx = 0.0, My = 0.0, Mz = 0.0;
			for (size_t C = 0; C < 3; ++C)
			{
				for (size_t A = 0; A < 3; ++A) P[C][A] = Sheet.Positions[Sheet.Triangles[K + C] * 3 + A];
				Mx += P[C][0] / 3.0;
				My += P[C][1] / 3.0;
				Mz += P[C][2] / 3.0;
			}
			if (Mx < 0.0 || My < 0.0 || Mx >= F.Width() || My >= F.Depth()) continue;
			if (!Sheet.Marks.empty() && Sheet.Marks[Sheet.Triangles[K]] < 251)
			{
				++Flooded;
				if (Mz > G.HeightAt(Mx, My) + 0.12) ++Aloft;
				// (well inside its plot: a man there stands in the mud over his boots, and a round throws up mud)
				const double Area = 0.5 * std::fabs((P[1][0] - P[0][0]) * (P[2][1] - P[0][1]) - (P[2][0] - P[0][0]) * (P[1][1] - P[0][1]));
				if (Area > 12.0)
				{
					++Inner;
					const double Down = G.WadeDepth(Mx, My);
					if (Down > 0.08 && Down < 0.13) ++Sinks;
					if (std::string(G.At(Mx, My).Fx) == "mud") ++Mud;
				}
				continue;
			}
			++Seen;
			const double Wide = std::max({ std::hypot(P[0][0] - P[1][0], P[0][1] - P[1][1]), std::hypot(P[1][0] - P[2][0], P[1][1] - P[2][1]), 1.0 });
			const double Rise = (std::max({ P[0][2], P[1][2], P[2][2] }) - std::min({ P[0][2], P[1][2], P[2][2] })) / Wide;
			Steepest = std::max(Steepest, Rise);
			if (Rise > 0.03) ++Tilted;
			LandField::Drawn What = LandField::Drawn::Pasture;
			const double Top = G.HeightAt(Mx, My, &What);
			// (where the ground's own surface says water, it stands at the sheet's level)
			if (What == LandField::Drawn::Water && std::fabs(Top - Mz) > 0.12) ++Bare;
		}
		Check(Seen > 100 && Tilted == 0, "the river's water lies level", Fmt("%.0f triangles in the field, the steepest climbs %.3f m a metre", static_cast<double>(Seen), Steepest));
		if (Flooded > 0) Check(Aloft * 1000 <= Flooded, "a flooded rice plot's water lies in its plot, not over the ground round it", Fmt("%.0f of %.0f triangles more than 12 cm up", static_cast<double>(Aloft), static_cast<double>(Flooded)));
		if (Inner > 0) Check(Sinks * 20 >= Inner * 19 && Mud * 20 >= Inner * 19, "who stands in a flooded rice plot stands in its mud", Fmt("%.0f of %.0f places a hand deep, %.0f that throw up mud", static_cast<double>(Sinks), static_cast<double>(Inner), static_cast<double>(Mud)));
		Check(Bare == 0, "who asks for the ground's height on the water gets the water's", Fmt("%.0f of %.0f places off by more than 12 cm", static_cast<double>(Bare), static_cast<double>(Seen)));
		for (int J = 0; J < F.Rows; ++J)
			for (int I = 0; I < F.Cols; ++I)
			{
				const double X = (I + 0.5) * F.Cell, Y = (J + 0.5) * F.Cell;
				if (WetWord(WordOf(X, Y))) continue;
				++DrySquares;
				LandField::Drawn What = LandField::Drawn::Pasture;
				G.HeightAt(X, Y, &What);
				DryUnder += What == LandField::Drawn::Water ? 1 : 0;
			}
		Check(DryUnder == 0, "no square the rules call dry has its middle in the water", Fmt("%.0f of %.0f", static_cast<double>(DryUnder), static_cast<double>(DrySquares)));
		// The banks: an edge crossed anywhere is met by rising ground, and the water is deeper a few metres in.
		long Edges = 0, High = 0, Shallow = 0, Sprays = 0, Earths = 0;
		for (double Y = 1.0; Y < F.Depth(); Y += 7.3)
			for (double X = 1.0; X < F.Width(); X += 7.3)
			{
				const double In = Read(X, Y, 0);
				if (In <= 0.0) continue;
				const LandField::Surface S = G.At(X, Y);
				const bool bWet = std::string(S.Fx) == "water";
				if (In > 128 + 24 && S.What != LandField::Drawn::Lane) Sprays += bWet ? 0 : 1;
				if (In < 128 - 24) Earths += bWet ? 1 : 0;
				if (In > 128 - 8 && In < 128 + 8) ++Edges;
				if (In > 128 + 16 * 6)
				{
					++High;
					Shallow += Read(X, Y, 3) < 60.0 ? 1 : 0;
				}
			}
		Check(Edges > 5 && Sprays == 0 && Earths == 0, "a shell throws spray where the water is drawn and earth where it is not", Fmt("%.0f places on the edge; %.0f wet ones dry, %.0f dry ones wet", static_cast<double>(Edges), static_cast<double>(Sprays), static_cast<double>(Earths)));
		Check(High > 0 && Shallow <= High / 20, "six metres in, the water is deeper than a man's knees", Fmt("%.0f of %.0f places under 0.6 m", static_cast<double>(Shallow), static_cast<double>(High)));
		// What stands in it: nothing but the bridges' own piers.
		long Wading = 0, Things = 0;
		std::string First;
		for (int B = 0; B < static_cast<int>(LandField::Base::Tuft); ++B)
			for (const LandField::Placed& P : G.Instances(static_cast<LandField::Base>(B)))
			{
				// (between the map's points, which are 2 m apart: the nearest one's word can be a metre and more off at a bend)
				const double U = (P.X - Map.X0) / Map.Metre - 0.5, V = (P.Y - Map.Y0) / Map.Metre - 0.5, FU = U - std::floor(U), FV = V - std::floor(V);
				const double BX = Map.X0 + (std::floor(U) + 0.5) * Map.Metre, BY = Map.Y0 + (std::floor(V) + 0.5) * Map.Metre;
				const double A = Read(BX, BY, 0), Bq = Read(BX + Map.Metre, BY, 0), C = Read(BX, BY + Map.Metre, 0), D = Read(BX + Map.Metre, BY + Map.Metre, 0);
				if (std::min({ A, Bq, C, D }) < 0.0) continue;
				const double In = (A * (1.0 - FU) + Bq * FU) * (1.0 - FV) + (C * (1.0 - FU) + D * FU) * FV;
				++Things;
				if (In <= 128 + 12) continue;
				if (Wading < 4) First += (Wading ? ", " : "") + G.BaseOf(P.Kind).Name + Fmt(" at %.0f, %.0f (%.1f m in)", P.X, P.Y, (In - 128.0) / 16.0);
				++Wading;
			}
		Check(Wading == 0, "no tree, bush, house or post stands in the river", Fmt("%.0f of %.0f; ", static_cast<double>(Wading), static_cast<double>(Things)) + First);
		long Reeds = 0, Others = 0, Corn = 0, Sown = 0;
		for (int K = 0; K < 40; ++K)
		{
			// (squares of growth along the river: the eye walks its middle)
			const double X = F.Width() * (K + 0.5) / 40.0;
			double Y = -1.0;
			for (double Try = 0.0; Try < F.Depth(); Try += 3.0)
				if (Read(X, Try, 0) > 128 + 16)
				{
					Y = Try;
					break;
				}
			if (Y < 0.0) continue;
			std::vector<LandField::Placed> Out;
			G.Clutter(X - 24.0, Y - 24.0, X + 24.0, Y + 24.0, Out);
			for (const LandField::Placed& P : Out)
			{
				const double In = Read(P.X, P.Y, 0);
				if (In < 0.0) continue;
				if (P.Kind == LandField::Base::Reed) ++Reeds;
				else if (In > 128 + 24) ++Others; // (the pictures' points are 2 m wide)
				Sown += P.Kind == LandField::Base::Wheat || P.Kind == LandField::Base::Stalks ? 1 : 0;
				Corn += (P.Kind == LandField::Base::Wheat || P.Kind == LandField::Base::Stalks) && In > 1.0 ? 1 : 0;
			}
		}
		Check(Others == 0 && Corn == 0, "only reeds grow in the water, and no corn within eight metres of it", Fmt("%.0f reeds, %.0f other plants in it, %.0f of %.0f corn plants too near", static_cast<double>(Reeds), static_cast<double>(Others), static_cast<double>(Corn), static_cast<double>(Sown)));
		// The bridges: a deck is over the water all along, and a man on it is not in the river.
		long OnDeck = 0, Low = 0;
		double Least = 1e9;
		for (const LandField::Deck& D : G.Decks())
			for (double T = 0.1; T < 0.95; T += 0.1)
			{
				const double X = D.AX + (D.BX - D.AX) * T, Y = D.AY + (D.BY - D.AY) * T;
				if (D.bBlown || Read(X, Y, 0) <= 128 + 8) continue;
				// (the water's level a few metres beside it)
				const double Long = std::max(1.0, std::hypot(D.BX - D.AX, D.BY - D.AY)), Out = D.Half + 5.0, WX = X - (D.BY - D.AY) / Long * Out, WY = Y + (D.BX - D.AX) / Long * Out;
				if (Read(WX, WY, 0) <= 128 + 24) continue;
				const double Over = G.At(X, Y).Z - G.HeightAt(WX, WY);
				++OnDeck;
				Least = std::min(Least, Over);
				Low += Over < 0.9 ? 1 : 0;
			}
		if (OnDeck > 0) Check(Low == 0, "the bridges clear the water", Fmt("%.0f places on them, the lowest %.2f m over it", static_cast<double>(OnDeck), Least));
		std::printf("  river: %d wet squares, %zu triangles of water, pictures %d x %d of %.0f m, %ld reeds in forty squares along it\n", Wet, Sheet.Tris(), Map.W, Map.H, Map.Metre, Reeds);
	}

	// The trenches of a dug-in line (the trial "trenches": LandTrench; Brian, 24 December: "realistic like I'm watching a
	// World War II movie"): the ground is whole over them, seen from above at every place; what is drawn is what is stood on;
	// a man fits into every place; and the rest of the field is as it was.
	void CheckTrenches(const LandField::Field& F, const LandField::Ground& G)
	{
		if (!F.Tried("trenches")) return;
		const LandTrench::Works* W = G.Trenches();
		int Works = 0;
		for (const int K : F.Ground) Works += K >= 0 && static_cast<size_t>(K) < F.Grounds.size() && F.Grounds[static_cast<size_t>(K)] == "works" ? 1 : 0;
		if (!W)
		{
			std::printf("  trenches: none dug (%d squares of field works)\n", Works);
			return;
		}
		using LandTrench::Kind;
		using LandTrench::Pt;
		double Metres[5] = {};
		int Count[5] = {};
		for (const LandTrench::Run& R : W->Runs())
		{
			++Count[static_cast<int>(R.What)];
			for (size_t K = 1; K < R.Points.size(); ++K) Metres[static_cast<int>(R.What)] += std::hypot(R.Points[K].X - R.Points[K - 1].X, R.Points[K].Y - R.Points[K - 1].Y);
		}
		const std::vector<LandTrench::Slot> Slots = W->Slots();
		std::printf("  trenches on %d squares of field works: %d fire trenches (%.0f m), %d support (%.0f m), %d ways (%.0f m), %d rifle pits, %d machine gun posts, %zu places for men\n", Works, Count[0], Metres[0], Count[1], Metres[1],
		            Count[2], Metres[2], Count[3], Count[4], Slots.size());
		Check(Count[0] > 0 && Slots.size() >= 60, "a dug-in line has its fire trench, and places for its men", Fmt("%.0f places", static_cast<double>(Slots.size())));

		// The near ground's triangles about the trenches, filed by the metre: what is on top at a place, and every face.
		constexpr double Reach = LandTrench::Works::Reach + 0.6;
		struct Face
		{
			const LandField::Mesh* M;
			size_t T;
		};
		std::map<std::pair<int, int>, std::vector<Face>> Filed;
		int Turned = 0, Faces = 0;
		for (const LandField::Tile& Tl : G.Tiles())
			for (const LandField::Mesh* M : { &Tl.Near, &Tl.Built })
				for (size_t T = 0; T + 2 < M->Triangles.size(); T += 3)
				{
					const float *A = &M->Positions[M->Triangles[T] * 3], *B = &M->Positions[M->Triangles[T + 1] * 3], *C = &M->Positions[M->Triangles[T + 2] * 3];
					const double X0 = std::min({ A[0], B[0], C[0] }), X1 = std::max({ A[0], B[0], C[0] }), Y0 = std::min({ A[1], B[1], C[1] }), Y1 = std::max({ A[1], B[1], C[1] });
					if (W->Off(0.5 * (X0 + X1), 0.5 * (Y0 + Y1)) > Reach + 0.5 * std::hypot(X1 - X0, Y1 - Y0)) continue;
					const double U[3] = { B[0] - A[0], B[1] - A[1], B[2] - A[2] }, V[3] = { C[0] - A[0], C[1] - A[1], C[2] - A[2] };
					const double N[3] = { U[1] * V[2] - U[2] * V[1], U[2] * V[0] - U[0] * V[2], U[0] * V[1] - U[1] * V[0] };
					double Lit = 0.0;
					for (int K = 0; K < 3; ++K) Lit += N[K] * (M->Normals[M->Triangles[T] * 3 + K] + M->Normals[M->Triangles[T + 1] * 3 + K] + M->Normals[M->Triangles[T + 2] * 3 + K]);
					// (a tile's skirt hangs straight down, lit as the ground over it)
					const double Size = std::hypot(N[0], N[1], N[2]);
					if (Size > 0.003) // (nor a sliver under 15 square centimetres)
					{
						Turned += Lit < -0.3 * Size ? 1 : 0;
						++Faces;
					}
					if (M == &Tl.Built) continue;
					for (int J = static_cast<int>(std::floor(Y0)); J <= static_cast<int>(std::floor(Y1)); ++J)
						for (int I = static_cast<int>(std::floor(X0)); I <= static_cast<int>(std::floor(X1)); ++I) Filed[{ I, J }].push_back({ M, T });
				}
		Check(Turned == 0, "every face of the trenches and of what stands in them is turned the way it is lit", Fmt("%.0f of %.0f turned away", Turned, Faces));
		const auto Top = [&Filed](double X, double Y) {
			double Best = std::nan("");
			const auto Found = Filed.find({ static_cast<int>(std::floor(X)), static_cast<int>(std::floor(Y)) });
			if (Found == Filed.end()) return Best;
			for (const Face& One : Found->second)
			{
				const LandField::Mesh& M = *One.M;
				const float *A = &M.Positions[M.Triangles[One.T] * 3], *B = &M.Positions[M.Triangles[One.T + 1] * 3], *C = &M.Positions[M.Triangles[One.T + 2] * 3];
				const double Den = (B[1] - C[1]) * (A[0] - C[0]) + (C[0] - B[0]) * (A[1] - C[1]);
				if (std::fabs(Den) < 1e-9) continue;
				const double L1 = ((B[1] - C[1]) * (X - C[0]) + (C[0] - B[0]) * (Y - C[1])) / Den, L2 = ((C[1] - A[1]) * (X - C[0]) + (A[0] - C[0]) * (Y - C[1])) / Den, L3 = 1.0 - L1 - L2;
				if (L1 < -1e-6 || L2 < -1e-6 || L3 < -1e-6) continue;
				const double Z = L1 * A[2] + L2 * B[2] + L3 * C[2];
				if (std::isnan(Best) || Z > Best) Best = Z;
			}
			return Best;
		};
		// Seen from above, a quarter of a metre apart, over every trench and its banks.
		int Looked = 0, Gaps = 0, InSeen = 0, InWrong = 0, OutWrong = 0, Bent = 0;
		double Worst = 0.0, GapX = 0.0, GapY = 0.0, OffX = 0.0, OffY = 0.0;
		std::set<std::pair<int, int>> Seen;
		for (const LandTrench::Run& R : W->Runs())
			for (size_t K = 1; K < R.Points.size(); ++K)
			{
				const Pt A = R.Points[K - 1], B = R.Points[K];
				const double Wide = R.Half + Reach;
				for (double Y = std::min(A.Y, B.Y) - Wide; Y <= std::max(A.Y, B.Y) + Wide; Y += 0.25)
					for (double X = std::min(A.X, B.X) - Wide; X <= std::max(A.X, B.X) + Wide; X += 0.25)
					{
						const int I = static_cast<int>(std::floor(X * 4.0)), J = static_cast<int>(std::floor(Y * 4.0));
						const double Px = I * 0.25 + 0.113, Py = J * 0.25 + 0.137, Off = W->Off(Px, Py);
						if (Off > Reach - 0.3 || !Seen.insert({ I, J }).second) continue;
						++Looked;
						const double Z = Top(Px, Py);
						if (std::isnan(Z))
						{
							++Gaps;
							GapX = Px;
							GapY = Py;
							continue;
						}
						double Stood = G.HeightAt(Px, Py);
						bool bIn = false;
						W->StandsAt(Px, Py, Stood, bIn);
						// (the wall between the lip and the floor's edge: any height)
						if (Off > -0.24 && Off < 0.04) continue;
						// (where the land itself bends, a desert wadi's bank, its flat triangles some 4 m wide are as far off without a trench)
						const double Bend = 0.25 * (G.HeightAt(Px - 2.0, Py) + G.HeightAt(Px + 2.0, Py) + G.HeightAt(Px, Py - 2.0) + G.HeightAt(Px, Py + 2.0)) - G.HeightAt(Px, Py);
						if (std::fabs(Bend) > 0.06)
						{
							++Bent;
							continue;
						}
						const double Wrong = std::fabs(Z - Stood);
						InSeen += bIn ? 1 : 0;
						if (Wrong > (bIn ? 0.12 : 0.2))
						{
							++(bIn ? InWrong : OutWrong);
							if (Wrong > Worst)
							{
								Worst = Wrong;
								OffX = Px;
								OffY = Py;
							}
						}
					}
			}
		Check(Gaps == 0, "no hole in the ground over the trenches and their banks", Fmt("%.0f of %.0f places, the last at %.1f, %.1f", Gaps, Looked, GapX, GapY));
		Check(InSeen > 500 && InWrong <= InSeen / 200 && OutWrong <= Looked / 200 && Bent <= Looked / 40, "a trench is as deep, and a bank as high, as the men find them",
			Fmt("%.0f in and %.0f by them off, %.0f in all", InWrong, OutWrong, Looked) + Fmt(" (%.0f left out where the land bends), ", Bent) + Fmt("the worst %.2f m at %.1f, %.1f", Worst, OffX, OffY));

		// The men's places: each on a floor, a step from the next, nothing standing in it.
		int NotIn = 0, Tight = 0, Blocked = 0;
		double Least = 1e9;
		for (size_t K = 0; K < Slots.size(); ++K)
		{
			const LandTrench::Slot& S = Slots[K];
			double Z = G.HeightAt(S.X, S.Y);
			const double Field = Z;
			bool bIn = false;
			NotIn += W->StandsAt(S.X, S.Y, Z, bIn) && bIn && Field - Z > 0.45 && Field - Z < 1.4 ? 0 : 1;
			for (size_t J = K + 1; J < Slots.size(); ++J)
			{
				const double D = std::hypot(Slots[J].X - S.X, Slots[J].Y - S.Y);
				Least = std::min(Least, D);
				Tight += D < 0.6 ? 1 : 0;
			}
		}
		for (int B = 0; B < static_cast<int>(LandField::Base::Tuft); ++B)
			for (const LandField::Placed& P : G.Instances(static_cast<LandField::Base>(B))) Blocked += W->Off(P.X, P.Y) < 0.5 ? 1 : 0;
		for (const auto& L : G.Lanes())
			for (const auto& P : L) Blocked += W->Off(P.first, P.second) < 1.5 ? 1 : 0;
		Check(NotIn == 0 && Tight == 0, "every man's place is on a trench's floor, a step from the next", Fmt("%.0f not, %.0f too near, the nearest two %.2f m apart", NotIn, Tight, Least));
		Check(Blocked == 0, "no tree, no house's thing and no lane where a trench is dug", Fmt("%.0f", Blocked));
		// The shell holes' own answer, which the men's feet, the wires and the tracks ask: a trench's floor, before a round has
		// fallen and after; one that falls in it digs no bowl, its earth lies over the walls; one in the field beside it does.
		{
			LandCrater::Field Holes;
			Holes.Begin([&G](double X, double Y) { return G.HeightAt(X, Y); }, 7, [&G](double X, double Y) { return G.ColourAt(X, Y); });
			Holes.Drawn = [&G](double X, double Y) { return G.DrawnZ(X, Y); };
			Holes.Dig = LandCrater::Field::DigOn(G);
			Holes.Trench = [W](double X, double Y, double& Z, bool& bIn) { return W->StandsAt(X, Y, Z, bIn); };
			int Astray = 0, Filled = 0, Floating = 0, Dug = 0, Torn = 0;
			for (const LandTrench::Slot& S : Slots)
			{
				double Z = G.HeightAt(S.X, S.Y), Found = 0.0;
				bool bIn = false;
				W->StandsAt(S.X, S.Y, Z, bIn);
				Astray += Holes.TopAt(S.X, S.Y, Found) && Holes.InCut(S.X, S.Y) && Found == Z && Holes.SurfaceAt(S.X, S.Y) == Z ? 0 : 1;
			}
			for (size_t K = 0; K < Slots.size(); K += 40)
			{
				const LandTrench::Slot& S = Slots[K];
				if (!Holes.Add(S.X, S.Y + 0.4, "shell_105", 105.0, "earth")) continue;
				++Torn;
				Dug += Holes.All().back().Deep > 0.0 ? 1 : 0;
				double Z = G.HeightAt(S.X, S.Y), Found = 0.0;
				const double Field = Z;
				bool bIn = false;
				W->StandsAt(S.X, S.Y, Z, bIn);
				Filled += Holes.TopAt(S.X, S.Y, Found) && Found >= Z ? 0 : 1;
				Floating += Found > Field + 0.35 ? 1 : 0;
			}
			// (one in the field beside it digs what it would with no trench there: a road's or a yard's hard ground takes none)
			LandCrater::Field Bare;
			Bare.Begin([&G](double X, double Y) { return G.HeightAt(X, Y); }, 7, [&G](double X, double Y) { return G.ColourAt(X, Y); });
			Bare.Drawn = [&G](double X, double Y) { return G.DrawnZ(X, Y); };
			Bare.Dig = LandCrater::Field::DigOn(G);
			int Beside = 0, Bowls = 0;
			for (size_t K = 20; K < Slots.size(); K += 40)
				for (double D = 6.0; D < 9.0; D += 0.5)
				{
					const double X = Slots[K].X, Y = Slots[K].Y + D;
					if (W->Off(X, Y) < 5.2 || W->Off(X, Y) > 1e8) continue;
					if (!Bare.Add(X, Y, "shell_105", 105.0, "earth") || Bare.All().back().Deep <= 0.0) continue;
					if (!Holes.Add(X, Y, "shell_105", 105.0, "earth")) continue;
					++Beside;
					Bowls += Holes.All().back().Deep > 0.0 ? 1 : 0;
					break;
				}
			Check(Astray == 0 && Filled == 0 && Floating == 0 && Dug == 0 && Torn > 3 && Beside > 0 && Bowls == Beside, "the holes' ground answers for the trenches: a floor to stand on, no bowl dug through a wall",
			      Fmt("%.0f places astray; %.0f rounds in them, %.0f dug; ", Astray, Torn, Dug) + Fmt("%.0f of %.0f beside them dug, %.0f floating", Bowls, Beside, Floating));
		}
		// No grass in them nor on the lip.
		int Grown = 0, Plants = 0;
		std::vector<LandField::Placed> Out;
		for (const LandTrench::Run& R : W->Runs())
		{
			if (R.What != Kind::Post && R.What != Kind::Way) continue;
			const Pt C = R.Points.front();
			Out.clear();
			G.Clutter(C.X - 12.0, C.Y - 12.0, C.X + 12.0, C.Y + 12.0, Out);
			for (const LandField::Placed& P : Out)
			{
				Grown += W->Off(P.X, P.Y) < 0.5 ? 1 : 0;
				++Plants;
			}
		}
		Check(Grown == 0, "nothing grows in a trench nor on its lip", Fmt("%.0f of %.0f plants", Grown, Plants));

		// The same field without them: what stands on it is the same, and so is its ground but for the works and the banks.
		LandField::Field Old = F;
		for (size_t At = Old.Trial.find("trenches"); At != std::string::npos; At = Old.Trial.find("trenches")) Old.Trial.replace(At, 8, "-");
		const LandField::Ground Before(Old);
		size_t Unlike = 0, Strayed = 0, NearMore = 0, BuiltMore = 0, FarMore = 0, PlainMore = 0;
		double Shrunk = 0.0;
		for (int B = 0; B < static_cast<int>(LandField::Base::Count); ++B)
		{
			const auto &A = Before.Instances(static_cast<LandField::Base>(B)), &C = G.Instances(static_cast<LandField::Base>(B));
			bool bSame = A.size() == C.size();
			for (size_t K = 0; bSame && K < A.size(); ++K) bSame = A[K].X == C[K].X && A[K].Y == C[K].Y && A[K].Z == C[K].Z && A[K].Yaw == C[K].Yaw;
			Unlike += bSame ? 0 : 1;
		}
		for (size_t T = 0; T < G.Tiles().size(); ++T)
		{
			const LandField::Tile &A = Before.Tiles()[T], &C = G.Tiles()[T];
			NearMore += C.Near.Tris() - A.Near.Tris();
			BuiltMore += C.Built.Tris() - A.Built.Tris();
			FarMore += C.Far.Tris() - A.Far.Tris();
			const LandField::Mesh &Pa = A.BuiltFar.Empty() ? A.Built : A.BuiltFar, &Pc = C.BuiltFar.Empty() ? C.Built : C.BuiltFar;
			PlainMore += Pc.Tris() - Pa.Tris();
			// (what stands there from afar reaches as far as it does near by)
			double Box[2][6];
			const LandField::Mesh* Two[2] = { &C.Built, &Pc };
			for (int W2 = 0; W2 < 2 && !C.Built.Empty(); ++W2)
			{
				for (int K = 0; K < 6; ++K) Box[W2][K] = K < 3 ? 1e9 : -1e9;
				for (size_t K = 0; K < Two[W2]->Positions.size(); ++K)
				{
					Box[W2][K % 3] = std::min(Box[W2][K % 3], static_cast<double>(Two[W2]->Positions[K]));
					Box[W2][3 + K % 3] = std::max(Box[W2][3 + K % 3], static_cast<double>(Two[W2]->Positions[K]));
				}
			}
			for (int K = 0; K < 6 && !C.Built.Empty() && A.BuiltFar.Empty(); ++K) Shrunk = std::max(Shrunk, std::fabs(Box[0][K] - Box[1][K]));
			for (size_t K = 0; K < A.Near.Points(); ++K)
			{
				const float *P = &A.Near.Positions[3 * K], *Q = &C.Near.Positions[3 * K];
				const LandField::Rgb8 Ca = A.Near.Colours[K], Cc = C.Near.Colours[K];
				if (P[0] == Q[0] && P[1] == Q[1] && P[2] == Q[2] && Ca.R == Cc.R && Ca.G == Cc.G && Ca.B == Cc.B) continue;
				// (only on the works, whose brown is grass again, and where the grass about them is trodden)
				const int I = static_cast<int>(std::floor(P[0] / F.Cell)), J = static_cast<int>(std::floor(P[1] / F.Cell));
				bool bWorks = W->Off(P[0], P[1]) < LandTrench::Works::Trod + 1.0;
				// (the drawn works' edge wanders past the rules' squares, by up to three of them where two patches of works meet at a corner)
				for (int V = -3; V <= 3 && !bWorks; ++V)
					for (int U = -3; U <= 3 && !bWorks; ++U)
						if (I + U >= 0 && J + V >= 0 && I + U < F.Cols && J + V < F.Rows)
						{
							const int Kind = F.Ground[static_cast<size_t>(J + V) * F.Cols + I + U];
							bWorks = Kind >= 0 && static_cast<size_t>(Kind) < F.Grounds.size() && (F.Grounds[static_cast<size_t>(Kind)] == "works" || F.Grounds[static_cast<size_t>(Kind)] == "bunker");
						}
				Strayed += bWorks && P[0] == Q[0] && P[1] == Q[1] && P[2] == Q[2] ? 0 : 1;
			}
		}
		Check(Unlike == 0 && Strayed == 0, "the rest of the field is as it was without them", Fmt("%.0f kinds of thing and %.0f points of the ground differ", static_cast<double>(Unlike), static_cast<double>(Strayed)));
		const double Long = Metres[0] + Metres[1] + Metres[2];
Check(static_cast<double>(NearMore + BuiltMore) < 260.0 * Long && static_cast<double>(PlainMore) < 60.0 * Long, "and what they cost to draw",
		      Fmt("%.0f triangles of earth and %.0f of timber and sandbags near, %.0f far", static_cast<double>(NearMore), static_cast<double>(BuiltMore), static_cast<double>(FarMore)) +
		          Fmt(" and %.0f of timber and plain bags, for %.0f m", static_cast<double>(PlainMore), Long));
		Check(Shrunk < 0.12, "from afar what stands in them reaches as far as near by", Fmt("%.2f m off at the most", Shrunk));
	}

	/** The trial "snowmud": along the vehicles' ways the ground shows through the snow, and it is mud; where nobody went the snow
	 * lies as it lay; and what lies on the ground (a track's mark) is told the colour that is drawn there. */
	void CheckSnowMud(const LandField::Field& F, const LandField::Ground& G)
	{
		if (!F.Tried("fieldrows") || G.SnowLying() <= 0.3) return;
		const LandField::Ground::FieldMap Map = G.MapFields();
		if (Map.Paint.empty()) return;
		if (!F.Tried("snowmud"))
		{
			int Other = 0;
			for (double Y = 10.0; Y < F.Depth(); Y += 31.0)
				for (double X = 10.0; X < F.Width(); X += 31.0)
				{
					const LandField::Rgb8 A = G.ColourAt(X, Y), B = G.ShownAt(X, Y);
					Other += A.R != B.R || A.G != B.G || A.B != B.B;
				}
			Check(Other == 0 && Map.How[0] == 1.0f, "without \"snowmud\" the snow's surface and what is laid on it are as they were", Fmt("%.0f places told otherwise", static_cast<double>(Other)));
			return;
		}
		// (how near a way each point of the map lies: 2 on a vehicle's own middle, 1 within some 8 metres of anybody's, 0 clear)
		const auto At = [&Map](double X, double Y) {
			const int I = static_cast<int>((X - Map.X0) / Map.Metre), J = static_cast<int>((Y - Map.Y0) / Map.Metre);
			return I < 0 || J < 0 || I >= Map.W || J >= Map.H ? std::numeric_limits<size_t>::max() : static_cast<size_t>(J) * static_cast<size_t>(Map.W) + static_cast<size_t>(I);
		};
		std::vector<uint8_t> Near(static_cast<size_t>(Map.W) * static_cast<size_t>(Map.H), 0);
		for (const LandField::Field::Way& W : F.Ways)
			for (size_t K = 0; K + 1 < W.Points.size(); ++K)
			{
				const double DX = W.Points[K + 1].first - W.Points[K].first, DY = W.Points[K + 1].second - W.Points[K].second, Long = std::hypot(DX, DY);
				for (double T = 0.0; T <= Long; T += 3.0)
				{
					const double X = W.Points[K].first + DX * T / std::max(Long, 1e-9), Y = W.Points[K].second + DY * T / std::max(Long, 1e-9);
					for (double V = -8.0; V <= 8.0; V += 2.0)
						for (double U = -8.0; U <= 8.0; U += 2.0)
							if (const size_t P = At(X + U, Y + V); P < Near.size()) Near[P] = std::max<uint8_t>(Near[P], 1);
					if (const size_t P = At(X, Y); P < Near.size() && W.HalfWidth > 1.2) Near[P] = 2;
				}
			}
		const auto Luma = [](const LandField::Rgb8& C) { return 0.3 * C.R + 0.59 * C.G + 0.11 * C.B; };
		double Bare[3] = {}, Dark[3] = {}, Red[3] = {};
		long Of[3] = {};
		for (size_t P = 0; P < Near.size(); ++P)
		{
			const double X = Map.X0 + (static_cast<double>(P % static_cast<size_t>(Map.W)) + 0.5) * Map.Metre, Y = Map.Y0 + (static_cast<double>(P / static_cast<size_t>(Map.W)) + 0.5) * Map.Metre;
			if (std::min({ X, Y, F.Width() - X, F.Depth() - Y }) < LandField::Ground::RimFrom + LandField::Ground::RimOver) continue;
			const LandField::Drawn What = G.At(X, Y).What;
			if (What != LandField::Drawn::Pasture && What != LandField::Drawn::Crop) continue;
			const uint8_t* C = &Map.Paint[0][P * 4];
			const LandField::Rgb8 Own = G.ColourAt(X, Y), Seen = G.ShownAt(X, Y);
			++Of[Near[P]];
			Bare[Near[P]] += C[3] / 255.0;
			Red[Near[P]] += C[0] - C[2];
			Dark[Near[P]] += Luma(Own) - Luma(Seen);
		}
		if (Of[0] < 200 || Of[2] < 200)
		{
			std::printf("  the snow: too few places to judge it by (%ld on the vehicles' ways, %ld where nobody went)\n", Of[2], Of[0]);
			return;
		}
		for (int K = 0; K < 3; ++K)
			if (Of[K] > 0)
			{
				Bare[K] /= static_cast<double>(Of[K]);
				Red[K] /= static_cast<double>(Of[K]);
				Dark[K] /= static_cast<double>(Of[K]);
			}
		std::printf("  the snow: bare %.0f%% on the vehicles' ways, %.0f%% where nobody went; told darker by %.0f and %.0f; %ld and %ld places\n", 100.0 * Bare[2], 100.0 * Bare[0], Dark[2], Dark[0], Of[2], Of[0]);
		Check(Bare[2] > Bare[0] + 0.15 && Bare[2] < 0.8 && Red[2] > 15.0 && Dark[2] > Dark[0] + 12.0 && Map.How[0] > 1.1f && Map.How[0] < 1.5f,
			"where vehicles went through the snow it lies in rags and the mud shows between, and a track's mark is told so", Fmt("%.0f%% bare", 100.0 * Bare[2]) + Fmt(", %.0f%% beyond", 100.0 * Bare[0]) + Fmt("; told darker by %.0f", Dark[2]) + Fmt(", %.0f beyond", Dark[0]));
	}

	// The grass and the corn as slabs of the field (the trial "thickgrass": LandGrass; Brian, 24 December: "like I'm
	// watching a World War II movie"): each card whole on its picture and seen from both sides, every other thing on the
	// ground where it was, and no more to draw than the clumps before them though they run half as far again.
	// Shells that land beside a hedge bank (LandCrater::Field::Bank): the soil they throw lies up the bank's face and ends at its
	// top, and no face of it stands clear of the ground, spanning from the bank down to the field (Normandy's pale pyramids and
	// blades of 25 December). Away from every bank a hole is the same to the byte whether the banks are given or not.
	void CheckBankHoles(const LandField::Field& F, const LandField::Ground& G)
	{
		struct Spot { double X, Y; };
		std::vector<Spot> By, Off;
		const auto Dig = LandCrater::Field::DigOn(G, true);
		for (double Y = 20.0; Y < F.Depth() - 20.0; Y += 7.0)
			for (double X = 20.0; X < F.Width() - 20.0; X += 7.0)
			{
				if (!Dig(X, Y) || G.BankRise(X, Y) > 0.0) continue;
				double Near = 1e9, Any = 1e9;
				for (int K = 0; K < 12; ++K)
					for (double R = 1.0; R < 20.0; R += 1.0)
					{
						const double A = 0.5235987756 * K, Rise = G.BankRise(X + std::cos(A) * R, Y + std::sin(A) * R);
						if (Rise > 0.0) Any = std::min(Any, R);
						if (Rise > 0.6) Near = std::min(Near, R);
					}
				bool bFree = true;
				for (const std::vector<Spot>* Of : { &By, &Off })
					for (const Spot& S : *Of) bFree = bFree && std::hypot(S.X - X, S.Y - Y) > 26.0;
				if (!bFree) continue;
				if (Near <= 3.0 && By.size() < 80) By.push_back({ X, Y });
				else if (Any > 19.0 && Off.size() < 20) Off.push_back({ X, Y });
			}
		if (By.size() < 20) return; // (a land of no banks)
		struct Laid { int Clear = 0, Up = 0; double Worst = 0.0; };
		const auto Lay = [&](LandCrater::Field& Holes, bool bBanks, const std::vector<Spot>& At)
		{
			Holes.Begin([&G](double X, double Y) { return G.HeightAt(X, Y); }, 11, [&G](double X, double Y) { return G.ColourAt(X, Y); });
			Holes.Drawn = [&G](double X, double Y) { return G.DrawnZ(X, Y); };
			Holes.Dig = Dig;
			Holes.bVariety = true;
			Holes.bLoose = true;
			if (bBanks) Holes.Bank = [&G](double X, double Y) { return G.BankRise(X, Y); };
			Laid Out;
			for (const Spot& S : At)
			{
				if (!Holes.Add(S.X, S.Y, "howitzer", 105.0, "earth")) continue;
				const LandCrater::Field::Hole& H = Holes.All().back();
				const LandField::Mesh& M = Holes.Section(H.In);
				const uint32_t Rings = static_cast<uint32_t>(1 + 9 * H.Sides); // (LandCrater.cpp's HoleRings)
				bool bClear = false, bUp = false;
				for (uint32_t P = H.First; P < H.First + Rings; ++P) bUp = bUp || G.BankRise(M.Positions[P * 3], M.Positions[P * 3 + 1]) > 0.3;
				for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3)
				{
					const uint32_t* V = &M.Triangles[T];
					if (std::min({ V[0], V[1], V[2] }) < H.First || std::max({ V[0], V[1], V[2] }) >= H.First + Rings) continue;
					// (the thrown soil alone: the crest's own ring stands over the ground by its rim)
					if (std::max({ V[0], V[1], V[2] }) < H.First + 1 + static_cast<uint32_t>(5 * H.Sides)) continue;
					for (const auto& W : { std::array<double, 3>{ 0.34, 0.33, 0.33 }, { 0.5, 0.5, 0.0 }, { 0.0, 0.5, 0.5 }, { 0.5, 0.0, 0.5 } })
					{
						double Q[3] = {};
						for (int K = 0; K < 3; ++K)
							for (int A = 0; A < 3; ++A) Q[A] += W[static_cast<size_t>(K)] * M.Positions[V[K] * 3 + static_cast<uint32_t>(A)];
						const double Over = Q[2] - G.HeightAt(Q[0], Q[1]);
						Out.Worst = std::max(Out.Worst, Over);
						bClear = bClear || Over > 0.5;
					}
				}
				Out.Clear += bClear ? 1 : 0;
				Out.Up += bUp ? 1 : 0;
			}
			return Out;
		};
		LandCrater::Field Was, Is, FarWas, FarIs;
		const Laid Old = Lay(Was, false, By), New = Lay(Is, true, By);
		Lay(FarWas, false, Off);
		Lay(FarIs, true, Off);
		bool bSame = FarWas.All().size() == FarIs.All().size() && FarWas.Patches() == FarIs.Patches();
		for (int P = 0; bSame && P < FarIs.Patches(); ++P)
			for (size_t Q = 0; bSame && Q < FarIs.PatchAt(P).Sections.size(); ++Q)
			{
				const LandField::Mesh &A = FarWas.PatchAt(P).Sections[Q], &B = FarIs.PatchAt(P).Sections[Q];
				bSame = A.Positions == B.Positions && A.Normals == B.Normals && A.Triangles == B.Triangles && A.Colours.size() == B.Colours.size()
					&& std::equal(A.Colours.begin(), A.Colours.end(), B.Colours.begin(), [](const LandField::Rgb8& C, const LandField::Rgb8& D) { return C.R == D.R && C.G == D.G && C.B == D.B; });
			}
		Check(New.Clear * 25 <= static_cast<int>(By.size()) && New.Up * 2 >= static_cast<int>(By.size()), "a shell beside a hedge bank tears its face, and no soil spans the air behind it",
			Fmt("%.0f of %.0f holes with soil standing clear, ", New.Clear, static_cast<double>(By.size())) + Fmt("the worst by %.2f m (%.0f and %.2f m with the banks not given), ", New.Worst, Old.Clear, Old.Worst) + Fmt("%.0f with soil up on the bank", New.Up));
		Check(bSame, "a hole away from every bank is the same whether the banks are given or not", Fmt("%.0f holes", static_cast<double>(Off.size())));
	}

	void CheckSlabs(const LandField::Field& F, const LandField::Ground& G)
	{
		using LandField::Base;
		using LandField::BaseMesh;
		using LandField::Placed;
		if (!F.ThickGrass()) return;
		constexpr Base Kinds[] = { Base::Tuft, Base::TallGrass, Base::Wheat, Base::Flowers, Base::Sward };
		int Bad = 0, Turned = 0, Tris = 0;
		std::string Said;
		auto Facing = [&Turned, &Tris](const LandField::Mesh& M) {
			for (size_t K = 0; K + 2 < M.Triangles.size(); K += 3)
			{
				auto At = [&M, K](size_t C) { return &M.Positions[3 * M.Triangles[K + C]]; };
				const float *A = At(0), *B = At(1), *C = At(2), *N = &M.Normals[3 * M.Triangles[K]];
				const double U[3] = { B[0] - A[0], B[1] - A[1], B[2] - A[2] }, V[3] = { C[0] - A[0], C[1] - A[1], C[2] - A[2] };
				Turned += (U[1] * V[2] - U[2] * V[1]) * N[0] + (U[2] * V[0] - U[0] * V[2]) * N[1] + (U[0] * V[1] - U[1] * V[0]) * N[2] < 0.0 ? 1 : 0;
				++Tris;
			}
		};
		for (const Base B : Kinds)
		{
			const BaseMesh& M = G.BaseOf(B);
			if (G.SnowLying() > 0.0 && (B == Base::Tuft || B == Base::TallGrass))
			{
				// (with snow lying a tuft is a bunch of dead blades by itself: slabs crossed on the white like straw)
				Bad += !M.bGrass && M.Cards.Empty() && M.Near.Tris() > 60 && M.Near.Tris() < 400 && M.Height > 0.3f && M.Height < 1.1f ? 0 : 1;
				Said += (Said.empty() ? "" : ", ") + M.Name + Fmt(" %.0f with no slabs", static_cast<double>(M.Near.Tris()));
				continue;
			}
			bool bOk = M.bGrass && !M.Near.Empty() && !M.Cards.Empty() && M.Far.Empty() && M.Sprigs.Empty() && M.Cards.Uvs.size() == 2 * M.Cards.Points();
			for (const float U : M.Cards.Uvs) bOk = bOk && U >= 0.0f && U <= 1.0f;
			double Foot = 1e9, Top = -1e9;
			for (size_t K = 0; K < M.Cards.Points(); ++K)
			{
				Foot = std::min(Foot, static_cast<double>(M.Cards.Positions[3 * K + 2]));
				Top = std::max(Top, static_cast<double>(M.Cards.Positions[3 * K + 2]));
			}
			bOk = bOk && Foot < 0.0 && Foot > -0.06 && Top > 0.08 && Top < 1.4;
			Facing(M.Cards);
			Bad += bOk ? 0 : 1;
			Said += (Said.empty() ? "" : ", ") + M.Name + Fmt(" %.0f and ", static_cast<double>(M.Near.Tris())) + Fmt("%.0f", static_cast<double>(M.Cards.Tris()));
		}
		Check(Bad == 0, "the slabs of grass and corn stand on their pictures, their feet in the ground", Said + " triangles (solid and on cards)");
		// (their material is one-sided: a triangle turned from its own normal would show dark, or not at all)
		Check(Turned == 0 && Tris > 0, "every card of them is turned the way it is lit", Fmt("%.0f of %.0f turned away", Turned, Tris));
		// They melt into the field: whole near the eye, none left where the squares end.
		bool bMelts = LandGrass::Stands(LandGrass::MeltFrom, 0.0) == 1.0 && LandGrass::Stands(LandGrass::LaidTo, 1.0) == 0.0;
		for (double D = 0.0, Last = 2.0; D < 80.0; D += 0.5)
		{
			const double Now = LandGrass::Stands(D, 0.5);
			bMelts = bMelts && Now <= Last;
			Last = Now;
		}
		Check(bMelts, "the slabs sink into the field before the last of the squares laid round the eye", std::string());
		// The same ground without them.
		LandField::Field Old = F;
		Old.bNoGrass = true;
		const LandField::Ground Before(Old);
		size_t Moved = 0;
		for (size_t T = 0; T < G.Tiles().size(); ++T)
		{
			const LandField::Mesh &A = Before.Tiles()[T].Near, &C = G.Tiles()[T].Near;
			bool bSame = A.Positions == C.Positions && A.Colours.size() == C.Colours.size();
			for (size_t K = 0; bSame && K < A.Colours.size(); ++K) bSame = A.Colours[K].R == C.Colours[K].R && A.Colours[K].G == C.Colours[K].G && A.Colours[K].B == C.Colours[K].B;
			Moved += bSame ? 0 : 1;
		}
		size_t Unlike = 0;
		for (int B = 0; B < static_cast<int>(Base::Count); ++B)
		{
			const auto &A = Before.Instances(static_cast<Base>(B)), &C = G.Instances(static_cast<Base>(B));
			bool bSame = A.size() == C.size();
			for (size_t K = 0; bSame && K < A.size(); K += 7) bSame = A[K].X == C[K].X && A[K].Y == C[K].Y && A[K].Z == C[K].Z && A[K].Yaw == C[K].Yaw;
			Unlike += bSame ? 0 : 1;
		}
		Check(Moved == 0 && Unlike == 0, "the ground, its trees and its houses are as without the slabs", Fmt("%.0f tiles and %.0f kinds of thing differ", static_cast<double>(Moved), static_cast<double>(Unlike)));
		// The eye at nine places: what it lays, and what is lost by it.
		const bool bSown = LandScape::Pick(F) == LandScape::Look::Farmland && !F.Tried("farmgrass");
		long Lost = 0, Kept = 0, Bundles = 0, BundlesNow = 0;
		double Then = 0.0, Now = 0.0, WorstThen = 0.0, WorstNow = 0.0, MsThen = 0.0, MsNow = 0.0;
		for (int K = 0; K < 9; ++K)
		{
			const double X = F.Width() * (0.2 + 0.3 * (K % 3)), Y = F.Depth() * (0.2 + 0.3 * (K / 3)), R = LandCarpet::Squares::EyeHalf, Far = LandGrass::LaidTo;
			std::vector<Placed> A, C, All;
			auto T0 = std::chrono::steady_clock::now();
			Before.Clutter(X - R, Y - R, X + R, Y + R, A);
			MsThen += Seconds(T0) * 1000.0;
			// (what the game holds: whole squares, half of one past the reach on either side)
			std::vector<Placed> Held;
			Before.Clutter(X - R - 8.0, Y - R - 8.0, X + R + 8.0, Y + R + 8.0, Held);
			T0 = std::chrono::steady_clock::now();
			G.Clutter(X - R, Y - R, X + R, Y + R, C);
			MsNow += Seconds(T0) * 1000.0;
			G.Clutter(X - Far - 8.0, Y - Far - 8.0, X + Far + 8.0, Y + Far + 8.0, All);
			std::set<std::tuple<int, float, float>> Have;
			for (const Placed& P : C)
			{
				Have.insert({ static_cast<int>(P.Kind), P.X, P.Y });
				BundlesNow += P.Kind == Base::Wheat ? 1 : 0;
			}
			for (const Placed& P : A)
			{
				if (P.Kind == Base::Wheat)
				{
					++Bundles;
					continue;
				}
				// (farmland's meadows are sown anew with the slabs, turf between tufts: LandFarm's FieldGrass)
				if (bSown && (G.BaseOf(P.Kind).bGrass || P.Kind == Base::Rosette)) continue;
				++Kept;
				Lost += Have.count({ static_cast<int>(P.Kind), P.X, P.Y }) == 0 ? 1 : 0;
			}
			auto Drawn = [X, Y, R, &Before](const LandField::Ground& Of, const std::vector<Placed>& Them) {
				double Sum = 0.0;
				for (const Placed& P : Them)
				{
					const BaseMesh& M = Of.BaseOf(P.Kind);
					const double To = std::hypot(P.X - X, P.Y - Y);
					if (To < M.FarFrom && (&Of == &Before || M.bGrass || (std::fabs(P.X - X) < R + 8.0 && std::fabs(P.Y - Y) < R + 8.0))) Sum += static_cast<double>(M.Near.Tris() + M.Cards.Tris());
				}
				return Sum;
			};
			const double DA = Drawn(Before, Held), DN = Drawn(G, All);
			Then += DA;
			Now += DN;
			WorstThen = std::max(WorstThen, DA);
			WorstNow = std::max(WorstNow, DN);
		}
		Check(Lost == 0, "nothing else that grew or lay on the ground is gone", Fmt("%.0f of %.0f lost", static_cast<double>(Lost), static_cast<double>(Kept)));
		Check(Bundles == 0 || (BundlesNow * 100 > Bundles * 35 && BundlesNow * 100 < Bundles * 65), "a bundle of slabs stands for two of the corn's before it", Fmt("%.0f for %.0f", static_cast<double>(BundlesNow), static_cast<double>(Bundles)));
		Check(WorstNow <= std::max(WorstThen * 1.05, 2.4e6), "the slabs are no more to draw than the clumps before them, laid half as far again (or than a full wheat field of them)",
		      Fmt("%.2f million triangles at the most against %.2f; ", WorstNow / 1e6, WorstThen / 1e6) + Fmt("%.2f on average against %.2f; ", Now / 9e6, Then / 9e6) +
		      Fmt("the old box's things found in %.2f ms against %.2f", MsNow / 9.0, MsThen / 9.0));
	}

	/**
	 * The bocage as a man in it meets it: the banks' height and foot across the hedge lines, the hedge's top over the
	 * field (bank and shrubs) and where it is low enough to see through at eye height, the hedgerow trees' spacing and
	 * height, and sight lines from the middles of fields at a man's eye (1.7 m) in 16 directions, each stopped by the
	 * ground, a bank or a shrub's crown (the shrubs taken as solid from the ground to their top within 0.8 of their
	 * radius). Returns the sight lines' median, and the share of them stopped by the field's own hedge.
	 */
	double Bocage(const LandField::Ground& G, const LandField::Field& F, double& OwnShare)
	{
		using LandField::Base;
		// The shrubs filed by 4 m square: a crown's middle, its reach and its top.
		struct Crown
		{
			double X, Y, R, Top;
		};
		constexpr double Sq4 = 4.0;
		const int CX = static_cast<int>(std::ceil((F.Width() + 600.0) / Sq4)), CY = static_cast<int>(std::ceil((F.Depth() + 600.0) / Sq4));
		std::vector<std::vector<Crown>> Grid(static_cast<size_t>(CX) * CY);
		auto Cell = [&](double X, double Y) -> std::vector<Crown>* {
			const int I = static_cast<int>(std::floor((X + 300.0) / Sq4)), J = static_cast<int>(std::floor((Y + 300.0) / Sq4));
			if (I < 0 || J < 0 || I >= CX || J >= CY) return nullptr;
			return &Grid[static_cast<size_t>(J) * CX + I];
		};
		for (const Base B : { Base::ShrubA, Base::ShrubB, Base::ShrubC, Base::Bramble })
		{
			const LandField::BaseMesh& Bm = G.BaseOf(B);
			for (const LandField::Placed& P : G.Instances(B))
				if (std::vector<Crown>* C = Cell(P.X, P.Y)) C->push_back({ P.X, P.Y, 0.8 * Bm.Radius * P.Scale, P.Z + Bm.Height * P.ScaleZ });
		}
		// The top of what stands at a place: the ground drawn (banks and all), or a shrub's crown over it.
		auto Wall = [&](double X, double Y) {
			double Z = G.At(X, Y).Z;
			for (int DJ = -1; DJ <= 1; ++DJ)
				for (int DI = -1; DI <= 1; ++DI)
					if (const std::vector<Crown>* C = Cell(X + DI * Sq4, Y + DJ * Sq4))
						for (const Crown& Cr : *C)
							if (std::hypot(X - Cr.X, Y - Cr.Y) < Cr.R) Z = std::max(Z, Cr.Top);
			return Z;
		};
		auto In = [&F](double X, double Y) { return X > 20.0 && Y > 20.0 && X < F.Width() - 20.0 && Y < F.Depth() - 20.0; };
		// The trees' crowns filed the same way (8 m squares): a crown's middle, its reach and its bottom, from its leaves.
		struct Leafy
		{
			double X, Y, R, Bottom;
		};
		constexpr double Sq8 = 8.0;
		const int LX = static_cast<int>(std::ceil((F.Width() + 600.0) / Sq8)), LY = static_cast<int>(std::ceil((F.Depth() + 600.0) / Sq8));
		std::vector<std::vector<Leafy>> Crowns(static_cast<size_t>(LX) * LY);
		for (const Base B : { Base::Oak, Base::Elm, Base::Ash, Base::Beech, Base::Pollard })
		{
			const LandField::BaseMesh& Bm = G.BaseOf(B);
			const LandField::Mesh& Leaves = Bm.Cards.Empty() ? Bm.Sprigs : Bm.Cards;
			double Low = 1e9, Reach = 0.0;
			for (size_t K = 0; K + 2 < Leaves.Positions.size(); K += 3)
			{
				Low = std::min(Low, static_cast<double>(Leaves.Positions[K + 2]));
				Reach = std::max(Reach, std::hypot(static_cast<double>(Leaves.Positions[K]), static_cast<double>(Leaves.Positions[K + 1])));
			}
			for (const LandField::Placed& P : G.Instances(B))
			{
				const int I = static_cast<int>(std::floor((P.X + 300.0) / Sq8)), J = static_cast<int>(std::floor((P.Y + 300.0) / Sq8));
				if (I >= 0 && J >= 0 && I < LX && J < LY) Crowns[static_cast<size_t>(J) * LX + I].push_back({ P.X, P.Y, 0.8 * Reach * P.Scale, P.Z + Low * P.ScaleZ });
			}
		}
		// (a crown over a place whose leaves come down within half a metre of the hedge's top there)
		auto Touched = [&](double X, double Y, double Top) {
			const int I = static_cast<int>(std::floor((X + 300.0) / Sq8)), J = static_cast<int>(std::floor((Y + 300.0) / Sq8));
			for (int DJ = -1; DJ <= 1; ++DJ)
				for (int DI = -1; DI <= 1; ++DI)
				{
					if (I + DI < 0 || J + DJ < 0 || I + DI >= LX || J + DJ >= LY) continue;
					for (const Leafy& C : Crowns[static_cast<size_t>(J + DJ) * LX + I + DI])
						if (C.Bottom <= Top + 0.5 && std::hypot(X - C.X, Y - C.Y) < C.R) return true;
				}
			return false;
		};
		// Along the hedgerows and lane banks, every metre: the bank's rise over the field beside it, its foot, the top.
		std::vector<double> BankH, BankFoot, TopH, GapLen;
		double Metres = 0.0, Low = 0.0;
		int Gaps = 0, WayGaps = 0;
		// (a gap where a recorded man or vehicle crosses is one the rules ask for; where a vehicle drove, the bank is gone)
		auto OnWay = [&F](double X, double Y, bool bVehicles) {
			for (const LandField::Field::Way& W : F.Ways)
			{
				if (bVehicles && W.HalfWidth < 1.2) continue;
				for (size_t K = 0; K + 1 < W.Points.size(); ++K)
				{
					const double AX = W.Points[K].first, AY = W.Points[K].second, DX = W.Points[K + 1].first - AX, DY = W.Points[K + 1].second - AY, LL = DX * DX + DY * DY;
					const double U = LL > 0.0 ? std::clamp(((X - AX) * DX + (Y - AY) * DY) / LL, 0.0, 1.0) : 0.0;
					if (std::hypot(X - AX - DX * U, Y - AY - DY * U) < W.HalfWidth + 3.0) return true;
				}
			}
			return false;
		};
		// The fight's ground: within 30 m of a recorded man's way (by 5 m square).
		constexpr double FzSq = 5.0, FzPad = 60.0, FzReach = 30.0;
		const int FzX = static_cast<int>(std::ceil((F.Width() + 2.0 * FzPad) / FzSq)), FzY = static_cast<int>(std::ceil((F.Depth() + 2.0 * FzPad) / FzSq));
		std::vector<char> Fight(static_cast<size_t>(FzX) * FzY, 0);
		for (const LandField::Field::Way& W : F.Ways)
		{
			if (W.HalfWidth >= 1.2) continue;
			for (size_t K = 0; K + 1 < W.Points.size(); ++K)
			{
				const double AX = W.Points[K].first, AY = W.Points[K].second, DX = W.Points[K + 1].first - AX, DY = W.Points[K + 1].second - AY, LL = DX * DX + DY * DY;
				const int I0 = std::max(0, static_cast<int>((std::min(AX, AX + DX) - FzReach + FzPad) / FzSq)), I1 = std::min(FzX - 1, static_cast<int>((std::max(AX, AX + DX) + FzReach + FzPad) / FzSq));
				const int J0 = std::max(0, static_cast<int>((std::min(AY, AY + DY) - FzReach + FzPad) / FzSq)), J1 = std::min(FzY - 1, static_cast<int>((std::max(AY, AY + DY) + FzReach + FzPad) / FzSq));
				for (int J = J0; J <= J1; ++J)
					for (int I = I0; I <= I1; ++I)
					{
						char& Mark = Fight[static_cast<size_t>(J) * FzX + I];
						if (Mark) continue;
						const double MX = (I + 0.5) * FzSq - FzPad, MY = (J + 0.5) * FzSq - FzPad;
						const double U = LL > 0.0 ? std::clamp(((MX - AX) * DX + (MY - AY) * DY) / LL, 0.0, 1.0) : 0.0;
						if (std::hypot(MX - AX - DX * U, MY - AY - DY * U) < FzReach) Mark = 1;
					}
			}
		}
		auto InFight = [&](double X, double Y) {
			const int I = static_cast<int>((X + FzPad) / FzSq), J = static_cast<int>((Y + FzPad) / FzSq);
			return I >= 0 && J >= 0 && I < FzX && J < FzY && Fight[static_cast<size_t>(J) * FzX + I] != 0;
		};
		double FightMetres = 0.0, FightHigh = 0.0, High25 = 0.0, LongestOff = 0.0, Touch = 0.0, LongestLevel = 0.0;
		std::vector<double> Rise;
		for (const LandField::HedgeLine& H : G.Hedges())
		{
			if (H.Kind > 1) continue;
			double Run = 0.0, Since = 0.0, RunX = 0.0, RunY = 0.0;
			// (its top's rise and fall: in each 10 m along it, highest less lowest; and its longest stretch within 0.5 m)
			std::vector<double> Tops;
			std::vector<char> Fought;
			for (size_t K = 0; K + 1 < H.Points.size(); ++K)
			{
				const double AX = H.Points[K].first, AY = H.Points[K].second, BX = H.Points[K + 1].first, BY = H.Points[K + 1].second;
				const double L = std::hypot(BX - AX, BY - AY);
				if (L < 1e-6) continue;
				const double NX = -(BY - AY) / L, NY = (BX - AX) / L;
				for (double S = 0.0; S < L; S += 1.0)
				{
					const double X = AX + (BX - AX) * S / L, Y = AY + (BY - AY) * S / L;
					if (!In(X, Y)) continue;
					// (the field beside it: the higher side, 5 m out, so a lane's bank is measured from its field)
					const double Field = std::max(G.At(X + NX * 5.0, Y + NY * 5.0).Z, G.At(X - NX * 5.0, Y - NY * 5.0).Z);
					const double Top = Wall(X, Y) - Field;
					Metres += 1.0;
					Since += 1.0;
					TopH.push_back(Top);
					Tops.push_back(Top);
					Fought.push_back(InFight(X, Y) ? 1 : 0);
					if (Touched(X, Y, Field + Top)) Touch += 1.0;
					if (Top >= 2.5) High25 += 1.0;
					if (InFight(X, Y))
					{
						FightMetres += 1.0;
						if (Top >= 2.5) FightHigh += 1.0;
					}
					if (Since >= 5.0)
					{
						Since = 0.0;
						BankH.push_back(G.At(X, Y).Z - Field);
						double Foot = 0.0;
						for (int Side = -1; Side <= 1; Side += 2)
							for (double D = 0.25; D < 4.0; D += 0.25)
								if (G.At(X + NX * D * Side, Y + NY * D * Side).Z - Field < 0.1)
								{
									Foot += D;
									break;
								}
						BankFoot.push_back(Foot);
					}
					if (Top < 1.9)
					{
						Low += 1.0;
						if (Run == 0.0)
						{
							RunX = X;
							RunY = Y;
						}
						Run += 1.0;
					}
					else if (Run > 0.0)
					{
						if (Run >= 1.0)
						{
							++Gaps;
							GapLen.push_back(Run);
							if (OnWay(0.5 * (RunX + X), 0.5 * (RunY + Y), false)) ++WayGaps;
							if (Run > LongestOff && !OnWay(0.5 * (RunX + X), 0.5 * (RunY + Y), true)) LongestOff = Run;
							if (Run >= 8.0 && std::getenv("LAND_FIELD_GAPS"))
							{
								const double MX = 0.5 * (RunX + X), MY = 0.5 * (RunY + Y);
								int Veh = 0, Man = 0;
								for (const LandField::Field::Way& W : F.Ways)
									for (size_t Q = 0; Q + 1 < W.Points.size(); ++Q)
									{
										const double WX = W.Points[Q].first, WY = W.Points[Q].second, DX = W.Points[Q + 1].first - WX, DY = W.Points[Q + 1].second - WY, LL = DX * DX + DY * DY;
										const double U = LL > 0.0 ? std::clamp(((MX - WX) * DX + (MY - WY) * DY) / LL, 0.0, 1.0) : 0.0;
										if (std::hypot(MX - WX - DX * U, MY - WY - DY * U) < W.HalfWidth + 3.0) ++(W.HalfWidth >= 1.2 ? Veh : Man);
									}
								int Shrubs = 0, Trees = 0;
								double Tallest = 0.0;
								for (int B = 0; B <= static_cast<int>(LandField::Base::Cart); ++B)
									for (const LandField::Placed& Pl : G.Instances(static_cast<LandField::Base>(B)))
										if (std::hypot(Pl.X - MX, Pl.Y - MY) < 0.5 * Run + 1.0)
										{
											++(B <= static_cast<int>(LandField::Base::Bramble) ? Shrubs : Trees);
											if (B <= static_cast<int>(LandField::Base::Bramble)) Tallest = std::max(Tallest, Pl.Z + G.BaseOf(static_cast<LandField::Base>(B)).Height * Pl.ScaleZ - G.At(MX, MY).Z);
										}
								std::printf("      gap %.0f m from %.0f, %.0f to %.0f, %.0f: bank %.2f m at its middle, %d vehicle and %d men's segments near; %d shrubs (tallest %.1f m over the bank), %d other things\n", Run, RunX, RunY, X, Y,
								            G.At(MX, MY).Z - std::max(G.At(MX + NX * 5.0, MY + NY * 5.0).Z, G.At(MX - NX * 5.0, MY - NY * 5.0).Z), Veh, Man, Shrubs, Tallest, Trees);
							}
						}
						Run = 0.0;
					}
				}
			}
			for (size_t K = 0; K + 20 <= Tops.size(); K += 20)
			{
				const auto Ends = std::minmax_element(Tops.begin() + static_cast<std::ptrdiff_t>(K), Tops.begin() + static_cast<std::ptrdiff_t>(K + 20));
				Rise.push_back(*Ends.second - *Ends.first);
			}
			// (the art review asks no level run over 12 m; one in Normandy's 71 km runs 16, where broad crowns overlap)
			// (where its shrubs stand, 2.9 m or more, and men did not trample it: a vehicle's gap, a bank bare by a house's
			// wall or a hedge pushed through all along is no clipped hedge)
			for (size_t K = 0; K < Tops.size(); ++K)
			{
				if (Tops[K] < 2.9 || Fought[K]) continue;
				double Lo = Tops[K], Hi = Tops[K];
				size_t E = K + 1;
				for (; E < Tops.size() && Tops[E] >= 2.9 && !Fought[E]; ++E)
				{
					Lo = std::min(Lo, Tops[E]);
					Hi = std::max(Hi, Tops[E]);
					if (Hi - Lo >= 0.5) break;
				}
				LongestLevel = std::max(LongestLevel, static_cast<double>(E - K));
			}
		}
		std::printf("  bocage, along %.1f km of hedgerows and lane banks in the field:\n", Metres / 1000.0);
		std::printf("    bank over the field: median %.2f m (10%% %.2f, 90%% %.2f); its foot across %.1f m (10%% %.1f, 90%% %.1f)\n", Pctl(BankH, 0.5), Pctl(BankH, 0.1), Pctl(BankH, 0.9), Pctl(BankFoot, 0.5), Pctl(BankFoot, 0.1),
		            Pctl(BankFoot, 0.9));
		std::printf("    hedge's top over the field (bank and shrubs): median %.2f m (10%% %.2f, 90%% %.2f); under 1.9 m (seen over or through at a man's eye) %.1f%% of its length, %d gaps (%d of them where the recording's men or vehicles cross), median %.0f m, longest %.0f m\n",
		            Pctl(TopH, 0.5), Pctl(TopH, 0.1), Pctl(TopH, 0.9), 100.0 * Low / std::max(1.0, Metres), Gaps, WayGaps, Pctl(GapLen, 0.5), GapLen.empty() ? 0.0 : Pctl(GapLen, 1.0));
		std::printf("    2.5 m or more over the field: %.1f%% of its length; where the fight is (within 30 m of a man's way, %.1f km) %.1f%%; the longest run under 1.9 m but where a vehicle drove %.0f m\n",
		            100.0 * High25 / std::max(1.0, Metres), FightMetres / 1000.0, 100.0 * FightHigh / std::max(1.0, FightMetres), LongestOff);
		{
			int Ragged = 0;
			for (const double R : Rise) Ragged += R >= 1.0 ? 1 : 0;
			const double RaggedShare = static_cast<double>(Ragged) / std::max<size_t>(1, Rise.size()), TouchShare = Touch / std::max(1.0, Metres);
			std::printf("    its top rises and falls: in each 20 m, highest less lowest median %.1f m, 1 m or more in %.0f%% of them; the longest stretch of shrubs level within half a metre (away from the fight) %.0f m; a tree's leaves down to its top over %.0f%% of its length\n",
			            Pctl(Rise, 0.5), 100.0 * RaggedShare, LongestLevel, 100.0 * TouchShare);
			if (Metres > 1000.0)
				Check(Pctl(TopH, 0.5) >= 3.8 && Pctl(TopH, 0.5) <= 4.8 && Pctl(TopH, 0.1) >= 2.8 && Pctl(TopH, 0.9) >= 5.5 && RaggedShare >= 0.85 && LongestLevel <= 16.0 && TouchShare >= 0.7,
				      "the hedgerows stand 4 to 6 m over the field, untrimmed, the trees' leaves down to them (not a clipped hedge before an avenue)",
				      Fmt("top median %.2f m (10%% %.2f, 90%% %.2f); %.0f%% of 20 m rise 1 m", Pctl(TopH, 0.5), Pctl(TopH, 0.1), Pctl(TopH, 0.9), 100.0 * RaggedShare) +
				          Fmt("; level %.0f m at longest; leaves to the top over %.0f%%", LongestLevel, 100.0 * TouchShare));
		}
		if (Metres > 1000.0)
			Check(FightHigh >= 0.9 * FightMetres && LongestOff <= 8.0, "the hedges stay walls where the fight is (no hedge cleared for the men who cross it)",
			      Fmt("%.1f%% of %.1f km at 2.5 m or more; longest low run %.0f m", 100.0 * FightHigh / std::max(1.0, FightMetres), FightMetres / 1000.0, LongestOff));
		// The breaches: where the recording's men went over in numbers, each 4 m across at most and one in 40 m of a hedge.
		{
			std::vector<const LandField::HedgeOpening*> Br;
			int Gw = 0;
			for (const LandField::HedgeOpening& O : G.Openings())
			{
				if (O.Kind == 1) Br.push_back(&O);
				else ++Gw;
			}
			std::vector<double> Wide, Men;
			double Closest = 1e9;
			for (size_t A = 0; A < Br.size(); ++A)
			{
				Wide.push_back(Br[A]->Width);
				Men.push_back(Br[A]->Men);
				const double UX = std::cos(Br[A]->Yaw), UY = std::sin(Br[A]->Yaw);
				for (size_t B = A + 1; B < Br.size(); ++B)
				{
					// (on the same line: each across the other's within 3 m, heading within 20 degrees)
					const double DX = Br[B]->X - Br[A]->X, DY = Br[B]->Y - Br[A]->Y, VX = std::cos(Br[B]->Yaw), VY = std::sin(Br[B]->Yaw);
					const double Turn = std::fabs(std::remainder(Br[B]->Yaw - Br[A]->Yaw, 3.14159265358979));
					if (std::fabs(DX * UY - DY * UX) < 3.0 && std::fabs(DX * VY - DY * VX) < 3.0 && Turn < 0.35) Closest = std::min(Closest, std::fabs(DX * UX + DY * UY));
				}
			}
			if (Gw == 0 && Br.empty()) std::printf("    openings: none\n");
			else std::printf("    openings: %d gateways; %zu breaches blown where the men crossed, %.1f to %.1f m across (median %.1f), gathering %.0f to %.0f crossings each (median %.0f); the closest two on one hedge %.0f m apart\n", Gw,
			            Br.size(), Pctl(Wide, 0.0), Pctl(Wide, 1.0), Pctl(Wide, 0.5), Pctl(Men, 0.0), Pctl(Men, 1.0), Pctl(Men, 0.5), Closest);
			Check(Wide.empty() || (Pctl(Wide, 1.0) <= 4.0 + 1e-6 && Closest >= 40.0 - 1e-6), "a breach is 4 m across at most, one in 40 m of hedge",
			      Fmt("widest %.1f m, closest two %.0f m apart", Pctl(Wide, 1.0), Closest));
		}
		// The gateways: from the hedge's end at each gate's hinge to the next hedge's end across the gap, how wide it is
		// open (bank and shrubs under a metre over the gateway's ground).
		{
			std::vector<std::pair<double, double>> Ends;
			std::vector<size_t> EndLine;
			for (size_t L = 0; L < G.Hedges().size(); ++L)
			{
				const LandField::HedgeLine& H = G.Hedges()[L];
				if (H.Kind > 1 || H.Points.size() < 2) continue;
				for (const auto& E : { H.Points.front(), H.Points.back() })
				{
					Ends.push_back(E);
					EndLine.push_back(L);
				}
			}
			std::vector<double> Open;
			auto Lp = [](double A, double B, double T) { return A + (B - A) * T; };
			size_t InField = 0;
			for (const LandField::Placed& P : G.Instances(Base::Gate))
			{
				if (!In(P.X, P.Y)) continue;
				++InField;
				size_t A = Ends.size();
				double DA = 3.0;
				for (size_t K = 0; K < Ends.size(); ++K)
				{
					const double D = std::hypot(Ends[K].first - P.X, Ends[K].second - P.Y);
					if (D < DA)
					{
						DA = D;
						A = K;
					}
				}
				if (A == Ends.size()) continue;
				size_t B = Ends.size();
				double DB = 9.0;
				for (size_t K = 0; K < Ends.size(); ++K)
				{
					if (EndLine[K] == EndLine[A]) continue;
					const double D = std::hypot(Ends[K].first - Ends[A].first, Ends[K].second - Ends[A].second);
					if (D < DB)
					{
						DB = D;
						B = K;
					}
				}
				if (B == Ends.size()) continue;
				const double AX = Ends[A].first, AY = Ends[A].second, BX = Ends[B].first, BY = Ends[B].second;
				double Floor = 1e9;
				for (double T = 0.0; T <= 1.0; T += 0.05) Floor = std::min(Floor, G.At(Lp(AX, BX, T), Lp(AY, BY, T)).Z);
				double Best = 0.0, Cur = 0.0;
				const double Step = 0.25 / std::max(0.25, DB);
				for (double T = 0.0; T <= 1.0; T += Step)
				{
					if (Wall(Lp(AX, BX, T), Lp(AY, BY, T)) < Floor + 1.0) Cur += 0.25;
					else Cur = 0.0;
					Best = std::max(Best, Cur);
				}
				Open.push_back(Best);
			}
			std::printf("    gateways: %zu gates in the field, %zu measured across their gap: open %.1f m median (10%% %.1f, 90%% %.1f)\n", InField, Open.size(), Pctl(Open, 0.5), Pctl(Open, 0.1), Pctl(Open, 0.9));
		}
		// The hedgerow trees: within 2.5 m of a hedge line, their spacing along it and their height over the ground.
		{
			std::vector<double> Spacing, High;
			int Trees = 0, Pollards = 0;
			std::vector<std::pair<double, double>> Pts;
			std::vector<std::pair<double, int>> Along;
			std::vector<std::vector<std::pair<double, double>>> TreeGrid(static_cast<size_t>(CX) * CY);
			for (const Base B : { Base::Oak, Base::Elm, Base::Ash, Base::Beech, Base::Pollard })
			{
				const LandField::BaseMesh& Bm = G.BaseOf(B);
				for (const LandField::Placed& P : G.Instances(B))
				{
					const int I = static_cast<int>(std::floor((P.X + 300.0) / Sq4)), J = static_cast<int>(std::floor((P.Y + 300.0) / Sq4));
					if (I < 0 || J < 0 || I >= CX || J >= CY) continue;
					TreeGrid[static_cast<size_t>(J) * CX + I].push_back({ P.X, P.Y });
					if (!In(P.X, P.Y)) continue;
					// (a hedge's tree stands on or by its bank)
					const double Field = std::min({ G.At(P.X + 5.0, P.Y).Z, G.At(P.X - 5.0, P.Y).Z, G.At(P.X, P.Y + 5.0).Z, G.At(P.X, P.Y - 5.0).Z });
					if (P.Z - Field < 0.3) continue;
					++Trees;
					if (B == Base::Pollard) ++Pollards;
					High.push_back(P.Z + Bm.Height * P.ScaleZ - Field);
				}
			}
			for (const LandField::HedgeLine& H : G.Hedges())
			{
				if (H.Kind > 1) continue;
				double S0 = 0.0;
				std::vector<double> At;
				for (size_t K = 0; K + 1 < H.Points.size(); ++K)
				{
					const double AX = H.Points[K].first, AY = H.Points[K].second, BX = H.Points[K + 1].first, BY = H.Points[K + 1].second;
					const double L = std::hypot(BX - AX, BY - AY);
					if (L < 1e-6) continue;
					const int I = static_cast<int>(std::floor((0.5 * (AX + BX) + 300.0) / Sq4)), J = static_cast<int>(std::floor((0.5 * (AY + BY) + 300.0) / Sq4));
					for (int DJ = -2; DJ <= 2; ++DJ)
						for (int DI = -2; DI <= 2; ++DI)
						{
							if (I + DI < 0 || J + DJ < 0 || I + DI >= CX || J + DJ >= CY) continue;
							for (const auto& T : TreeGrid[static_cast<size_t>(J + DJ) * CX + I + DI])
							{
								const double U = ((T.first - AX) * (BX - AX) + (T.second - AY) * (BY - AY)) / (L * L);
								if (U < 0.0 || U >= 1.0) continue;
								const double D = std::fabs((T.first - AX) * (BY - AY) - (T.second - AY) * (BX - AX)) / L;
								if (D < 2.5) At.push_back(S0 + U * L);
							}
						}
					S0 += L;
				}
				if (!In(H.Points[H.Points.size() / 2].first, H.Points[H.Points.size() / 2].second) || S0 < 40.0) continue;
				std::sort(At.begin(), At.end());
				At.erase(std::unique(At.begin(), At.end(), [](double A, double B) { return std::fabs(A - B) < 0.5; }), At.end());
				for (size_t K = 1; K < At.size(); ++K) Spacing.push_back(At[K] - At[K - 1]);
				if (At.empty()) Spacing.push_back(S0);
			}
			std::printf("    hedgerow trees: %d on banks in the field (%d pollards), %.1f m to the top over the field median (10%% %.1f, 90%% %.1f); spaced along their hedge median %.1f m (25%% %.1f, 75%% %.1f, 90%% %.1f)\n", Trees, Pollards,
			            Pctl(High, 0.5), Pctl(High, 0.1), Pctl(High, 0.9), Pctl(Spacing, 0.5), Pctl(Spacing, 0.25), Pctl(Spacing, 0.75), Pctl(Spacing, 0.9));
		}
		// Sight lines at a man's eye from the middles of fields.
		std::vector<double> Sight, Across;
		int Fields = 0, Own = 0;
		{
			std::map<int, std::pair<std::pair<double, double>, int>> Mid;
			for (double Y = 25.0; Y < F.Depth() - 25.0; Y += 10.0)
				for (double X = 25.0; X < F.Width() - 25.0; X += 10.0)
				{
					const int P = G.ParcelAt(X, Y);
					if (P < 0) continue;
					auto& M = Mid[P];
					M.first.first += X;
					M.first.second += Y;
					++M.second;
				}
			int Index = 0;
			for (const auto& [P, M] : Mid)
			{
				if (M.second < 60) continue; // 6000 square metres and more
				if (Index++ % 6 != 0) continue;
				const double X = M.first.first / M.second, Y = M.first.second / M.second;
				const LandField::Surface Su = G.At(X, Y);
				if (G.ParcelAt(X, Y) != P || (Su.What != LandField::Drawn::Pasture && Su.What != LandField::Drawn::Crop)) continue;
				++Fields;
				const double Eye = Su.Z + 1.7;
				for (int K = 0; K < 16; ++K)
				{
					const double A = K * 2.0 * 3.14159265358979 / 16.0;
					double D = 1.0, Leaves = 1e9;
					for (; D < 600.0; D += 1.0)
					{
						const double QX = X + std::cos(A) * D, QY = Y + std::sin(A) * D;
						if (Leaves > 1e8 && G.ParcelAt(QX, QY) != P) Leaves = D;
						if (Wall(QX, QY) > Eye) break;
					}
					Sight.push_back(D);
					if (D <= Leaves + 8.0) ++Own;
				}
				// (and across the field, from its hedge on one side to its hedge on the other: what a man at its edge sees)
				for (int K = 0; K < 8; ++K) Across.push_back(Sight[Sight.size() - 16 + static_cast<size_t>(K)] + Sight[Sight.size() - 8 + static_cast<size_t>(K)]);
			}
		}
		const double Rays = std::max<double>(1.0, static_cast<double>(Sight.size()));
		std::printf("    sight at a man's eye (1.7 m) from %d field middles, 16 ways each: median %.0f m (10%% %.0f, 25%% %.0f, 75%% %.0f, 90%% %.0f), %.0f%% past 250 m; %.0f%% stopped by the field's own hedge\n", Fields, Pctl(Sight, 0.5), Pctl(Sight, 0.1),
		            Pctl(Sight, 0.25), Pctl(Sight, 0.75), Pctl(Sight, 0.9), 100.0 * static_cast<double>(std::count_if(Sight.begin(), Sight.end(), [](double D) { return D > 250.0; })) / Rays, 100.0 * Own / Rays);
		std::printf("    across those fields, hedge to hedge: median %.0f m (10%% %.0f, 25%% %.0f, 75%% %.0f, 90%% %.0f)\n", Pctl(Across, 0.5), Pctl(Across, 0.1), Pctl(Across, 0.25), Pctl(Across, 0.75), Pctl(Across, 0.9));
		OwnShare = Own / Rays;
		return Pctl(Sight, 0.5);
	}

	/** Whether a kit slot's house goes down into the ground on a plinth of its own (LandHouse's), needing no footing under it. */
	bool HasPlinth(const LandField::BaseMesh& Bm)
	{
		for (size_t K = 2; K < Bm.Near.Positions.size(); K += 3)
			if (Bm.Near.Positions[K] < -0.55f) return true;
		return false;
	}
}

/** The day's light (Battle/LandDay): a high sun keeps the numbers that every battle was lit by, a low one opens the field
 * to them without a jump on the way down, and the hours stand where a sun is up. */
void CheckDay()
{
	const double Rad = 3.14159265358979323846 / 180.0;
	double Off = 0.0, Darkest = 1e9, Jump = 0.0;
	for (const double Cover : { 0.1, 0.45, 0.7 })
	{
		LandDay::Lamps Last;
		for (int Tenths = 900; Tenths >= 80; --Tenths)
		{
			LandDay::Ask A;
			A.Cover = Cover;
			A.SunZ = std::sin(Tenths / 10.0 * Rad);
			// (HideTheTable's own sums, as they stood before LandDay)
			const double Whole = (7.0 - 2.5 * Cover) * A.SunZ + 0.5, Key = 0.64 * Whole / A.SunZ, Sky = std::max(0.72 + 0.25 * Cover, 0.6 * 0.36 * Whole / 0.15);
			const double Fill = std::max(0.05, (0.36 * Whole - 0.15 * Sky) / std::sin(60.0 * Rad));
			const LandDay::Lamps Was = LandDay::LampsOf(A);
			Off = std::max({ Off, std::fabs(Was.Key - Key), std::fabs(Was.SkyLight - Sky), std::fabs(Was.Fill - Fill) });
			A.bLow = true;
			const LandDay::Lamps Now = LandDay::LampsOf(A);
			if (Tenths >= 400) Off = std::max({ Off, std::fabs(Now.Key - Key), std::fabs(Now.SkyLight - Sky), std::fabs(Now.Fill - Fill), std::fabs(Now.KeyKelvin - 5200.0) });
			Darkest = std::min(Darkest, Now.Whole / ((7.0 - 2.5 * Cover) * std::sin(40.0 * Rad) + 0.5));
			if (Tenths < 900) Jump = std::max({ Jump, std::fabs(Now.Key - Last.Key), std::fabs(Now.Shade - Last.Shade) * 10.0, std::fabs(Now.KeyKelvin - Last.KeyKelvin) / 200.0 });
			Last = Now;
		}
	}
	Check(Off < 1e-9, "a high sun's lamps are what they were", Fmt("%.12f off at the most", Off));
	Check(Darkest > 0.8 && Jump < 0.2, "a low sun lights the field, and sinks without a jump", Fmt("%.2f of a high sun's light at the least; %.3f the most a tenth of a degree changes", Darkest, Jump));
	int Lows = 0, Kept = 0, All = 0;
	double Least = 90.0;
	for (int Month = 1; Month <= 12; ++Month)
		for (uint64_t Seed = 1; Seed <= 200; ++Seed)
		{
			const double Hour = LandDay::HourOf(Seed * 7919, 49.0, Month, 0.3, false, 10.0), Height = LandDay::SunHeight(49.0, Month, Hour);
			++All;
			Kept += Hour == 10.0 ? 1 : 0;
			Lows += Height < 18.0 ? 1 : 0;
			Least = std::min(Least, Height);
		}
	Check(Least > LandDay::LeastSun && Lows > All / 4 && Kept > All / 5 && Kept < All * 2 / 5, "the campaign's battles are fought from the first light to the last sun",
		Fmt("the lowest sun %.0f degrees; %.0f in a hundred under 18", Least, 100.0 * Lows / All) + Fmt(", %.0f at ten as before", 100.0 * Kept / All));
	Check(LandDay::HourOf(5, 49.0, 7, 0.3, false, 9.5) == 9.5 && LandDay::HourOf(5, 49.0, 7, 0.9, true, 11.0) == 11.0, "a recording's own hour and a closed sky's stay", "");
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::fprintf(stderr, "usage: land_field_test <recording.json> [picture folder]\n");
		return 2;
	}
	CheckDay();
	std::ifstream In(Argv[1], std::ios::binary);
	std::stringstream Buf;
	Buf << In.rdbuf();
	const std::string Text = Buf.str();
	Json Rec;
	Reader Rd{ Text };
	if (Text.empty() || !Rd.Value(Rec) || Rec.K != Json::Object)
	{
		std::fprintf(stderr, "cannot read %s\n", Argv[1]);
		return 2;
	}
	const Json* Fj = Rec.Get("field");
	if (!Fj)
	{
		std::fprintf(stderr, "%s has no field\n", Argv[1]);
		return 2;
	}
	LandField::Field F;
	F.Cols = static_cast<int>(Fj->Num("cols", 0));
	F.Rows = static_cast<int>(Fj->Num("rows", 0));
	F.Cell = Fj->Num("cell", 25.0);
	if (const Json* G = Fj->Get("grounds"))
		for (const Json& S : G->A) F.Grounds.push_back(S.S);
	if (const Json* G = Fj->Get("ground"))
		for (const Json& N : G->A) F.Ground.push_back(static_cast<int>(N.N));
	if (const Json* G = Fj->Get("height"))
		for (const Json& N : G->A) F.Height.push_back(N.N);
	if (const Json* G = Fj->Get("storeys"))
		for (const Json& N : G->A) F.Storeys.push_back(static_cast<int>(N.N));
	if (const Json* T = Fj->Get("town"); T && T->K == Json::Object)
	{
		F.bTown = true;
		F.TownX = T->Num("x", 0.0);
		F.TownY = T->Num("y", 0.0);
		F.TownR = T->Num("r", 150.0);
	}
	if (const Json* P = Fj->Get("place"))
		if (const Json* T = P->Get("terrain"); T && T->K == Json::String) F.Terrain = T->S;
	// The look of the land (LandScape): the recording's own word and snow where it gives them, the place from the sky's
	// latLon. LAND_FIELD_LOOK ("desert", "med", "jungle", "island", "farmland", "bocage"), LAND_FIELD_LATLON ("lat lon"),
	// LAND_FIELD_SNOW (0 to 1), LAND_FIELD_MONTH (1 to 12) and LAND_FIELD_TERRAIN lay a recording's battle on other ground.
	if (const Json* L = Fj->Get("look"); L && L->K == Json::String) F.Look = L->S;
	F.Snow = Fj->Num("snow", -1.0);
	if (const Json* Sky = Rec.Get("sky"))
		if (const Json* L = Sky->Get("latLon"); L && L->A.size() == 2)
		{
			F.Lat = L->A[0].N;
			F.Lon = L->A[1].N;
		}
	if (const Json* D = Rec.Get("date"); D && D->K == Json::String)
	{
		static const char* const Months[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
		for (int M = 0; M < 12; ++M)
			if (D->S.find(Months[M]) != std::string::npos) F.Month = M + 1;
	}
	F.Seed = static_cast<uint64_t>(Rec.Num("seed", 1.0));
	if (const char* V = std::getenv("LAND_FIELD_LOOK")) F.Look = V;
	if (const char* V = std::getenv("LAND_FIELD_LATLON")) std::sscanf(V, "%lf %lf", &F.Lat, &F.Lon);
	if (const char* V = std::getenv("LAND_FIELD_SNOW")) F.Snow = std::atof(V);
	if (const char* V = std::getenv("LAND_FIELD_TRIAL")) F.Trial = V; // (the looks on trial: Field::Trial)
	if (const char* V = std::getenv("LAND_FIELD_WEATHER")) F.Weather = V; // (the campaign's weather word: "mud")
	if (const char* V = std::getenv("LAND_FIELD_RAIN")) F.Rain = std::atof(V); // (rain's wetness on the open ground, 0 to 1: Field::Rain)
	if (const char* V = std::getenv("LAND_FIELD_MONTH")) F.Month = std::atoi(V);
	if (const char* V = std::getenv("LAND_FIELD_TERRAIN")) F.Terrain = V;
	if (std::getenv("LAND_FIELD_OLD_RIVER_BED")) F.bOldRiverBed = true; // (the game's -TheaterLandOldRiverBed: Field::bOldRiverBed)
	// (rain or snow seen falling, release 2's G10: LAND_FIELD_FALL="rain,0.8" (or "snow,0.5", a strength alone, or "word"
	// for the campaign's own word and the recording's sky: the game's -TheaterLandFalling) paints it over the pictures,
	// and wets the field under rain as the game does (LandWeather::RainOnField), unless LAND_FIELD_RAIN says otherwise)
	LandWeather::Asked FallAsked;
	const bool bFallAsked = std::getenv("LAND_FIELD_FALL") != nullptr;
	if (bFallAsked)
	{
		const std::string FallWord = std::getenv("LAND_FIELD_FALL");
		FallAsked.Word = F.Weather;
		if (const Json* Sky = Rec.Get("sky"))
		{
			FallAsked.Cover = Sky->Num("cover", 0.45);
			FallAsked.bDeck = FallAsked.Cover >= 0.8 || (Sky->Get("kind") && Sky->Get("kind")->K == Json::String && Sky->Get("kind")->S == "deck");
		}
		if (FallWord != "word") LandWeather::ReadForced(FallWord, FallAsked.ForcedKind, FallAsked.ForcedStrength);
		FallAsked.Look = LandScape::NameOf(LandScape::Pick(F));
		if (!std::getenv("LAND_FIELD_RAIN")) F.Rain = LandWeather::RainOnField(FallAsked, LandWeather::Book());
	}
	// The open steppe, where the recording lays it (field.steppe), and the east kit's models beside the recordings
	// (Content/Models/East: the recording's folder's ../../Models/East), as the game reads them.
	if (const Json* St = Fj->Get("steppe"); St && St->K == Json::Object)
	{
		LandField::SteppeLay& L = F.Steppe;
		auto Digits = [](const Json* J, std::vector<uint8_t>& Out) {
			if (J && J->K == Json::String)
				for (const char Ch : J->S) Out.push_back(static_cast<uint8_t>(Ch >= '0' && Ch <= '9' ? Ch - '0' : 0));
		};
		auto Line = [](const Json* J, std::vector<std::pair<double, double>>& Out) {
			if (J)
				for (const Json& P : J->A)
					if (P.A.size() >= 2) Out.push_back({ P.A[0].N, P.A[1].N });
		};
		if (const Json* Fl = St->Get("fields"))
		{
			L.Turn = Fl->Num("turn", 0.0);
			L.CX = Fl->Num("cx", F.Width() / 2.0);
			L.CY = Fl->Num("cy", F.Depth() / 2.0);
			if (const Json* X = Fl->Get("xs"))
				for (const Json& N : X->A) L.Xs.push_back(N.N);
			if (const Json* Y = Fl->Get("ys"))
				for (const Json& N : Y->A) L.Ys.push_back(N.N);
			if (const Json* S = Fl->Get("shift"))
				for (const Json& N : S->A) L.Shift.push_back(N.N);
			Digits(Fl->Get("patch"), L.Patch);
		}
		Digits(St->Get("crop"), L.Crop);
		if (const Json* B = St->Get("balka"))
		{
			Line(B->Get("line"), L.Balka);
			L.BalkaDeep = B->Num("deep", 0.0);
		}
		if (const Json* R = St->Get("rail"))
		{
			Line(R->Get("line"), L.Rail);
			L.RailBank = R->Num("bank", 0.0);
		}
		if (const Json* H = St->Get("hill"))
		{
			L.HillX = H->Num("x", 0.0);
			L.HillY = H->Num("y", 0.0);
			L.HillR = H->Num("r", 0.0);
			L.HillRise = H->Num("rise", 0.0);
		}
		L.bOn = L.Xs.size() >= 2 && L.Ys.size() >= 2;
		const std::filesystem::path KitDir = std::filesystem::path(Argv[1]).parent_path() / ".." / ".." / "Models" / "East";
		int Kits = 0;
		for (const char* Name : { "Khata", "BurntChimney", "TelegraphPole", "WattleFence", "WellSweep", "Haystack", "Birch" })
		{
			std::ifstream KitIn(KitDir / (std::string(Name) + ".json"), std::ios::binary);
			if (!KitIn) continue;
			std::stringstream KitBuf;
			KitBuf << KitIn.rdbuf();
			L.Kit[Name] = KitBuf.str();
			++Kits;
		}
		std::printf("steppe: %zu fields, %zu railway points (bank %.1f m), balka %zu points, the east kit's models %d of 7\n", L.Patch.size(), L.Rail.size(), L.RailBank, L.Balka.size(), Kits);
	}
	// A region's kit (LandScape::KitWanted): Content/Models/<Folder> beside the recordings, as the game reads it, else the
	// shared folder's battle-models/<folder>/models (LAND_FIELD_KITS=<folder> to read another).
	{
		std::string Folder;
		std::vector<std::string> Names;
		for (int Part = 0; LandScape::KitWanted(F, Folder, Names, Part); ++Part)
		{
			std::string Lower = Folder;
			for (char& Ch : Lower) Ch = static_cast<char>(std::tolower(static_cast<unsigned char>(Ch)));
			std::vector<std::filesystem::path> Dirs;
			if (const char* V = std::getenv("LAND_FIELD_KITS")) Dirs.push_back(V);
			Dirs.push_back(std::filesystem::path(Argv[1]).parent_path() / ".." / ".." / "Models" / Folder);
			Dirs.push_back(std::filesystem::path("/mnt/project-files/battle-models") / Lower / "models");
			int Read = 0;
			std::string From;
			for (const std::string& Name : Names)
				for (const std::filesystem::path& D : Dirs)
				{
					std::ifstream KitIn(D / (Name + ".json"), std::ios::binary);
					if (!KitIn) continue;
					std::stringstream KitBuf;
					KitBuf << KitIn.rdbuf();
					F.Kit[Name] = KitBuf.str();
					++Read;
					if (From.find(D.string()) == std::string::npos) From += (From.empty() ? "" : ", ") + D.string();
					break;
				}
			std::printf("look %s (%s at %.1f, %.1f): the %s kit's models %d of %zu (%s)\n", LandScape::NameOf(LandScape::Pick(F)), LandScape::ClimateAt(F.Lat, F.Lon), F.Lat, F.Lon, Folder.c_str(), Read, Names.size(),
			            From.empty() ? "none found: plain stand-ins" : From.c_str());
		}
	}
	const bool bSteppe = F.Steppe.bOn;
	std::string Key = "battle";
	if (const Json* K = Rec.Get("key"); K && K->K == Json::String) Key = K->S;
	int Vehicles = 0, Men = 0;
	if (const Json* Ms = Rec.Get("men"))
		for (const Json& M : Ms->A)
		{
			const Json* R = M.Get("r");
			const std::string Role = R ? R->S : "";
			LandField::Field::Way W;
			W.HalfWidth = Role == "tank" ? 2.0 : (Role == "gun" || Role == "lorry") ? 1.6 : 0.5;
			if (const Json* At = M.Get("at"))
				for (const Json& P : At->A)
				{
					if (P.A.size() < 3) continue;
					const double X = P.A[1].N, Y = P.A[2].N;
					if (!W.Points.empty() && std::hypot(X - W.Points.back().first, Y - W.Points.back().second) < 0.75) continue;
					W.Points.push_back({ X, Y });
				}
			if (W.Points.size() < 2) continue;
			(W.HalfWidth >= 1.2 ? Vehicles : Men) += 1;
			F.Ways.push_back(std::move(W));
		}
	if (std::getenv("LAND_FIELD_NO_WAYS")) F.Ways.clear(); // (as the game lays a battle about to be fought: no man's way is known yet)
	std::printf("%s: field %d x %d cells of %.0f m (%.0f x %.0f m), %zu ways (%d vehicles, %d men), town %s\n", Key.c_str(), F.Cols, F.Rows, F.Cell, F.Width(), F.Depth(), F.Ways.size(), Vehicles, Men,
	            F.bTown ? Fmt("at %.0f, %.0f r %.0f m", F.TownX, F.TownY, F.TownR).c_str() : "none");

	const auto Start = std::chrono::steady_clock::now();
	LandField::Ground GroundMade(F);
	// (burnt ground without the scorch layer, for a picture or a count: LAND_FIELD_BURN="x y core outer; x y core outer")
	if (const char* Burns = std::getenv("LAND_FIELD_BURN"))
		for (const char* At = Burns; At && *At;)
		{
			double BX = 0.0, BY = 0.0, BCore = 0.0, BOuter = 0.0;
			if (std::sscanf(At, "%lf %lf %lf %lf", &BX, &BY, &BCore, &BOuter) == 4) GroundMade.AddBurn(BX, BY, BCore, BOuter);
			At = std::strchr(At, ';');
			if (At) ++At;
		}
	const LandField::Ground& G = GroundMade;
	// A region's ground (LandScape: the desert, the Mediterranean, the jungle, the islands, the farmland): the bocage's
	// own checks (its hedges, gates, cow paths, church, sunken lanes, closed views, corn) are not asked of it; its own are.
	const std::string LookLaid = G.LookWord();
	const bool bRegion = LookLaid != "bocage" && LookLaid != "steppe";
	// A ruined city (LandCity): most of its ground is paved street, yard or a building's floor, so a round landed at
	// random leaves a shallow hole far more often than in open country, and a tank driven straight across the field
	// spends much of her run inside blocks where she would never go. The checks that count on open country say so.
	const bool bCity = LookLaid == "city";
	const double Build = Seconds(Start);
	const LandField::Tally& T = G.Laid();
	std::printf("built in %.2f s (core %.2f s: heights, lanes, parcels, hedges, village, instances; meshes %.2f s: tiles, ring, bases)\n", Build, T.CoreSeconds, T.MeshSeconds);
	// LAND_FIELD_HEDGES=<folder>: the hedges and their openings as laid, for the rules (<key>-hedges.json): metres from
	// the field's south-west corner, a hedge's points along its bank's middle after its gaps are cut, an opening's yaw
	// the hedge's own heading there (radians from east).
	if (const char* Dir = std::getenv("LAND_FIELD_HEDGES"))
	{
		const std::string Path = std::string(Dir) + "/" + Key + "-hedges.json";
		if (FILE* Out = std::fopen(Path.c_str(), "w"))
		{
			static const char* const KindWords[] = { "hedgerow", "lane_bank", "wood_edge", "garden", "wall" };
			std::fprintf(Out, "{\"field\":\"%s\",\"width\":%.1f,\"depth\":%.1f,\"ways\":%zu,\"hedges\":[", Key.c_str(), F.Width(), F.Depth(), F.Ways.size());
			bool bFirst = true;
			int Lines = 0, Gates = 0, Breaches = 0;
			for (const LandField::HedgeLine& H : G.Hedges())
			{
				if (H.Kind < 0 || H.Kind > 4 || H.Points.size() < 2) continue; // (the far ring's strips are scenery)
				std::fprintf(Out, "%s\n{\"kind\":\"%s\",\"points\":[", bFirst ? "" : ",", KindWords[H.Kind]);
				for (size_t K = 0; K < H.Points.size(); ++K) std::fprintf(Out, "%s[%.2f,%.2f]", K ? "," : "", H.Points[K].first, H.Points[K].second);
				std::fprintf(Out, "]}");
				bFirst = false;
				++Lines;
			}
			std::fprintf(Out, "\n],\"openings\":[");
			bFirst = true;
			for (const LandField::HedgeOpening& O : G.Openings())
			{
				std::fprintf(Out, "%s\n{\"x\":%.2f,\"y\":%.2f,\"yaw\":%.4f,\"width\":%.2f,\"kind\":\"%s\",\"men\":%d}", bFirst ? "" : ",", O.X, O.Y, O.Yaw, O.Width, O.Kind == 0 ? "gate" : "breach", O.Men);
				bFirst = false;
				++(O.Kind == 0 ? Gates : Breaches);
			}
			std::fprintf(Out, "\n]}\n");
			std::fclose(Out);
			std::printf("  hedges for the rules: %d lines, %d gates, %d breaches -> %s\n", Lines, Gates, Breaches, Path.c_str());
		}
		else std::printf("  hedges for the rules: could not write %s\n", Path.c_str());
	}
	std::printf("  %d parcels in the field and its band, mean %.0f m across; %d lanes, %.1f km; %.1f km of banks and walls; %d gates; %d hedges opened by the recording's vehicles\n", T.Parcels, T.ParcelMean, T.Lanes,
	            T.LaneKm, T.HedgeKm, T.Gates, T.WayGaps);
	std::printf("  village: %d houses, barns and byres (%d damaged), church %s, %d farmsteads\n", T.Houses, T.Damaged, T.bChurch ? "yes" : "no", T.Farmsteads);
	// (the bocage's fields in another month than July: the trial "fieldmonths"; as the month is north of the line)
	const int FieldMonth = !F.Steppe.bOn && !bRegion && F.Tried("fieldmonths") ? (F.Lat < 0.0 ? (F.Month + 5) % 12 + 1 : F.Month) : 0;
	const bool bCornStands = FieldMonth <= 0 || (FieldMonth >= 5 && FieldMonth <= 8);
	{
		// What the fields grow, by their ground in the field (a 4 m sample): mid-July, the harvest barely begun (the
		// environment review of 22 November: stubble 3% of the arable at most, the barley's only).
		std::map<std::string, double> Area;
		double Arable = 0.0, Grass = 0.0, All = 0.0;
		for (double Y = 2.0; Y < F.Depth(); Y += 4.0)
			for (double X = 2.0; X < F.Width(); X += 4.0)
			{
				const std::string C = G.CropOfParcel(G.ParcelAt(X, Y));
				if (C.empty()) continue;
				Area[C] += 16.0;
				All += 16.0;
				if (C == "wheat" || C == "barley" || C == "oats" || C == "green wheat" || C == "stubble" || C == "roots" || C == "rye" || C == "young corn" || C == "ploughed") Arable += 16.0;
				else Grass += 16.0;
			}
		std::string Line;
		for (const auto& Kv : Area) Line += Kv.first + Fmt(" %.0f%%, ", 100.0 * Kv.second / std::max(1.0, All));
		std::printf("  crops by ground: %sarable %.0f%%, grass %.0f%%\n", Line.c_str(), 100.0 * Arable / std::max(1.0, All), 100.0 * Grass / std::max(1.0, All));
		if (FieldMonth > 0)
		{
			const double Standing = Area["wheat"] + Area["barley"] + Area["oats"] + Area["green wheat"];
			const bool bHay = FieldMonth >= 6 && FieldMonth <= 8, bRoots = FieldMonth >= 6 && FieldMonth <= 10;
			Check((bCornStands || Standing == 0.0) && (bHay || Area["hay cut"] == 0.0) && (bRoots || Area["roots"] == 0.0) && (!bCornStands || Standing > 0.1 * Arable), "the hedged fields are their month's: corn stands from May to August, hay lies from June to August, roots stand from June to October",
				Fmt("month %.0f: %.0f%% of the arable standing corn, hay cut %.0f sq m, roots %.0f sq m", static_cast<double>(FieldMonth), 100.0 * Standing / std::max(1.0, Arable), Area["hay cut"], Area["roots"]));
		}
		if (Arable > 0.0 && !F.Steppe.bOn && !bRegion && (FieldMonth <= 0 || FieldMonth == 7)) // Normandy's July only: a region's harvest keeps its own calendar
			Check(Area["stubble"] <= 0.035 * Arable, "mid-July: the harvest barely begun (stubble 3% of the arable at most)", Fmt("stubble %.1f%% of the arable", 100.0 * Area["stubble"] / Arable));
	}
	if (F.Tried("openroads") && (F.Steppe.bOn || bRegion))
	{
		// The roads of open country (the trial "openroads"): none cut off where the rules' field works lie across it, none
		// farther from the rules' own road than a cart would cut a corner, and over the steppe no jog like a stair's.
		auto GroundIs = [&F](double X, double Y) -> std::string {
			const int I = static_cast<int>(std::floor(X / F.Cell)), J = static_cast<int>(std::floor(Y / F.Cell));
			if (I < 0 || J < 0 || I >= F.Cols || J >= F.Rows) return "";
			const int K = F.Ground[static_cast<size_t>(J) * F.Cols + I];
			return K >= 0 && static_cast<size_t>(K) < F.Grounds.size() ? F.Grounds[static_cast<size_t>(K)] : "";
		};
		int CutOff = 0, Jogs = 0;
		double Strays = 0.0, Sharpest = 0.0;
		for (const auto& L : G.Lanes())
		{
			if (L.size() < 40) continue;
			for (const bool bBack : { false, true })
			{
				const auto A = bBack ? L.back() : L.front(), B = bBack ? L[L.size() - 16] : L[15];
				const double Long = std::max(1e-6, std::hypot(A.first - B.first, A.second - B.second));
				const double Ux = (A.first - B.first) / Long, Uy = (A.second - B.second) / Long;
				bool bMet = false;
				for (const auto& O : G.Lanes())
					for (size_t K = 0; K < O.size() && !bMet; K += 4) bMet = &O != &L && std::hypot(O[K].first - A.first, O[K].second - A.second) < 12.0;
				// (dug ground right behind its end, and a road again behind that)
				bool bDug = false, bRoad = false;
				for (double S = 10.0; S < 260.0 && !bRoad; S += 5.0)
				{
					const std::string At = GroundIs(A.first + Ux * S, A.second + Uy * S);
					if (S < 40.0 && At == "works") bDug = true;
					bRoad = bDug && At == "road";
				}
				CutOff += !bMet && bRoad ? 1 : 0;
			}
			for (size_t K = 0; K < L.size(); K += 5)
			{
				const double X = L[K].first, Y = L[K].second;
				if (X < 0.0 || Y < 0.0 || X >= F.Width() || Y >= F.Depth() || GroundIs(X, Y) == "works") continue;
				double Least = 1e9;
				for (double Dy = -50.0; Dy <= 50.0; Dy += F.Cell)
					for (double Dx = -50.0; Dx <= 50.0; Dx += F.Cell)
						if (GroundIs(X + Dx, Y + Dy) == "road" || GroundIs(X + Dx, Y + Dy) == "bridge" || GroundIs(X + Dx, Y + Dy) == "blown")
						{
							const double Cx = (std::floor((X + Dx) / F.Cell) + 0.5) * F.Cell, Cy = (std::floor((Y + Dy) / F.Cell) + 0.5) * F.Cell;
							Least = std::min(Least, std::max(0.0, std::hypot(Cx - X, Cy - Y) - 0.5 * F.Cell));
						}
				Strays = std::max(Strays, std::min(Least, 99.0));
				if (F.Steppe.bOn && K >= 15 && K + 15 < L.size() && !(F.bTown && std::hypot(X - F.TownX, Y - F.TownY) < 1.5 * F.TownR))
				{
					// (how much it turns within 60 m)
					const double A0 = std::atan2(Y - L[K - 15].second, X - L[K - 15].first), A1 = std::atan2(L[K + 15].second - Y, L[K + 15].first - X);
					const double Turn = std::fabs(std::remainder(A1 - A0, 6.28318530717959)) * 57.29578;
					Sharpest = std::max(Sharpest, Turn);
					Jogs += Turn > 25.0 ? 1 : 0;
				}
			}
		}
		Check(CutOff == 0, "no road is cut off at the field works dug across it (it runs on behind them)", Fmt("%.0f ends", static_cast<double>(CutOff)));
		Check(Strays < 35.0, "a road keeps to the rules' own", Fmt("%.1f m off it at the most", Strays));
		if (F.Steppe.bOn) Check(Jogs == 0, "a road over the steppe bends, it does not jog from square to square", Fmt("%.0f places, %.0f degrees within 60 m at the most", static_cast<double>(Jogs), Sharpest));
	}
	std::printf("  triangles: near %zu, far %zu, built %zu, ring %zu; instances %zu\n", T.NearTris, T.FarTris, T.BuiltTris, T.RingTris, T.Instances);
	size_t NearMax = 0, FarMax = 0, BuiltMax = 0, NearSum = 0, FarSum = 0;
	for (const LandField::Tile& Tl : G.Tiles())
	{
		NearMax = std::max(NearMax, Tl.Near.Tris());
		FarMax = std::max(FarMax, Tl.Far.Tris());
		BuiltMax = std::max(BuiltMax, Tl.Built.Tris());
		NearSum += Tl.Near.Tris();
		FarSum += Tl.Far.Tris();
	}
	const size_t NT = std::max<size_t>(1, G.Tiles().size());
	std::printf("  per tile (%zu tiles of 250 m): near max %zu mean %zu, far max %zu mean %zu, built max %zu\n", G.Tiles().size(), NearMax, NearSum / NT, FarMax, FarSum / NT, BuiltMax);
	size_t RingMax = 0;
	for (const LandField::Tile& Tl : G.Ring()) RingMax = std::max(RingMax, Tl.Near.Tris());
	std::printf("  ring: %zu tiles, max %zu triangles\n", G.Ring().size(), RingMax);
	// The woods beyond the tiles are lines of trees with a lumpy top behind them, not raised slabs with a level lid (the
	// trial "filmtrees": the Mac's Prokhorovka of 24 December had table mountains on its skyline). What stands over the
	// ground there within 1,500 m: the crowns' heights spread, none taller than a tree.
	if (F.FilmTrees())
	{
		std::vector<double> Tops;
		double Tallest = 0.0;
		for (const LandField::Tile& Tl : G.Ring())
		{
			if (Tl.Spacing > 30.0) continue;
			const std::vector<float>& Pos = Tl.Near.Positions;
			for (size_t K = 0; K + 2 < Pos.size(); K += 3)
			{
				const double Over = Pos[K + 2] - G.At(Pos[K], Pos[K + 1]).Z;
				if (Over < 8.0) continue;
				Tops.push_back(Over);
				Tallest = std::max(Tallest, Over);
			}
		}
		std::sort(Tops.begin(), Tops.end());
		if (Tops.size() > 500)
		{
			const double Low = Tops[Tops.size() / 10], High = Tops[Tops.size() * 9 / 10];
			// (on a range the trees stand on its drawn face, whose points lie 12 to 40 m apart: over a gully that is well over the
			// ground asked for here)
			const double Slack = F.Terrain == "mountain" ? 24.0 : 0.0;
			Check(High - Low > 4.0 && Tallest < 23.0 + Slack, "the woods beyond the tiles stand as ragged lines of trees, not as slabs with a level lid",
			      Fmt("%.0f points over 8 m, 80 in 100 of them between %.1f and %.1f m, the tallest %.1f m", static_cast<double>(Tops.size()), Low, High, Tallest));
		}
	}
	std::printf("  instances and base meshes (near / far triangles, far from):\n");
	std::string BadCards;
	int Carded = 0;
	for (int B = 0; B < static_cast<int>(LandField::Base::Count); ++B)
	{
		const LandField::BaseMesh& Bm = G.BaseOf(static_cast<LandField::Base>(B));
		std::printf("    %-9s %6zu   %5zu / %4zu tris, far from %3.0f m, %.1f m high, %.1f m round%s\n", BaseNames[B], G.Instances(static_cast<LandField::Base>(B)).size(), Bm.Near.Tris(), Bm.Far.Tris(), Bm.FarFrom,
		            Bm.Height, Bm.Radius, Bm.Cards.Empty() ? "" : (", leaves on " + std::to_string(Bm.Cards.Tris() / 2) + " cards (or " + std::to_string(Bm.Sprigs.Tris()) + " tris of sprigs)").c_str());
		// (a leaf card mesh carries its picture's place at every point; no other mesh has any)
		// (nor its further levels, but the cards of a tree grown leaf by leaf, on trial "leaftrees")
		// (but the near wood of such a tree on trial "filmtrees": which bark, how far round and up, LandTree::RindStep)
		bool bUvs = (Bm.Near.Uvs.empty() || (Bm.bRinds && Bm.bBoughs && Bm.Near.Uvs.size() == 2 * Bm.Near.Points())) && Bm.Far.Uvs.empty() && Bm.Sprigs.Uvs.empty() && Bm.Crown.Uvs.empty();
		for (size_t K = 0; bUvs && K + 1 < Bm.Near.Uvs.size(); K += 2) bUvs = Bm.Near.Uvs[K] >= 0.0f && Bm.Near.Uvs[K] < 9.0f * LandTree::RindStep && std::fabs(Bm.Near.Uvs[K + 1]) < 64.0f;
		for (const LandField::Mesh* M : { &Bm.Cards, &Bm.FarCards, &Bm.CrownCards }) bUvs = bUvs && M->Uvs.size() == 2 * M->Points();
		if (!Bm.bBoughs && !(Bm.FarCards.Empty() && (Bm.Crown.Empty() || Bm.Class == LandField::BaseMesh::Draw::House) && Bm.CrownCards.Empty())) bUvs = false;
		if (!bUvs) BadCards += std::string(" ") + BaseNames[B];
		// (the slabs of grass, on trial "thickgrass", have a picture of their own: CheckSlabs; a garden's plants have the leaves')
		// (nor does a region's own low scrub in the fern's place count, the desert's thorn bush: twigs' leaves, and no boughs)
		const bool bScrub = static_cast<LandField::Base>(B) == LandField::Base::Fern && !Bm.bBoughs;
		if (!Bm.Cards.Empty() && !Bm.bGrass && !bScrub && B < static_cast<int>(LandField::Base::Clut0)) ++Carded;
	}
	// LAND_FIELD_DIGEST=1: a digest of everything laid (the tiles' three meshes, the ring, every base's levels, every
	// instance), so a change meant to leave the ground as it was can be shown to (the same digest before and after).
	if (std::getenv("LAND_FIELD_DIGEST"))
	{
		auto Mix = [](uint64_t H, const void* P, size_t N) {
			const unsigned char* C = static_cast<const unsigned char*>(P);
			for (size_t I = 0; I < N; ++I) H = (H ^ C[I]) * 1099511628211ull;
			return H;
		};
		auto Of = [&Mix](uint64_t H, const LandField::Mesh& M) {
			H = Mix(H, M.Positions.data(), M.Positions.size() * sizeof(float));
			H = Mix(H, M.Normals.data(), M.Normals.size() * sizeof(float));
			H = Mix(H, M.Colours.data(), M.Colours.size() * sizeof(LandField::Rgb8));
			H = Mix(H, M.Uvs.data(), M.Uvs.size() * sizeof(float));
			return Mix(H, M.Triangles.data(), M.Triangles.size() * sizeof(uint32_t));
		};
		uint64_t Tiles = 1469598103934665603ull, Ring = Tiles, Bases = Tiles, Things = Tiles;
		for (const LandField::Tile& Tl : G.Tiles()) Tiles = Of(Of(Of(Tiles, Tl.Near), Tl.Far), Tl.Built);
		for (const LandField::Tile& Tl : G.Ring()) Ring = Of(Of(Of(Ring, Tl.Near), Tl.Far), Tl.Built);
		for (int B = 0; B < static_cast<int>(LandField::Base::Count); ++B)
		{
			const LandField::BaseMesh& Bm = G.BaseOf(static_cast<LandField::Base>(B));
			for (const LandField::Mesh* M : { &Bm.Near, &Bm.Mid, &Bm.Far, &Bm.Cards, &Bm.Sprigs }) Bases = Of(Bases, *M);
			if (Bm.bBoughs)
				for (const LandField::Mesh* M : { &Bm.FarCards, &Bm.Crown, &Bm.CrownCards }) Bases = Of(Bases, *M);
			for (const LandField::Placed& P : G.Instances(static_cast<LandField::Base>(B)))
			{
				const float Pose[6] = { P.X, P.Y, P.Z, P.Yaw, P.Scale, P.ScaleZ };
				Things = Mix(Mix(Things, Pose, sizeof(Pose)), &P.Tint, sizeof(P.Tint));
			}
		}
		std::printf("  digest: tiles %016llx, ring %016llx, bases %016llx, instances %016llx\n", static_cast<unsigned long long>(Tiles), static_cast<unsigned long long>(Ring),
		            static_cast<unsigned long long>(Bases), static_cast<unsigned long long>(Things));
	}
	CheckSlabs(F, G);
	CheckTrenches(F, G);
	CheckRiver(F, G);
	CheckWalls(F, G);
	CheckBankHoles(F, G);
	CheckSnowMud(F, G);
	// How the fields lie (the trial "fieldrows"): the map the ground's surface draws their rows and the lanes' tracks from,
	// and the ground under it, which keeps its shape and, field by field, its colour.
	{
		const auto Began = std::chrono::steady_clock::now();
		const LandField::Ground::FieldMap Map = G.MapFields();
		const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		if (!F.Tried("fieldrows") || F.bNoRows)
			Check(Map.Px.empty(), "no rows drawn on the fields: the word is off", "");
		else
		{
			const size_t Points = static_cast<size_t>(Map.W) * Map.H;
			bool bCovers = Map.W > 0 && Map.H > 0 && Map.Px.size() == Points * 4;
			for (const LandField::Tile& Ti : G.Tiles())
				bCovers = bCovers && Map.X0 <= Ti.X0 && Map.Y0 <= Ti.Y0 && Map.X0 + Map.W * Map.Metre >= Ti.X1 && Map.Y0 + Map.H * Map.Metre >= Ti.Y1;
			Check(bCovers, "the fields' map covers every tile of the field and its band", Fmt("%.0f x %.0f points of %.1f m, %.0f ms", Map.W, Map.H, Map.Metre, Took));
			const bool bPaves = F.Tried("wallwork") && F.Tried("city"); // (a city's streets in their setts)
			std::string First;
			size_t OfKind[8] = {}, Rim = 0, Wrong = 0, Off = 0, Unlaned = 0, Ruts = 0;
			for (int J = 0; J < Map.H; ++J)
				for (int I = 0; I < Map.W; ++I)
				{
					const uint8_t* Px = &Map.Px[(static_cast<size_t>(J) * Map.W + I) * 4];
					const bool bBed = Px[1] / 32 != 5 && Px[1] % 32 == LandField::BedMark;
					const int Kind = Px[1] / 32, Half = bBed ? 0 : Px[1] % 32;
					if (Kind == 5 ? !bPaves : Kind == 7 && !F.Tried("beetrows"))
					{
						++Wrong;
						continue;
					}
					++OfKind[Kind];
					if (I == 0 || J == 0 || I + 1 == Map.W || J + 1 == Map.H) Rim += Px[1] != 0 ? 1 : 0;
					if (Kind == 0 && Half == 0) continue;
					const double X = Map.X0 + (I + 0.5) * Map.Metre, Y = Map.Y0 + (J + 0.5) * Map.Metre;
					if (X < 1.0 || Y < 1.0 || X > F.Width() - 1.0 || Y > F.Depth() - 1.0 || (I + J) % 7 != 0) continue;
					const LandField::Drawn What = G.At(X, Y).What;
					if (Kind == 5)
					{
						if (What != LandField::Drawn::Woods && What != LandField::Drawn::Water) continue;
						if (++Off == 1) First = Fmt(" (the first at %.0f, %.0f, paved, drawn as %.0f)", X, Y, static_cast<double>(What));
						continue;
					}
					// (a point's own middle: a bank, a yard or a wood there would have rows drawn over it)
					if (Kind > 0 && (What == LandField::Drawn::Woods || What == LandField::Drawn::Works || What == LandField::Drawn::Yard || What == LandField::Drawn::Floor || What == LandField::Drawn::Water))
						if (++Off == 1) First = Fmt(" (the first at %.0f, %.0f, lying as %.0f, drawn as %.0f)", X, Y, static_cast<double>(Kind), static_cast<double>(What));
					if (Half > 0) ++Ruts;
					// (its half width told to 20 cm)
					if (Half > 0 && std::abs(static_cast<int>(Px[2]) - 128) > (Half / 5.0 + 2.9) * 16.0) ++Unlaned;
				}
			std::printf("  fields' rows: standing %.1f%%, swaths %.1f%%, ploughed %.1f%%, planted %.1f%%, paved %.1f%%, mown %.1f%%, beet %.1f%% of the map; made in %.0f ms\n", 100.0 * OfKind[1] / Points, 100.0 * OfKind[2] / Points, 100.0 * OfKind[3] / Points,
			            100.0 * OfKind[4] / Points, 100.0 * OfKind[5] / Points, 100.0 * OfKind[6] / Points, 100.0 * OfKind[7] / Points, Took);
			Check(Wrong == 0 && Rim == 0 && Off == 0, "every point of it says what lies there, none on its rim (past it the picture repeats its last point), none in a wood, a yard, a house or water",
			      Fmt("%.0f wrong, %.0f on the rim, %.0f out of place", static_cast<double>(Wrong), static_cast<double>(Rim), static_cast<double>(Off)) + First);
			// (the trial "beetrows": each beet stands on a row that the surface draws there, T_LandRows' 37 rows to 24 m turned
			// the way the map says, and nowhere but where the map says beet; every row of a whole field has them)
			if (F.Tried("beetrows") && OfKind[7] > 0)
			{
				size_t Beets = 0, OffRow = 0, OffField = 0, OffWay = 0, Squares = 0, Thin = 0;
				std::vector<LandField::Placed> Out;
				for (int J = 20; J + 20 < Map.H; J += 40)
					for (int I = 20; I + 20 < Map.W; I += 40)
					{
						// (squares of 16 m that lie whole in one field)
						const uint8_t Way = Map.Px[(static_cast<size_t>(J) * Map.W + I) * 4];
						bool bWhole = true;
						for (int B = -8; B <= 8 && bWhole; ++B)
							for (int A = -8; A <= 8 && bWhole; ++A)
							{
								const uint8_t* Px = &Map.Px[(static_cast<size_t>(J + B) * Map.W + I + A) * 4];
								bWhole = Px[0] == Way && Px[1] == 7 * 32;
							}
						if (!bWhole) continue;
						const double X = Map.X0 + I * Map.Metre, Y = Map.Y0 + J * Map.Metre, Turn = Way / 256.0 * std::acos(-1.0);
						Out.clear();
						G.Clutter(X - 8.0, Y - 8.0, X + 8.0, Y + 8.0, Out);
						++Squares;
						size_t Here = 0;
						for (const LandField::Placed& P : Out)
						{
							if (P.Kind != LandField::Base::Beet) continue;
							++Here;
							const double Row = (P.Y * std::cos(Turn) - P.X * std::sin(Turn)) * 37.0 / 24.0 - 0.5;
							OffRow += std::fabs(Row - std::round(Row)) > 0.05 ? 1 : 0;
							OffWay += std::fabs(std::sin(P.Yaw - Turn)) > 0.06 ? 1 : 0;
							// (round a city the fields lie on the rules' open ground)
							const LandField::Drawn On = G.At(P.X, P.Y).What;
							OffField += On != LandField::Drawn::Crop && On != LandField::Drawn::Pasture ? 1 : 0;
						}
						Beets += Here;
						// (16 m by 16 m of rows 65 cm apart: 395 pieces of a metre; tracks and shell holes thin them)
						Thin += Here < 200 ? 1 : 0;
					}
				Check(OffRow == 0 && OffWay == 0 && OffField == 0 && Thin * 10 <= Squares, "beet stands along the very rows its field's ground draws, and in every one of them",
				      Fmt("%.0f metres of row in %.0f squares of 16 m, ", static_cast<double>(Beets), static_cast<double>(Squares)) + Fmt("%.0f off a row, %.0f across it, %.0f off the field, ", static_cast<double>(OffRow), static_cast<double>(OffWay), static_cast<double>(OffField)) + Fmt("%.0f squares thin", static_cast<double>(Thin)));
			}
			// (and round a city, on trial "outskirts", its gardens' beds and strips: potatoes, cabbages and beet on the rows drawn under
			// them, at least two of the three (potatoes are lifted by September), none strewn off them)
			if (F.Tried("beetrows") && F.Tried("outskirts") && F.Tried("city") && F.Snow <= 0.0 && OfKind[7] > 0 && G.BaseOf(LandField::Base::Clut13).Radius > 0.0f && !G.BaseOf(LandField::Base::Clut13).Near.Empty())
			{
				size_t Of[3] = {}, OffRow = 0, OffWay = 0, Beds = 0, Thin = 0;
				std::vector<LandField::Placed> Out;
				for (int J = 4; J + 4 < Map.H; J += 3)
					for (int I = 4; I + 4 < Map.W; I += 3)
					{
						// (2 m by 2 m in the middle of a bed or a strip: the map's points round it all in the one lie)
						const uint8_t Way = Map.Px[(static_cast<size_t>(J) * Map.W + I) * 4];
						bool bWhole = true;
						for (int B = -1; B <= 1 && bWhole; ++B)
							for (int A = -1; A <= 1 && bWhole; ++A)
							{
								const uint8_t* Px = &Map.Px[(static_cast<size_t>(J + B) * Map.W + I + A) * 4];
								bWhole = Px[0] == Way && Px[1] == 7 * 32;
							}
						const double X = Map.X0 + (I + 0.5) * Map.Metre, Y = Map.Y0 + (J + 0.5) * Map.Metre, Turn = Way / 256.0 * std::acos(-1.0);
						if (!bWhole || G.At(X, Y).What != LandField::Drawn::Pasture) continue;
						Out.clear();
						G.Clutter(X - 1.0, Y - 1.0, X + 1.0, Y + 1.0, Out);
						++Beds;
						size_t Here = 0;
						for (const LandField::Placed& P : Out)
						{
							const int Kind = P.Kind == LandField::Base::Beet ? 0 : P.Kind == LandField::Base::Clut13 ? 1 : P.Kind == LandField::Base::Clut14 ? 2 : -1;
							if (Kind < 0) continue;
							++Of[Kind];
							++Here;
							const double Row = (P.Y * std::cos(Turn) - P.X * std::sin(Turn)) * 37.0 / 24.0 - 0.5;
							OffRow += std::fabs(Row - std::round(Row)) > 0.05 ? 1 : 0;
							OffWay += std::fabs(std::sin(P.Yaw - Turn)) > 0.06 ? 1 : 0;
						}
						Thin += Here < 3 ? 1 : 0; // (of some six)
					}
				// (a city may have no garden left outside its suburbs, or only the farmers' beet strips: then its beds are all in their yards)
				if (Beds > 0 || !F.Tried("yards")) Check(Beds > 0 && (Of[0] > 0) + (Of[1] > 0) + (Of[2] > 0) >= (F.Tried("yards") ? 1 : 2) && OffRow == 0 && OffWay == 0 && Thin * 4 <= Beds, "round a city beet, potatoes and cabbages stand along the very rows their beds' and strips' ground draws",
				      Fmt("%.0f, %.0f and %.0f metres of them in %.0f places, ", static_cast<double>(Of[0]), static_cast<double>(Of[1]), static_cast<double>(Of[2]), static_cast<double>(Beds)) + Fmt("%.0f off a row, %.0f across it, %.0f places thin", static_cast<double>(OffRow), static_cast<double>(OffWay), static_cast<double>(Thin)));
			}
			// (what stands in its rows turns the way it is lit: a leaf's upper halves up, its underside down. It is drawn from one
			// side only, so a leaf the other way round shows its inside)
			if (F.Tried("beetrows") && F.Tried("outskirts") && F.Tried("city") && F.Snow <= 0.0 && G.BaseOf(LandField::Base::Clut14).Radius > 0.0f && !G.BaseOf(LandField::Base::Clut14).Near.Empty())
			{
				auto Turned = [&G](LandField::Base Of) {
					const LandField::Mesh& M = G.BaseOf(Of).Near;
					size_t With = 0;
					for (size_t Face = 0; Face + 2 < M.Triangles.size(); Face += 3)
					{
						double P[3][3], N[3] = {};
						for (size_t K = 0; K < 3; ++K)
							for (size_t C = 0; C < 3; ++C)
							{
								P[K][C] = M.Positions[M.Triangles[Face + K] * 3 + C];
								N[C] += M.Normals[M.Triangles[Face + K] * 3 + C];
							}
						const double A[3] = { P[1][0] - P[0][0], P[1][1] - P[0][1], P[1][2] - P[0][2] }, B[3] = { P[2][0] - P[0][0], P[2][1] - P[0][1], P[2][2] - P[0][2] };
						With += (A[1] * B[2] - A[2] * B[1]) * N[0] + (A[2] * B[0] - A[0] * B[2]) * N[1] + (A[0] * B[1] - A[1] * B[0]) * N[2] > 0.0 ? 1 : 0;
					}
					return M.Triangles.empty() ? 0.0 : 3.0 * static_cast<double>(With) / static_cast<double>(M.Triangles.size());
				};
				const double Potatoes = Turned(LandField::Base::Clut13), Cabbages = Turned(LandField::Base::Clut14);
				// (a country whose fields know no beet: against one another)
				const double Beet = G.BaseOf(LandField::Base::Beet).Near.Triangles.empty() ? Potatoes : Turned(LandField::Base::Beet);
				Check((Beet > 0.5) == (Potatoes > 0.5) && (Beet > 0.5) == (Cabbages > 0.5), "a garden's leaves show their upper sides, as the fields' beet does", Fmt("%.2f of beet's faces turn as they are lit, %.2f of the potatoes', %.2f of the cabbages'", Beet, Potatoes, Cabbages));
			}
			// (and in its suburbs, on trial "yards": what stands in the beds behind the houses stands on the rows drawn there, and
			// beside a dirt street's own middle no second one is read between two of the map's points)
			if (F.Tried("yards") && F.Tried("outskirts") && F.Tried("city") && F.Snow <= 0.0)
			{
				size_t Beds = 0, Grew = 0, OffRow = 0, Steps = 0, Twice = 0, Ends = 0, Square = 0;
				std::string Second, Cut;
				std::vector<LandField::Placed> Out;
				for (int J = 4; J + 4 < Map.H; ++J)
					for (int I = 4; I + 4 < Map.W; ++I)
					{
						const uint8_t* Px = &Map.Px[(static_cast<size_t>(J) * Map.W + I) * 4];
						const double X = Map.X0 + (I + 0.5) * Map.Metre, Y = Map.Y0 + (J + 0.5) * Map.Metre;
						if (X < 1.0 || Y < 1.0 || X > F.Width() - 1.0 || Y > F.Depth() - 1.0 || G.At(X, Y).What != LandField::Drawn::Village) continue;
						for (const uint8_t* Of : { Px + 4, Px + 4 * static_cast<size_t>(Map.W) })
						{
							const double Here = Px[2] - 128.0, There = Of[2] - 128.0;
							auto Cart = [](const uint8_t* P) { return P[1] / 32 != 5 && P[1] % 32 == 12; }; // (its cart way's 2.4 m; a paved one tells its dust there)
							if (!Cart(Px) && !Cart(Of)) continue;
							++Steps;
							if (Here * There >= 0.0 || std::fabs(Here - There) < 2.9 * 16.0) continue;
							if (Cart(Here / (Here - There) < 0.5 ? Px : Of) && ++Twice == 1) Second = Fmt(" (the first at %.0f, %.0f)", X, Y);
						}
						// (what lies in rows is the nearest point's, its edge read between them: where the two part, a bed that has not run
						// out by then ends in a square)
						for (const uint8_t* Of : { Px + 4, Px + 4 * static_cast<size_t>(Map.W) })
						{
							const bool bHere = Px[1] % 32 == LandField::BedMark, bThere = Of[1] % 32 == LandField::BedMark;
							if (Px[1] / 32 == 5 || Of[1] / 32 == 5 || Px[1] / 32 == Of[1] / 32 || !(bHere || bThere)) continue;
							++Ends;
							if (0.5 * (Px[3] + Of[3]) / 16.0 > 1.25 && ++Square == 1) Cut = Fmt(" (the first at %.0f, %.0f)", X, Y);
						}
						if ((I + J) % 3 != 0) continue;
						bool bWhole = true;
						for (int B = -1; B <= 1 && bWhole; ++B)
							for (int A = -1; A <= 1 && bWhole; ++A)
							{
								const uint8_t* By = &Map.Px[(static_cast<size_t>(J + B) * Map.W + I + A) * 4];
								bWhole = By[0] == Px[0] && By[1] / 32 == 7 && By[3] >= 17; // (not its path: 0.7 of a metre and more of the bed)
							}
						if (!bWhole) continue;
						const double Turn = Px[0] / 256.0 * std::acos(-1.0);
						Out.clear();
						G.Clutter(X - 1.0, Y - 1.0, X + 1.0, Y + 1.0, Out);
						++Beds;
						size_t Rows = 0;
						for (const LandField::Placed& P : Out)
						{
							if (P.Kind != LandField::Base::Beet && P.Kind != LandField::Base::Clut13 && P.Kind != LandField::Base::Clut14) continue;
							++Rows;
							const double Row = (P.Y * std::cos(Turn) - P.X * std::sin(Turn)) * 37.0 / 24.0 - 0.5;
							OffRow += std::fabs(Row - std::round(Row)) > 0.05 || std::fabs(std::sin(P.Yaw - Turn)) > 0.06 ? 1 : 0;
						}
						Grew += Rows > 0 ? 1 : 0;
					}
				if (Beds > 0) Check(OffRow == 0 && Grew * 10 >= Beds * 7, "behind a suburb's houses the beds' plants stand along the rows their ground draws", Fmt("%.0f places in the beds, %.0f grown, %.0f metres off their row", static_cast<double>(Beds), static_cast<double>(Grew), static_cast<double>(OffRow)));
				if (Ends > 0) Check(Square * 50 <= Ends, "a suburb's bed runs out softly before the map's last point of it, never in a square", Fmt("%.0f of %.0f ends", static_cast<double>(Square), static_cast<double>(Ends)) + Cut);
				if (Steps > 0 || Beds > 0) Check(Steps > 0 && Twice == 0, "a suburb's dirt street has one middle, not a second beside it", Fmt("%.0f of %.0f steps between points", static_cast<double>(Twice), static_cast<double>(Steps)) + Second);
			}
			Check(Unlaned == 0, "a lane's width told only on the lane and its verge", Fmt("%.0f of %.0f points told", static_cast<double>(Unlaned), static_cast<double>(Ruts)));
			// (read between its points, as the surface reads it: the middle of every lane is where its tracks are laid round, but
			// for where two meet)
			int Asked = 0, Astray = 0, Bare = 0, Streets = 0, Kerbed = 0;
			for (const std::vector<std::pair<double, double>>& L : G.Lanes())
				for (size_t K = 0; K + 1 < L.size(); ++K)
				{
					const double X = 0.5 * (L[K].first + L[K + 1].first), Y = 0.5 * (L[K].second + L[K + 1].second);
					const double U = (X - Map.X0) / Map.Metre - 0.5, V = (Y - Map.Y0) / Map.Metre - 0.5;
					const int I = static_cast<int>(std::floor(U)), J = static_cast<int>(std::floor(V));
					if (I < 1 || J < 1 || I + 2 >= Map.W || J + 2 >= Map.H) continue;
					double Said = 0.0, FromKerb = 0.0;
					bool bTold = true, bAny = false;
					int Setts = 0;
					for (int B = 0; B < 2; ++B)
						for (int A = 0; A < 2; ++A)
						{
							const uint8_t* Px = &Map.Px[(static_cast<size_t>(J + B) * Map.W + I + A) * 4];
							Said += (Px[2] - 128.0) / 16.0 * (A ? U - I : 1.0 - (U - I)) * (B ? V - J : 1.0 - (V - J));
							FromKerb += (Px[3] - 128.0) / 16.0 * (A ? U - I : 1.0 - (U - I)) * (B ? V - J : 1.0 - (V - J));
							const bool bSetts = Px[1] / 32 == 5;
							Setts += bSetts ? 1 : 0;
							bTold = bTold && !bSetts && Px[1] % 32 != 0;
							bAny = bAny || bSetts || Px[1] % 32 != 0;
						}
					if (Setts == 4)
					{
						++Streets;
						Kerbed += FromKerb > 1.2 ? 0 : 1;
					}
					Bare += bAny ? 0 : 1;
					if (!bTold) continue;
					++Asked;
					Astray += std::fabs(Said) > 0.5 ? 1 : 0;
				}
			const bool bCarts = Ruts > 0; // (a city's streets are paved)
			if (OfKind[5] > 0)
				Check(Streets > 5 && Kerbed * 50 <= Streets, "the middle of a city's paved street lies well inside its kerbs", Fmt("%.0f of %.0f places not", Kerbed, Streets));
			Check(!bCarts || (Asked > 20 && Astray * 50 <= Asked), "a lane's two tracks run either side of its own middle", Fmt("%.0f of %.0f places more than half a metre off, %.0f places told no lane", Astray, Asked, Bare));
			// The tiles' colours for the painted surface (Unpaint) times the picture of plain tones, as the chip multiplies them, give
			// the tiles' own colours back; under snow they are the tiles' own as they stand.
			{
				double Sum = 0.0, Read = 0.0;
				size_t Far = 0;
				for (size_t T2 = 0; T2 < G.Tiles().size(); T2 += 3)
					for (int L = 0; L < 2; ++L)
					{
						const LandField::Tile& Tl = G.Tiles()[T2];
						const LandField::Mesh& M = L ? Tl.Far : Tl.Near;
						std::vector<LandField::Rgb8> Its;
						std::vector<uint8_t> Whole;
						G.Unpaint(M, L ? G.FarApart(Tl) : 0.0, Its, Whole);
						if (Its.size() != M.Points() || Whole.size() != M.Points()) Far = static_cast<size_t>(-1) / 2;
						for (size_t K = 0; K < std::min(Its.size(), Whole.size()); K += 7)
						{
							const double U = (M.Positions[3 * K] - Map.X0) / Map.Metre - 0.5, V = (M.Positions[3 * K + 1] - Map.Y0) / Map.Metre - 0.5;
							const int I = static_cast<int>(std::floor(U)), J = static_cast<int>(std::floor(V));
							if (I < 0 || J < 0 || I + 1 >= Map.W || J + 1 >= Map.H) continue;
							const uint8_t Was[3] = { M.Colours[K].R, M.Colours[K].G, M.Colours[K].B }, Is[3] = { Its[K].R, Its[K].G, Its[K].B };
							double Most = 0.0;
							for (size_t C = 0; C < 3; ++C)
							{
								double Tone = 0.0;
								for (int B = 0; B < 2; ++B)
									for (int A = 0; A < 2; ++A) Tone += Map.Paint[0][(static_cast<size_t>(J + B) * Map.W + I + A) * 4 + C] * (A ? U - I : 1.0 - (U - I)) * (B ? V - J : 1.0 - (V - J));
								const double Own = Whole[K] / 255.0, Made = Map.Over == LandField::LiesOver::Snow ? Is[C] : Is[C] * (Own + (1.0 - Own) * Tone / LandField::Ground::PaintOne);
								Most = std::max(Most, std::fabs(Made - Was[C]));
							}
							Read += 1.0;
							Sum += Most;
							Far += Most > 16.0 ? 1 : 0;
						}
					}
				Check(!Map.Paint.empty() && Map.Paint[0].size() == static_cast<size_t>(Map.W) * Map.H * 4 && Map.Paint.back().size() == 4 && Read > 10000.0 && Sum < 4.0 * Read && static_cast<double>(Far) < 0.07 * Read,
				      "a tile's colours over its fields' plain tones, times the picture of those, are its own again",
				      Fmt("%.1f of 255 off at the mean, %.1f in 100 more than 16 (a field's edge between two points)", Sum / std::max(1.0, Read), 100.0 * static_cast<double>(Far) / std::max(1.0, Read)));
			}
			// Shell holes on it (UnpaintLaid): a hole's bowl and crest are soil, the thin edge of what it threw out is the ground
			// itself, and between them the surface makes the holes' own colours of what it is given; a hole added later leaves
			// what was worked out for the others as if all had been asked at once.
			{
				LandCrater::Field Holes;
				Holes.Begin([&G](double X, double Y) { return G.HeightAt(X, Y); }, 7, [&G](double X, double Y) { return G.ColourAt(X, Y); });
				Holes.Drawn = [&G](double X, double Y) { return G.DrawnZ(X, Y); };
				Holes.Dig = LandCrater::Field::DigOn(G);
				Holes.Worn = [&G](const LandField::Rgb8& C) { return G.Worn(C); };
				const LandField::Rgb8 Soil = LandCrater::ThrownOn(G, F.Steppe.bOn);
				std::map<std::pair<int, int>, LandField::ThinPaint> Kept;
				auto All = [&](auto&& Each)
				{
					for (int P = 0; P < Holes.Patches(); ++P)
						for (int Q = 0; Q < static_cast<int>(Holes.PatchAt(P).Sections.size()); ++Q) Each(P, Q, Holes.Section({ P, Q }));
				};
				int Dug = 0;
				for (int K = 0; K < 900 && Dug < 40; ++K)
				{
					const double X = F.Width() * (0.05 + 0.9 * ((K * 37) % 100) / 100.0), Y = F.Depth() * (0.05 + 0.9 * ((K * 61) % 97) / 97.0);
					if (!Holes.Dig(X, Y) || G.ParcelAt(X, Y) < 0 || !Holes.Add(X, Y, "shell_105", 105.0, "earth")) continue;
					if (++Dug % 10 == 0) All([&](int P, int Q, const LandField::Mesh& M) { G.UnpaintLaid(M, Soil, Kept[{ P, Q }]); });
				}
				double Edge = 0.0, Barer = 0.0, Deep = 0.0, Kind = 0.0, Read = 0.0, Amiss = 0.0, Unlike = 0.0;
				All([&](int P, int Q, const LandField::Mesh& M)
				{
					LandField::ThinPaint Fresh;
					G.UnpaintLaid(M, Soil, Fresh);
					const LandField::ThinPaint& Was = Kept[{ P, Q }];
					for (size_t K = 0; K < M.Points(); ++K)
					{
						Unlike += K >= Was.Whole.size() || Was.Whole[K] != Fresh.Whole[K] || Was.Colours[K].R != Fresh.Colours[K].R || Was.Colours[K].G != Fresh.Colours[K].G || Was.Colours[K].B != Fresh.Colours[K].B || Was.Lit[2 * K] != Fresh.Lit[2 * K] ? 1.0 : 0.0;
						const double X = M.Positions[3 * K], Y = M.Positions[3 * K + 1], U = (X - Map.X0) / Map.Metre - 0.5, V = (Y - Map.Y0) / Map.Metre - 0.5;
						const int I = static_cast<int>(std::floor(U)), J = static_cast<int>(std::floor(V));
						if (I < 0 || J < 0 || I + 1 >= Map.W || J + 1 >= Map.H || Fresh.Lit[2 * K] <= 0.0f) continue;
						const LandField::Rgb8 Own = G.ColourAt(X, Y), C = M.Colours[K], Is = Fresh.Colours[K];
						if (std::max({ std::abs(C.R - Own.R), std::abs(C.G - Own.G), std::abs(C.B - Own.B) }) <= 1 && std::fabs(M.Positions[3 * K + 2] - G.DrawnZ(X, Y)) < 0.02)
						{
							Edge += 1.0;
							Barer += Fresh.Whole[K] > 6 ? 1.0 : 0.0;
						}
						if (std::fabs(M.Positions[3 * K + 2] - G.DrawnZ(X, Y)) > 0.16)
						{
							Deep += 1.0;
							Kind += Fresh.Whole[K] != 255 || Is.R != C.R || Is.G != C.G || Is.B != C.B ? 1.0 : 0.0;
						}
						const uint8_t Of[3] = { C.R, C.G, C.B }, To[3] = { Is.R, Is.G, Is.B };
						for (size_t H = 0; H < 3; ++H)
						{
							double Tone = 0.0;
							for (int B = 0; B < 2; ++B)
								for (int A = 0; A < 2; ++A) Tone += Map.Paint[0][(static_cast<size_t>(J + B) * Map.W + I + A) * 4 + H] * (A ? U - I : 1.0 - (U - I)) * (B ? V - J : 1.0 - (V - J));
							const double Whole = Fresh.Whole[K] / 255.0, Made = Map.Over == LandField::LiesOver::Snow ? To[H] : To[H] * (Whole + (1.0 - Whole) * Tone / LandField::Ground::PaintOne);
							Amiss += std::fabs(Made - Of[H]) / 3.0;
						}
						Read += 1.0;
					}
				});
				Check(Dug >= 20 && Edge > 200.0 && Barer < 0.02 * Edge && Deep > 200.0 && Kind == 0.0, "a shell hole's thin edge is the ground itself, its bowl and crest are soil", Fmt("%.0f of %.0f edge points bare", Barer, Edge) + Fmt(", %.0f of %.0f points of bowls not soil", Kind, Deep));
				Check(Read > 1000.0 && Amiss < 4.0 * Read, "and the surface makes the holes' own colours of what it is given", Fmt("%.1f of 255 off at the mean", Amiss / std::max(1.0, Read)));
				Check(Unlike == 0.0, "a hole added later leaves the others' as it was", Fmt("%.0f points", Unlike));
				// (the burnt ground under a wreck: on its way from the ground to soot, the other holes' soil none of it)
				double Scorched = 0.0, Between = 0.0, Holed = 0.0, Turned = 0.0;
				for (int K = 0; K < 900 && Scorched < 6.0; ++K)
				{
					const double X = F.Width() * (0.06 + 0.88 * ((K * 41) % 100) / 100.0), Y = F.Depth() * (0.06 + 0.88 * ((K * 59) % 97) / 97.0);
					if (Holes.Dig(X, Y) && G.ParcelAt(X, Y) >= 0 && Holes.AddScorch(K, X, Y, 0.6, 0.8, 6.0, 3.0, 1.0, 0.3, 1.0, "earth")) Scorched += 1.0;
				}
				double Burnt = 0.0;
				All([&](int P, int Q, const LandField::Mesh& M)
				{
					LandField::ThinPaint Plain, Told;
					Told.Burnt = Holes.BurntPoints({ P, Q });
					G.UnpaintLaid(M, Soil, Plain);
					G.UnpaintLaid(M, Soil, Told);
					for (size_t K = 0; K < M.Points(); ++K)
					{
						const bool bIn = std::any_of(Told.Burnt.begin(), Told.Burnt.end(), [K](const std::pair<uint32_t, uint32_t>& Of) { return K >= Of.first && K < Of.second; });
						Burnt += bIn ? 1.0 : 0.0;
						Between += bIn && Told.Whole[K] > 20 && Told.Whole[K] < 235 ? 1.0 : 0.0;
						Holed += bIn ? 0.0 : 1.0;
						Turned += !bIn && Plain.Whole[K] != Told.Whole[K] ? 1.0 : 0.0;
					}
				});
				Check(Scorched >= 3.0 && Between > 0.15 * Burnt && Holed > 0.0 && Turned == 0.0, "burnt ground thins out into the field on its way to soot, and no hole beside it is taken for it",
				      Fmt("%.0f burnt places", Scorched) + Fmt(", %.0f of %.0f points between", Between, Burnt) + Fmt(", %.0f of %.0f of the holes' turned", Turned, Holed));
			}
			// The ground under it: the same points and slopes, and each field's own colour kept, only calmer.
			LandField::Field Old = F;
			const size_t Word = Old.Trial.find("fieldrows");
			if (Word != std::string::npos) Old.Trial.erase(Word, 9);
			else Old.bNoRows = true;
			const LandField::Ground Before(Old);
			size_t Moved = 0;
			std::map<int, std::array<double, 9>> Sums;
			// (where a second ground of its own colour lies over a dry or hot land's, sand or high grass or scrub, the tiles bear
			// the first alone and the surface lays the second: as much of it as the map's paint says)
			const LandField::Ground::FieldMap Laid = G.MapFields();
			const bool bSecond = Laid.Over != LandField::LiesOver::Nothing && Laid.Over != LandField::LiesOver::Snow && Laid.Over != LandField::LiesOver::Tussocks && !Laid.Paint.empty();
			auto Covered = [&](double X, double Y) {
				const int I = static_cast<int>((X - Laid.X0) / Laid.Metre), J = static_cast<int>((Y - Laid.Y0) / Laid.Metre);
				return !bSecond || I < 0 || J < 0 || I >= Laid.W || J >= Laid.H ? 0.0 : Laid.Paint[0][(static_cast<size_t>(J) * Laid.W + I) * 4 + 3] / 255.0;
			};
			for (size_t T2 = 0; T2 < G.Tiles().size(); ++T2)
			{
				const LandField::Mesh &A = Before.Tiles()[T2].Near, &B = G.Tiles()[T2].Near;
				if (A.Positions != B.Positions || A.Normals != B.Normals || A.Triangles != B.Triangles || Before.Tiles()[T2].Built.Positions != G.Tiles()[T2].Built.Positions)
				{
					++Moved;
					continue;
				}
				for (size_t K = 0; K < B.Points(); K += 5)
				{
					const int Id = G.ParcelAt(B.Positions[3 * K], B.Positions[3 * K + 1]);
					if (Id < 0) continue;
					std::array<double, 9>& S = Sums[Id];
					S[0] += 1.0;
					S[7] += B.Positions[3 * K];
					S[8] += B.Positions[3 * K + 1];
					S[1] += A.Colours[K].R;
					S[2] += A.Colours[K].G;
					S[3] += A.Colours[K].B;
					const double Second = Covered(B.Positions[3 * K], B.Positions[3 * K + 1]);
					S[4] += B.Colours[K].R + Second * (255.0 * Laid.Under[0] - B.Colours[K].R);
					S[5] += B.Colours[K].G + Second * (255.0 * Laid.Under[1] - B.Colours[K].G);
					S[6] += B.Colours[K].B + Second * (255.0 * Laid.Under[2] - B.Colours[K].B);
				}
			}
			int Fields = 0, Turned = 0;
			double Worst = 0.0;
			std::string At;
			for (const auto& [Id, S] : Sums)
			{
				if (S[0] < 60.0) continue;
				++Fields;
				double Most = 0.0;
				for (size_t C = 0; C < 3; ++C) Most = std::max(Most, std::fabs(S[4 + C] - S[1 + C]) / S[0]);
				if (Most > Worst) At = Fmt(", of %.0f points round %.0f, %.0f", S[0], S[7] / S[0], S[8] / S[0]) + Fmt(": %.0f %.0f %.0f", S[4] / S[0], S[5] / S[0], S[6] / S[0]) + Fmt(" for %.0f %.0f %.0f", S[1] / S[0], S[2] / S[0], S[3] / S[0]);
				Worst = std::max(Worst, Most);
				Turned += Most > 6.0 ? 1 : 0;
			}
			Check(Moved == 0, "the ground keeps its shape under them", Fmt("%.0f tiles moved", static_cast<double>(Moved)));
			// (standing corn is trodden to mud far less with its rows drawn, so a field of it is 6 to 17 lighter and warmer; snow
			// is laid another way altogether, its colour that of the snow alone; and with a second ground drawn in its own streaks
			// and patches a whole land may stand a shade paler, none by more than a tenth; in rain the pools are the paint's to
			// lay and no longer on the points, so a wet ploughland is as much darker; a desert's flats of dark gravel, laid by the
			// surface over the pale sheet, reach a quarter)
			Check(Fields > 5 && (G.SnowLying() > 0.0 || (bSecond || F.Rain > 0.0 ? Worst < (Laid.Over == LandField::LiesOver::Sand ? 36.0 : 25.0) : Turned * 5 <= 2 * Fields && Worst < 18.0)), "each field keeps its own colour", Fmt("%.0f of %.0f fields more than 6 of 255 off, the worst %.1f", Turned, Fields, Worst) + At);
		}
	}
	// The bocage's farmhouses built to the vehicles' detail (release 2, the trial "houses", LandHouse), and their barns and
	// byres: each kind a kit slot drawn as a building, near, its middle level from 90 m and plain from 300 m; every one
	// standing on its house's floor, its levels within their triangle budgets (a farmhouse's or a barn's near some 25 to 40
	// thousand, as a vehicle's; a byre's from 18 thousand), every point a number and within the house's reach, and its
	// normals of unit length. The village church the same, whole in one slot (nave, chancel and tower; its near some 75 to
	// 90 thousand, three buildings' worth, its middle at most 14 thousand, its far 1.5), standing once where the village has one.
	// The village's houses the same, each its own (their near some 6 to 45 thousand: a rendered cottage's few stones, a
	// rubble house of three storeys).
	if (F.Tried("houses") && LookLaid == "bocage")
	{
		int Kinds = 0, Barns = 0, Byres = 0, Churches = 0, Village = 0;
		size_t Standing = 0, NearFew = static_cast<size_t>(-1), NearMost = 0, MidMost = 0, FarMost = 0;
		size_t VNearFew = static_cast<size_t>(-1), VNearMost = 0, VMidMost = 0, VFarMost = 0, VNear = 0;
		std::string Bad;
		for (int K = 0; K < LandField::KitSlots; ++K)
		{
			const LandField::Base B = static_cast<LandField::Base>(static_cast<int>(LandField::Base::Kit0) + K);
			const LandField::BaseMesh& Bm = G.BaseOf(B);
			const bool bByre = Bm.Name.rfind("Byre", 0) == 0;
			if (Bm.Class == LandField::BaseMesh::Draw::House && Bm.Name.rfind("Church", 0) == 0)
			{
				Churches += static_cast<int>(G.Instances(B).size());
				std::printf("    %-24s %4zu standing   %5zu / %4zu / %3zu tris near / middle from %.0f m / far from %.0f m\n", Bm.Name.c_str(), G.Instances(B).size(), Bm.Near.Tris(), Bm.Mid.Tris(), Bm.Far.Tris(),
				            Bm.MidFrom, Bm.FarFrom);
				if (Bm.Near.Tris() < 60000 || Bm.Near.Tris() > 90000 || Bm.Mid.Tris() > 14000 || Bm.Far.Tris() > 1500 || Bm.Mid.Empty() || Bm.Far.Empty() || Bm.MidFrom != 90.0f || Bm.FarFrom != 300.0f || Bm.bSight)
					Bad += " " + Bm.Name + " (its levels)";
				for (const LandField::Mesh* M : { &Bm.Near, &Bm.Mid, &Bm.Far })
				{
					bool bOk = M->Normals.size() == M->Positions.size() && M->Colours.size() * 3 == M->Positions.size();
					for (size_t I = 0; bOk && I + 2 < M->Positions.size(); I += 3)
					{
						const float X = M->Positions[I], Y = M->Positions[I + 1], Z = M->Positions[I + 2];
						const double Nl = std::hypot(M->Normals[I], M->Normals[I + 1], M->Normals[I + 2]);
						if (!std::isfinite(X) || !std::isfinite(Y) || !std::isfinite(Z) || std::fabs(X) > 18.0f || std::fabs(Y) > 8.0f || Z < -6.0f || Z > 32.0f || std::fabs(Nl - 1.0) > 0.01) bOk = false;
					}
					for (const uint32_t Ix : M->Triangles)
						if (static_cast<size_t>(Ix) * 3 >= M->Positions.size()) bOk = false;
					if (!bOk) Bad += " " + Bm.Name + " (a point)";
				}
				for (const LandField::Placed& P : G.Instances(B))
				{
					LandField::Drawn What = LandField::Drawn::Beyond;
					const double Z = G.HeightAt(P.X, P.Y, &What);
					if (What != LandField::Drawn::Floor || std::fabs(Z - P.Z) > 0.02) Bad += Fmt(" church %.0f", P.X) + Fmt(",%.0f (off its floor)", P.Y);
				}
				continue;
			}
			const bool bVillage = Bm.Name.rfind("House", 0) == 0;
			if (Bm.Class != LandField::BaseMesh::Draw::House || (Bm.Name.rfind("Farmhouse", 0) != 0 && Bm.Name.rfind("Barn", 0) != 0 && !bByre && !bVillage)) continue;
			if (bVillage)
			{
				Village += static_cast<int>(G.Instances(B).size());
				VNearFew = std::min(VNearFew, Bm.Near.Tris());
				VNearMost = std::max(VNearMost, Bm.Near.Tris());
				VMidMost = std::max(VMidMost, Bm.Mid.Tris());
				VFarMost = std::max(VFarMost, Bm.Far.Tris());
				VNear += Bm.Near.Tris();
				if (std::getenv("LAND_FIELD_HOUSES"))
					std::printf("    %-24s %4zu standing   %5zu / %4zu / %3zu tris near / middle from %.0f m / far from %.0f m\n", Bm.Name.c_str(), G.Instances(B).size(), Bm.Near.Tris(), Bm.Mid.Tris(), Bm.Far.Tris(), Bm.MidFrom, Bm.FarFrom);
			}
			else ++Kinds;
			Barns += Bm.Name.rfind("Barn", 0) == 0 ? static_cast<int>(G.Instances(B).size()) : 0;
			Byres += bByre ? static_cast<int>(G.Instances(B).size()) : 0;
			if (!bVillage)
			{
			Standing += G.Instances(B).size();
			// (a burnt-out shell has no roof: its near level some 13 thousand; a byre, low, some 21 thousand whole)
			if (Bm.Name.find("Shell") == std::string::npos && !bByre) NearFew = std::min(NearFew, Bm.Near.Tris());
			else if (Bm.Near.Tris() < (bByre && Bm.Name.find("Shell") == std::string::npos ? 18000u : 8000u)) Bad += " " + Bm.Name + " (too few)";
			NearMost = std::max(NearMost, Bm.Near.Tris());
			MidMost = std::max(MidMost, Bm.Mid.Tris());
			FarMost = std::max(FarMost, Bm.Far.Tris());
			std::printf("    %-24s %4zu standing   %5zu / %4zu / %3zu tris near / middle from %.0f m / far from %.0f m\n", Bm.Name.c_str(), G.Instances(B).size(), Bm.Near.Tris(), Bm.Mid.Tris(), Bm.Far.Tris(),
			            Bm.MidFrom, Bm.FarFrom);
			}
			if (Bm.Mid.Empty() || Bm.Far.Empty() || Bm.MidFrom != 90.0f || Bm.FarFrom != 300.0f || Bm.bSight) Bad += " " + Bm.Name + " (its levels)";
			// (over risen ground a fallen gable's stones run down farther out before they are under the grass)
			const float LongMost = F.Tried("rollingground") || F.Tried("wallwork") ? 14.5f : 12.0f;
			for (const LandField::Mesh* M : { &Bm.Near, &Bm.Mid, &Bm.Far })
			{
				bool bOk = M->Normals.size() == M->Positions.size() && M->Colours.size() * 3 == M->Positions.size();
				for (size_t I = 0; bOk && I + 2 < M->Positions.size(); I += 3)
				{
					const float X = M->Positions[I], Y = M->Positions[I + 1], Z = M->Positions[I + 2];
					const double Nl = std::hypot(M->Normals[I], M->Normals[I + 1], M->Normals[I + 2]);
					if (!std::isfinite(X) || !std::isfinite(Y) || !std::isfinite(Z) || std::fabs(X) > LongMost || std::fabs(Y) > 8.0f || Z < -6.0f || Z > 16.0f || std::fabs(Nl - 1.0) > 0.01) bOk = false;
				}
				for (const uint32_t Ix : M->Triangles)
					if (static_cast<size_t>(Ix) * 3 >= M->Positions.size()) bOk = false;
				if (!bOk) Bad += " " + Bm.Name + " (a point)";
			}
			for (const LandField::Placed& P : G.Instances(B))
			{
				LandField::Drawn What = LandField::Drawn::Beyond;
				const double Z = G.HeightAt(P.X, P.Y, &What);
				if (What != LandField::Drawn::Floor || std::fabs(Z - P.Z) > 0.02) Bad += Fmt(" %.0f", P.X) + Fmt(",%.0f (off its floor)", P.Y);
			}
		}
		std::printf("  farmhouses, barns and byres at the vehicles' detail: %zu standing (%d barns, %d byres) in %d kinds; near %zu to %zu triangles, middle at most %zu, far at most %zu; the church %d; the tiles' built %zu\n", Standing, Barns,
		            Byres, Kinds, NearFew == static_cast<size_t>(-1) ? 0 : NearFew, NearMost, MidMost, FarMost, Churches, T.BuiltTris);
		std::printf("  the village's houses at the vehicles' detail: %d standing; near %zu to %zu triangles (%zu in all), middle at most %zu, far at most %zu\n", Village, VNearFew == static_cast<size_t>(-1) ? 0 : VNearFew, VNearMost, VNear, VMidMost, VFarMost);
		// (with "wallwork" a shelled one, one or two of a kind on a field, has its heaps of broken stone built stone by stone)
		const size_t NearCap = F.Tried("wallwork") ? 50000 : 45000, MidCap = F.Tried("wallwork") ? 6800 : 6000;
		Check(Kinds > 0 && Standing > 0 && Barns > 0 && Byres > 0 && Bad.empty() && (NearFew == static_cast<size_t>(-1) || NearFew >= 15000) && NearMost <= NearCap && MidMost <= MidCap && FarMost <= 1200 && Churches == (T.bChurch ? 1 : 0),
		      "the trial \"houses\": each bocage farmhouse, barn, byre and the church at the vehicles' detail, on its floor, three levels within budget", Fmt("%.0f standing, ", static_cast<double>(Standing)) + Fmt("church %.0f, ", static_cast<double>(Churches)) + "bad:" + (Bad.empty() ? std::string(" none") : Bad.substr(0, 200)));
		Check(Village > 0 && (VNearFew == static_cast<size_t>(-1) || VNearFew >= 6000) && VNearMost <= NearCap && VMidMost <= MidCap && VFarMost <= 1200,
		      "the trial \"houses\": the village's houses at the vehicles' detail, each its own, three levels within budget", Fmt("%.0f standing", static_cast<double>(Village)));
	}
	// The east's kit houses built to the vehicles' detail (the same trial: Brian 24 November, every theatre's houses): the
	// farmland's log izbas, plank-roofed and thatched (LandHouse's Kind 7), four looks of each, each a kit slot drawn as a
	// building with its three levels, each house planted on its floor (as the kit's model: a tenth of a metre down), within
	// its footprint and its triangle budgets.
	if (F.Tried("houses") && LookLaid == "farmland" && F.Lon >= 15.5 && !BalkanVillage(F))
	{
		size_t Standing = 0, NearFew = static_cast<size_t>(-1), NearMost = 0, MidMost = 0, FarMost = 0, Near = 0;
		int Kinds = 0;
		std::string Bad;
		for (int K = 0; K < LandField::KitSlots; ++K)
		{
			const LandField::Base B = static_cast<LandField::Base>(static_cast<int>(LandField::Base::Kit0) + K);
			const LandField::BaseMesh& Bm = G.BaseOf(B);
			const bool bKhata = Bm.Name.rfind("Khata", 0) == 0;
			if ((Bm.Name.rfind("Izba", 0) != 0 && !bKhata) || Bm.Class != LandField::BaseMesh::Draw::House) continue;
			++Kinds;
			// (an izba 7.5 by 7.2 m with its porch and woodpile; a khata 9.18 by 6.46 m, its snow lip some 0.2 m past the eaves)
			const float HalfX = bKhata ? 4.85f : 4.6f, HalfY = bKhata ? 3.5f : 4.0f;
			Standing += G.Instances(B).size();
			Near += Bm.Near.Tris() * G.Instances(B).size();
			NearFew = std::min(NearFew, Bm.Near.Tris());
			NearMost = std::max(NearMost, Bm.Near.Tris());
			MidMost = std::max(MidMost, Bm.Mid.Tris());
			FarMost = std::max(FarMost, Bm.Far.Tris());
			std::printf("    %-24s %4zu standing   %5zu / %4zu / %3zu tris near / middle from %.0f m / far from %.0f m\n", Bm.Name.c_str(), G.Instances(B).size(), Bm.Near.Tris(), Bm.Mid.Tris(), Bm.Far.Tris(), Bm.MidFrom, Bm.FarFrom);
			// (LAND_FIELD_HOUSES=1: where each stands, and which way its front faces, degrees from east)
			if (std::getenv("LAND_FIELD_HOUSES"))
				for (const LandField::Placed& P : G.Instances(B)) std::printf("      at %.0f, %.0f, its front %.0f degrees\n", P.X, P.Y, std::fmod(P.Yaw * 180.0 / 3.14159265358979 + 90.0 + 720.0, 360.0));
			if (Bm.Mid.Empty() || Bm.Far.Empty() || Bm.MidFrom != 90.0f || Bm.FarFrom != 300.0f || Bm.bSight) Bad += " " + Bm.Name + " (its levels)";
			for (const LandField::Mesh* M : { &Bm.Near, &Bm.Mid, &Bm.Far })
			{
				bool bOk = M->Normals.size() == M->Positions.size() && M->Colours.size() * 3 == M->Positions.size();
				for (size_t I = 0; bOk && I + 2 < M->Positions.size(); I += 3)
				{
					const float X = M->Positions[I], Y = M->Positions[I + 1], Z = M->Positions[I + 2];
					const double Nl = std::hypot(M->Normals[I], M->Normals[I + 1], M->Normals[I + 2]);
					// (a khata's doorstep goes on down in flat stones where the ground falls away before it)
					const float Steps = bKhata && Z < 0.0f ? 1.6f : 0.0f;
					if (!std::isfinite(X) || !std::isfinite(Y) || !std::isfinite(Z) || std::fabs(X) > HalfX || std::fabs(Y) > HalfY + Steps || Z < -6.0f || Z > 9.0f || std::fabs(Nl - 1.0) > 0.01) bOk = false;
				}
				for (const uint32_t Ix : M->Triangles)
					if (static_cast<size_t>(Ix) * 3 >= M->Positions.size()) bOk = false;
				if (!bOk) Bad += " " + Bm.Name + " (a point)";
			}
		}
		std::printf("  the east's izbas and khatas at the vehicles' detail: %zu standing in %d looks; near %zu to %zu triangles (%zu in all), middle at most %zu, far at most %zu\n", Standing, Kinds, NearFew == static_cast<size_t>(-1) ? 0 : NearFew, NearMost, Near, MidMost, FarMost);
		Check(Kinds > 0 && Standing > 0 && Bad.empty() && NearFew >= 15000 && NearMost <= 45000 && MidMost <= 6000 && FarMost <= 1200,
		      "the trial \"houses\": the east's izbas and khatas at the vehicles' detail, three levels within budget", Fmt("%.0f standing, bad:", static_cast<double>(Standing)) + (Bad.empty() ? std::string(" none") : Bad.substr(0, 200)));
	}
	// The desert's kit houses built to the vehicles' detail (a trial of their own, "deserthouses"): the town's flat-roofed houses round their
	// walled yards (LandHouse's Kind 10), limewashed, of bare mud or of two storeys, four looks of each, each a kit slot
	// drawn as a building with its three levels, within its footprint (its spouts and its beams' ends some 0.7 m out past
	// its walls) and its triangle budgets.
	if (F.Tried("deserthouses") && LookLaid == "desert")
	{
		size_t Standing = 0, NearFew = static_cast<size_t>(-1), NearMost = 0, MidMost = 0, FarMost = 0, Near = 0;
		int Kinds = 0;
		std::string Bad;
		for (int K = 0; K < LandField::KitSlots; ++K)
		{
			const LandField::Base B = static_cast<LandField::Base>(static_cast<int>(LandField::Base::Kit0) + K);
			const LandField::BaseMesh& Bm = G.BaseOf(B);
			if (Bm.Name.rfind("Desert", 0) != 0 || Bm.Class != LandField::BaseMesh::Draw::House) continue;
			++Kinds;
			Standing += G.Instances(B).size();
			Near += Bm.Near.Tris() * G.Instances(B).size();
			NearFew = std::min(NearFew, Bm.Near.Tris());
			NearMost = std::max(NearMost, Bm.Near.Tris());
			MidMost = std::max(MidMost, Bm.Mid.Tris());
			FarMost = std::max(FarMost, Bm.Far.Tris());
			std::printf("    %-24s %4zu standing   %5zu / %4zu / %3zu tris near / middle from %.0f m / far from %.0f m\n", Bm.Name.c_str(), G.Instances(B).size(), Bm.Near.Tris(), Bm.Mid.Tris(), Bm.Far.Tris(), Bm.MidFrom, Bm.FarFrom);
			if (std::getenv("LAND_FIELD_HOUSES"))
				for (const LandField::Placed& P : G.Instances(B)) std::printf("      at %.0f, %.0f, its front %.0f degrees\n", P.X, P.Y, std::fmod(P.Yaw * 180.0 / 3.14159265358979 + 90.0 + 720.0, 360.0));
			if (Bm.Mid.Empty() || Bm.Far.Empty() || Bm.MidFrom != 90.0f || Bm.FarFrom != 300.0f || Bm.bSight) Bad += " " + Bm.Name + " (its levels)";
			for (const LandField::Mesh* M : { &Bm.Near, &Bm.Mid, &Bm.Far })
			{
				bool bOk = M->Normals.size() == M->Positions.size() && M->Colours.size() * 3 == M->Positions.size();
				for (size_t I = 0; bOk && I + 2 < M->Positions.size(); I += 3)
				{
					const float X = M->Positions[I], Y = M->Positions[I + 1], Z = M->Positions[I + 2];
					const double Nl = std::hypot(M->Normals[I], M->Normals[I + 1], M->Normals[I + 2]);
					// (the ramp before its gate and what fell from its walls run on outward under the ground, for a fall of it;
					// a struck house's mound lies past its walls, no higher than a man)
					const bool bStruck = Bm.Name.find("Whole") == std::string::npos;
					const float Wide = Z > -0.35f ? (bStruck && Z < 1.8f ? 8.4f : 6.2f) : 9.5f + 1.5f * std::max(0.0f, -1.0f - Z);
					if (!std::isfinite(X) || !std::isfinite(Y) || !std::isfinite(Z) || std::fabs(X) > Wide || std::fabs(Y) > Wide || Z < -6.0f || Z > 9.0f || std::fabs(Nl - 1.0) > 0.01) bOk = false;
				}
				for (const uint32_t Ix : M->Triangles)
					if (static_cast<size_t>(Ix) * 3 >= M->Positions.size()) bOk = false;
				if (!bOk) Bad += " " + Bm.Name + " (a point)";
			}
		}
		std::printf("  the desert's houses at the vehicles' detail: %zu standing in %d looks; near %zu to %zu triangles (%zu in all), middle at most %zu, far at most %zu\n", Standing, Kinds, NearFew == static_cast<size_t>(-1) ? 0 : NearFew, NearMost, Near, MidMost, FarMost);
		Check(Kinds > 0 && Standing > 0 && Bad.empty() && NearFew >= 15000 && NearMost <= 45000 && MidMost <= 6000 && FarMost <= 1200,
		      "the trial \"deserthouses\": the desert's flat-roofed houses at the vehicles' detail, three levels within budget", Fmt("%.0f standing, bad:", static_cast<double>(Standing)) + (Bad.empty() ? std::string(" none") : Bad.substr(0, 200)));
	}
	// The east's burnt-out houses (the same trial): the kit's chimney a burnt-out izba or khata at the vehicles' detail
	// (LandHouse's Kind 9) on its house's footprint, its ash bed's skirt run down into the ground; four looks of each; in
	// sight with the chimney's own shape; within its footprint (its ashes 0.55 m past it) and its triangle budgets.
	if (F.Tried("houses") && LookLaid == "farmland" && F.Lon >= 15.5 && !BalkanVillage(F))
	{
		size_t Standing = 0, NearMost = 0, MidMost = 0, FarMost = 0, NearFew = static_cast<size_t>(-1);
		int Kinds = 0;
		std::string Bad;
		for (int K = 0; K < LandField::KitSlots; ++K)
		{
			const LandField::Base B = static_cast<LandField::Base>(static_cast<int>(LandField::Base::Kit0) + K);
			const LandField::BaseMesh& Bm = G.BaseOf(B);
			if (Bm.Name.rfind("Burnt", 0) != 0 || Bm.Class != LandField::BaseMesh::Draw::House) continue;
			++Kinds;
			const bool bClay = Bm.Name.rfind("BurntClay", 0) == 0;
			const float HalfX = (bClay ? 4.59f : 3.75f) + 0.6f, HalfY = (bClay ? 3.23f : 3.6f) + 0.6f;
			Standing += G.Instances(B).size();
			NearFew = std::min(NearFew, Bm.Near.Tris());
			NearMost = std::max(NearMost, Bm.Near.Tris());
			MidMost = std::max(MidMost, Bm.Mid.Tris());
			FarMost = std::max(FarMost, Bm.Far.Tris());
			std::printf("    %-24s %4zu standing   %5zu / %4zu / %3zu tris near / middle from %.0f m / far from %.0f m; in sight %s, %.2f m across\n", Bm.Name.c_str(), G.Instances(B).size(), Bm.Near.Tris(), Bm.Mid.Tris(), Bm.Far.Tris(), Bm.MidFrom, Bm.FarFrom, Bm.bSight ? "yes" : "no", Bm.SightAcross * Bm.Radius);
			if (std::getenv("LAND_FIELD_HOUSES"))
				for (const LandField::Placed& P : G.Instances(B)) std::printf("      at %.0f, %.0f, %.1f m up, turned %.0f degrees\n", P.X, P.Y, P.Z, std::fmod(P.Yaw * 180.0 / 3.14159265358979 + 720.0, 360.0));
			if (Bm.Mid.Empty() || Bm.Far.Empty() || Bm.MidFrom != 90.0f || Bm.FarFrom != 300.0f || !Bm.bSight || Bm.SightAcross * Bm.Radius > 9.0f) Bad += " " + Bm.Name + " (its levels or its sight)";
			for (const LandField::Mesh* M : { &Bm.Near, &Bm.Mid, &Bm.Far })
			{
				bool bOk = M->Normals.size() == M->Positions.size() && M->Colours.size() * 3 == M->Positions.size();
				for (size_t I = 0; bOk && I + 2 < M->Positions.size(); I += 3)
				{
					const float X = M->Positions[I], Y = M->Positions[I + 1], Z = M->Positions[I + 2];
					const double Nl = std::hypot(M->Normals[I], M->Normals[I + 1], M->Normals[I + 2]);
					if (!std::isfinite(X) || !std::isfinite(Y) || !std::isfinite(Z) || std::fabs(X) > HalfX || std::fabs(Y) > HalfY || Z < -5.5f || Z > 6.0f || std::fabs(Nl - 1.0) > 0.01) bOk = false;
				}
				for (const uint32_t Ix : M->Triangles)
					if (static_cast<size_t>(Ix) * 3 >= M->Positions.size()) bOk = false;
				if (!bOk) Bad += " " + Bm.Name + " (a point)";
			}
		}
		std::printf("  the east's burnt-out houses at the vehicles' detail: %zu standing in %d looks; near %zu to %zu triangles, middle at most %zu, far at most %zu\n", Standing, Kinds, NearFew == static_cast<size_t>(-1) ? 0 : NearFew, NearMost, MidMost, FarMost);
		Check(Kinds > 0 && Standing > 0 && Bad.empty() && NearFew >= 8000 && NearMost <= 30000 && MidMost <= 3000 && FarMost <= 200,
		      "the trial \"houses\": the east's burnt-out houses at the vehicles' detail, three levels within budget, in sight as the chimney", Fmt("%.0f standing, bad:", static_cast<double>(Standing)) + (Bad.empty() ? std::string(" none") : Bad.substr(0, 200)));
	}
	// The trees far off (GS9): a crown of some 40 triangles from each tree's far level, inside the tree, every face and
	// point's normal turned out, its underside darker than its top.
	{
		std::string Line, Bad;
		int Crowns = 0;
		// (and a region's kit trees, which the game draws far off the same way)
		std::vector<LandField::Base> Trees = { LandField::Base::Oak, LandField::Base::Elm, LandField::Base::Ash, LandField::Base::Beech, LandField::Base::Pollard, LandField::Base::Apple, LandField::Base::Birch };
		for (int K = 0; K < LandField::KitSlots; ++K)
		{
			const LandField::Base Kb = static_cast<LandField::Base>(static_cast<int>(LandField::Base::Kit0) + K);
			if (G.BaseOf(Kb).bTree) Trees.push_back(Kb);
		}
		for (const LandField::Base B : Trees)
		{
			const LandField::BaseMesh& Bm = G.BaseOf(B);
			const LandField::Mesh& From = Bm.Far.Empty() ? Bm.Near : Bm.Far;
			if (From.Empty() || Bm.bBoughs) continue; // (one grown leaf by leaf has its own: the check after this)
			const LandField::Mesh C = LandField::CrownOf(From);
			++Crowns;
			double High = 0.0, Wide = 0.0, Mid[3] = { 0, 0, 0 };
			for (size_t K = 0; K < From.Points(); ++K)
			{
				High = std::max(High, static_cast<double>(From.Positions[K * 3 + 2]));
				Wide = std::max(Wide, std::hypot(static_cast<double>(From.Positions[K * 3]), static_cast<double>(From.Positions[K * 3 + 1])));
			}
			// (the ball's middle, from its own points: the trunk's six first would pull it down and toward the trunk, off a
			// leaning palm's flat crown)
			for (size_t K = 6; K < C.Points(); ++K)
				for (int A = 0; A < 3; ++A) Mid[A] += C.Positions[K * 3 + A] / static_cast<double>(C.Points() - 6);
			bool bInside = true, bOut = true;
			for (size_t K = 0; K < C.Points(); ++K)
			{
				const float* P = &C.Positions[K * 3];
				if (P[2] < -0.01 || P[2] > High * 1.02 + 0.05 || std::hypot(static_cast<double>(P[0]), static_cast<double>(P[1])) > Wide * 1.02 + 0.05) bInside = false;
			}
			for (size_t K = 0; K + 2 < C.Triangles.size(); K += 3)
			{
				const float* A = &C.Positions[C.Triangles[K] * 3];
				const float* Bp = &C.Positions[C.Triangles[K + 1] * 3];
				const float* Cp = &C.Positions[C.Triangles[K + 2] * 3];
				const double UX = Bp[0] - A[0], UY = Bp[1] - A[1], UZ = Bp[2] - A[2], VX = Cp[0] - A[0], VY = Cp[1] - A[1], VZ = Cp[2] - A[2];
				const double NX = UY * VZ - UZ * VY, NY = UZ * VX - UX * VZ, NZ = UX * VY - UY * VX;
				// (the trunk's faces out from its own axis, the crown's from its middle)
				const bool bTrunk = K < 18;
				const double OX = (A[0] + Bp[0] + Cp[0]) / 3.0 - (bTrunk ? 0.0 : Mid[0]), OY = (A[1] + Bp[1] + Cp[1]) / 3.0 - (bTrunk ? 0.0 : Mid[1]);
				const double OZ = bTrunk ? 0.0 : (A[2] + Bp[2] + Cp[2]) / 3.0 - Mid[2];
				if (NX * OX + NY * OY + NZ * OZ <= 0.0) bOut = false;
			}
			const bool bDark = C.Points() > 2 && C.Colours.back().G < C.Colours[6].G;
			Line += std::string(" ") + BaseNames[static_cast<int>(B)] + Fmt(" %.0f;", static_cast<double>(C.Tris()));
			if (C.Tris() < 30 || C.Tris() > 48 || !bInside || !bOut || !bDark) Bad += std::string(" ") + BaseNames[static_cast<int>(B)];
		}
		std::printf("  far crowns (GS9), triangles:%s\n", Line.c_str());
		Check((Crowns > 0 || F.LeafTrees()) && Bad.empty(), "the trees far off as crowns of 30 to 48 triangles, inside the tree, faces out, darker beneath", Bad.empty() ? Fmt("%.0f trees", Crowns) : "wrong:" + Bad);
	}
	// The trees and hedges grown leaf by leaf (LandTree; on trial "leaftrees"): every level wood and cut-out boughs, each
	// lighter than the last and none heavier than the trees before them (near 3,100 triangles at most, a jungle's giant with its
	// roots; far 800; the crown 100, a palm with its leaves or a tree bare in winter with its limbs seen through it),
	// its foot where it stands, its trunk in its place, nothing of it far outside its own size. (Its levels are as bright as one another as
	// drawn, within 3 in 100, by the picture; by their paint the further ones are a little lighter, as they have fewer leaves
	// hidden deep in the crown.)
	int Leafed = 0; // (the kinds grown so that carry their own leaves near; undergrowth is grown only far off)
	if (F.LeafTrees())
	{
		std::string Line, Bad;
		int Grown = 0;
		for (int B = 0; B < static_cast<int>(LandField::Base::Count); ++B)
		{
			const LandField::BaseMesh& Bm = G.BaseOf(static_cast<LandField::Base>(B));
			if (!Bm.bBoughs) continue;
			++Grown;
			if (!Bm.Cards.Empty()) ++Leafed;
			const size_t Near = Bm.Near.Tris() + Bm.Cards.Tris(), Far = Bm.Far.Tris() + Bm.FarCards.Tris(), Crown = Bm.Crown.Tris() + Bm.CrownCards.Tris();
			Line += " " + Bm.Name + " " + std::to_string(Near) + "/" + std::to_string(Far) + "/" + std::to_string(Crown) + ";";
			if ((Near > 3100 && !Bm.Cards.Empty()) || Far > 800 || Crown > 100 || (Far > 0 && Far >= Near) || (Crown > 0 && Crown >= Far)) Bad += " " + Bm.Name + " (triangles)";
			double Mean[3] = { 0.0, 0.0, 0.0 };
			const LandField::Mesh* const Leaves[3] = { &Bm.Cards, &Bm.FarCards, &Bm.CrownCards };
			for (int L = 0; L < 3; ++L)
			{
				double Out = 0.0;
				for (size_t K = 0; K < Leaves[L]->Points(); ++K)
				{
					const float* P = &Leaves[L]->Positions[K * 3];
					Out = std::max({ Out, std::hypot(static_cast<double>(P[0]), static_cast<double>(P[1])) - 1.35 * Bm.Radius - 0.5, P[2] - 1.1 * Bm.Height - 0.8 });
					const LandField::Rgb8& C = Leaves[L]->Colours[K];
					Mean[L] += (0.3 * C.R + 0.59 * C.G + 0.11 * C.B) / static_cast<double>(Leaves[L]->Points());
				}
				if (Out > 0.0) Bad += " " + Bm.Name + Fmt(" (level %.0f, %.1f m outside)", L, Out);
				if (L > 0 && Mean[0] > 0.0 && Mean[L] > 0.0 && (Mean[L] < 0.75 * Mean[0] || Mean[L] > 1.45 * Mean[0])) Bad += " " + Bm.Name + Fmt(" (level %.0f, its leaves %.2f as bright)", L, Mean[L] / Mean[0]);
			}
		}
		std::printf("  grown leaf by leaf (leaftrees), triangles near/far/crown:%s\n", Line.c_str());
		Check(Grown >= 10 && Bad.empty(), "the trial \"leaftrees\": every level of a tree or a hedge wood and boughs, within budget, inside its size, its paint near and far alike", Bad.empty() ? Fmt("%.0f kinds", Grown) : "wrong:" + Bad);
	}
	// The film's trees up close (on trial "filmtrees"): each face of their wood lies on one bark's picture from corner to
	// corner (the first of its two places is eight times the bark and how often the picture has gone round, which must stay
	// under eight, also on a birch, whose picture winds up the stem), a trunk stands on roots that run out wide of it and
	// under the ground, and a hedge's bush goes down into the ground it stands on.
	if (F.LeafTrees() && F.Tried("filmtrees"))
	{
		std::string Bad;
		int Trunks = 0, Bushes = 0;
		for (int B = 0; B < static_cast<int>(LandField::Base::Count); ++B)
		{
			const LandField::BaseMesh& Bm = G.BaseOf(static_cast<LandField::Base>(B));
			const LandField::Mesh& M = Bm.Near;
			if (!Bm.bBoughs || !Bm.bRinds || M.Empty() || M.Uvs.size() != 2 * M.Points()) continue;
			for (size_t K = 0; K + 2 < M.Triangles.size(); K += 3)
			{
				const int Of = static_cast<int>(M.Uvs[2 * M.Triangles[K]] / LandTree::RindStep);
				bool bOne = Of >= 0 && Of <= static_cast<int>(LandTree::Rind::Tangle);
				for (size_t C = 1; C < 3; ++C) bOne = bOne && static_cast<int>(M.Uvs[2 * M.Triangles[K + C]] / LandTree::RindStep) == Of;
				if (bOne) continue;
				Bad += " " + Bm.Name + " (a face on two barks)";
				break;
			}
			double Foot = 0.0, Bole = 0.0, Low = 0.0;
			for (size_t K = 0; K < M.Points(); ++K)
			{
				const double Z = M.Positions[3 * K + 2], Off = std::hypot(static_cast<double>(M.Positions[3 * K]), static_cast<double>(M.Positions[3 * K + 1]));
				Low = std::min(Low, Z);
				if (std::fabs(Z) < 0.2) Foot = std::max(Foot, Off);
				if (Z > 0.25 && Z < 0.5) Bole = std::max(Bole, Off);
			}
			const bool bBush = Bm.Name.rfind("Shrub", 0) == 0, bRooted = Bm.Name == "Oak" || Bm.Name == "Elm" || Bm.Name == "Ash" || Bm.Name == "Beech" || Bm.Name == "Birch" || Bm.Name == "Spruce";
			Bushes += bBush;
			Trunks += bRooted;
			if (bRooted && (Foot < 1.3 * Bole || Low > -0.35)) Bad += " " + Bm.Name + Fmt(" (its foot %.2f m wide, %.2f over it)", Foot, Bole);
			if (bBush && Low > -0.6) Bad += " " + Bm.Name + Fmt(" (its foot %.2f m down)", -Low);
		}
		Check(Bad.empty(), "the trial \"filmtrees\": every face of a tree's wood on one bark, trunks on roots wide of them, a hedge's bushes down into the ground", Bad.empty() ? Fmt("%.0f trunks, %.0f bushes", Trunks, Bushes) : "wrong:" + Bad);
	}
	// Trees past the reach of their crowns (on trial "farcrowns"): each kind of LandTree's as a trunk and three cards that
	// cross, 9 triangles, each card one cell of the boughs' picture (a palm as solid blades, 38 and no picture), as high and
	// about as wide as its crown and as light as its crown's leaves; and how many of them the field has.
	if (F.LeafTrees() && F.FarCrowns())
	{
		std::string Bad;
		int Made = 0;
		size_t Trees = 0, Tris = 0;
		for (int B = 0; B < static_cast<int>(LandField::Base::Count); ++B)
		{
			const LandField::BaseMesh& Bm = G.BaseOf(static_cast<LandField::Base>(B));
			LandField::Mesh Boughs;
			const LandField::Mesh Far = LandTree::FarCrown(Bm, &Boughs);
			if (!Bm.bBoughs || Bm.CrownCards.Empty())
			{
				if (!Far.Empty() || !Boughs.Empty()) Bad += " " + Bm.Name + " (no boughs, and a far crown)";
				continue;
			}
			++Made;
			if (Bm.bTree || B <= static_cast<int>(LandField::Base::Apple) || B == static_cast<int>(LandField::Base::Birch))
			{
				Trees += G.Instances(static_cast<LandField::Base>(B)).size();
				Tris += (Far.Tris() + Boughs.Tris()) * G.Instances(static_cast<LandField::Base>(B)).size();
			}
			const bool bPalm = Boughs.Empty();
			if (bPalm ? Far.Tris() != 38 : Far.Tris() != 3 || Boughs.Tris() != 6) Bad += " " + Bm.Name + Fmt(" (%.0f triangles and %.0f of leaves)", static_cast<double>(Far.Tris()), static_cast<double>(Boughs.Tris()));
			if (!Far.Uvs.empty() || Boughs.Uvs.size() != 2 * Boughs.Points()) Bad += " " + Bm.Name + " (its places in the picture)";
			double Top[2] = { 0.0, 0.0 }, Out = 0.0, Wide = 0.0, Bright[2] = { 0.0, 0.0 };
			for (const LandField::Mesh* Each : { &Far, static_cast<const LandField::Mesh*>(&Boughs) })
			{
				if (Each->Normals.size() != Each->Positions.size() || Each->Colours.size() != Each->Points()) Bad += " " + Bm.Name + " (its points' own numbers)";
				for (size_t K = 0; K < Each->Points(); ++K)
				{
					const float* P = &Each->Positions[K * 3];
					if (!std::isfinite(P[0] + P[1] + P[2])) Bad += " " + Bm.Name + " (no number)";
					Top[0] = std::max(Top[0], static_cast<double>(P[2]));
					Wide = std::max(Wide, std::hypot(static_cast<double>(P[0]), static_cast<double>(P[1])));
					if (P[2] < (Each == &Boughs ? -0.12 * Bm.Height : -0.5)) Out = 1.0; // (a card's empty foot may stand in the ground)
					const LandField::Rgb8& C = Each->Colours[K];
					if (bPalm || Each == &Boughs) Bright[0] += (0.3 * C.R + 0.59 * C.G + 0.11 * C.B) / static_cast<double>(Each->Points());
				}
			}
			for (size_t First = 0; First + 2 < Boughs.Triangles.size(); First += 3)
			{
				// (its three corners in the cell its middle is in)
				double Mid[2] = { 0.0, 0.0 };
				for (size_t Q = 0; Q < 6; ++Q) Mid[Q % 2] += Boughs.Uvs[2 * Boughs.Triangles[First + Q / 2] + Q % 2] * (Q % 2 ? 8.0 : 4.0) / 3.0;
				for (size_t Q = 0; Q < 6; ++Q)
				{
					const double Along = Boughs.Uvs[2 * Boughs.Triangles[First + Q / 2] + Q % 2] * (Q % 2 ? 8.0 : 4.0) - std::floor(Mid[Q % 2]);
					if (Along < 0.0 || Along > 1.0) Bad += " " + Bm.Name + " (a card over two cells of the picture)";
				}
			}
			for (size_t K = 0; K < Bm.CrownCards.Points(); ++K)
			{
				Top[1] = std::max(Top[1], static_cast<double>(Bm.CrownCards.Positions[K * 3 + 2]));
				const LandField::Rgb8& C = Bm.CrownCards.Colours[K];
				Bright[1] += (0.3 * C.R + 0.59 * C.G + 0.11 * C.B) / static_cast<double>(Bm.CrownCards.Points());
			}
			// (a clump of bamboo's middle ends a little lower than its nodding tips: 0.8)
			if (Out > 0.0 || Top[0] > 1.05 * Top[1] + 0.3 || Top[0] < (bPalm ? 0.7 : 0.8) * Top[1] || Wide > 1.6 * Bm.Radius + 0.5 || Wide < 0.35 * Bm.Radius)
				Bad += " " + Bm.Name + Fmt(" (%.1f m high, its crown %.1f)", Top[0], Top[1]) + Fmt(" (%.1f m wide, its trunk's reach %.1f)", Wide, Bm.Radius);
			if (Bright[0] < 0.6 * Bright[1] || Bright[0] > 1.7 * Bright[1]) Bad += " " + Bm.Name + Fmt(" (%.0f bright, its leaves %.0f)", Bright[0], Bright[1]);
		}
		std::printf("  far crowns (farcrowns): %zu trees on the field, %zu triangles if every one stood past the reach of its crown\n", Trees, Tris);
		Check(Made > 0 && Bad.empty(), "the trial \"farcrowns\": a tree past a kilometre stands there still, as high, as wide and as light as its crown, with 9 triangles, a palm with 38", Bad.empty() ? Fmt("%.0f kinds", Made) : "wrong:" + Bad);
	}
	// A city's far half (on trial "cityfar"): every building has a plain level with its windows and, from BlocksFrom on, a
	// plainest one. Seen from its four sides, a ray every half metre, it hides as much and is about as light as the plain one.
	if (F.Tried("cityfar") && LandScape::Pick(F) == LandScape::Look::City)
	{
		std::string Bad;
		int Made = 0;
		size_t Standing = 0, Whole = 0, Lean = 0;
		// (a mesh from one side, on a grid of half metres over 40 by 40: the light of the nearest piece in each)
		auto SeenFrom = [](const LandField::Mesh& M, int Side, double& Hides, double& Light) {
			constexpr int Wide = 80;
			std::vector<double> Near(Wide * Wide, 1e9), Lit(Wide * Wide, 0.0);
			const double C = Side % 2 == 0 ? 0.0 : 1.0, S = Side % 2 == 0 ? 1.0 : 0.0, Way = Side < 2 ? 1.0 : -1.0;
			for (size_t At = 0; At + 2 < M.Triangles.size(); At += 3)
			{
				double Px[3], Py[3], Pd[3], L[3];
				for (size_t K = 0; K < 3; ++K)
				{
					const uint32_t I = M.Triangles[At + K];
					const double X = M.Positions[I * 3], Y = M.Positions[I * 3 + 1];
					Px[K] = (X * S + Y * C) * 2.0 + 0.5 * Wide;
					Py[K] = M.Positions[I * 3 + 2] * 2.0;
					Pd[K] = Way * (X * C + Y * S);
					L[K] = 0.3 * M.Colours[I].R + 0.59 * M.Colours[I].G + 0.11 * M.Colours[I].B;
				}
				const double Area = (Px[1] - Px[0]) * (Py[2] - Py[0]) - (Px[2] - Px[0]) * (Py[1] - Py[0]);
				if (std::fabs(Area) < 1e-9) continue;
				const int X0 = std::max(0, static_cast<int>(std::floor(std::min({ Px[0], Px[1], Px[2] })))), X1 = std::min(Wide - 1, static_cast<int>(std::ceil(std::max({ Px[0], Px[1], Px[2] }))));
				const int Y0 = std::max(0, static_cast<int>(std::floor(std::min({ Py[0], Py[1], Py[2] })))), Y1 = std::min(Wide - 1, static_cast<int>(std::ceil(std::max({ Py[0], Py[1], Py[2] }))));
				for (int Y = Y0; Y <= Y1; ++Y)
					for (int X = X0; X <= X1; ++X)
					{
						const double Qx = X + 0.5, Qy = Y + 0.5;
						const double B = ((Qx - Px[0]) * (Py[2] - Py[0]) - (Px[2] - Px[0]) * (Qy - Py[0])) / Area, D = ((Px[1] - Px[0]) * (Qy - Py[0]) - (Qx - Px[0]) * (Py[1] - Py[0])) / Area, A = 1.0 - B - D;
						if (A < 0.0 || B < 0.0 || D < 0.0) continue;
						const size_t Cell = static_cast<size_t>(Y * Wide + X);
						const double Deep = A * Pd[0] + B * Pd[1] + D * Pd[2];
						if (Deep >= Near[Cell]) continue;
						Near[Cell] = Deep;
						Lit[Cell] = A * L[0] + B * L[1] + D * L[2];
					}
			}
			for (size_t Cell = 0; Cell < Near.size(); ++Cell)
				if (Near[Cell] < 1e9)
				{
					Hides += 0.25;
					Light += 0.25 * Lit[Cell];
				}
		};
		for (int B = 0; B < static_cast<int>(LandField::Base::Count); ++B)
		{
			const LandField::BaseMesh& Bm = G.BaseOf(static_cast<LandField::Base>(B));
			if (Bm.bBoughs || Bm.Crown.Empty()) continue;
			++Made;
			const size_t Here = G.Instances(static_cast<LandField::Base>(B)).size();
			Standing += Here;
			Whole += Here * Bm.Far.Tris();
			Lean += Here * Bm.Crown.Tris();
			double Hides[2] = {}, Light[2] = {};
			for (int Side = 0; Side < 4; ++Side)
			{
				SeenFrom(Bm.Far, Side, Hides[0], Light[0]);
				SeenFrom(Bm.Crown, Side, Hides[1], Light[1]);
			}
			for (int Of = 0; Of < 2; ++Of) Light[Of] /= std::max(1.0, Hides[Of]);
			const bool bCommon = Bm.Name.rfind("CityRow", 0) == 0 || Bm.Name.rfind("CityVilla", 0) == 0;
			if ((bCommon && Bm.Crown.Tris() > 200) || Bm.Crown.Tris() > Bm.Far.Tris()) Bad += " " + Bm.Name + Fmt(" (%.0f triangles, its plain level %.0f)", static_cast<double>(Bm.Crown.Tris()), static_cast<double>(Bm.Far.Tris()));
			if (Hides[1] < 0.9 * Hides[0] || Hides[1] > 1.1 * Hides[0]) Bad += " " + Bm.Name + Fmt(" (hides %.0f square metres, its plain level %.0f)", Hides[1], Hides[0]);
			if (Light[1] < 0.85 * Light[0] || Light[1] > 1.15 * Light[0]) Bad += " " + Bm.Name + Fmt(" (%.0f bright, its plain level %.0f)", Light[1], Light[0]);
			if (!Bm.Crown.Uvs.empty() || Bm.Crown.Normals.size() != Bm.Crown.Positions.size() || Bm.Crown.Colours.size() != Bm.Crown.Points()) Bad += " " + Bm.Name + " (its points' own numbers)";
		}
		std::printf("  a city's far half (cityfar): %zu buildings, %zu triangles if all wore their plain level, %zu their plainest\n", Standing, Whole, Lean);
		Check(Made > 0 && Lean < 0.65 * Whole && Bad.empty(), "the trial \"cityfar\": a building in the far half of the town hides as much and is about as light as nearer by, a terrace house or villa at no more than 200 triangles", Bad.empty() ? Fmt("%.0f kinds", Made) : "wrong:" + Bad);
	}
	// The land worn and dirty (on trial "gritty"): the same field without it, point for point and triangle for triangle,
	// only its paint another: darker, but no darker than men and tanks still stand out against, and drained of green.
	if (F.Trial != "all" && F.Tried("gritty"))
	{
		LandField::Field Before = F;
		Before.Trial.clear();
		for (size_t P = 0; P < F.Trial.size();)
		{
			const size_t E = std::min(F.Trial.find(',', P), F.Trial.size());
			const std::string Word = F.Trial.substr(P, E - P);
			if (Word != "gritty") Before.Trial += (Before.Trial.empty() ? "" : ",") + Word;
			P = E + 1;
		}
		const LandField::Ground Clean(Before);
		bool bSame = Clean.Tiles().size() == G.Tiles().size();
		double Sum[2][3] = {}, Points = 0.0;
		size_t Black = 0;
		for (size_t At = 0; bSame && At < G.Tiles().size(); ++At)
		{
			const LandField::Mesh &Now = G.Tiles()[At].Near, &Was = Clean.Tiles()[At].Near;
			bSame = Now.Positions == Was.Positions && Now.Triangles == Was.Triangles && Now.Colours.size() == Was.Colours.size();
			for (size_t K = 0; bSame && K < Now.Colours.size(); ++K, Points += 1.0)
			{
				const LandField::Rgb8 C[2] = { Was.Colours[K], Now.Colours[K] };
				for (int A = 0; A < 2; ++A)
				{
					Sum[A][0] += C[A].R;
					Sum[A][1] += C[A].G;
					Sum[A][2] += C[A].B;
				}
				Black += C[1].G < 24 && C[0].G >= 24 ? 1 : 0;
			}
		}
		for (int B = 0; bSame && B < static_cast<int>(LandField::Base::Count); ++B)
		{
			const LandField::Base K = static_cast<LandField::Base>(B);
			bSame = G.BaseOf(K).Near.Positions == Clean.BaseOf(K).Near.Positions && G.Instances(K).size() == Clean.Instances(K).size();
		}
		const auto Luma = [](const double (&C)[3]) { return 0.2126 * C[0] + 0.7152 * C[1] + 0.0722 * C[2]; };
		const double Darker = bSame && Points > 0.0 ? Luma(Sum[1]) / std::max(1.0, Luma(Sum[0])) : 0.0;
		const double GreenWas = Sum[0][1] / std::max(1.0, Sum[0][0]), GreenNow = Sum[1][1] / std::max(1.0, Sum[1][0]);
		Check(bSame && Darker > 0.62 && Darker < 0.95 && GreenNow <= GreenWas + 0.005 && Black * 500 < Points,
		      "the trial \"gritty\": the same ground and things, only their paint darker, drained of green, and nowhere gone to black",
		      bSame ? Fmt("%.2f as bright", Darker) + Fmt(", green over red %.3f to %.3f", GreenWas, GreenNow) + Fmt(", %.0f points gone black", static_cast<double>(Black)) : std::string("the field itself differs"));
	}
	Check(BadCards.empty() && Carded == (F.LeafTrees() ? Leafed : 10), "the hedge shrubs and the trees have their leaf cards, each point its place on the leaves' picture, and no other mesh has any",
	      Fmt("%.0f bases with cards", Carded) + (BadCards.empty() ? std::string() : ", wrong:" + BadCards));

	// The clutter: what a soldier's eye gets round it, and that boxes that overlap agree.
	{
		double CX = F.bTown ? F.TownX : F.Width() / 2.0, CY = F.bTown ? F.TownY - 500.0 : F.Depth() / 2.0;
		// (where nothing lies at the field's middle, a village's street or a lane, the nearest place where something does)
		{
			const double X0 = CX, Y0 = CY;
			std::vector<LandField::Placed> Some;
			for (int Ring = 0; Ring < 12 && Some.size() < 40; ++Ring)
				for (int Way = 0; Way < (Ring ? 8 : 1) && Some.size() < 40; ++Way)
				{
					CX = X0 + 60.0 * Ring * std::cos(0.7853981634 * Way);
					CY = Y0 + 60.0 * Ring * std::sin(0.7853981634 * Way);
					Some.clear();
					G.Clutter(CX - 10.0, CY - 10.0, CX + 10.0, CY + 10.0, Some);
				}
		}
		size_t Wide = 0;
		for (const double Half : { 40.0, 60.0 })
		{
			std::vector<LandField::Placed> Out;
			// (the quickest of five, so a busy machine's hiccup is not read as the field's cost)
			double Best = 1e9;
			for (int Try = 0; Try < 5; ++Try)
			{
				Out.clear();
				const auto C0 = std::chrono::steady_clock::now();
				G.Clutter(CX - Half, CY - Half, CX + Half, CY + Half, Out);
				Best = std::min(Best, Seconds(C0));
			}
			std::map<int, int> ByKind;
			for (const LandField::Placed& P : Out) ++ByKind[static_cast<int>(P.Kind)];
			std::string Kinds;
			for (const auto& [K, N] : ByKind) Kinds += std::string(" ") + BaseNames[K] + " " + std::to_string(N);
			std::printf("  clutter in %.0f m square round %.0f, %.0f: %zu things in %.1f ms (%s )\n", 2.0 * Half, CX, CY, Out.size(), Best * 1000.0, Kinds.c_str());
			Wide = Out.size();
		}
		// (the frame rate: a region's ground draws no more than Normandy's, which the Mac holds at 45 frames a second warm
		// with the day's figures; production, 22 November: no thread raises drawn counts until the gate passes. Normandy
		// lays 14,635 clutter things in this square, 178,257 things standing and 1.24 million near triangles)
		if (bRegion)
			// (the trial "thickgrass": a clump is some 40 triangles where it was 100 to 300, and a third more of them close the
			// meadow; what is drawn of them is weighed in CheckSlabs)
			Check(Wide <= (F.ThickGrass() ? 21000u : 15000u) && G.Laid().Instances <= 180000 && G.Laid().NearTris <= 1250000, "a region's ground draws no more than Normandy's (clutter round the eye, things standing, near triangles)",
			      Fmt("%.0f clutter things in 120 m, ", static_cast<double>(Wide)) + Fmt("%.0f standing, ", static_cast<double>(G.Laid().Instances)) + Fmt("%.0f near triangles", static_cast<double>(G.Laid().NearTris)));
		std::vector<LandField::Placed> A, B;
		G.Clutter(CX - 30.0, CY - 30.0, CX + 10.0, CY + 10.0, A);
		G.Clutter(CX - 10.0, CY - 10.0, CX + 30.0, CY + 30.0, B);
		// (the desert's ruts, the trial "trigh": a piece lies at its station on the rut, up to 2 m from the try that lays
		// it, so the pieces are matched 4 m inside the overlap, where every try that lays one lies within it)
		const bool bRuts = F.Tried("trigh") && LookLaid == "desert";
		auto Inside = [&](const LandField::Placed& P) {
			// (reeds stand in clumps, each some way off the try that lays them)
			const double M = P.Kind == LandField::Base::Reed ? 6.0 : bRuts && (P.Kind == LandField::Base::Clut5 || P.Kind == LandField::Base::Trodden || P.Kind == LandField::Base::Stubble) ? 6.0 : 10.0;
			return P.X >= CX - M && P.X < CX + M && P.Y >= CY - M && P.Y < CY + M;
		};
		std::vector<std::pair<float, float>> PA, PB;
		for (const LandField::Placed& P : A)
			if (Inside(P)) PA.push_back({ P.X, P.Y });
		for (const LandField::Placed& P : B)
			if (Inside(P)) PB.push_back({ P.X, P.Y });
		std::sort(PA.begin(), PA.end());
		std::sort(PB.begin(), PB.end());
		std::printf("checks\n");
		Check(PA == PB && !PA.empty(), "clutter boxes that overlap lay the same things", Fmt("%.0f and %.0f in the overlap", static_cast<double>(PA.size()), static_cast<double>(PB.size())));
	}

	// The desert's braided tracks at a man's eye (the trial "trigh"): each strand's two wheel ruts laid in pieces end to
	// end at stations along their lines, square-ended where a piece has both neighbours (Clut5's slot), else fading
	// toward the one it lacks (Trodden's slot fading ahead as built, Stubble's behind). In the 120 m square round the eye
	// (LAND_FIELD_EYE's place where it is given): every try at a station lays the same piece in the same place; each
	// piece's middle on its rut's line (its neighbours') and its way the line's, one width a rut, no piece doubling
	// another; neighbours meeting end to end, neither apart nor overlapping by more than a centimetre, the gaps between
	// pieces a station or more and most of a rut's length within 30 m covered, a square end only where a neighbour meets
	// it; built with its edges the ground's own colour, its pressed floor one tone, mirrored across its line; and each
	// lying on the drawn ground, not under it nor floating over it.
	if (F.Tried("trigh") && LookLaid == "desert")
	{
		double EX = F.bTown ? F.TownX : F.Width() / 2.0, EY = F.bTown ? F.TownY - 500.0 : F.Depth() / 2.0;
		if (const char* E = std::getenv("LAND_FIELD_EYE"))
		{
			double X = 0.0, Y = 0.0, A = 0.0;
			if (std::sscanf(E, "%lf %lf %lf", &X, &Y, &A) == 3)
			{
				EX = X;
				EY = Y;
			}
		}
		std::vector<LandField::Placed> Out;
		G.Clutter(EX - 60.0, EY - 60.0, EX + 60.0, EY + 60.0, Out);
		// (the three meshes as built: their length and width, their edge points', floor points' and fades' greys)
		const LandField::Mesh* Built[3] = { &G.BaseOf(LandField::Base::Clut5).Near, &G.BaseOf(LandField::Base::Trodden).Near, &G.BaseOf(LandField::Base::Stubble).Near };
		double Long[3] = { 0.0, 0.0, 0.0 }, Wide[3] = { 0.0, 0.0, 0.0 };
		bool bMirror = true;
		std::string Shape;
		for (int K = 0; K < 3; ++K)
		{
			const LandField::Mesh& M = *Built[K];
			double X0 = 1e9, X1 = -1e9, Y0 = 1e9, Y1 = -1e9;
			for (size_t I = 0; I < M.Points(); ++I)
			{
				X0 = std::min(X0, static_cast<double>(M.Positions[I * 3]));
				X1 = std::max(X1, static_cast<double>(M.Positions[I * 3]));
				Y0 = std::min(Y0, static_cast<double>(M.Positions[I * 3 + 1]));
				Y1 = std::max(Y1, static_cast<double>(M.Positions[I * 3 + 1]));
			}
			Long[K] = X1 - X0;
			Wide[K] = Y1 - Y0;
			// (mirrored across its middle line: each point's mirror a point of the same grey, each triangle's mirror a
			// triangle, so its diagonals turn the same way both sides)
			auto Find = [&M](double X, double Y) {
				for (size_t I = 0; I < M.Points(); ++I)
					if (std::fabs(M.Positions[I * 3] - X) < 1e-4 && std::fabs(M.Positions[I * 3 + 1] - Y) < 1e-4) return static_cast<long>(I);
				return -1L;
			};
			std::vector<std::vector<long>> Tris;
			for (size_t Q = 0; Q + 2 < M.Triangles.size(); Q += 3)
			{
				std::vector<long> V = { static_cast<long>(M.Triangles[Q]), static_cast<long>(M.Triangles[Q + 1]), static_cast<long>(M.Triangles[Q + 2]) };
				std::sort(V.begin(), V.end());
				Tris.push_back(V);
			}
			for (int Flip = 0; Flip < 1; ++Flip)
			{
				std::vector<long> Map(M.Points(), -1);
				for (size_t I = 0; I < M.Points(); ++I)
				{
					const double X = M.Positions[I * 3], Y = M.Positions[I * 3 + 1];
					Map[I] = Find(X, -Y);
					if (Map[I] < 0 || M.Colours[static_cast<size_t>(Map[I])].G != M.Colours[I].G) bMirror = false;
				}
				for (const std::vector<long>& Tr : Tris)
				{
					if (!bMirror) break;
					std::vector<long> V = { Map[static_cast<size_t>(Tr[0])], Map[static_cast<size_t>(Tr[1])], Map[static_cast<size_t>(Tr[2])] };
					std::sort(V.begin(), V.end());
					if (std::find(Tris.begin(), Tris.end(), V) == Tris.end()) bMirror = false;
				}
			}
			Shape += Fmt(" %.2f by %.3f m,", Long[K], Wide[K]) + Fmt(" %.0f points, %.0f triangles;", static_cast<double>(M.Points()), static_cast<double>(M.Tris()));
		}
		// The pieces (a station's copies, one a try that lays it, taken once).
		struct Rut
		{
			double X, Y, Z, Yaw, Scale, ScaleZ;
			int Odd; // (its mesh: 0 square-ended, 1 fading ahead as built, 2 behind)
			LandField::Rgb8 Tint;
			std::vector<size_t> Next;
		};
		std::vector<Rut> Ps;
		std::map<std::pair<float, float>, size_t> Where;
		int Unlike = 0, TintApart = 0;
		size_t Laid = 0;
		for (const LandField::Placed& P : Out)
		{
			const int Odd = P.Kind == LandField::Base::Trodden ? 1 : P.Kind == LandField::Base::Stubble ? 2 : 0;
			if (!Odd && P.Kind != LandField::Base::Clut5) continue;
			++Laid;
			const auto Found = Where.find({ P.X, P.Y });
			if (Found == Where.end())
			{
				Where[{ P.X, P.Y }] = Ps.size();
				Ps.push_back({ P.X, P.Y, P.Z, P.Yaw, P.Scale, P.ScaleZ, Odd, P.Tint, {} });
				continue;
			}
			const Rut& R = Ps[Found->second];
			if (static_cast<float>(R.Z) != P.Z || static_cast<float>(R.Yaw) != P.Yaw || static_cast<float>(R.Scale) != P.Scale || static_cast<float>(R.ScaleZ) != P.ScaleZ || R.Odd != Odd) ++Unlike;
			TintApart = std::max(TintApart, std::abs(R.Tint.R - P.Tint.R) + std::abs(R.Tint.G - P.Tint.G) + std::abs(R.Tint.B - P.Tint.B));
		}
		auto Dec = [](double C) { return std::pow((std::clamp(C, 0.0, 255.0) / 255.0 + 0.055) / 1.055, 2.4); };
		auto Enc = [](double L) { return 255.0 * (1.055 * std::pow(std::clamp(L, 0.0, 1.0), 1.0 / 2.4) - 0.055); };
		auto Luma = [](double R, double G_, double B) { return 0.2126 * R + 0.7152 * G_ + 0.0722 * B; };
		auto DrawnTop = [&G](double X, double Y) {
			double Z = std::nan("");
			for (const LandField::Tile& C : G.Tiles())
				if (X >= C.X0 - 4.0 && X < C.X1 + 4.0 && Y >= C.Y0 - 4.0 && Y < C.Y1 + 4.0)
				{
					const double Q = MeshTop(C.Near, X, Y);
					if (!std::isnan(Q) && (std::isnan(Z) || Q > Z)) Z = Q;
				}
			return Z;
		};
		// Each piece as drawn: its mesh placed, its height over the drawn ground at its ends, quarters, middle and sides
		// (13 along it by 3 across, its edges' 0.48 of its width out); its edges' colour against the ground's there, its
		// floor's light against the ground's.
		std::vector<double> Over, EdgeOff, FloorUnder;
		for (const Rut& R : Ps)
		{
			const LandField::Mesh& M = *Built[R.Odd];
			LandField::Mesh W = M;
			const double Ca = std::cos(R.Yaw), Sa = std::sin(R.Yaw);
			double Grey = 0.0;
			for (size_t I = 0; I < M.Points(); ++I)
			{
				const double X = M.Positions[I * 3] * R.Scale, Y = M.Positions[I * 3 + 1] * R.Scale;
				W.Positions[I * 3] = static_cast<float>(R.X + X * Ca - Y * Sa);
				W.Positions[I * 3 + 1] = static_cast<float>(R.Y + X * Sa + Y * Ca);
				W.Positions[I * 3 + 2] = static_cast<float>(R.Z + M.Positions[I * 3 + 2] * R.ScaleZ);
				Grey = std::max(Grey, static_cast<double>(M.Colours[I].G));
			}
			const double L = 0.5 * Long[R.Odd] * R.Scale, H = 0.5 * Wide[R.Odd] * R.Scale;
			for (int A = 0; A < 13; ++A)
				for (int C = -1; C <= 1; ++C)
				{
					const double U = (-1.0 + A / 6.0) * (L - 0.01), V = C * 0.96 * H;
					const double X = R.X + U * Ca - V * Sa, Y = R.Y + U * Sa + V * Ca;
					const double Zp = MeshTop(W, X, Y), Zg = DrawnTop(X, Y);
					if (!std::isnan(Zp) && !std::isnan(Zg)) Over.push_back(Zp - Zg);
				}
			for (size_t I = 0; I < M.Points(); ++I)
			{
				const LandField::Rgb8 Gr = G.ColourAt(W.Positions[I * 3], W.Positions[I * 3 + 1]);
				const double Cr = Enc(Dec(M.Colours[I].R) * R.Tint.R / 128.0), Cg = Enc(Dec(M.Colours[I].G) * R.Tint.G / 128.0), Cb = Enc(Dec(M.Colours[I].B) * R.Tint.B / 128.0);
				if (std::fabs(std::fabs(M.Positions[I * 3 + 1]) - 0.5 * Wide[R.Odd]) < 1e-4)
					EdgeOff.push_back(std::fabs(Cr - Gr.R) + std::fabs(Cg - Gr.G) + std::fabs(Cb - Gr.B));
				else if (M.Colours[I].G < Grey)
					FloorUnder.push_back(Luma(Gr.R, Gr.G, Gr.B) - Luma(Cr, Cg, Cb));
			}
		}
		// The joints: each piece's neighbour ahead and behind on its rut (the nearest of the pieces within 25 m whose way
		// is its way, the line between their middles the mean of their ways: on one gently bending line); overlaps where
		// they meet, gaps where they do not, the sideways step between their lines at the joint, their widths and tints.
		auto Ahead = [](const Rut& A, const Rut& B, double& Along, double& Turn) {
			Turn = std::remainder(B.Yaw - A.Yaw, 3.141592653589793); // (a piece is laid either way round: its line's way, mod a half turn)
			const double Mean = A.Yaw + 0.5 * Turn, Dx = B.X - A.X, Dy = B.Y - A.Y;
			Along = Dx * std::cos(Mean) + Dy * std::sin(Mean);
			const double Side = -Dx * std::sin(Mean) + Dy * std::cos(Mean);
			return std::fabs(Turn) < 0.2 && std::fabs(Along) > 0.5 && std::fabs(Along) < 25.0 && std::fabs(Side) < 0.25;
		};
		for (size_t I = 0; I < Ps.size(); ++I)
		{
			long Best[2] = { -1, -1 };
			double BestAt[2] = { 1e9, 1e9 };
			for (size_t J = 0; J < Ps.size(); ++J)
			{
				double Along = 0.0, Turn = 0.0;
				if (J == I || !Ahead(Ps[I], Ps[J], Along, Turn)) continue;
				const int Way = Along > 0.0 ? 0 : 1;
				if (std::fabs(Along) < BestAt[Way])
				{
					BestAt[Way] = std::fabs(Along);
					Best[Way] = static_cast<long>(J);
				}
			}
			for (int Way = 0; Way < 2; ++Way)
				if (Best[Way] >= 0) Ps[I].Next.push_back(static_cast<size_t>(Best[Way]));
		}
		auto Near = [&](const Rut& R, double Within) { return std::hypot(R.X - EX, R.Y - EY) <= Within; };
		std::vector<double> Laps, Gaps, Steps, Jitter, OffLine, WidthOff, TintStep;
		int HardEnds = 0, Ends = 0, Doubled = 0, ShortGaps = 0;
		double Covered30 = 0.0, Missing30 = 0.0;
		for (size_t I = 0; I < Ps.size(); ++I)
		{
			const Rut& A = Ps[I];
			const double La = 0.5 * Long[A.Odd] * A.Scale;
			// (its ends: each covered by a neighbour, or bare; a bare end square is a hard end)
			int Covered[2] = { 0, 0 };
			for (const size_t J : A.Next)
			{
				const Rut& B = Ps[J];
				double Along = 0.0, Turn = 0.0;
				Ahead(A, B, Along, Turn);
				const double Lb = 0.5 * Long[B.Odd] * B.Scale, Lap = La + Lb - std::fabs(Along);
				if (Lap > -0.01) Covered[Along > 0.0 ? 0 : 1] = 1;
				if (J < I) continue; // (each joint once)
				const bool bMutual = std::find(B.Next.begin(), B.Next.end(), I) != B.Next.end();
				if (!bMutual) continue;
				if (Lap > -0.01)
				{
					if (Near(A, 25.0) || Near(B, 25.0)) Laps.push_back(Lap);
				}
				else
				{
					if (Near(A, 30.0) || Near(B, 30.0)) Gaps.push_back(-Lap);
					if (-Lap < 1.8) ++ShortGaps;
					if (Near(A, 30.0) && Near(B, 30.0)) Missing30 += -Lap;
				}
				// (the step at the joint: the joint's middle off each piece's line, the difference; B's end the one nearer A's,
				// either piece laid either way round)
				const double Sg = Along > 0.0 ? 1.0 : -1.0;
				const double Ax_ = A.X + Sg * La * std::cos(A.Yaw), Ay_ = A.Y + Sg * La * std::sin(A.Yaw);
				const double B1x = B.X + Lb * std::cos(B.Yaw), B1y = B.Y + Lb * std::sin(B.Yaw), B2x = B.X - Lb * std::cos(B.Yaw), B2y = B.Y - Lb * std::sin(B.Yaw);
				const bool bOne = std::hypot(B1x - Ax_, B1y - Ay_) < std::hypot(B2x - Ax_, B2y - Ay_);
				const double Ex = 0.5 * (Ax_ + (bOne ? B1x : B2x)), Ey = 0.5 * (Ay_ + (bOne ? B1y : B2y));
				const double Sa = -(Ex - A.X) * std::sin(A.Yaw) + (Ey - A.Y) * std::cos(A.Yaw);
				const double Sb = -(Ex - B.X) * std::sin(B.Yaw) + (Ey - B.Y) * std::cos(B.Yaw);
				const double Flip = std::cos(B.Yaw - A.Yaw) < 0.0 ? -1.0 : 1.0;
				if (Lap > -0.01 && (Near(A, 25.0) || Near(B, 25.0))) Steps.push_back(std::fabs(Sa - Flip * Sb));
				if (Lap > -0.01) WidthOff.push_back(std::fabs(B.Scale / A.Scale - 1.0));
				const double Ta = Luma(A.Tint.R, A.Tint.G, A.Tint.B), Tb = Luma(B.Tint.R, B.Tint.G, B.Tint.B);
				TintStep.push_back(std::fabs(Ta - Tb) / std::max(1.0, 0.5 * (Ta + Tb)));
			}
			if (Near(A, 30.0)) Covered30 += 2.0 * La;
			// (a square end: both of a square-ended piece's, the end a fading piece fades from; Way 0 its +x as laid; only
			// where its neighbour would lie in the square too)
			const bool bInside = std::max(std::fabs(A.X - EX), std::fabs(A.Y - EY)) < 56.0;
			for (int Way = 0; Way < 2; ++Way)
				if (!Covered[Way] && bInside)
				{
					++Ends;
					if (A.Odd == 0 || (A.Odd == 1 && Way == 1) || (A.Odd == 2 && Way == 0)) ++HardEnds;
				}
			// (its middle and way against the line its two neighbours lie on, one either side a station off: the arc
			// between them, bending as they turn; its middle the chord's, out by its sagitta, its way the chord's)
			if (A.Next.size() == 2 && Near(A, 25.0))
			{
				double Along[2] = { 0.0, 0.0 }, Turn[2] = { 0.0, 0.0 };
				for (int K = 0; K < 2; ++K) Ahead(A, Ps[A.Next[static_cast<size_t>(K)]], Along[K], Turn[K]);
				const int Fw = Along[0] > 0.0 ? 0 : 1, Bk = 1 - Fw;
				if (Along[Fw] > 0.0 && Along[Bk] < 0.0 && std::fabs(Along[Fw] + Along[Bk]) < 0.3)
				{
					const Rut& P = Ps[A.Next[static_cast<size_t>(Bk)]];
					const Rut& Q = Ps[A.Next[static_cast<size_t>(Fw)]];
					const double Cx = Q.X - P.X, Cy = Q.Y - P.Y, Tn = 0.5 * std::tan(0.25 * (Turn[Fw] - Turn[Bk]));
					const double Mx = 0.5 * (P.X + Q.X) + Cy * Tn, My = 0.5 * (P.Y + Q.Y) - Cx * Tn;
					OffLine.push_back(std::hypot(A.X - Mx, A.Y - My));
					Jitter.push_back(std::fabs(std::remainder(A.Yaw - std::atan2(Cy, Cx), 3.141592653589793)) * 57.29577951308232);
				}
			}
			// (another piece doubling it: one alongside, its way the same, overlapping it but not on its line)
			for (size_t J = I + 1; J < Ps.size(); ++J)
			{
				const Rut& B = Ps[J];
				if ((!Near(A, 25.0) && !Near(B, 25.0)) || std::find(A.Next.begin(), A.Next.end(), J) != A.Next.end() || std::find(B.Next.begin(), B.Next.end(), I) != B.Next.end()) continue;
				const double Turn = std::remainder(B.Yaw - A.Yaw, 3.141592653589793), Dx = B.X - A.X, Dy = B.Y - A.Y;
				const double Along = Dx * std::cos(A.Yaw) + Dy * std::sin(A.Yaw), Side = -Dx * std::sin(A.Yaw) + Dy * std::cos(A.Yaw);
				const double Hb = 0.5 * Wide[B.Odd] * B.Scale, Ha = 0.5 * Wide[A.Odd] * A.Scale;
				if (std::fabs(Turn) < 0.2 && std::fabs(Side) > 0.03 && std::fabs(Side) < Ha + Hb && std::fabs(Along) < La + 0.5 * Long[B.Odd] * B.Scale) ++Doubled;
			}
		}
		const double Under_ = static_cast<double>(std::count_if(Over.begin(), Over.end(), [](double O) { return O < -0.002; })) / std::max<size_t>(1, Over.size());
		const double Inside = static_cast<double>(std::count_if(Over.begin(), Over.end(), [](double O) { return O >= -0.002 && O <= 0.025; })) / std::max<size_t>(1, Over.size());
		const double Worst = Over.empty() ? 0.0 : *std::max_element(Over.begin(), Over.end());
		const double Cover = Covered30 + Missing30 > 0.0 ? Covered30 / (Covered30 + Missing30) : 0.0;
		double EdgeMean = 0.0;
		for (const double E : EdgeOff) EdgeMean += E / static_cast<double>(EdgeOff.size());
		int Odds = 0;
		for (const Rut& R : Ps) Odds += R.Odd == 0;
		std::printf("  ruts round %.0f, %.0f: %zu laid, %zu pieces (%d square-ended, %zu fading), copies apart %d (tints by %d at most); built%s mirrored %s\n", EX, EY, Laid, Ps.size(), Odds,
			Ps.size() - static_cast<size_t>(Odds), Unlike, TintApart, Shape.c_str(), bMirror ? "yes" : "no");
		std::printf("  ruts on their lines (within 25 m): middles off the line by median %.3f, worst %.3f m, ways by worst %.2f degrees (%zu); joints' sideways step median %.3f, worst %.3f m; widths apart %.1f%% at worst; tint steps median %.1f%%, worst %.1f%%; doubled %d\n",
			Pctl(OffLine, 0.5), Pctl(OffLine, 1.0), Pctl(Jitter, 1.0), OffLine.size(), Pctl(Steps, 0.5), Pctl(Steps, 1.0), 100.0 * Pctl(WidthOff, 1.0), 100.0 * Pctl(TintStep, 0.5), 100.0 * Pctl(TintStep, 1.0), Doubled);
		std::printf("  ruts' joints: met (within 25 m) %zu, overlapping least %.3f, most %.3f m; gaps (within 30 m) %zu, shortest %.2f m, under 1.8 m %d in all; covered within 30 m %.1f%% of %.0f m; bare ends %d, square %d\n",
			Laps.size(), Pctl(Laps, 0.0), Pctl(Laps, 1.0), Gaps.size(), Pctl(Gaps, 0.0), ShortGaps, 100.0 * Cover, Covered30 + Missing30, Ends, HardEnds);
		std::printf("  rut pieces over the drawn ground: 5%% %.3f, median %.3f, 95%% %.3f m, worst %.3f m, %.1f%% inside 0 to 2.5 cm, %.2f%% under it (%zu places); edges off the ground's colour by mean %.2f, 95%% %.1f; floor under the ground's light by median %.1f luma (5%% %.1f, 95%% %.1f)\n",
			Pctl(Over, 0.05), Pctl(Over, 0.5), Pctl(Over, 0.95), Worst, 100.0 * Inside, 100.0 * Under_, Over.size(), EdgeMean,
			Pctl(EdgeOff, 0.95), Pctl(FloorUnder, 0.5), Pctl(FloorUnder, 0.05), Pctl(FloorUnder, 0.95));
		Check(!Ps.empty() && Unlike == 0 && bMirror && Pctl(OffLine, 1.0) <= 0.02 && Pctl(Jitter, 1.0) <= 0.5 && Pctl(Steps, 1.0) <= 0.02 && Pctl(WidthOff, 1.0) <= 0.05 && Doubled == 0,
			"a track's ruts lie on their lines, one width a rut, no piece doubling another, built mirrored", Fmt("%.0f pieces, middles off by %.3f m, ways by %.2f degrees, steps %.3f m", static_cast<double>(Ps.size()), Pctl(OffLine, 1.0), Pctl(Jitter, 1.0), Pctl(Steps, 1.0)));
		Check(!Laps.empty() && Pctl(Laps, 0.0) >= -0.01 && Pctl(Laps, 1.0) <= 0.01 && ShortGaps == 0 && HardEnds == 0 && Cover >= 0.85, "a track's ruts run on unbroken, end to end, their gaps a station or more, ending faded",
			Fmt("joints %.3f to %.3f m over, ", Pctl(Laps, 0.0), Pctl(Laps, 1.0)) + Fmt("%.0f gaps under 1.8 m, %.0f square ends bare, ", ShortGaps, HardEnds) + Fmt("%.1f%% covered within 30 m", 100.0 * Cover));
		Check(!Over.empty() && Pctl(Over, 0.05) >= -0.002 && Pctl(Over, 0.95) <= 0.025 && Inside >= 0.95 && Under_ < 0.005 && Worst <= 0.04, "a track's ruts lie on the drawn ground",
			Fmt("%.1f%% inside 0 to 2.5 cm, %.2f%% under it, worst %.3f m over", 100.0 * Inside, 100.0 * Under_, Worst));
	}

	// The bracken keeps to the hedge banks (the art director's cut 5 note): none in the open grass or a field's rough
	// ground more than 5 m from a bank's middle, a dock's or a plantain's low rosette there instead; none of either on the
	// steppe (Prokhorovka's grass as it was). Squares 80 m across every 250 m over the field.
	{
		struct Seg
		{
			double AX, AY, BX, BY;
		};
		std::map<std::pair<int, int>, std::vector<Seg>> ByCell; // (the banks' middle lines, filed by 10 m cell)
		for (const LandField::HedgeLine& H : G.Hedges())
		{
			if (H.Kind < 0 || H.Kind > 3) continue; // (the banked kinds: hedgerow, lane bank, wood edge, garden hedge)
			for (size_t K = 0; K + 1 < H.Points.size(); ++K)
			{
				const Seg Sg{ H.Points[K].first, H.Points[K].second, H.Points[K + 1].first, H.Points[K + 1].second };
				for (int I = static_cast<int>(std::floor((std::min(Sg.AX, Sg.BX) - 6.0) / 10.0)); I <= static_cast<int>(std::floor((std::max(Sg.AX, Sg.BX) + 6.0) / 10.0)); ++I)
					for (int J = static_cast<int>(std::floor((std::min(Sg.AY, Sg.BY) - 6.0) / 10.0)); J <= static_cast<int>(std::floor((std::max(Sg.AY, Sg.BY) + 6.0) / 10.0)); ++J) ByCell[{ I, J }].push_back(Sg);
			}
		}
		auto ToBank = [&ByCell](double X, double Y) {
			double Best = 1e9;
			const auto Found = ByCell.find({ static_cast<int>(std::floor(X / 10.0)), static_cast<int>(std::floor(Y / 10.0)) });
			if (Found == ByCell.end()) return Best;
			for (const Seg& Sg : Found->second)
			{
				const double DX = Sg.BX - Sg.AX, DY = Sg.BY - Sg.AY, L2 = DX * DX + DY * DY;
				const double U = L2 > 1e-9 ? std::clamp(((X - Sg.AX) * DX + (Y - Sg.AY) * DY) / L2, 0.0, 1.0) : 0.0;
				Best = std::min(Best, std::hypot(Sg.AX + U * DX - X, Sg.AY + U * DY - Y));
			}
			return Best;
		};
		long Open = 0, OpenFar = 0, Banked = 0, Rosettes = 0, All = 0;
		std::vector<LandField::Placed> Out;
		for (double X = 40.0; X + 40.0 <= F.Width(); X += 250.0)
			for (double Y = 40.0; Y + 40.0 <= F.Depth(); Y += 250.0)
			{
				Out.clear();
				G.Clutter(X - 40.0, Y - 40.0, X + 40.0, Y + 40.0, Out);
				All += static_cast<long>(Out.size());
				for (const LandField::Placed& P : Out)
				{
					if (P.Kind == LandField::Base::Rosette) ++Rosettes;
					if (P.Kind != LandField::Base::Fern) continue;
					const LandField::Drawn W = G.At(P.X, P.Y).What;
					if (W != LandField::Drawn::Pasture && W != LandField::Drawn::Rough)
					{
						++Banked;
						continue;
					}
					++Open;
					if (ToBank(P.X, P.Y) > 5.05) ++OpenFar;
				}
			}
		std::printf("  bracken and docks (squares of 80 m every 250 m, %ld things): bracken %ld on banks, lanes, walls and in woods, %ld in the open grass (%ld more than 5 m from a bank); %ld dock and plantain rosettes\n",
		            All, Banked, Open, OpenFar, Rosettes);
		if (!bRegion)
		Check(OpenFar == 0 && (bSteppe ? Rosettes == 0 && Open + Banked == 0 : Rosettes > 0), bSteppe ? "no bracken and no docks on the steppe (its grass as it was)" : "the bracken keeps within 5 m of a hedge bank in the open grass, docks and plantains out in the fields",
		      Fmt("%.0f bracken in the open more than 5 m from a bank, ", static_cast<double>(OpenFar)) + Fmt("%.0f rosettes", static_cast<double>(Rosettes)));
	}

	// (the second box, round what the eye looks at, is a long lens's: from the general's view it was a square of corn in the
	// middle of his picture that came along with it, the land tester's LOOKS12-1)
	{
		using LandCarpet::Squares;
		const double Reach = F.Tried("thickgrass") ? LandGrass::LaidTo : Squares::EyeHalf;
		Check(!Squares::LensNear(220.0, 42.0, Reach, false) && !Squares::LensNear(90.0, 40.0, Reach, true) && Squares::LensNear(150.0, 12.0, Reach, false) && Squares::LensNear(Reach, 40.0, Reach, false),
		      "the clutter stands round what the eye looks at for a long lens only", Fmt("a 12 degree lens as far as %.0f m, a wide one as far as %.0f", Reach * 1.05 * std::tan(0.349066) / std::tan(0.10472), Reach * 1.05));
	}
	// The clutter laid once in squares as the eye moves (LandCarpet, as the scene drives it): an eye dollying across the
	// field at a tank's pace and looking 60 m ahead, cut away every 15 s, with shell holes torn near it. Its meshes kept
	// here as the engine would keep them, place by place, and what they hold checked against the old box. The same walk
	// three times, each frame's time and the old box's the quickest of the three (a busy box's swings are not the
	// squares'), checked on the third; the meshes kept packed (GS7: a given-back place filled from the mesh's end, the
	// last removed). Then once more the old way (-TheaterLandClutterShrunk: given-back places kept, shrunk), its places
	// checked as on the third, not timed.
	{
		constexpr int Kinds = static_cast<int>(LandField::Base::Count);
		constexpr int Frames = 60 * 60;
		std::vector<double> FrameMs(Frames, 1e30), OldMsAt(Frames, 1e30);
		std::vector<char> CutAt(Frames, 0);
		for (int Run = 0; Run < 4; ++Run)
		{
			const bool bCompact = Run < 3;
			const char* const Way = bCompact ? "kept packed" : "the old way, given-back places shrunk";
			LandCarpet::Squares C;
			// (the slabs of the trial "thickgrass" run further out, and stand nearer the lens: as LayThings)
			const bool bSlabs = G.BaseOf(LandField::Base::Wheat).bGrass;
			const double Half = bSlabs ? LandGrass::LaidTo : LandCarpet::Squares::EyeHalf;
			C.EyeReach = Half;
			C.bCompact = bCompact;
			C.Reach.assign(Kinds, 1e9);
			C.Close.assign(Kinds, 0);
			for (int B = 0; bSlabs && B < Kinds; ++B) C.Close[static_cast<size_t>(B)] = G.BaseOf(static_cast<LandField::Base>(B)).bGrass ? 0 : 1;
			std::vector<double> Cull(Kinds, 1e9);
			for (int B = static_cast<int>(LandField::Base::Tuft); B < Kinds; ++B)
			{
				const LandField::BaseMesh& Shape = G.BaseOf(static_cast<LandField::Base>(B));
				if (Shape.Far.Empty())
				{
					C.Reach[static_cast<size_t>(B)] = Shape.FarFrom + 12.0; // (as LandBattle::LayThings sets it)
					Cull[static_cast<size_t>(B)] = Shape.FarFrom;            // (and where the engine stops drawing it)
				}
			}
			struct HoleAt
			{
				double X, Y, R;
			};
			std::vector<HoleAt> Holes;
			// (filed by 8 m cell, as the scene's holes are, so asking costs what it does there)
			std::map<std::pair<int, int>, std::vector<size_t>> HoleCells;
			auto InHole = [&Holes, &HoleCells](double X, double Y) {
				const auto Found = HoleCells.find({ static_cast<int>(std::floor(X / 8.0)), static_cast<int>(std::floor(Y / 8.0)) });
				if (Found == HoleCells.end()) return false;
				for (const size_t H : Found->second)
					if (std::hypot(X - Holes[H].X, Y - Holes[H].Y) < Holes[H].R) return true;
				return false;
			};
			// (the corn's bundles cleared within 3.5 m of the lens, where its stalks are drawn one by one: as LayThings)
			const double ClearCorn = bSlabs ? 1.0 : 3.5;
			C.Clear.assign(Kinds, 0.0);
			C.Clear[static_cast<size_t>(LandField::Base::Wheat)] = ClearCorn;
			C.CopyOf = [](const LandField::Placed& P) { return static_cast<int32_t>(P.Kind); };
			C.Stands = [&InHole](const LandField::Placed& P) { return !InHole(P.X, P.Y); };
			// (the corn's shadows within 25 m, GS9: its mesh's shadowed twin is one more mesh, after the kinds' own)
			constexpr double CornShadowTo = 25.0;
			constexpr int CornTwin = Kinds;
			C.ShadowTo.assign(Kinds, 0.0);
			C.ShadowTo[static_cast<size_t>(LandField::Base::Wheat)] = CornShadowTo;
			C.Twin.assign(Kinds + 1, -1);
			C.Twin[static_cast<size_t>(LandField::Base::Wheat)] = CornTwin;
			long CornNearPlain = 0, CornFarShadowed = 0, CornLaid = 0, CornShadowed = 0;
			std::vector<std::vector<std::pair<bool, LandField::Placed>>> Mesh(Kinds + 1); // (laid, thing) a place
			long BadOps = 0, Ops = 0, Puts = 0, Hides = 0, Pops = 0, Moves = 0, HiddenHeld = 0, OutOfStep = 0, Checked = 0;
			double ShrunkSum = 0.0; // (hidden places the meshes hold, summed over the frames: what the old way drew for nothing)
			size_t MostShrunk = 0;
			double WorstMoving = 0.0, SumMoving = 0.0, WorstCut = 0.0, OldSum = 0.0, OldWorst = 0.0;
			int Moving = 0, Cuts = 0, Settled = 0, OldLays = 0, MostMade = 0, Relaid = 0, SinceCut = 0, SlowestFill = 0;
			long Missing = 0, Wanted = 0, Extra = 0, InHoles = 0, InClearing = 0, StalksWanted = 0, HighCorn = 0, HighFrames = 0;
			size_t PeakLaid = 0;
			std::vector<LandCarpet::Op> Out;
			const double W = F.Width(), D = F.Depth();
			double EX = W * 0.3, EY = D * 0.3, Head = 0.6, OldX = 1e9, OldY = 1e9, OldLX = 1e9, OldLY = 1e9;
			unsigned Rng = 12345u;
			auto Rand = [&Rng]() { Rng = Rng * 1664525u + 1013904223u; return (Rng >> 8) / 16777216.0; };
			for (int Frame = 0; Frame < Frames; ++Frame)
			{
				const double Now = Frame / 60.0;
				const bool bCut = Frame == 0 || Frame % (15 * 60) == 0;
				if (bCut && Frame > 0)
				{
					EX = W * (0.2 + 0.6 * Rand());
					EY = D * (0.2 + 0.6 * Rand());
					Head = 6.2832 * Rand();
				}
				// (a tank's pace, 6 m/s, turning slowly; kept inside the field)
				Head += 0.15 / 60.0;
				EX = std::clamp(EX + 6.0 / 60.0 * std::cos(Head), 60.0, W - 60.0);
				EY = std::clamp(EY + 6.0 / 60.0 * std::sin(Head), 60.0, D - 60.0);
				const double LX = EX + 60.0 * std::cos(Head), LY = EY + 60.0 * std::sin(Head);
				// (a shell hole near the eye every 2 s)
				if (Frame % 120 == 60)
				{
					const double R = 2.0 + 3.0 * Rand(), A = 6.2832 * Rand(), Far = 5.0 + 30.0 * Rand();
					Holes.push_back({ EX + Far * std::cos(A), EY + Far * std::sin(A), R });
					for (int CJ = static_cast<int>(std::floor((Holes.back().Y - R) / 8.0)); CJ <= static_cast<int>(std::floor((Holes.back().Y + R) / 8.0)); ++CJ)
						for (int CI = static_cast<int>(std::floor((Holes.back().X - R) / 8.0)); CI <= static_cast<int>(std::floor((Holes.back().X + R) / 8.0)); ++CI)
							HoleCells[{ CI, CJ }].push_back(Holes.size() - 1);
					C.Mark(Holes.back().X, Holes.back().Y, R);
				}
				// (the eye rises out of the corn for 1.5 s in every 6, as the scene lifts it: the clearing let go, and
				// taken again as it comes down)
				const bool bHigh = (Frame / 90) % 4 == 3;
				const double ClearNow = bHigh ? 0.0 : ClearCorn;
				C.Clear[static_cast<size_t>(LandField::Base::Wheat)] = ClearNow;
				HighFrames += bHigh ? 1 : 0;
				std::vector<int32_t> Before(Kinds + 1);
				for (int K = 0; K <= Kinds; ++K) Before[static_cast<size_t>(K)] = C.Count(K);
				Out.clear();
				const auto T0 = std::chrono::steady_clock::now();
				const LandCarpet::Tally Tl = C.Update(G, EX, EY, LX, LY, bCut, 4, Now, Out);
				if (bCompact)
					FrameMs[static_cast<size_t>(Frame)] = std::min(FrameMs[static_cast<size_t>(Frame)], Seconds(T0) * 1000.0);
				CutAt[static_cast<size_t>(Frame)] = bCut ? 1 : 0;
				Relaid += Tl.Relaid;
				// (how many frames a cut's far squares take to follow: until the first frame with none waiting)
				if (bCut) SinceCut = 0;
				if (SinceCut >= 0 && Tl.Waiting == 0)
				{
					SlowestFill = std::max(SlowestFill, SinceCut);
					SinceCut = -1;
				}
				else if (SinceCut >= 0)
					++SinceCut;
				if (bCut)
				{
					++Cuts;
				}
				else
				{
					++Moving;
					MostMade = std::max(MostMade, Tl.Made);
				}
				// The meshes as the engine keeps them: a new place only at the end, in order. Kept packed: no hide; a put
				// into a held place only of the mesh's last thing, the last place removed straight after; a pop only of
				// the last. The old way: no pop; a put only into a free place; a hide only of a laid one.
				int32_t PopDue = -1;
				for (const LandCarpet::Op& O : Out)
				{
					++Ops;
					if (O.Copy == -1 && O.Slot == -1)
					{
						for (auto& M : Mesh) M.clear();
						std::fill(Before.begin(), Before.end(), 0);
						BadOps += PopDue >= 0 ? 1 : 0;
						PopDue = -1;
						continue;
					}
					if (O.Copy < 0 || O.Copy > Kinds)
					{
						++BadOps;
						continue;
					}
					auto& M = Mesh[static_cast<size_t>(O.Copy)];
					if (PopDue >= 0 && (!O.bPop || O.Copy != PopDue))
					{
						++BadOps;
					}
					PopDue = -1;
					if (O.bPop)
					{
						if (!bCompact || M.empty() || O.Slot != static_cast<int32_t>(M.size()) - 1)
						{
							++BadOps;
							continue;
						}
						M.pop_back();
						++Pops;
						continue;
					}
					if (O.Slot >= static_cast<int32_t>(M.size()))
					{
						if (O.bHide || O.Slot != static_cast<int32_t>(M.size()) || (!bCompact && O.Slot < Before[static_cast<size_t>(O.Copy)]))
						{
							++BadOps;
							continue;
						}
						M.push_back({ true, O.Thing });
						++Puts;
						continue;
					}
					auto& Place = M[static_cast<size_t>(O.Slot)];
					if (bCompact)
					{
						const auto& Back = M.back().second;
						if (O.bHide || O.Slot + 1 >= static_cast<int32_t>(M.size()) || Back.X != O.Thing.X || Back.Y != O.Thing.Y || Back.Kind != O.Thing.Kind)
						{
							++BadOps;
							continue;
						}
						Place = { true, O.Thing };
						PopDue = O.Copy;
						++Moves;
						continue;
					}
					if (O.bHide != Place.first)
					{
						++BadOps;
					}
					Place = { !O.bHide, O.Thing };
					(O.bHide ? Hides : Puts) += 1;
				}
				BadOps += PopDue >= 0 ? 1 : 0;
				// (the meshes' counts as the squares give them, every frame; kept packed, nothing hidden held; and every
				// tenth frame each laid thing where the squares say it is)
				for (int K = 0; K <= Kinds; ++K)
				{
					const auto& M = Mesh[static_cast<size_t>(K)];
					OutOfStep += C.Count(K) != static_cast<int32_t>(M.size()) ? 1 : 0;
					if (bCompact)
						for (const auto& P : M) HiddenHeld += P.first ? 0 : 1;
					if (Frame % 10 != 0) continue;
					long Each = 0, Shown = 0;
					C.Each(K, [&](int32_t Slot, const LandField::Placed& P) {
						++Each;
						if (Slot < 0 || Slot >= static_cast<int32_t>(M.size()) || !M[static_cast<size_t>(Slot)].first || M[static_cast<size_t>(Slot)].second.X != P.X
							|| M[static_cast<size_t>(Slot)].second.Y != P.Y)
							++OutOfStep;
					});
					for (const auto& P : M) Shown += P.first ? 1 : 0;
					OutOfStep += Each != Shown ? 1 : 0;
					++Checked;
				}
				size_t Laid = 0;
				for (const auto& M : Mesh)
					for (const auto& P : M) Laid += P.first ? 1 : 0;
				PeakLaid = std::max(PeakLaid, Laid);
				{
					size_t PlacesNow = 0;
					for (const auto& M : Mesh) PlacesNow += M.size();
					ShrunkSum += static_cast<double>(PlacesNow - Laid);
					MostShrunk = std::max(MostShrunk, PlacesNow - Laid);
				}
				// (no bundle of corn laid in the clearing round the lens, any frame)
				for (const int Corn : { static_cast<int>(LandField::Base::Wheat), CornTwin })
					for (const auto& P : Mesh[static_cast<size_t>(Corn)])
						if (P.first && std::hypot(P.second.X - EX, P.second.Y - EY) < ClearNow - 1e-3) ++InClearing;
				// The old way, for its time: the whole box made again every 12 m.
				if (std::hypot(EX - OldX, EY - OldY) > 12.0 || std::hypot(LX - OldLX, LY - OldLY) > 12.0)
				{
					std::vector<LandField::Placed> A;
					const auto T1 = std::chrono::steady_clock::now();
					G.Clutter(EX - 45.0, EY - 45.0, EX + 45.0, EY + 45.0, A);
					G.Clutter(LX - 25.0, LY - 25.0, LX + 25.0, LY + 25.0, A);
					if (bCompact)
						OldMsAt[static_cast<size_t>(Frame)] = std::min(OldMsAt[static_cast<size_t>(Frame)], Seconds(T1) * 1000.0);
					++OldLays;
					OldX = EX;
					OldY = EY;
					OldLX = LX;
					OldLY = LY;
				}
				// Once a second, with nothing left waiting: every thing the old box would draw is laid, and nothing laid
				// stands in a hole past its mark's time.
				if (Frame % 60 == 30 && Tl.Waiting == 0)
				{
					++Settled;
					// (the corn's shadows: every bundle within 25 m less the sway in the shadowed twin, none past 25 m, the
					// sway and a square's diagonal)
					for (const int Corn : { static_cast<int>(LandField::Base::Wheat), CornTwin })
						for (const auto& P : Mesh[static_cast<size_t>(Corn)])
						{
							if (!P.first) continue;
							const double Away = std::hypot(P.second.X - EX, P.second.Y - EY);
							++CornLaid;
							CornShadowed += Corn == CornTwin ? 1 : 0;
							if (Corn != CornTwin && Away < CornShadowTo - LandCarpet::Squares::ReachSway) ++CornNearPlain;
							if (Corn == CornTwin && Away > CornShadowTo + LandCarpet::Squares::ReachSway + LandCarpet::Squares::Side * 1.4143) ++CornFarShadowed;
						}
					std::vector<std::pair<float, float>> Have;
					for (const auto& M : Mesh)
						for (const auto& P : M)
							if (P.first) Have.push_back({ P.second.X, P.second.Y });
					std::sort(Have.begin(), Have.end());
					std::vector<LandField::Placed> Box;
					G.Clutter(EX - Half, EY - Half, EX + Half, EY + Half, Box);
					if (std::hypot(LX - EX, LY - EY) >= 40.0)
					{
						std::vector<LandField::Placed> Round;
						G.Clutter(LX - 25.0, LY - 25.0, LX + 25.0, LY + 25.0, Round);
						for (const LandField::Placed& P : Round)
							if (std::fabs(P.X - EX) > Half || std::fabs(P.Y - EY) > Half || C.Close[static_cast<size_t>(P.Kind)]) Box.push_back(P);
					}
					if (bSlabs) // (what does not melt stays in the old box, or in the look's own)
						Box.erase(std::remove_if(Box.begin(), Box.end(), [&](const LandField::Placed& P) {
							const bool bLookBox = std::hypot(LX - EX, LY - EY) >= 40.0 && std::fabs(P.X - LX) <= 25.0 && std::fabs(P.Y - LY) <= 25.0;
							const double Old = LandCarpet::Squares::EyeHalf;
							return C.Close[static_cast<size_t>(P.Kind)] && !bLookBox && (std::fabs(P.X - EX) > Old || std::fabs(P.Y - EY) > Old); }), Box.end());
					long Drawn = 0;
					for (const LandField::Placed& P : Box)
					{
						if (std::hypot(P.X - EX, P.Y - EY) >= Cull[static_cast<size_t>(P.Kind)] || InHole(P.X, P.Y)) continue;
						if (P.Kind == LandField::Base::Wheat && std::hypot(P.X - EX, P.Y - EY) < ClearNow) continue;
						if (P.Kind == LandField::Base::Stalks) ++StalksWanted;
						if (bHigh && P.Kind == LandField::Base::Wheat && std::hypot(P.X - EX, P.Y - EY) < ClearCorn) ++HighCorn;
						++Drawn;
						if (!std::binary_search(Have.begin(), Have.end(), std::make_pair(P.X, P.Y))) ++Missing;
					}
					Wanted += Drawn;
					Extra += static_cast<long>(Have.size()) - Drawn;
					// (holes older than the marks' wait)
					for (const auto& M : Mesh)
						for (const auto& P : M)
							if (P.first)
								for (size_t H = 0; H + 1 < Holes.size(); ++H) // (the newest may still be within its wait)
									if (std::hypot(P.second.X - Holes[H].X, P.second.Y - Holes[H].Y) < Holes[H].R) ++InHoles;
				}
			}
			size_t Places = 0;
			for (const auto& M : Mesh) Places += M.size();
			if (Run < 2) continue;
			for (int Frame = 0; Frame < Frames && Run == 2; ++Frame)
			{
				const double Ms = FrameMs[static_cast<size_t>(Frame)];
				if (CutAt[static_cast<size_t>(Frame)])
					WorstCut = std::max(WorstCut, Ms);
				else
				{
					WorstMoving = std::max(WorstMoving, Ms);
					SumMoving += Ms;
				}
				if (OldMsAt[static_cast<size_t>(Frame)] < 1e29)
				{
					OldSum += OldMsAt[static_cast<size_t>(Frame)];
					OldWorst = std::max(OldWorst, OldMsAt[static_cast<size_t>(Frame)]);
				}
			}
			if (Run == 2)
				std::printf("  clutter in squares: a cut's far squares all laid within %d frames\n", SlowestFill);
			if (Run == 2)
				std::printf("  clutter in squares: %d moving frames %.3f ms mean, worst %.2f ms (at most %d squares made a frame), %d cuts worst %.2f ms; "
				            "the old box made %d times, %.2f ms mean, worst %.2f ms\n",
					Moving, Moving ? SumMoving / Moving : 0.0, WorstMoving, MostMade, Cuts, WorstCut, OldLays, OldLays ? OldSum / OldLays : 0.0, OldWorst);
			std::printf("  clutter in squares (%s): %d squares laid again (holes, reach); %ld puts, %ld hides, %ld filled from the end, %ld removed; "
			            "%zu places at the end for %zu laid at most; hidden places drawn %.0f a frame on average, %zu at most; %ld of %ld drawn things missing over %d settled frames, %.2f laid for each drawn\n",
				Way, Relaid, Puts, Hides, Moves, Pops, Places, PeakLaid, ShrunkSum / Frames, MostShrunk, Missing, Wanted, Settled, Wanted ? static_cast<double>(Wanted + Extra) / Wanted : 0.0);
			Check(BadOps == 0 && Ops > 0, (std::string("the grass squares' places kept straight, ") + Way + (bCompact ? " (new ones at the end, a put into a held place only of the mesh's last thing, the last removed straight after)" : " (new ones at the end, a put only into a free place, a hide only of a laid one)")).c_str(),
			      Fmt("%.0f wrong of %.0f", static_cast<double>(BadOps), static_cast<double>(Ops)));
			Check(OutOfStep == 0 && Checked > 0, (std::string("the meshes as the squares count them, every thing where they say, ") + Way).c_str(),
			      Fmt("%.0f out of step", static_cast<double>(OutOfStep)) + Fmt(" in %.0f meshes checked whole", static_cast<double>(Checked)));
			Check(Settled >= 40 && Missing == 0 && InHoles == 0, (std::string("the grass squares hold everything the old box drew, and nothing in a hole once its square is laid again, ") + Way).c_str(),
			      Fmt("%.0f missing of %.0f, %.0f in holes", static_cast<double>(Missing), static_cast<double>(Wanted), static_cast<double>(InHoles)) + Fmt(", %.0f settled frames", Settled));
			if (bCompact)
				Check(HiddenHeld == 0 && Pops > 0 && Hides == 0, "the clutter's meshes kept packed (GS7): no place given back is drawn, shrunk or not",
				      Fmt("%.0f hidden places held", static_cast<double>(HiddenHeld)) + Fmt(", %.0f removed from the end", static_cast<double>(Pops)));
			else
				Check(Places <= PeakLaid * 3 / 2 + 2000, "the grass squares' places reused (not grown without end), the old way", Fmt("%.0f places, %.0f laid at most", static_cast<double>(Places), static_cast<double>(PeakLaid)));
			std::printf("  corn's shadows (GS9): %.0f%% of the corn laid casts one (%ld of %ld over the settled frames)\n", CornLaid ? 100.0 * CornShadowed / CornLaid : 0.0, CornShadowed, CornLaid);
			Check(CornNearPlain == 0 && CornFarShadowed == 0 && (CornLaid == 0 || CornShadowed > 0), "the corn casts its shadow within 25 m of the eye (less the 4 m sway) and none far past it",
			      Fmt("%.0f near without, ", static_cast<double>(CornNearPlain)) + Fmt("%.0f far with", static_cast<double>(CornFarShadowed)));
			// (the slabs' clearing is a metre round the lens: a field's corner of corn may leave none to see come back)
			Check(InClearing == 0 && (HighCorn > 0 || StalksWanted < (bSlabs ? 1000 : 1)), "no bundle of corn laid in the clearing round a low lens (its stalks drawn one by one there), each laid again as the lens leaves it or rises",
			      Fmt("%.0f laid in the clearing; ", static_cast<double>(InClearing)) + Fmt("%.0f single-stalk clumps wanted near the lens; ", static_cast<double>(StalksWanted)) +
			      Fmt("%.0f bundles back under a risen lens", static_cast<double>(HighCorn)) + Fmt(" in %.0f frames", static_cast<double>(HighFrames)));
			if (Run == 3) continue; // (the old way's walk not timed)
			Check(Moving > 0 && WorstMoving < 0.5 * OldWorst, "a moving eye's grass costs under half the old box's re-lay in its worst frame",
			      Fmt("worst %.2f ms against %.2f ms", WorstMoving, OldWorst));
			Check(WorstCut <= 1.1 * OldWorst && SlowestFill <= 20, "a cut's grass costs no more than the old box's re-lay, and its far squares follow within a third of a second",
			      Fmt("worst %.2f ms against %.2f ms, ", WorstCut, OldWorst) + Fmt("%.0f frames", SlowestFill));
		}
	}

	// The footprint shade under a tank, a gun, a standing man and a prone one (LandShade, the art director's cut 4 fix
	// 3): laid without a fold or an overlap (it multiplies, so an overlap would be a dark seam), deepest under the
	// belly, at the outline's share there, back to nothing 0.8 to 1.2 m out with no straight edge, and small.
	{
		struct Kind
		{
			const char* Name;
			LandShade::Shape S;
		};
		const Kind Kinds[] = { { "tank", LandShade::Tank(-3.2, -1.85, 3.2, 1.85) }, { "car", LandShade::Car(-1.7, -0.8, 1.7, 0.8) },
			{ "gun", LandShade::Gun(-3.5, -0.9, 1.2, 0.9) },
			{ "worn tank", LandShade::Softer(LandShade::Tank(-3.2, -1.85, 3.2, 1.85)) }, { "worn car", LandShade::Softer(LandShade::Car(-1.7, -0.8, 1.7, 0.8)) },
			{ "worn gun", LandShade::Softer(LandShade::Gun(-3.5, -0.9, 1.2, 0.9)) },
			{ "standing man", LandShade::Standing() }, { "prone man", LandShade::Prone() }, { "body", LandShade::Body() },
			{ "far standing man", LandShade::StandingFar() }, { "far prone man", LandShade::ProneFar() },
			{ "far standing man of an evening", LandShade::StandingFar(8.0) }, { "far prone man of an evening", LandShade::ProneFar(8.0) },
			{ "far man's sun shadow", LandShade::Cast(LandShade::Sunlit(0.36, 0.0)) } };
		for (const Kind& K : Kinds)
		{
			LandShade::Mesh M;
			LandShade::Make(K.S, M);
			const LandShade::Fitted Fi = LandShade::Fit(K.S);
			const size_t N = M.Count();
			double Area = 0.0, Folded = 0.0;
			for (size_t Tri = 0; Tri + 2 < M.Triangles.size(); Tri += 3)
			{
				const float* A = &M.Points[M.Triangles[Tri] * 3];
				const float* B = &M.Points[M.Triangles[Tri + 1] * 3];
				const float* C = &M.Points[M.Triangles[Tri + 2] * 3];
				const double Twice = (static_cast<double>(B[0]) - A[0]) * (static_cast<double>(C[1]) - A[1]) - (static_cast<double>(B[1]) - A[1]) * (static_cast<double>(C[0]) - A[0]);
				Area += 0.5 * Twice;
				if (Twice < -1e-6) Folded += -0.5 * Twice;
			}
			// (the outer ring's own area: with no triangle turned over, the triangles' areas add up to it only if none
			// overlaps)
			const size_t Ring = (N - 1) / 9, OuterAt = 1 + 8 * Ring;
			double Outline = 0.0, NearestOut = 1e9, FarthestOut = 0.0, Deepest = 1.0, AtEdge = 0.0, EdgeCount = 0.0, OuterLight = 1.0;
			bool bInOrder = true;
			for (size_t I = 0; I < Ring; ++I)
			{
				const float* A = &M.Points[(OuterAt + I) * 3];
				const float* B = &M.Points[(OuterAt + (I + 1) % Ring) * 3];
				Outline += 0.5 * (static_cast<double>(A[0]) * B[1] - static_cast<double>(B[0]) * A[1]);
				const double D = LandShade::Outside(Fi, A[0], A[1]);
				NearestOut = std::min(NearestOut, D);
				FarthestOut = std::max(FarthestOut, D);
				OuterLight = std::min(OuterLight, static_cast<double>(M.Light[OuterAt + I]));
				AtEdge += M.Light[1 + 3 * Ring + I];
				EdgeCount += 1.0;
				for (size_t J = 0; J + 1 < 9; ++J)
					if (M.Light[1 + (J + 1) * Ring + I] + 1e-6 < M.Light[1 + J * Ring + I]) bInOrder = false;
			}
			for (size_t I = 0; I < N; ++I) Deepest = std::min(Deepest, static_cast<double>(M.Light[I]));
			AtEdge = EdgeCount > 0.0 ? AtEdge / EdgeCount : 0.0;
			const double Lo = K.S.Feather * (1.0 - K.S.Wander) - 0.02, Hi = K.S.Feather * (1.0 + K.S.Wander) + 0.02;
			std::printf("  footprint shade, %s: %zu points, %zu triangles; deepest %.2f, at the outline %.2f, back to %.2f between %.2f and %.2f m out\n", K.Name, N,
				M.Triangles.size() / 3, Deepest, AtEdge, OuterLight, NearestOut, FarthestOut);
			Check(Folded < 1e-9 && std::fabs(Area - Outline) < 1e-4 * std::max(1.0, Outline), (std::string("the ") + K.Name + "'s footprint shade laid without a fold or an overlap").c_str(),
				Fmt("%.4f m2 turned over, ", Folded) + Fmt("%.4f m2 laid for ", Area) + Fmt("%.4f m2 inside its edge", Outline));
			Check(std::fabs(Deepest - K.S.Belly) < 0.01 && std::fabs(AtEdge - K.S.Edge) < 0.01 && OuterLight > 0.999 && bInOrder,
				(std::string("the ") + K.Name + "'s footprint shade deepest under it, its share at the outline, lighter outward, nothing at its edge").c_str(),
				Fmt("deepest %.2f, ", Deepest) + Fmt("outline %.2f, ", AtEdge) + Fmt("edge %.2f", OuterLight));
			Check(NearestOut >= Lo && FarthestOut <= Hi && FarthestOut - NearestOut >= K.S.Feather * K.S.Wander && N < 1500,
				(std::string("the ") + K.Name + "'s footprint shade fades out over its feather, its edge wavering, in under 1,500 points").c_str(),
				Fmt("%.2f to ", NearestOut) + Fmt("%.2f m out, ", FarthestOut) + Fmt("%.0f points", static_cast<double>(N)));
		}
		// (the row "armourskin": what the general sees of it from above, the rim past her outline, takes under half the light
		// it took; under her belly it is as deep as before)
		{
			const LandShade::Shape Was = LandShade::Tank(-3.2, -1.85, 3.2, 1.85), Now = LandShade::Softer(Was);
			const LandShade::Fitted Fi = LandShade::Fit(Was);
			double Before = 0.0, After = 0.0;
			for (double D = 0.005; D < 1.5; D += 0.01)
			{
				Before += 1.0 - LandShade::LightAt(Was, Fi.Deep, D, Was.Feather);
				After += 1.0 - LandShade::LightAt(Now, Fi.Deep, D, Now.Feather);
			}
			Check(After < 0.5 * Before && After > 0.2 * Before && Now.Belly == Was.Belly, "a worn tank's footprint shade shows under half the rim from above, as deep under her",
				Fmt("%.2f of what it was", After / Before));
		}
		// (the row "longshadows", a far man's shadow in the sun: a July noon's is shorter than he is, a winter afternoon's
		// four times his height and no more; about 0.6 of the open ground's brightness on a fair day, and none under a closed
		// sky; at a mid morning's 35 degrees it covers more of the picture from above than the man does)
		{
			const double Noon = LandShade::CastLength(std::sin(0.45 * 3.14159265)), Morning = LandShade::CastLength(std::sin(35.0 * 3.14159265 / 180.0));
			const double Winter = LandShade::CastLength(std::sin(8.0 * 3.14159265 / 180.0)), Fair = LandShade::Sunlit(0.36, 0.0), Dull = LandShade::Sunlit(0.62, 1.0);
			Check(Noon < 1.7 && Noon >= 0.5 && Morning > 2.0 && Morning < 3.0 && Winter <= 7.0 && Winter > Morning, "a far man's sun shadow is as long as the sun is low, and never past 7 m",
				Fmt("noon %.2f m, ", Noon) + Fmt("morning %.2f, ", Morning) + Fmt("winter %.2f", Winter));
			Check(Fair > 0.55 && Fair < 0.7 && Dull == 1.0, "a far man's sun shadow is about 0.6 as bright as the open ground, and there is none under a closed sky",
				Fmt("fair %.2f, ", Fair) + Fmt("overcast %.2f", Dull));
		}
		// (the general's view with that row, LandShade::FromAbove: a ring round her that cannot blacken her. The Mac drew the
		// big shade it replaces over the hulls too, 24 December. So it is held to three things: laid without a fold, light
		// at both its edges and darkest at her outline; nothing of it further in under her than the corners' radius; and
		// were all of it drawn over her, she keeps most of her light, where the big shade left her a tenth.)
		{
			const auto Linear = [](double Share) { return std::pow(Share, 2.2); };
			const Kind Above[] = { { "tank", LandShade::Tank(-3.2, -1.85, 3.2, 1.85) }, { "lorry", LandShade::Lorry(-2.9, -1.05, 2.9, 1.05) },
				{ "car", LandShade::Car(-1.7, -0.8, 1.7, 0.8) } };
			for (const Kind& K : Above)
			{
				const LandShade::Shape Ringed = LandShade::FromAbove(K.S, false), Big = LandShade::Softer(K.S);
				LandShade::Mesh M;
				LandShade::Make(Ringed, M);
				const LandShade::Fitted Fi = LandShade::Fit(Ringed), FiBig = LandShade::Fit(Big);
				const size_t Ring = M.Count() / 9;
				double Area = 0.0, Folded = 0.0;
				for (size_t Tri = 0; Tri + 2 < M.Triangles.size(); Tri += 3)
				{
					const float* A = &M.Points[M.Triangles[Tri] * 3];
					const float* B = &M.Points[M.Triangles[Tri + 1] * 3];
					const float* C = &M.Points[M.Triangles[Tri + 2] * 3];
					const double Twice = (static_cast<double>(B[0]) - A[0]) * (static_cast<double>(C[1]) - A[1]) - (static_cast<double>(B[1]) - A[1]) * (static_cast<double>(C[0]) - A[0]);
					Area += 0.5 * Twice;
					if (Twice < -1e-6) Folded += -0.5 * Twice;
				}
				const auto Round = [&M, Ring](size_t From) {
					double Sum = 0.0;
					for (size_t I = 0; I < Ring; ++I)
					{
						const float* A = &M.Points[(From + I) * 3];
						const float* B = &M.Points[(From + (I + 1) % Ring) * 3];
						Sum += 0.5 * (static_cast<double>(A[0]) * B[1] - static_cast<double>(B[0]) * A[1]);
					}
					return Sum;
				};
				const double Between = Round(8 * Ring) - Round(0);
				double Furthest = 0.0, EdgesLight = 1.0, AtOutline = 0.0, Darkest = 1.0;
				for (size_t I = 0; I < M.Count(); ++I)
				{
					Furthest = std::max(Furthest, -LandShade::Outside(Fi, M.Points[I * 3], M.Points[I * 3 + 1]));
					Darkest = std::min(Darkest, static_cast<double>(M.Light[I]));
				}
				for (size_t I = 0; I < Ring; ++I)
				{
					EdgesLight = std::min(EdgesLight, static_cast<double>(std::min(M.Light[I], M.Light[8 * Ring + I])));
					AtOutline = std::max(AtOutline, static_cast<double>(M.Light[3 * Ring + I]));
				}
				// (her light were the shade drawn over all of her: the ring at her own size, and the big one at 1.4)
				double Ours = 0.0, Theirs = 0.0, Spots = 0.0;
				for (double X = K.S.LoX + 0.05; X < K.S.HiX; X += 0.1)
					for (double Y = K.S.LoY + 0.05; Y < K.S.HiY; Y += 0.1)
					{
						const double D = LandShade::Outside(Fi, X, Y);
						Ours += D < -Fi.Deep ? 1.0 : Linear(LandShade::LightAt(Ringed, Fi.Deep, D, Ringed.Feather));
						Theirs += Linear(LandShade::LightAt(Big, FiBig.Deep, LandShade::Outside(FiBig, X / 1.4, Y / 1.4), Big.Feather));
						Spots += 1.0;
					}
				Ours /= Spots;
				Theirs /= Spots;
				Check(Ring * 9 == M.Count() && Folded < 1e-9 && std::fabs(Area - Between) < 1e-4 * Between && EdgesLight > 0.999 && std::fabs(AtOutline - Ringed.Edge) < 0.01 && Darkest > Ringed.Edge - 0.01,
					(std::string("from above the ") + K.Name + "'s shade is a ring laid without a fold, darkest at her outline and nothing at both edges").c_str(),
					Fmt("outline %.2f, ", AtOutline) + Fmt("darkest %.2f, ", Darkest) + Fmt("edges %.2f", EdgesLight));
				Check(Furthest <= Fi.R + 0.01 && Furthest <= 0.61 && Ours >= 0.65 && Ours >= 2.5 * Theirs,
					(std::string("from above the ") + K.Name + "'s ring cannot blacken her, even drawn over her").c_str(),
					Fmt("it ends %.2f m in under her; ", Furthest) + Fmt("she keeps %.2f of her light, ", Ours) + Fmt("the big shade left %.2f", Theirs));
			}
			const LandShade::Shape Gun = LandShade::FromAbove(LandShade::Gun(-3.5, -0.9, 1.2, 0.9), true);
			Check(!Gun.bRing && Gun.Belly >= 0.8 && Gun.Edge >= Gun.Belly && Gun.Edge < 1.0, "from above a gun's shade is whole, for the ground shows through her, and faint",
				Fmt("%.2f under her, ", Gun.Belly) + Fmt("%.2f at her outline", Gun.Edge));
		}
		// (a car's whole shade no longer than 1.2 of her, and on full snow no share darker than L 100 on snow at L 158:
		// the art director's Mac pass 1, B4)
		const LandShade::Shape Car = LandShade::Car(-1.7, -0.8, 1.7, 0.8);
		const double CarLong = (3.4 + 2.0 * Car.Feather * (1.0 + Car.Wander)) / 3.4;
		const auto OnSnow = [](double Share, double Strength) {
			const double Lin = std::pow(Share, 2.2), Left = 1.0 - Strength * (1.0 - Lin);
			return 158.0 * std::pow(Left, 1.0 / 2.2);
		};
		const double Full = LandShade::SnowStrength(1.0), Lying = LandShade::SnowStrength(0.87);
		Check(CarLong <= 1.25 && OnSnow(LandShade::Tank(-3, -1.6, 3, 1.6).Belly, Lying) >= 100.0 && OnSnow(Car.Belly, Lying) >= 100.0 && Full < 1.0 && LandShade::SnowStrength(0.0) == 1.0,
		      "a car's footprint shade no longer than about 1.2 of her, and on snow no shade under L 100",
		      Fmt("%.2f of her length, ", CarLong) + Fmt("a tank's belly L %.0f, ", OnSnow(LandShade::Tank(-3, -1.6, 3, 1.6).Belly, Lying)) + Fmt("a car's L %.0f on snow at 158", OnSnow(Car.Belly, Lying)));
	}

	Check(Build < 2.0, "built in under two seconds", Fmt("%.2f s", Build));
	// The gentle rises and dips (on trial, "rollingground"): the same ground laid without them beside it. The same
	// triangles; level at the water, the bridges and among the houses; more rise and fall in open country, but no hills;
	// and what a man or a tank stands on is the ground drawn. (A city and rice country lie level: the same ground.)
	if (F.Tried("rollingground"))
	{
		LandField::Field Plain = F;
		std::string Words;
		for (size_t P = 0; P <= F.Trial.size();)
		{
			const size_t E = std::min(F.Trial.find(',', P), F.Trial.size());
			const std::string Word = F.Trial.substr(P, E - P);
			if (Word != "rollingground") Words += (Words.empty() ? "" : ",") + Word;
			P = E + 1;
		}
		Plain.Trial = Words;
		const LandField::Ground Old(Plain);
		size_t Tris = 0, OldTris = 0;
		for (const LandField::Tile& Tl : G.Tiles()) Tris += Tl.Near.Tris() + Tl.Far.Tris();
		for (const LandField::Tile& Tl : Old.Tiles()) OldTris += Tl.Near.Tris() + Tl.Far.Tris();
		double Wet = 0.0, Spanned = 0.0, Housed = 0.0, Off = 0.0, OffX = 0.0, OffY = 0.0;
		int WetCells = 0, Spans = 0;
		std::vector<double> Range, Was, Slope;
		auto Rise = [&](double X, double Y) { return G.HeightAt(X, Y) - Old.HeightAt(X, Y); };
		for (int J = 0; J < F.Rows; ++J)
			for (int I = 0; I < F.Cols; ++I)
			{
				const std::string& W = F.Grounds[static_cast<size_t>(F.Ground[static_cast<size_t>(J) * F.Cols + I])];
				const double X = (I + 0.5) * F.Cell, Y = (J + 0.5) * F.Cell;
				if (W == "water" || W == "blown" || W == "bridge")
				{
					++(W == "water" ? WetCells : Spans);
					for (double B = -0.48; B < 0.5; B += 0.24)
						for (double A = -0.48; A < 0.5; A += 0.24)
						{
							// (the road that comes to the bridge lies over the edge of the water's cells)
							LandField::Drawn On;
							G.HeightAt(X + A * F.Cell, Y + B * F.Cell, &On);
							double& Worst = On == LandField::Drawn::Lane ? Spanned : Wet;
							Worst = std::max(Worst, std::fabs(Rise(X + A * F.Cell, Y + B * F.Cell)));
						}
				}
				else if (W == "buildings" || W == "suburb" || W == "industry") Housed = std::max(Housed, std::fabs(Rise(X, Y)));
			}
		for (double Y = 60.0; Y < F.Depth() - 60.0; Y += 71.0)
			for (double X = 60.0; X < F.Width() - 60.0; X += 71.0)
			{
				double Lo = 1e9, Hi = -1e9, OldLo = 1e9, OldHi = -1e9;
				int Got = 0;
				for (double B = -50.0; B <= 50.0; B += 10.0)
					for (double A = -50.0; A <= 50.0; A += 10.0)
					{
						LandField::Drawn W;
						const double Z = G.HeightAt(X + A, Y + B, &W);
						if (A * A + B * B > 2500.0 || (W != LandField::Drawn::Pasture && W != LandField::Drawn::Crop)) continue;
						const double Z0 = Old.HeightAt(X + A, Y + B);
						Lo = std::min(Lo, Z);
						Hi = std::max(Hi, Z);
						OldLo = std::min(OldLo, Z0);
						OldHi = std::max(OldHi, Z0);
						++Got;
					}
				if (Got > 50) { Range.push_back(Hi - Lo); Was.push_back(OldHi - OldLo); }
				Slope.push_back(std::hypot(Rise(X + 4.0, Y) - Rise(X - 4.0, Y), Rise(X, Y + 4.0) - Rise(X, Y - 4.0)) / 8.0);
				// (not inside a house: there one stands on its floor, level over whatever the ground under it does)
				LandField::Drawn On;
				const double Stand = G.HeightAt(X, Y, &On);
				if (On == LandField::Drawn::Floor) continue;
				const double Gap = std::fabs(G.DrawnZ(X, Y) - Stand) - std::fabs(Old.DrawnZ(X, Y) - Old.HeightAt(X, Y)); // (how much worse than without)
				if (Gap > Off) { Off = Gap; OffX = X; OffY = Y; }
			}
		std::sort(Range.begin(), Range.end());
		std::sort(Was.begin(), Was.end());
		std::sort(Slope.begin(), Slope.end());
		const double Mid = Range.empty() ? 0.0 : Range[Range.size() / 2], WasMid = Was.empty() ? 0.0 : Was[Was.size() / 2];
		const std::string Lies = G.LookWord();
		// (a city's streets stay level; the country round it, on trial "outskirts", rises and falls as its region does)
		const bool bRound = Lies == "city" && F.Tried("outskirts");
		const bool bLevel = (Lies == "city" && !bRound) || Lies == "rice";
		std::printf("  gentle rises: open ground rises and falls %.2f m within 100 m, %.2f without; they lie %.1f%% steep at the middle, %.1f%% at the steepest of %zu places\n", Mid, WasMid, 100.0 * Slope[Slope.size() / 2], 100.0 * Slope.back(), Slope.size());
		Check(Tris == OldTris, "the rises cost not one triangle", Fmt("%.0f, %.0f without", static_cast<double>(Tris), static_cast<double>(OldTris)));
		// (a lane's floor is graded along its length, so a bridge's own takes a few centimetres from the road that climbs to it.
		// The recordings have no river: the ticket Tools/land_fix/scenes/vinnitsa.json, through Tools/land_live/deltas.ts, has)
		Check(Wet < 0.001 && Spanned < 0.05 && Housed <= 0.45, "water lies as level as ever, bridges and the ground among houses nearly",
		      Fmt("off by %.3f m in ", Wet) + Fmt("%.0f cells of water, ", static_cast<double>(WetCells)) + Fmt("%.3f m on %.0f of a bridge, ", Spanned, static_cast<double>(Spans)) + Fmt("%.2f m by a house", Housed));
		Check(Range.empty() || (bLevel ? Mid == WasMid : Mid > WasMid + (bRound ? -0.001 : 0.2) && Mid < WasMid + 2.2), bLevel ? "a city's and a paddy's ground lies as before" : "little bits of elevation, no hills", Fmt("%.2f m within 100 m, %.2f without", Mid, WasMid));
		Check(Slope.back() < 0.25, "no rise steeper than a tank takes without a thought", Fmt("%.1f%%", 100.0 * Slope.back()));
		Check(Off < 0.12, "what stands on a rise stands on the ground drawn", Fmt("off by %.3f m more than without at the worst, ", Off) + Fmt("at %.0f, %.0f", OffX, OffY));
	}
	// (the field walls of a tile that has many are drawn plainly from BuiltFrom on: the most of them any eye in the field has
	// before it)
	size_t Raised = 0, PlainTiles = 0;
	for (const LandField::Tile& Eye : G.Tiles())
	{
		const double EX = 0.5 * (Eye.X0 + Eye.X1), EY = 0.5 * (Eye.Y0 + Eye.Y1);
		size_t Sum = 0;
		for (const LandField::Tile& Tl : G.Tiles())
		{
			const double DX = std::max({ 0.0, Tl.X0 - EX, EX - Tl.X1 }), DY = std::max({ 0.0, Tl.Y0 - EY, EY - Tl.Y1 });
			Sum += !Tl.BuiltFar.Empty() && std::hypot(DX, DY) > LandField::Tile::BuiltFrom ? Tl.BuiltFar.Tris() : Tl.Built.Tris();
		}
		Raised = std::max(Raised, Sum);
		PlainTiles += Eye.BuiltFar.Empty() ? 0 : 1;
	}
	Check(T.NearTris + Raised < 1500000, "near level (ground, lanes, banks) and buildings under 1.5 million triangles",
	      Fmt("%.0f + %.0f", static_cast<double>(T.NearTris), static_cast<double>(Raised)) + Fmt(" (%.0f with every wall whole; %.0f tiles with plain walls from afar)", static_cast<double>(T.BuiltTris), static_cast<double>(PlainTiles)));
	if (bSteppe)
	{
		// The steppe: the collective farm's great fields, no hedge or gate; the farm's cottages and sheds, a share burnt;
		// the railway on its bank with its telegraph poles.
		Check(T.ParcelMean >= 250.0 && T.ParcelMean <= 900.0, "the steppe's fields 250 to 900 m across", Fmt("mean %.0f m", T.ParcelMean));
		Check(T.HedgeKm < 0.01 && T.Gates == 0, "no hedge, bank or gate on the steppe", Fmt("%.2f km, %.0f gates", T.HedgeKm, T.Gates));
		Check(!F.bTown || (T.Houses >= 15 && T.Damaged >= T.Houses / 5 && !T.bChurch), "the farm has its cottages and sheds, a share of them burnt or hit",
		      Fmt("%.0f buildings, %.0f burnt or hit", T.Houses, T.Damaged));
		Check(F.Steppe.Rail.size() < 2 || (T.RailKm > 2.0 && T.Poles > 40), "the railway laid on its bank, its telegraph poles beside it", Fmt("%.1f km, %.0f poles", T.RailKm, T.Poles));
		// (with "wallwork" LandHouse's cottage and burnt-out cottage stand in the kit's places, in slots of their own)
		std::vector<LandField::Placed> Ruined = G.Instances(LandField::Base::Chimney);
		int Cottages = 0;
		for (int B = static_cast<int>(LandField::Base::Kit0); F.Tried("wallwork") && B <= static_cast<int>(LandField::Base::Kit63); ++B)
		{
			const std::string& Name = G.BaseOf(static_cast<LandField::Base>(B)).Name;
			const std::vector<LandField::Placed>& Stand = G.Instances(static_cast<LandField::Base>(B));
			if (Name.rfind("Khata", 0) == 0) Cottages += static_cast<int>(Stand.size());
			if (Name.rfind("Burnt", 0) == 0) Ruined.insert(Ruined.end(), Stand.begin(), Stand.end());
		}
		int Kit = F.Tried("wallwork") ? (Cottages > 0 ? 1 : 0) + (Ruined.empty() ? 0 : 1) : 0;
		for (const LandField::Base B : { LandField::Base::Khata, LandField::Base::Chimney, LandField::Base::Pole, LandField::Base::Wattle, LandField::Base::Sweep, LandField::Base::Haystack, LandField::Base::Birch })
			if (!G.Instances(B).empty()) ++Kit;
		Check(Kit == 7, "every one of the east kit's models stands somewhere on the steppe", Fmt("%.0f of 7", Kit));
		if (F.Tried("ruinash"))
		{
			// The burnt-out cottages' ground (the trial "ruinash"; from the air the kit's flat black oval read as a hole in the
			// ground): none of the oval left in the kit's levels; round each a patch laid a hand's breadth over the ground as
			// drawn, its outermost points the ground's own colour, most of it neither black nor pale; and a coarser one far.
			const LandField::BaseMesh& Ruin = G.BaseOf(LandField::Base::Chimney);
			int Oval = 0;
			for (const LandField::Mesh* M : { &Ruin.Near, &Ruin.Mid, &Ruin.Far })
				for (const LandField::Rgb8& C : M->Colours) Oval += C.R == 0x34 && C.G == 0x31 && C.B == 0x2D ? 1 : 0;
			const auto Luma = [](const LandField::Rgb8& C) { return 0.2126 * C.R + 0.7152 * C.G + 0.0722 * C.B; };
			int Bare = 0, FarBare = 0, Ruins = 0;
			double WorstEdge = 0.0, MostBlack = 0.0;
			for (const LandField::Placed& P : Ruined)
			{
				++Ruins;
				for (const LandField::Tile& Ti : G.Tiles())
				{
					if (P.X < Ti.X0 || P.X >= Ti.X1 || P.Y < Ti.Y0 || P.Y >= Ti.Y1) continue;
					const LandField::Mesh& M = Ti.Near;
					const auto IsLaid = [&](size_t K) {
						const double X = M.Positions[3 * K], Y = M.Positions[3 * K + 1];
						return std::hypot(X - P.X, Y - P.Y) < 13.0 && std::fabs(M.Positions[3 * K + 2] - G.DrawnZ(X, Y) - 0.03) < 0.004;
					};
					const size_t Side = static_cast<size_t>(std::lround((Ti.X1 - Ti.X0) / Ti.Spacing)) + 1, Lattice = Side * Side;
					std::vector<uint8_t> Laid(M.Points(), 0);
					for (size_t K = Lattice; K < M.Points(); ++K) Laid[K] = IsLaid(K) ? 1 : 0;
					std::map<std::pair<uint32_t, uint32_t>, int> Edges;
					double Area = 0.0, Black = 0.0;
					for (size_t T3 = 0; T3 + 2 < M.Triangles.size(); T3 += 3)
					{
						const uint32_t* V = &M.Triangles[T3];
						if (!Laid[V[0]] || !Laid[V[1]] || !Laid[V[2]]) continue;
						for (int E = 0; E < 3; ++E) ++Edges[std::minmax(V[E], V[(E + 1) % 3])];
						Area += 1.0;
						Black += (Luma(M.Colours[V[0]]) + Luma(M.Colours[V[1]]) + Luma(M.Colours[V[2]])) / 3.0 < 50.0 ? 1.0 : 0.0;
					}
					if (Area < 100.0) ++Bare;
					else MostBlack = std::max(MostBlack, Black / Area);
					double Off = 0.0;
					int Points = 0;
					for (const auto& [E, N] : Edges)
						if (N == 1)
						{
							Off += std::fabs(Luma(M.Colours[E.first]) - Luma(G.ColourAt(M.Positions[3 * E.first], M.Positions[3 * E.first + 1])));
							++Points;
						}
					if (Points > 0) WorstEdge = std::max(WorstEdge, Off / Points);
					int Far = 0;
					for (size_t K = 16 * 16; K < Ti.Far.Points(); ++K) Far += std::hypot(Ti.Far.Positions[3 * K] - P.X, Ti.Far.Positions[3 * K + 1] - P.Y) < 13.0 ? 1 : 0;
					if (Far < 20) ++FarBare;
				}
			}
			Check(Ruins > 0 && Oval == 0 && Bare == 0 && FarBare == 0, "every burnt-out cottage stands on burnt ground of its own, near and far, and none on the kit's black oval",
			      Fmt("%.0f ruins, ", Ruins) + Fmt("%.0f of the oval's points, %.0f without near, ", Oval, Bare) + Fmt("%.0f without far", FarBare));
			Check(WorstEdge < 8.0 && MostBlack < 0.45, "that ground ends in the field's own colour, and most of it is not black", Fmt("off by %.1f of 255 at the worst, %.0f%% black at most", WorstEdge, 100.0 * MostBlack));
		}
	}
	else if (bRegion)
	{
		// A region's ground: its village of its own kit's houses round the rules' town, and every model of its kit read.
		Check(!F.bTown || T.Houses >= 10, "the village has its houses (the region's own)", Fmt("%.0f houses", T.Houses));
		int Named = 0, Read = 0, Standing = 0;
		for (int B = static_cast<int>(LandField::Base::Kit0); B < static_cast<int>(LandField::Base::Kit0) + LandField::KitSlots; ++B)
		{
			const LandField::BaseMesh& Bm = G.BaseOf(static_cast<LandField::Base>(B));
			if (Bm.Near.Empty()) continue;
			++Named;
			if (F.Kit.count(Bm.Name)) ++Read;
			if (!G.Instances(static_cast<LandField::Base>(B)).empty()) ++Standing;
		}
		std::printf("  %s: kit %d models (%d read from their files, the rest plain), %d of them standing somewhere\n", LookLaid.c_str(), Named, Read, Standing);
	}
	else
	{
		Check(T.ParcelMean >= 80.0 && T.ParcelMean <= 200.0, "parcels 80 to 200 m across", Fmt("mean %.0f m", T.ParcelMean));
		Check(T.Gates > T.Parcels / 3, "a gate in most parcels", Fmt("%.0f gates, %.0f parcels", T.Gates, T.Parcels));
		// The floor (the art director's review of 22 November, item 3): the June hay in cocks in half the mown meadows or
		// more, 1.0 to 1.6 m (cut 5); the cattle's paths along the pastures' hedges and out of their gateways, bare; the grass
		// in clumps, not spread even.
		{
			std::vector<double> High;
			const LandField::BaseMesh& Hc = G.BaseOf(LandField::Base::Haycock);
			for (const LandField::Placed& P : G.Instances(LandField::Base::Haycock)) High.push_back(Hc.Height * P.ScaleZ);
			const std::vector<LandField::Placed>& Cocks = G.Instances(LandField::Base::Haycock);
			const LandField::Placed* Mid = nullptr;
			for (const LandField::Placed& P : Cocks)
				if (!Mid || std::hypot(P.X - F.Width() / 2.0, P.Y - F.Depth() / 2.0) < std::hypot(Mid->X - F.Width() / 2.0, Mid->Y - F.Depth() / 2.0)) Mid = &P;
			std::printf("  hay: %d mown meadows, %d with their hay in cocks, %d cocks (%.2f to %.2f m, median %.2f); the cock nearest the middle at %.0f, %.0f\n", T.HayFields,
			            T.HayFieldsCocked, T.Haycocks, Pctl(High, 0.1), Pctl(High, 0.9), Pctl(High, 0.5), Mid ? Mid->X : 0.0, Mid ? Mid->Y : 0.0);
			// (cocks of every size, 1.0 to 1.6 m: the art director's cut 5, item 5, saw them all one size)
			Check(T.HayFields == 0 || (T.HayFieldsCocked * 2 >= T.HayFields && Pctl(High, 0.1) >= 0.95 && Pctl(High, 0.9) <= 1.65 && Pctl(High, 0.9) - Pctl(High, 0.1) >= 0.25),
			      "the June hay in cocks 1.0 to 1.6 m high and of mixed sizes, in half the mown meadows or more",
			      Fmt("%.0f of %.0f meadows, 10%% %.2f m, 90%% %.2f m", T.HayFieldsCocked, T.HayFields, Pctl(High, 0.1), Pctl(High, 0.9)));
			// Every gateway into a pasture with beasts: its paths, and the grass off them.
			int Into = 0, Pathed = 0, Unlike = 0;
			double GateX = 1e9, GateY = 1e9;
			double OnPath = 0.0, OnArea = 0.0, Grass = 0.0, Area = 0.0;
			for (const LandField::HedgeOpening& O : G.Openings())
			{
				if (O.Kind != 0) continue;
				bool bPasture = false;
				for (const double Side : { -1.0, 1.0 })
				{
					const std::string Crop = G.CropOfParcel(G.ParcelAt(O.X - std::sin(O.Yaw) * 4.0 * Side, O.Y + std::cos(O.Yaw) * 4.0 * Side));
					bPasture = bPasture || Crop == "grazed" || Crop == "lush";
				}
				if (!bPasture) continue;
				++Into;
				std::vector<LandField::Placed> Out;
				G.Clutter(O.X - 10.0, O.Y - 10.0, O.X + 10.0, O.Y + 10.0, Out);
				std::vector<std::pair<double, double>> Bits;
				G.TroddenIn(O.X - 10.0, O.Y - 10.0, O.X + 10.0, O.Y + 10.0, Bits);
				int Pieces = 0;
				for (const LandField::Placed& P : Out) Pieces += P.Kind == LandField::Base::Trodden ? 1 : 0;
				if (Pieces != (F.Tried("worndown") ? 0 : static_cast<int>(Bits.size()))) ++Unlike;
				if (Bits.size() >= 8)
				{
					++Pathed;
					if (std::hypot(O.X - F.Width() / 2.0, O.Y - F.Depth() / 2.0) < std::hypot(GateX - F.Width() / 2.0, GateY - F.Depth() / 2.0))
					{
						GateX = O.X;
						GateY = O.Y;
					}
				}
				for (const LandField::Placed& P : Out)
				{
					if (P.Kind == LandField::Base::Trodden || P.Kind == LandField::Base::Stone) continue;
					bool bOn = false;
					for (const auto& [BX, BY] : Bits) bOn = bOn || std::hypot(P.X - BX, P.Y - BY) < 0.15;
					(bOn ? OnPath : Grass) += 1.0;
				}
				OnArea += Bits.size() * 3.14159 * 0.15 * 0.15 * 0.75; // (the pieces' circles overlap a quarter along the path)
				Area += 400.0;
			}
			const double Bare = Area > 0.0 && OnArea > 0.0 && Grass > 0.0 ? (OnPath / OnArea) / (Grass / Area) : 1.0;
			std::printf("  cow paths: %.1f km; %d of %d gateways into a pasture with a path out of them (the nearest the middle at %.0f, %.0f); grass on a path's middle %.2f of the ground round it\n",
			            T.CowPathKm, Pathed, Into, GateX, GateY, Bare);
			// (under snow no beasts are out: their paths are laid, and lie under it)
			if (G.SnowLying() > 0.0)
				Check(T.CowPathKm > 0.5 && Into > 0 && Pathed == 0, "cow paths along the pastures' hedges laid, and under the snow: none trodden through it",
				      Fmt("%.1f km, %.0f of %.0f gateways with a path showing", T.CowPathKm, Pathed, Into));
			else
			// (in another month than July hay meadows are grazed too, without paths of their own: "fieldmonths")
			Check(T.CowPathKm > 0.5 && Into > 0 && Pathed * 100 >= Into * (FieldMonth > 0 ? 65 : 80) && Bare < (FieldMonth > 0 ? 0.25 : 0.2), "cow paths along the pastures' hedges and out of eight in ten of their gateways, trodden bare",
			      Fmt("%.1f km, %.0f of %.0f gateways, grass on them %.2f of round them", T.CowPathKm, Pathed, Into, Bare));
			Check(Unlike == 0, F.Tried("worndown") ? "no piece of earth laid along a cow path (the ground itself is worn)" : "a cow path's pieces of earth lie where it is told to be",
			      Fmt("%.0f gateways unlike", Unlike));
			if (F.Tried("worndown") && G.SnowLying() <= 0.0)
			{
				// The paths worn into the ground (the trial "worndown"; on the Mac the pieces read as a flat brown ribbon): in the
				// near tiles' own mesh, wherever a path is told to be; its outermost points the ground's own colour, so that no
				// edge shows; browner than the grass in its middle; and over the ground as drawn, never dipping under it.
				double EdgeOff = 0.0, EdgeWorst = 0.0, Browner = 0.0, Least = 1e9, Most = -1e9;
				int64_t Edge = 0, Hard = 0, Middle = 0, Asked = 0, Under = 0, Places = 0, Without = 0;
				for (const LandField::Tile& Ti : G.Tiles())
				{
					const LandField::Mesh& M = Ti.Near;
					std::vector<std::pair<double, double>> Told;
					G.TroddenIn(Ti.X0, Ti.Y0, Ti.X1, Ti.Y1, Told);
					if (Told.empty()) continue;
					// (a metre's squares of the tile: whether a path is told within a metre or so, and whether any is laid)
					const int Sq = static_cast<int>(std::ceil(Ti.X1 - Ti.X0)) + 4;
					std::vector<uint8_t> Near(static_cast<size_t>(Sq) * Sq, 0), Worn(static_cast<size_t>(Sq) * Sq, 0);
					const auto SqOf = [&](double X, double Y) {
						const int I = std::clamp(static_cast<int>(X - Ti.X0) + 2, 0, Sq - 1), J = std::clamp(static_cast<int>(Y - Ti.Y0) + 2, 0, Sq - 1);
						return static_cast<size_t>(J) * Sq + I;
					};
					const auto Mark = [&](std::vector<uint8_t>& On, double X, double Y, int Reach) {
						for (int J = -Reach; J <= Reach; ++J)
							for (int I = -Reach; I <= Reach; ++I) On[SqOf(X + I, Y + J)] = 1;
					};
					for (const auto& [X, Y] : Told) Mark(Near, X, Y, 2);
					const size_t Side = static_cast<size_t>(std::lround((Ti.X1 - Ti.X0) / Ti.Spacing)) + 1, Lattice = Side * Side;
					std::vector<uint8_t> Laid(M.Points(), 0);
					for (size_t K = Lattice; K < M.Points(); ++K)
					{
						const double X = M.Positions[3 * K], Y = M.Positions[3 * K + 1], Over = M.Positions[3 * K + 2] - G.DrawnZ(X, Y);
						Laid[K] = Near[SqOf(X, Y)] && Over > 0.018 && Over < 0.034 ? 1 : 0;
					}
					std::map<std::pair<uint32_t, uint32_t>, int> Edges;
					for (size_t T3 = 0; T3 + 2 < M.Triangles.size(); T3 += 3)
					{
						const uint32_t* V = &M.Triangles[T3];
						if (!Laid[V[0]] || !Laid[V[1]] || !Laid[V[2]]) continue;
						double Mx = 0.0, My = 0.0, Mz = 0.0;
						for (int E = 0; E < 3; ++E)
						{
							const uint32_t A = V[E], B = V[(E + 1) % 3];
							++Edges[std::minmax(A, B)];
							const double X = 0.5 * (M.Positions[3 * A] + M.Positions[3 * B]), Y = 0.5 * (M.Positions[3 * A + 1] + M.Positions[3 * B + 1]);
							const double Over = 0.5 * (M.Positions[3 * A + 2] + M.Positions[3 * B + 2]) - G.DrawnZ(X, Y);
							Least = std::min(Least, Over);
							Most = std::max(Most, Over);
							++Asked;
							Under += Over < 0.0 ? 1 : 0;
							Mx += M.Positions[3 * A] / 3.0;
							My += M.Positions[3 * A + 1] / 3.0;
							Mz += M.Positions[3 * A + 2] / 3.0;
						}
						const double Over = Mz - G.DrawnZ(Mx, My);
						Least = std::min(Least, Over);
						++Asked;
						Under += Over < 0.0 ? 1 : 0;
						Mark(Worn, Mx, My, 1);
					}
					// (round a strip's points: outer edges are the long sides and its two ends, but for a row where it crosses into
					// the next tile)
					std::vector<uint8_t> AtEdge(M.Points(), 0);
					for (const auto& [E, N] : Edges)
						if (N == 1) AtEdge[E.first] = AtEdge[E.second] = 1;
					for (size_t K = Lattice; K < M.Points(); ++K)
					{
						if (!Laid[K]) continue;
						const LandField::Rgb8 Own = G.ColourAt(M.Positions[3 * K], M.Positions[3 * K + 1]), Is = M.Colours[K];
						if (AtEdge[K])
						{
							const double Off = (std::abs(Is.R - Own.R) + std::abs(Is.G - Own.G) + std::abs(Is.B - Own.B)) / 3.0;
							++Edge;
							EdgeOff += Off;
							EdgeWorst = std::max(EdgeWorst, Off);
							Hard += Off > 8.0 ? 1 : 0;
						}
						else
						{
							++Middle;
							Browner += (Is.R - Is.G) - (Own.R - Own.G);
						}
					}
					for (const auto& [X, Y] : Told)
					{
						if (X < Ti.X0 + 2.0 || X > Ti.X1 - 2.0 || Y < Ti.Y0 + 2.0 || Y > Ti.Y1 - 2.0) continue;
						++Places;
						Without += Worn[SqOf(X, Y)] ? 0 : 1;
					}
				}
				std::printf("  worn paths: %lld points at their edges (off the ground's own colour by %.2f of 255, %.1f at the worst, %lld by more than 8), %lld inside, redder than the ground by %.1f; %.3f to %.3f m over the ground, %lld of %lld places under it; %lld of %lld told places without\n",
				            static_cast<long long>(Edge), EdgeOff / std::max<int64_t>(Edge, 1), EdgeWorst, static_cast<long long>(Hard), static_cast<long long>(Middle), Browner / std::max<int64_t>(Middle, 1), Least,
				            Most, static_cast<long long>(Under), static_cast<long long>(Asked), static_cast<long long>(Without), static_cast<long long>(Places));
				Check(Edge > 0 && Middle > 0 && Without * 100 <= Places && EdgeOff / Edge < 2.0 && Hard * 100 <= Edge * 2, "the cow paths are worn into the ground's own mesh wherever one is told to be, and end in its own colour",
				      Fmt("%.0f of %.0f places without, ", static_cast<double>(Without), static_cast<double>(Places)) + Fmt("%.2f off at the edge, %.0f hard points", EdgeOff / std::max<int64_t>(Edge, 1), static_cast<double>(Hard)));
				Check(Browner / std::max<int64_t>(Middle, 1) > 8.0 && Under * 1000 <= Asked && Least > (F.Tried("rollingground") ? -0.08 : -0.06), "their middle is bare earth, and lies over the ground as drawn",
				      Fmt("redder by %.1f, ", Browner / std::max<int64_t>(Middle, 1)) + Fmt("%.0f of %.0f places under it, ", static_cast<double>(Under), static_cast<double>(Asked)) + Fmt("%.3f m at the least", Least));
			}
			// Clumps: the tufts a 2 m square in grazed pasture, over random places (the docks among them, a share of the tufts'
			// growth in the same clumps since cut 5); their spread over their mean (1 when spread at random, more in clumps).
			uint64_t Sd = 777;
			auto Next = [&Sd]() {
				Sd = Sd * 6364136223846793005ull + 1442695040888963407ull;
				return static_cast<double>(Sd >> 11) / 9007199254740992.0;
			};
			double Sum = 0.0, Sum2 = 0.0, Cells = 0.0;
			for (int Try = 0, Boxes = 0; Try < 4000 && Boxes < 40; ++Try)
			{
				const double X = 20.0 + Next() * (F.Width() - 40.0), Y = 20.0 + Next() * (F.Depth() - 40.0);
				if (G.CropOfParcel(G.ParcelAt(X, Y)) != "grazed") continue;
				bool bAll = true;
				for (const double DX : { -8.0, 8.0 })
					for (const double DY : { -8.0, 8.0 })
					{
						LandField::Drawn What = LandField::Drawn::Floor;
						G.HeightAt(X + DX, Y + DY, &What);
						bAll = bAll && What == LandField::Drawn::Pasture && G.ParcelAt(X + DX, Y + DY) == G.ParcelAt(X, Y);
					}
				if (!bAll) continue;
				++Boxes;
				std::vector<LandField::Placed> Out;
				G.Clutter(X - 8.0, Y - 8.0, X + 8.0, Y + 8.0, Out);
				int N[64] = {};
				for (const LandField::Placed& P : Out)
					if (P.Kind == LandField::Base::Tuft || P.Kind == LandField::Base::Rosette) ++N[std::clamp(static_cast<int>((P.X - (X - 8.0)) / 2.0), 0, 7) * 8 + std::clamp(static_cast<int>((P.Y - (Y - 8.0)) / 2.0), 0, 7)];
				for (const int K : N)
				{
					Sum += K;
					Sum2 += static_cast<double>(K) * K;
					Cells += 1.0;
				}
			}
			const double Mean = Cells > 0.0 ? Sum / Cells : 0.0, Spread = Cells > 0.0 && Mean > 0.0 ? (Sum2 / Cells - Mean * Mean) / Mean : 0.0;
			std::printf("  grazed pasture's tufts and docks: %.2f a 2 m square, spread over mean %.2f (%.0f squares)\n", Mean, Spread, Cells);
			// (spread at random they read 1.19 here: b754375e, before the clumps)
			// (under snow only what stands out of the drifts shows, so the clumps read looser: still clear of random's 1.19)
			// (and the trial "thickgrass" closes the meadow over a third more of its floor)
			const double ClumpBar = G.SnowLying() > 0.0 ? 1.3 : F.ThickGrass() ? 1.38 : 1.45;
			Check(Cells < 64.0 || Spread >= ClumpBar, "the pasture's tufts in clumps, not spread even", Fmt("spread over mean %.2f (at least %.2f)", Spread, ClumpBar));
		}
		Check(!F.bTown || (T.bChurch && T.Houses >= 10), "the village has its church and houses", Fmt("%.0f houses", T.Houses));
	}

	// What is drawn against what At() says: the highest triangle of the tile's near level over random places.
	{
		uint64_t S = 12345;
		auto Next = [&S]() {
			S = S * 6364136223846793005ull + 1442695040888963407ull;
			return static_cast<double>(S >> 11) / 9007199254740992.0;
		};
		// (a lane's or a bank's strip near a tile's edge may be filed with the tile next door: every tile near is asked)
		auto DrawnTop = [&G](double X, double Y) {
			double Z = std::nan("");
			for (const LandField::Tile& C : G.Tiles())
				if (X >= C.X0 - 4.0 && X < C.X1 + 4.0 && Y >= C.Y0 - 4.0 && Y < C.Y1 + 4.0)
				{
					const double Q = MeshTop(C.Near, X, Y);
					if (!std::isnan(Q) && (std::isnan(Z) || Q > Z)) Z = Q;
				}
			return Z;
		};
		std::vector<double> Diff;
		std::map<int, std::pair<int, double>> ByDrawn;
		int Missed = 0;
		for (int K = 0; K < 600; ++K)
		{
			const double X = Next() * F.Width(), Y = Next() * F.Depth();
			const LandField::Surface Su = G.At(X, Y);
			if (Su.What == LandField::Drawn::Floor) continue; // inside a house: its floor is in Built
			const double Z = DrawnTop(X, Y);
			if (std::isnan(Z))
			{
				++Missed;
				continue;
			}
			const double D = std::fabs(Z - Su.Z);
			Diff.push_back(D);
			auto& E = ByDrawn[static_cast<int>(Su.What)];
			++E.first;
			E.second = std::max(E.second, D);
		}
		// And along the banks and lanes, where it matters most (a man stands on the bank, a tank in the lane).
		// (a hedge's line runs on through its own gaps, the gateways, the breaches and the ways the recording's vehicles
		// opened, where no bank is drawn by design: those points are left out of the count, so a recording with more gaps
		// is held to the same share of bank, not failed for its gaps; TESTS-8, the playtest of 15 December)
		std::vector<std::array<double, 3>> Gaps;
		for (const LandField::HedgeOpening& O : G.Openings()) Gaps.push_back({ O.X, O.Y, 0.5 * O.Width + 1.0 });
		for (const LandField::HedgeCrossing& C : G.Crossings()) Gaps.push_back({ C.X, C.Y, 0.5 * C.Width + 1.0 });
		int Banks = 0, OnBank = 0, InGaps = 0;
		std::vector<double> BankDiff;
		for (const LandField::HedgeLine& H : G.Hedges())
		{
			if (H.Kind > 2) continue;
			for (size_t K = 0; K < H.Points.size(); K += 3)
			{
				const double X = H.Points[K].first, Y = H.Points[K].second;
				if (X < 0.0 || Y < 0.0 || X > F.Width() || Y > F.Depth()) continue;
				if (std::any_of(Gaps.begin(), Gaps.end(), [X, Y](const std::array<double, 3>& Gp) { return std::hypot(X - Gp[0], Y - Gp[1]) < Gp[2]; }))
				{
					++InGaps;
					continue;
				}
				++Banks;
				const LandField::Surface Su = G.At(X, Y);
				if (Su.What == LandField::Drawn::Bank) ++OnBank;
				if (Banks % 5 != 0) continue;
				const double Z = DrawnTop(X, Y);
				if (!std::isnan(Z)) BankDiff.push_back(std::fabs(Z - Su.Z));
			}
		}
		int LanePts = 0, OnLane = 0;
		double Sunk = 0.0;
		int SunkN = 0;
		for (const auto& L : G.Lanes())
			for (size_t K = 2; K + 2 < L.size(); K += 5)
			{
				const double X = L[K].first, Y = L[K].second;
				if (X < 0.0 || Y < 0.0 || X > F.Width() || Y > F.Depth()) continue;
				++LanePts;
				const LandField::Surface Su = G.At(X, Y);
				if (Su.What == LandField::Drawn::Lane) ++OnLane;
				if (F.bTown && std::hypot(X - F.TownX, Y - F.TownY) < F.TownR * 1.3) continue;
				const double DX = L[K + 1].first - L[K - 1].first, DY = L[K + 1].second - L[K - 1].second, DL = std::hypot(DX, DY);
				if (DL < 1e-6) continue;
				double Field = -1e9;
				for (int Side = -1; Side <= 1; Side += 2)
				{
					const LandField::Surface O = G.At(X - DY / DL * Side * 9.0, Y + DX / DL * Side * 9.0);
					if (O.What == LandField::Drawn::Crop || O.What == LandField::Drawn::Pasture) Field = std::max(Field, O.Z);
				}
				if (Field > -1e8)
				{
					Sunk += Field - Su.Z;
					++SunkN;
				}
			}
		std::sort(Diff.begin(), Diff.end());
		std::sort(BankDiff.begin(), BankDiff.end());
		auto Pct = [](const std::vector<double>& V, double Q) { return V.empty() ? 0.0 : V[std::min(V.size() - 1, static_cast<size_t>(Q * V.size()))]; };
		Check(!Diff.empty() && Pct(Diff, 0.5) < 0.03 && Pct(Diff, 0.95) < 0.12 && Missed == 0, "At() stands on the drawn ground (600 random places)",
		      Fmt("median %.3f m, 95%% %.3f m, worst %.3f m", Pct(Diff, 0.5), Pct(Diff, 0.95), Diff.empty() ? 0.0 : Diff.back()) + Fmt(", %.0f with no ground", Missed));
		std::string Kinds;
		for (const auto& [K, E] : ByDrawn) Kinds += std::string(" ") + DrawnNames[K] + " " + std::to_string(E.first) + Fmt(" (worst %.2f)", E.second);
		std::printf("        by what is drawn:%s\n", Kinds.c_str());
		if (!bSteppe && !bRegion)
		{
			Check(!BankDiff.empty() && Pct(BankDiff, 0.5) < 0.03 && Pct(BankDiff, 0.95) < 0.12, "At() stands on the drawn banks",
			      Fmt("%.0f places, median %.3f m, 95%% %.3f m, worst %.3f m", static_cast<double>(BankDiff.size()), Pct(BankDiff, 0.5), Pct(BankDiff, 0.95), BankDiff.empty() ? 0.0 : BankDiff.back()));
			Check(Banks > 0 && OnBank > Banks * 0.9, "a hedge's line is drawn as its bank (its gaps left out)", Fmt("%.0f of %.0f (%.0f points in its gaps left out)", OnBank, Banks, InGaps));
		}
		Check(LanePts > 0 && OnLane > LanePts * 0.97, "a lane's middle is drawn as lane", Fmt("%.0f of %.0f", OnLane, LanePts));
		if (bRegion)
			Check(SunkN > 0 && Sunk / SunkN > -0.2 && Sunk / SunkN < 0.8, "a region's roads worn a little into the ground, not sunk as the bocage's", Fmt("mean %.2f m", SunkN ? Sunk / SunkN : 0.0));
		else if (bSteppe)
			Check(SunkN > 0 && Sunk / SunkN > 0.05 && Sunk / SunkN < 0.6, "the steppe's dirt roads worn a little into the black earth", Fmt("mean %.2f m", SunkN ? Sunk / SunkN : 0.0));
		else Check(SunkN > 0 && Sunk / SunkN > 0.5 && Sunk / SunkN < 2.2, "lanes sunk below the fields beside them (outside the village)", Fmt("mean %.2f m", SunkN ? Sunk / SunkN : 0.0));
		if (bSteppe && F.Steppe.Rail.size() >= 2)
		{
			// The railway's bank: At() on its top, and the bank as drawn (its swept strip) under a man standing there.
			std::vector<double> Top;
			int OnTop = 0, Asked = 0;
			for (const auto& [RX, RY] : F.Steppe.Rail)
			{
				if (RY < 50.0 || RY > F.Depth() - 50.0 || RX < 0.0 || RX > F.Width()) continue;
				for (const double Off : { -3.0, 3.0 })
				{
					++Asked;
					const LandField::Surface Su = G.At(RX + Off, RY);
					const LandField::Surface Beside = G.At(RX + Off * 6.0, RY);
					if (Su.Z > Beside.Z + 0.7 * F.Steppe.RailBank) ++OnTop;
					const double Z = DrawnTop(RX + Off, RY);
					if (!std::isnan(Z)) Top.push_back(std::fabs(Z - Su.Z));
				}
			}
			std::sort(Top.begin(), Top.end());
			Check(Asked > 0 && OnTop >= Asked * 0.9 && !Top.empty() && Pct(Top, 0.5) < 0.05, "the railway's bank stands up from the steppe, and At() stands on it as drawn",
			      Fmt("%.0f of %.0f places on its top, median %.3f m off the drawn bank", OnTop, Asked, Pct(Top, 0.5)));
		}
	}
	// A house with a plinth of its own (LandHouse's, the trial "houses") stands on the ground drawn all round, however the
	// field rises and dips under it: looked at in cells of a quarter of a metre, nothing low outside its walls hangs over
	// the grass with no part of the model going down into it close by (a stone past the edge of its heap), and there is no
	// way in under its walls (a doorway the plinth leaves out).
	{
		constexpr double Cell = 0.25;
		constexpr int N = 128, Ring = N / 2; // (16 m either way from its middle)
		int Built = 0, Hung = 0, Holed = 0;
		double Worst = 0.0;
		std::string Where;
		for (int B = static_cast<int>(LandField::Base::Kit0); B <= static_cast<int>(LandField::Base::Kit63); ++B)
		{
			const LandField::BaseMesh& Bm = G.BaseOf(static_cast<LandField::Base>(B));
			const std::vector<float>& Pos = Bm.Near.Positions;
			if (Bm.Class != LandField::BaseMesh::Draw::House || !HasPlinth(Bm)) continue;
			for (const LandField::Placed& P : G.Instances(static_cast<LandField::Base>(B)))
			{
				if (P.X < 0.0f || P.Y < 0.0f || P.X > F.Width() || P.Y > F.Depth()) continue;
				++Built;
				const double C = std::cos(P.Yaw), S = std::sin(P.Yaw);
				std::vector<double> Low(N * N, 1e9), Turf(N * N);
				std::vector<uint8_t> Floor(N * N, 0), Shut(N * N, 0), Out(N * N, 0);
				for (int K = 0; K < N * N; ++K)
				{
					const double LX = (K % N - Ring + 0.5) * Cell, LY = (K / N - Ring + 0.5) * Cell, X = P.X + LX * C - LY * S, Y = P.Y + LX * S + LY * C;
					LandField::Drawn What = LandField::Drawn::Beyond;
					const double Z = G.HeightAt(X, Y, &What);
					Floor[static_cast<size_t>(K)] = What == LandField::Drawn::Floor && std::fabs(Z - P.Z) < 0.02 ;
					Turf[static_cast<size_t>(K)] = G.DrawnZ(X, Y) - P.Z;
				}
				// (its own floor only, not a neighbour's as high: what hangs together with its middle)
				{
					std::vector<uint8_t> Own(N * N, 0);
					std::vector<int> Next{ Ring * N + Ring };
					while (!Next.empty())
					{
						const int K = Next.back();
						Next.pop_back();
						if (K < 0 || K >= N * N || Own[static_cast<size_t>(K)] || !Floor[static_cast<size_t>(K)]) continue;
						Own[static_cast<size_t>(K)] = 1;
						for (const int To : { K - 1, K + 1, K - N, K + N }) Next.push_back(To);
					}
					Floor = Own;
				}
				for (size_t At = 0; At + 2 < Bm.Near.Triangles.size(); At += 3)
				{
					double V[3][3];
					for (size_t K = 0; K < 3; ++K)
						for (size_t A = 0; A < 3; ++A) V[K][A] = Pos[Bm.Near.Triangles[At + K] * 3 + A] * (A == 2 ? P.ScaleZ : P.Scale);
					if (std::min({ V[0][2], V[1][2], V[2][2] }) > 0.3) continue;
					double Side = 0.0;
					for (size_t K = 0; K < 3; ++K) Side = std::max(Side, std::hypot(V[K][0] - V[(K + 1) % 3][0], V[K][1] - V[(K + 1) % 3][1], V[K][2] - V[(K + 1) % 3][2]));
					const int D = std::max(1, static_cast<int>(std::ceil(Side / (0.6 * Cell))));
					for (int I = 0; I <= D; ++I)
						for (int J = 0; J <= D - I; ++J)
						{
							const double U = static_cast<double>(I) / D, W = static_cast<double>(J) / D, O = 1.0 - U - W;
							const int CX = static_cast<int>(std::floor((V[0][0] * O + V[1][0] * U + V[2][0] * W) / Cell)) + Ring, CY = static_cast<int>(std::floor((V[0][1] * O + V[1][1] * U + V[2][1] * W) / Cell)) + Ring;
							if (CX < 0 || CY < 0 || CX >= N || CY >= N) continue;
							double& L = Low[static_cast<size_t>(CY * N + CX)];
							L = std::min(L, V[0][2] * O + V[1][2] * U + V[2][2] * W);
						}
				}
				for (size_t K = 0; K < Low.size(); ++K) Shut[K] = Low[K] <= Turf[K] + 0.05;
				auto Near = [&](int K, int Reach, auto&& Is) {
					for (int J = std::max(0, K / N - Reach); J <= std::min(N - 1, K / N + Reach); ++J)
						for (int I = std::max(0, K % N - Reach); I <= std::min(N - 1, K % N + Reach); ++I)
							if (Is(static_cast<size_t>(J * N + I))) return true;
					return false;
				};
				// (from the grass outside, where no part of the model goes down to it, as far as it goes)
				std::vector<int> Next{ 0 };
				Out[0] = 1;
				bool bIn = false;
				while (!Next.empty())
				{
					const int K = Next.back();
					Next.pop_back();
					bIn |= Floor[static_cast<size_t>(K)] && !Near(K, 3, [&](size_t I) { return !Floor[I]; });
					for (const int To : { K % N > 0 ? K - 1 : -1, K % N < N - 1 ? K + 1 : -1, K - N, K + N < N * N ? K + N : -1 })
						if (To >= 0 && !Out[static_cast<size_t>(To)] && !Shut[static_cast<size_t>(To)])
						{
							Out[static_cast<size_t>(To)] = 1;
							Next.push_back(To);
						}
				}
				double Most = 0.0, AtX = 0.0, AtY = 0.0;
				for (int K = 0; K < N * N; ++K)
				{
					const size_t Q = static_cast<size_t>(K);
					if (!Out[Q] || Floor[Q] || Low[Q] > 0.3 || Low[Q] <= Turf[Q] + 0.1) continue;
					if (Low[Q] - Turf[Q] <= Most || Near(K, 1, [&](size_t I) { return Shut[I] || Floor[I]; })) continue;
					Most = Low[Q] - Turf[Q];
					AtX = (K % N - Ring + 0.5) * Cell;
					AtY = (K / N - Ring + 0.5) * Cell;
				}
				if (Most > 0.0) ++Hung;
				if (bIn) ++Holed;
				if (std::getenv("LAND_FIELD_HOUSES") && (bIn || Most > 0.0)) std::printf("    %s at %.0f, %.0f: %.2f m over the grass outside its walls (%.1f, %.1f from its middle)%s\n", Bm.Name.c_str(), P.X, P.Y, Most, AtX, AtY, bIn ? ", a way in under them" : "");
				if (Most > Worst)
				{
					Worst = Most;
					Where = Fmt(" (most %.2f m, ", Most) + Bm.Name + Fmt(" at %.0f, ", P.X) + Fmt("%.0f)", P.Y);
				}
			}
		}
		if (Built > 0) Check(Hung == 0 && Holed == 0, "a house with a plinth of its own stands on the ground drawn all round, no stone of it in the air and no way in under its walls", Fmt("%.0f houses; ", static_cast<double>(Built)) + Fmt("%.0f with a part in the air, ", static_cast<double>(Hung)) + Fmt("%.0f with a way in", static_cast<double>(Holed)) + Where);
	}
	// A region's kit houses stand on the ground drawn all round: under each model's foot the ground drawn within 10 cm, or
	// its footing (Ground::Footings) reaching down to it, in the field (Brian, 24 November: the Algiers battle's houses
	// stood off the ground, men walking under them).
	{
		int Houses = 0, Floating = 0;
		double Worst = 0.0, Tallest = 0.0, WorstX = 0.0, WorstY = 0.0;
		const std::vector<LandField::Footing>& Fo = G.Footings();
		double TallX = 0.0, TallY = 0.0;
		for (const LandField::Footing& Ft : Fo)
			if (Ft.X >= 0.0 && Ft.Y >= 0.0 && Ft.X <= F.Width() && Ft.Y <= F.Depth() && Ft.Top - Ft.Foot > Tallest)
			{
				Tallest = Ft.Top - Ft.Foot;
				TallX = Ft.X;
				TallY = Ft.Y;
			}
		for (int B = static_cast<int>(LandField::Base::Kit0); B <= static_cast<int>(LandField::Base::Kit15); ++B)
		{
			const LandField::BaseMesh& Bm = G.BaseOf(static_cast<LandField::Base>(B));
			if (Bm.Class != LandField::BaseMesh::Draw::House || Bm.Near.Empty() || HasPlinth(Bm)) continue; // (its own plinth: above)
			const std::vector<float>& Pos = Bm.Near.Positions;
			for (const LandField::Placed& P : G.Instances(static_cast<LandField::Base>(B)))
			{
				if (P.X < 0.0f || P.Y < 0.0f || P.X > F.Width() || P.Y > F.Depth()) continue;
				++Houses;
				const double C = std::cos(P.Yaw), S = std::sin(P.Yaw);
				double Most = 0.0;
				for (size_t K = 0; K + 2 < Pos.size(); K += 3)
				{
					if (Pos[K + 2] > 0.3f) continue;
					const double LX = Pos[K] * P.Scale, LY = Pos[K + 1] * P.Scale;
					const double X = P.X + LX * C - LY * S, Y = P.Y + LX * S + LY * C;
					const double Gz = G.DrawnZ(X, Y), Over = P.Z + Pos[K + 2] * P.ScaleZ - Gz;
					if (Over <= 0.1) continue;
					bool bOn = false;
					for (const LandField::Footing& Ft : Fo)
					{
						const double Dx = X - Ft.X, Dy = Y - Ft.Y, Fc = std::cos(Ft.Yaw), Fs = std::sin(Ft.Yaw);
						const double U = Dx * Fc + Dy * Fs, V = -Dx * Fs + Dy * Fc;
						if (std::fabs(U) <= Ft.HalfL + 0.2 && std::fabs(V) <= Ft.HalfD + 0.2 && Ft.Foot <= Gz + 0.05 && Ft.Top >= P.Z - 0.02)
						{
							bOn = true;
							break;
						}
					}
					if (!bOn) Most = std::max(Most, Over);
				}
				if (Most > 0.0) ++Floating;
				if (Most > Worst) { Worst = Most; WorstX = P.X; WorstY = P.Y; }
			}
		}
		char Said[240];
		std::snprintf(Said, sizeof(Said), "%d of %d off the ground (most %.2f m, at %.0f, %.0f); %zu footings, the field's tallest %.2f m at %.0f, %.0f", Floating, Houses, Worst, WorstX, WorstY, Fo.size(), Tallest, TallX, TallY);
		if (Houses > 0) Check(Floating == 0, "a region's kit house stands on the ground drawn all round, or on its footing", Said);
	}
	// And a city's on its plot: the walls drawn (what stands upright between 0.8 and 2.2 m, no rubble) lie where the field knows the
	// house to be (Drawn::Floor), so nobody lies or walks inside them. In every city about half of the houses stood up to
	// 2.3 m beside their plots until 26 December, centred on their walls and their spilt rubble together.
	{
		int Houses = 0, Beside = 0;
		double Worst = 0.0;
		std::string Whose;
		for (int B = static_cast<int>(LandField::Base::Kit0); B <= static_cast<int>(LandField::Base::Kit15); ++B)
		{
			const LandField::BaseMesh& Bm = G.BaseOf(static_cast<LandField::Base>(B));
			// (a city's own; a farmstead's veranda and courtyard wall may stand past the plot kept for its house)
			if (Bm.Class != LandField::BaseMesh::Draw::House || Bm.Near.Empty() || Bm.Name.rfind("City", 0) != 0) continue;
			const LandField::Mesh& M = Bm.Near;
			std::vector<std::pair<float, float>> Walls;
			for (size_t I = 0; I < M.Points(); ++I)
			{
				const int Of = M.Marks.empty() ? 255 : M.Marks[I];
				if (M.Positions[I * 3 + 2] < 0.8f || M.Positions[I * 3 + 2] > 2.2f || std::fabs(M.Normals[I * 3 + 2]) > 0.2f) continue;
				if ((Of >= LandField::OfRubble && Of < LandField::OfRubble + 8) || (Of >= LandField::OfLoose && Of < LandField::OfLoose + 8)) continue;
				Walls.emplace_back(M.Positions[I * 3], M.Positions[I * 3 + 1]);
			}
			if (Walls.size() < 8) continue;
			for (const LandField::Placed& P : G.Instances(static_cast<LandField::Base>(B)))
			{
				if (P.X < 0.0f || P.Y < 0.0f || P.X > F.Width() || P.Y > F.Depth()) continue;
				const double C = std::cos(P.Yaw), S = std::sin(P.Yaw);
				++Houses;
				// (how much of its walls reaches more than a stride out of the plot: a hanging shutter and a fallen beam may)
				int Asked = 0, Out = 0;
				const size_t Step = std::max<size_t>(1, Walls.size() / 80);
				for (size_t I = 0; I < Walls.size(); I += Step)
				{
					const double LX = Walls[I].first * P.Scale, LY = Walls[I].second * P.Scale, K = 1.0 - 1.0 / std::max(1.01, std::hypot(LX, LY));
					LandField::Drawn What = LandField::Drawn::Pasture;
					G.HeightAt(P.X + (LX * C - LY * S) * K, P.Y + (LX * S + LY * C) * K, &What);
					++Asked;
					Out += What != LandField::Drawn::Floor;
				}
				const double Most = 100.0 * Out / Asked;
				if (Most > 20.0) ++Beside;
				if (Most > Worst)
				{
					Worst = Most;
					Whose = Bm.Name;
				}
			}
		}
		if (Houses > 0) Check(Beside == 0, "a city's house stands on the plot the field kept for it, its walls where the men find them", Fmt("%.0f of ", Beside) + Fmt("%.0f beside it", Houses) + Fmt(" (most %.0f%% of its walls out of the plot, ", Worst) + Whose + ")");
	}
	// Nothing standing in a house, and each thing standing on the ground drawn; no tree trunk on a vehicle's way.
	{
		int Bad = 0, Off = 0, All = 0, InLane = 0, ShrubsInLane = 0;
		double LaneX = 0.0, LaneY = 0.0; // (the last tree in one)
		for (int B = 0; B < static_cast<int>(LandField::Base::Tuft); ++B)
			for (const LandField::Placed& P : G.Instances(static_cast<LandField::Base>(B)))
			{
				if (B == static_cast<int>(LandField::Base::Khata)) continue; // (a cottage stands on its own floor)
				const LandField::Surface Su = G.At(P.X, P.Y);
				// (and a region's kit house on its own)
				if (B >= static_cast<int>(LandField::Base::Kit0) && B < static_cast<int>(LandField::Base::Kit0) + LandField::KitSlots && Su.What == LandField::Drawn::Floor) continue;
				++All;
				if (Su.What == LandField::Drawn::Floor) ++Bad;
				if (std::fabs(Su.Z - P.Z) > 0.02) ++Off;
				if (Su.What != LandField::Drawn::Lane) continue;
				const bool bTree = B >= static_cast<int>(LandField::Base::Oak) && B <= static_cast<int>(LandField::Base::Apple);
				++(bTree ? InLane : ShrubsInLane);
				if (bTree)
				{
					LaneX = P.X;
					LaneY = P.Y;
				}
			}
		Check(Bad == 0, "no shrub, tree, gate, prop or kit model in a house", Fmt("%.0f of %.0f", Bad, All));
		Check(InLane == 0, "no tree in a sunken lane (its floor or walls)", Fmt("%.0f trees (and %.0f shrubs, gates or props)", InLane, ShrubsInLane) + (InLane ? Fmt(", the last at %.1f, %.1f", LaneX, LaneY) : std::string()));
		Check(Off == 0, "each stands where At() puts the ground", Fmt("%.0f of %.0f off by more than 2 cm", Off, All));
		int OnWay = 0;
		for (const LandField::Field::Way& W : F.Ways)
		{
			if (W.HalfWidth < 1.2) continue;
			for (int B = static_cast<int>(LandField::Base::Oak); B <= static_cast<int>(LandField::Base::Apple); ++B)
				for (const LandField::Placed& P : G.Instances(static_cast<LandField::Base>(B)))
					for (size_t K = 0; K + 1 < W.Points.size(); K += 1)
					{
						const double AX = W.Points[K].first, AY = W.Points[K].second, BX = W.Points[K + 1].first, BY = W.Points[K + 1].second;
						const double DX = BX - AX, DY = BY - AY, LL = DX * DX + DY * DY;
						const double U = LL > 0 ? std::clamp(((P.X - AX) * DX + (P.Y - AY) * DY) / LL, 0.0, 1.0) : 0.0;
						if (std::hypot(P.X - (AX + DX * U), P.Y - (AY + DY * U)) < W.HalfWidth) ++OnWay;
					}
		}
		Check(OnWay == 0, "no tree on a vehicle's way", Fmt("%.0f", OnWay));
	}
	// The recording's ways: each crosses a hedge only where it is opened (no bank and no shrub standing across it), and
	// nothing laid stands on one (a stem or a post within its half width).
	{
		struct Seg
		{
			double AX, AY, BX, BY, Half;
		};
		std::vector<Seg> Segs;
		for (const LandField::Field::Way& W : F.Ways)
			for (size_t K = 0; K + 1 < W.Points.size(); ++K)
				Segs.push_back({ W.Points[K].first, W.Points[K].second, W.Points[K + 1].first, W.Points[K + 1].second, W.HalfWidth });
		// (the segments filed by 10 m square, each in every square its box with its half width touches)
		constexpr double Sq = 10.0, Pad = 320.0;
		const int SX = static_cast<int>(std::ceil((F.Width() + 2.0 * Pad) / Sq)), SY = static_cast<int>(std::ceil((F.Depth() + 2.0 * Pad) / Sq));
		std::vector<std::vector<uint32_t>> SegGrid(static_cast<size_t>(SX) * SY);
		auto Sqr = [](double V, int N) { return std::clamp(static_cast<int>(std::floor((V + Pad) / Sq)), 0, N - 1); };
		for (size_t K = 0; K < Segs.size(); ++K)
		{
			const Seg& S = Segs[K];
			const int I0 = Sqr(std::min(S.AX, S.BX) - S.Half, SX), I1 = Sqr(std::max(S.AX, S.BX) + S.Half, SX);
			const int J0 = Sqr(std::min(S.AY, S.BY) - S.Half, SY), J1 = Sqr(std::max(S.AY, S.BY) + S.Half, SY);
			for (int J = J0; J <= J1; ++J)
				for (int I = I0; I <= I1; ++I) SegGrid[static_cast<size_t>(J) * SX + I].push_back(static_cast<uint32_t>(K));
		}
		auto Dist = [](const Seg& S, double X, double Y) {
			const double DX = S.BX - S.AX, DY = S.BY - S.AY, LL = DX * DX + DY * DY;
			const double U = LL > 0.0 ? std::clamp(((X - S.AX) * DX + (Y - S.AY) * DY) / LL, 0.0, 1.0) : 0.0;
			return std::hypot(X - S.AX - DX * U, Y - S.AY - DY * U);
		};
		// The hedgerows' and lane banks' lines filed the same way: a shrub on a man's way within 1.6 m of one is in the hedge
		// he pushes through (the hedge kept a wall where the men crossed it outside its gateways and breaches).
		std::vector<Seg> Banks;
		std::vector<std::vector<uint32_t>> BankGrid(static_cast<size_t>(SX) * SY);
		for (const LandField::HedgeLine& H : G.Hedges())
		{
			if (H.Kind > 1) continue;
			for (size_t K = 0; K + 1 < H.Points.size(); ++K)
			{
				const Seg S{ H.Points[K].first, H.Points[K].second, H.Points[K + 1].first, H.Points[K + 1].second, 1.6 };
				const int I0 = Sqr(std::min(S.AX, S.BX) - S.Half, SX), I1 = Sqr(std::max(S.AX, S.BX) + S.Half, SX);
				const int J0 = Sqr(std::min(S.AY, S.BY) - S.Half, SY), J1 = Sqr(std::max(S.AY, S.BY) + S.Half, SY);
				for (int J = J0; J <= J1; ++J)
					for (int I = I0; I <= I1; ++I) BankGrid[static_cast<size_t>(J) * SX + I].push_back(static_cast<uint32_t>(Banks.size()));
				Banks.push_back(S);
			}
		}
		auto OnBank = [&](double X, double Y) {
			for (const uint32_t K : BankGrid[static_cast<size_t>(Sqr(Y, SY)) * SX + Sqr(X, SX)])
				if (Dist(Banks[K], X, Y) < Banks[K].Half) return true;
			return false;
		};
		// Nothing standing on a way (and the hedge shrubs' stems filed by square, for the crossings below).
		int Standing = 0, StandingMen = 0, All = 0, Through = 0;
		std::map<std::string, int> StandingBy;
		std::vector<std::vector<std::pair<double, double>>> Stems(static_cast<size_t>(SX) * SY);
		for (int B = 0; B <= static_cast<int>(LandField::Base::Cart); ++B)
			for (const LandField::Placed& P : G.Instances(static_cast<LandField::Base>(B)))
			{
				++All;
				if (B <= static_cast<int>(LandField::Base::Bramble)) Stems[static_cast<size_t>(Sqr(P.Y, SY)) * SX + Sqr(P.X, SX)].push_back({ P.X, P.Y });
				bool bMan = false, bVehicle = false;
				for (const uint32_t K : SegGrid[static_cast<size_t>(Sqr(P.Y, SY)) * SX + Sqr(P.X, SX)])
					if (Dist(Segs[K], P.X, P.Y) < Segs[K].Half) (Segs[K].Half < 1.2 ? bMan : bVehicle) = true;
				if (!bMan && !bVehicle) continue;
				if (!bVehicle && B <= static_cast<int>(LandField::Base::ShrubC) && OnBank(P.X, P.Y))
				{
					++Through;
					continue;
				}
				++Standing;
				++StandingBy[G.BaseOf(static_cast<LandField::Base>(B)).Name];
				if (!bVehicle) ++StandingMen;
			}
		auto NearestStem = [&](double X, double Y) {
			double Best = 1e9;
			const int I = Sqr(X, SX), J = Sqr(Y, SY);
			for (int DJ = -1; DJ <= 1; ++DJ)
				for (int DI = -1; DI <= 1; ++DI)
				{
					if (I + DI < 0 || J + DJ < 0 || I + DI >= SX || J + DJ >= SY) continue;
					for (const auto& St : Stems[static_cast<size_t>(J + DJ) * SX + I + DI]) Best = std::min(Best, std::hypot(St.first - X, St.second - Y));
				}
			return Best;
		};
		// Each crossing of a way and a bank's line (hedgerows, lane banks, wood edges and garden hedges, as laid after their
		// gaps): a vehicle's must find the bank down (under half a metre over the way a few metres either side); a man's
		// may climb the bank but must find the hedge open (no shrub's stem within his half width and half a metre more).
		int Crossings = 0, Shut = 0, MenCrossings = 0, MenShut = 0;
		for (const LandField::HedgeLine& H : G.Hedges())
		{
			if (H.Kind > 3) continue;
			for (size_t Q = 0; Q + 1 < H.Points.size(); ++Q)
			{
				const double CX = H.Points[Q].first, CY = H.Points[Q].second, DX = H.Points[Q + 1].first, DY = H.Points[Q + 1].second;
				std::vector<uint32_t> Near;
				for (const double Fr : { 0.0, 0.5, 1.0 })
					for (const uint32_t K : SegGrid[static_cast<size_t>(Sqr(CY + (DY - CY) * Fr, SY)) * SX + Sqr(CX + (DX - CX) * Fr, SX)]) Near.push_back(K);
				std::sort(Near.begin(), Near.end());
				Near.erase(std::unique(Near.begin(), Near.end()), Near.end());
				for (const uint32_t K : Near)
				{
					const Seg& S = Segs[K];
					const double RX = S.BX - S.AX, RY = S.BY - S.AY, EX = DX - CX, EY = DY - CY;
					const double Den = RX * EY - RY * EX;
					if (std::fabs(Den) < 1e-9) continue;
					const double Tw = ((CX - S.AX) * EY - (CY - S.AY) * EX) / Den, Uh = ((CX - S.AX) * RY - (CY - S.AY) * RX) / Den;
					if (Tw < 0.0 || Tw > 1.0 || Uh < 0.0 || Uh > 1.0) continue;
					const double X = S.AX + RX * Tw, Y = S.AY + RY * Tw, L = std::max(1e-6, std::hypot(RX, RY));
					if (S.Half >= 1.2)
					{
						++Crossings;
						const double Lo = std::min(G.At(X - RX / L * 3.0, Y - RY / L * 3.0).Z, G.At(X + RX / L * 3.0, Y + RY / L * 3.0).Z);
						if (G.At(X, Y).Z - Lo > 0.5) ++Shut;
					}
					else
					{
						++MenCrossings;
						if (NearestStem(X, Y) < S.Half + 0.5) ++MenShut;
					}
				}
			}
		}
		std::string By;
		for (const auto& [Name, N] : StandingBy) By += " " + Name + " " + std::to_string(N);
		std::printf("  ways: %zu segments; vehicles cross a bank's line %d times, %d of them over a standing bank; men cross one %d times, %d of them through a shrub (they climb the bank and push through; %d hedge shrubs stand on their ways); %d of %d things laid stand on a way otherwise (%d on a man's:%s)\n",
		            Segs.size(), Crossings, Shut, MenCrossings, MenShut, Through, Standing, All, StandingMen, By.c_str());
		Check(Shut == 0 && Standing == 0, "the vehicles cross the hedges where they are open, and nothing but a hedge's shrub stands on a way",
		      Fmt("%.0f vehicle crossings shut, %.0f things on a way", static_cast<double>(Shut), static_cast<double>(Standing)));
		// A region's kit on a way: only its low kit (a balk's ridge a man steps over, LandField::LowKitHigh or less as
		// planted), and only on a men's way (said only where some kit lies on a way).
		{
			int Low = 0, Tall = 0, OnVehicles = 0;
			for (int B = static_cast<int>(LandField::Base::Kit0); B < static_cast<int>(LandField::Base::Kit0) + LandField::KitSlots; ++B)
			{
				const LandField::BaseMesh& Bm = G.BaseOf(static_cast<LandField::Base>(B));
				for (const LandField::Placed& P : G.Instances(static_cast<LandField::Base>(B)))
				{
					bool bMan = false, bVehicle = false;
					for (const uint32_t K : SegGrid[static_cast<size_t>(Sqr(P.Y, SY)) * SX + Sqr(P.X, SX)])
						if (Dist(Segs[K], P.X, P.Y) < Segs[K].Half) (Segs[K].Half < 1.2 ? bMan : bVehicle) = true;
					if (bVehicle) ++OnVehicles;
					else if (bMan) ++(Bm.Height * P.ScaleZ <= LandField::LowKitHigh + 1e-3 ? Low : Tall);
				}
			}
			if (Low + Tall + OnVehicles > 0)
				Check(Tall == 0 && OnVehicles == 0, "a region's kit lies across a men's way only where it is low (a man steps over it), and never on a vehicles' way",
				      Fmt("%.0f low on men's ways, %.0f taller there, %.0f on vehicles' ways", Low, Tall, OnVehicles));
		}
	}
	// The bocage at a man's eye: a green wall round each field, the view closed at 100 to 200 m.
	{
		double Own = 0.0;
		const double Median = Bocage(G, F, Own);
		if (bSteppe) Check(Median >= 350.0, "the steppe lies open to a man's eye", Fmt("median sight line %.0f m", Median));
		else if (LookLaid == "desert") Check(Median >= 350.0, "the desert lies open to a man's eye", Fmt("median sight line %.0f m", Median));
		else if (bRegion) std::printf("  %s at a man's eye: median sight line %.0f m\n", LookLaid.c_str(), Median);
		else Check(Median >= 40.0 && Median <= 200.0 && Own >= 0.85, "the bocage closes a field's view at a man's eye", Fmt("median sight line %.0f m, %.0f%% stopped by the field's own hedge", Median, 100.0 * Own));
	}
	// The effects kit's words, as a shell would read them.
	{
		std::map<std::string, int> Words;
		for (int J = 0; J < 60; ++J)
			for (int I = 0; I < 90; ++I) ++Words[G.At((I + 0.5) * F.Width() / 90.0, (J + 0.5) * F.Depth() / 60.0).Fx];
		std::string Ws;
		for (const auto& [W, N] : Words) Ws += " " + W + " " + std::to_string(N);
		std::printf("  ground words over the field (90 x 60 places):%s\n", Ws.c_str());
		const auto A0 = std::chrono::steady_clock::now();
		double Sum = 0.0;
		for (int K = 0; K < 20000; ++K) Sum += G.At(100.0 + K * 0.137, 300.0 + K * 0.071).Z;
		std::printf("  At(): %.2f microseconds a call (%.1f)\n", Seconds(A0) / 20000.0 * 1e6, Sum / 20000.0);
	}

	// Shell holes laid on this ground fade into it (LandCrater with the ground's own colour): the thrown soil's thin edge
	// is the ground's colour exactly, with no outline on stubble, corn or pasture; the same seed lays the same shape.
	{
		const LandCrater::HeightFn Height = [&G](double X, double Y) { return G.At(X, Y).Z; };
		const LandCrater::ColourFn Under = [&G](double X, double Y) { return G.ColourAt(X, Y); };
		const LandCrater::UpFn GroundLit = [&G](double X, double Y, double& NX, double& NY, double& NZ) { G.DrawnUp(X, Y, NX, NY, NZ); };
		uint64_t S = 0x5eedull;
		auto U = [&S]() { S = S * 6364136223846793005ull + 1442695040888963407ull; return static_cast<double>(S >> 11) / 9007199254740992.0; };
		const char* Names[] = { "mortar", "gun75", "howitzer" };
		auto Diff = [](const LandField::Rgb8& A, const LandField::Rgb8& B) { return std::abs(A.R - B.R) + std::abs(A.G - B.G) + std::abs(A.B - B.B); };
		double Before = 0.0, After = 0.0, Inner = 0.0, InnerWas = 0.0;
		int Edges = 0, Moved = 0, Holes = 0, Worst = 0;
		// (and lit as the ground round it: the thin edge's normal against the drawn ground's under it)
		auto DrawnUp = [&G](double X, double Y, double Up[3]) {
			double Best = -1e30, Z = 0.0, Here[3];
			bool bAny = false;
			for (const LandField::Tile& C : G.Tiles())
				if (X >= C.X0 - 4.0 && X < C.X1 + 4.0 && Y >= C.Y0 - 4.0 && Y < C.Y1 + 4.0 && MeshUp(C.Near, X, Y, Z, Here) && Z > Best)
				{
					Best = Z;
					bAny = true;
					for (int K = 0; K < 3; ++K) Up[K] = Here[K];
				}
			return bAny;
		};
		std::vector<double> EdgeLit, BandLit;
		for (int K = 0; K < 300; ++K)
		{
			const double X = 30.0 + U() * (F.Width() - 60.0), Y = 30.0 + U() * (F.Depth() - 60.0);
			const LandField::Surface Here = G.At(X, Y);
			if (std::string(Here.Fx) == "water") continue;
			const LandCrater::Size Sz = LandCrater::SizeOf(Names[K % 3], 0.0);
			const LandCrater::Soil Paint = LandCrater::SoilOf(Here.Fx);
			LandField::Mesh Plain, Faded;
			LandCrater::Lay(X, Y, Sz, Paint, 1000u + static_cast<uint64_t>(K), Height, 0.0, Plain, LandCrater::ColourFn(), nullptr, GroundLit);
			LandCrater::Lay(X, Y, Sz, Paint, 1000u + static_cast<uint64_t>(K), Height, 0.0, Faded, Under, nullptr, GroundLit);
			if (Plain.Positions != Faded.Positions || Plain.Triangles != Faded.Triangles) ++Moved;
			const size_t N = static_cast<size_t>(std::clamp(Sz.Sides, 8, 48));
			if (Faded.Colours.size() < 1 + 9 * N) continue;
			++Holes;
			for (size_t I = 1 + 8 * N; I < 1 + 9 * N; ++I)
			{
				const LandField::Rgb8 Gc = G.ColourAt(Faded.Positions[3 * I], Faded.Positions[3 * I + 1]);
				Before += Diff(Plain.Colours[I], Gc);
				After += Diff(Faded.Colours[I], Gc);
				Worst = std::max(Worst, Diff(Faded.Colours[I], Gc));
				++Edges;
			}
			for (size_t I = 1 + 7 * N; I < 1 + 8 * N; ++I)
			{
				const LandField::Rgb8 Gc = G.ColourAt(Faded.Positions[3 * I], Faded.Positions[3 * I + 1]);
				InnerWas += Diff(Plain.Colours[I], Gc);
				Inner += Diff(Faded.Colours[I], Gc);
			}
			if (K % 3 == 0)
			{
				double Up[3];
				for (size_t I = 1 + 7 * N; I < 1 + 9 * N; ++I)
					if (DrawnUp(Faded.Positions[3 * I], Faded.Positions[3 * I + 1], Up)) (I >= 1 + 8 * N ? EdgeLit : BandLit).push_back(DegreesOff(Faded, I, Up));
			}
		}
		const double E = std::max(1, Edges);
		std::printf("  shell holes: %d laid; their thin edge off the ground's colour by %.2f (was %.1f, worst now %d), the ring inside %.1f (was %.1f), summed RGB steps\n",
			Holes, After / E, Before / E, Worst, Inner / E, InnerWas / E);
		// (the mesh keeps its points as floats: the colour read there again may be a step off the one laid)
		Check(Holes > 200 && Moved == 0 && After / E < 0.5 && Worst <= 3, "a shell hole's thin edge is the ground's own colour, its shape unchanged",
			Fmt("%.0f holes, %.0f changed shape, edge off by %.2f, worst %.0f", Holes, Moved, After / E, Worst));
		std::printf("  shell holes lit as the ground: the thin edge's normal off the drawn ground's by median %.2f, 95%% %.2f, worst %.2f degrees (%zu points); the ring inside it median %.2f, 95%% %.2f\n",
			Pctl(EdgeLit, 0.5), Pctl(EdgeLit, 0.95), Pctl(EdgeLit, 1.0), EdgeLit.size(), Pctl(BandLit, 0.5), Pctl(BandLit, 0.95));
		// (the art director's cut 4, shot 07: lit by its own slope down from the lip, a hole's edge drew a ruled polygon in
		// a low sun, a degree or two either way a tenth brighter or darker than the field)
		Check(EdgeLit.size() > 500 && Pctl(EdgeLit, 0.95) < 1.0 && Pctl(BandLit, 0.95) < 8.0, "a shell hole's thrown soil is lit as the ground it lies on, its edge drawing no outline",
			Fmt("edge 95%% %.2f, ring inside 95%% %.2f degrees off the ground's", Pctl(EdgeLit, 0.95), Pctl(BandLit, 0.95)));
	}
	// A body lies on a shell hole's face (Field::TopAt, the men's ground in the game): wherever a hole's floor, wall,
	// crest, thrown soil or clod stands, TopAt is at least that high, so nothing of the hole shows through a body laid
	// on it; and where no hole reaches, it says none. Holes laid in clusters, over each other, as a barrage lays them.
	{
		LandCrater::Field Holes;
		Holes.Begin([&G](double X, double Y) { return G.At(X, Y).Z; }, 77u, [&G](double X, double Y) { return G.ColourAt(X, Y); });
		Holes.Lit = [&G](double X, double Y, double& NX, double& NY, double& NZ) { G.DrawnUp(X, Y, NX, NY, NZ); };
		uint64_t S = 0xb0d1e5ull;
		auto U = [&S]() { S = S * 6364136223846793005ull + 1442695040888963407ull; return static_cast<double>(S >> 11) / 9007199254740992.0; };
		const char* Names[] = { "grenade", "mortar", "gun75", "howitzer", "heavy" };
		double X = 0.0, Y = 0.0;
		for (int K = 0; K < 300; ++K)
		{
			if (K % 4 == 0) { X = 40.0 + U() * (F.Width() - 80.0); Y = 40.0 + U() * (F.Depth() - 80.0); }
			else { X += U() * 6.0 - 3.0; Y += U() * 6.0 - 3.0; }
			if (std::string(G.At(X, Y).Fx) == "water") continue;
			Holes.Add(X, Y, Names[K % 5], 0.0, G.At(X, Y).Fx);
		}
		long Points = 0, Missed = 0, Under = 0;
		double WorstUnder = 0.0, CrestSum = 0.0;
		int Crests = 0;
		const double Bary[3][3] = { { 1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0 }, { 0.7, 0.15, 0.15 }, { 0.15, 0.15, 0.7 } };
		for (int P = 0; P < Holes.Patches(); ++P)
		{
			for (const LandField::Mesh& M : Holes.PatchAt(P).Sections)
			{
				for (size_t Tr = 0; Tr + 2 < M.Triangles.size(); Tr += 3)
				{
					const float* A = &M.Positions[M.Triangles[Tr] * 3];
					const float* B = &M.Positions[M.Triangles[Tr + 1] * 3];
					const float* C = &M.Positions[M.Triangles[Tr + 2] * 3];
					for (const auto& W : Bary)
					{
						const double Px = W[0] * A[0] + W[1] * B[0] + W[2] * C[0], Py = W[0] * A[1] + W[1] * B[1] + W[2] * C[1], Pz = W[0] * A[2] + W[1] * B[2] + W[2] * C[2];
						++Points;
						double Top = 0.0;
						if (!Holes.TopAt(Px, Py, Top)) { ++Missed; continue; }
						if (Top < Pz - 1e-3) { ++Under; WorstUnder = std::max(WorstUnder, Pz - Top); }
					}
				}
			}
		}
		// (how high a body is laid over the drawn ground on a 105's crest)
		for (const LandCrater::Field::Hole& H : Holes.All())
		{
			if (H.Sides != 20 || H.R < 1.3) continue;
			const LandField::Mesh& M = Holes.Section(H.In);
			for (int K = 0; K < H.Sides; ++K)
			{
				const size_t I = H.First + 1u + static_cast<size_t>(4 * H.Sides + K); // (the crest: Lay's fifth ring)
				double Top = 0.0;
				if (Holes.TopAt(M.Positions[I * 3], M.Positions[I * 3 + 1], Top)) { CrestSum += Top - G.At(M.Positions[I * 3], M.Positions[I * 3 + 1]).Z; ++Crests; }
			}
		}
		int Away = 0, AwaySaid = 0;
		for (int K = 0; K < 20000; ++K)
		{
			const double Qx = U() * F.Width(), Qy = U() * F.Depth();
			bool bNear = false;
			for (const LandCrater::Field::Hole& H : Holes.All()) bNear = bNear || (Qx - H.X) * (Qx - H.X) + (Qy - H.Y) * (Qy - H.Y) <= H.Out * H.Out;
			if (bNear) continue;
			++Away;
			double Top = 0.0;
			if (Holes.TopAt(Qx, Qy, Top)) ++AwaySaid;
		}
		const auto A0 = std::chrono::steady_clock::now();
		double Sum = 0.0;
		int Hits = 0;
		for (int K = 0; K < 200000; ++K)
		{
			const LandCrater::Field::Hole& H = Holes.All()[static_cast<size_t>(K) % Holes.All().size()];
			double Top = 0.0;
			if (Holes.TopAt(H.X + (K % 7 - 3) * 0.3 * H.R, H.Y + (K % 5 - 2) * 0.4 * H.R, Top)) { Sum += Top; ++Hits; }
		}
		const double Us = Seconds(A0) / 200000.0 * 1e6;
		std::printf("  holes' face: %d holes; %ld points on their triangles, %ld with no face found, %ld under the face (worst %.4f m); %d away from every hole, %d said to have one; a 105's crest lays a body %.2f m over the drawn ground; TopAt %.2f microseconds a call by a hole (%d, %.0f)\n",
			Holes.Count(), Points, Missed, Under, WorstUnder, Away, AwaySaid, CrestSum / std::max(1, Crests), Us, Hits, Sum / std::max(1, Hits));
		Check(Holes.Count() > 250 && Missed == 0 && Under == 0 && AwaySaid == 0 && Us < 5.0, "a body lies on a shell hole's face: nothing of a hole stands above it, and no face where none is torn",
			Fmt("%.0f points with no face, %.0f under it, %.0f away said to have one, %.2f microseconds", static_cast<double>(Missed), static_cast<double>(Under), static_cast<double>(AwaySaid), Us));
	}


	// Dug holes (Brian, 22 November: "explosions should create craters"): a mortar bomb's or a shell's hole is dug into the
	// ground and the ground drawn is cut away over its bowl (LandCrater::Dug, CutOut). Laid in barrages over each other:
	// the ground left outside every cut is the ground it was, to the millimetre, and covers every place it did; inside a
	// cut no ground is left; wherever the ground is gone a hole's face is there to stand on (no hole through the world);
	// just outside a cut's edge the hole's wall stands over the ground (its edge never seen); the bowls go as deep as dug.
	{
		LandCrater::Field Holes;
		LandCrater::Dug Ground;
		Ground.Begin(&G.Tiles());
		Holes.Begin([&G](double X, double Y) { return G.At(X, Y).Z; }, 91u, [&G](double X, double Y) { return G.ColourAt(X, Y); });
		Holes.Lit = [&G](double X, double Y, double& NX, double& NY, double& NZ) { G.DrawnUp(X, Y, NX, NY, NZ); };
		Holes.Dig = LandCrater::Field::DigOn(G);
		uint64_t S = 0xd1665ull;
		auto U = [&S]() { S = S * 6364136223846793005ull + 1442695040888963407ull; return static_cast<double>(S >> 11) / 9007199254740992.0; };
		const char* Names[] = { "mortar", "gun75", "howitzer", "mortar", "heavy", "grenade", "light" };
		double X = 0.0, Y = 0.0;
		std::vector<std::vector<double>> AllCuts;
		const auto C0 = std::chrono::steady_clock::now();
		for (int K = 0; K < 400; ++K)
		{
			if (K % 5 == 0) { X = 60.0 + U() * (F.Width() - 120.0); Y = 60.0 + U() * (F.Depth() - 120.0); }
			else { X += U() * 5.0 - 2.5; Y += U() * 5.0 - 2.5; }
			if (std::string(G.At(X, Y).Fx) == "water") continue;
			Holes.Add(X, Y, Names[K % 7], 0.0, G.At(X, Y).Fx);
			for (std::vector<double>& Cut : Holes.TakeCuts())
			{
				Ground.Cut(Cut);
				AllCuts.push_back(std::move(Cut));
			}
		}
		const double CutMs = Seconds(C0) * 1e3;
		int Dug = 0, Shallow = 0;
		double DeepSum = 0.0, DeepWant = 0.0;
		for (const LandCrater::Field::Hole& H : Holes.All())
		{
			if (H.Cut.empty()) { ++Shallow; continue; }
			++Dug;
		}
		// (holes dug alone in open ground: each one's floor read at its middle, under the ground by its depth less the
		// 3 cm its floor is laid over the ground it is dug in)
		int Measured = 0;
		{
			LandCrater::Field Lone;
			Lone.Begin([&G](double Px, double Py) { return G.At(Px, Py).Z; }, 5u);
			Lone.Dig = LandCrater::Field::DigOn(G);
			for (double Px = 80.0; Px < F.Width() - 80.0; Px += 90.0)
			{
				for (double Py = 80.0; Py < F.Depth() - 80.0; Py += 90.0)
				{
					Lone.Add(Px, Py, Names[Measured % 5], 0.0, G.At(Px, Py).Fx);
					++Measured;
				}
			}
			Measured = 0;
			for (const LandCrater::Field::Hole& H : Lone.All())
			{
				double Top = 0.0;
				if (!H.Cut.empty() && Lone.TopAt(H.X, H.Y, Top)) { DeepSum += G.At(H.X, H.Y).Z + 0.03 - Top; DeepWant += H.Deep; ++Measured; }
			}
		}
		// The ground left, part by part: what covers a point, and how high.
		const auto GroundAt = [&](double Px, double Py, double& OutZ, bool bUncut = false) -> bool
		{
			bool bAny = false;
			for (size_t Ti = 0; Ti < G.Tiles().size(); ++Ti)
			{
				const LandField::Tile& Tile = G.Tiles()[Ti];
				if (Px < Tile.X0 - 12.0 || Px > Tile.X1 + 12.0 || Py < Tile.Y0 - 12.0 || Py > Tile.Y1 + 12.0) continue;
				const bool bSplit = !bUncut && Ground.IsSplit(static_cast<int>(Ti));
				const int Parts = bSplit ? LandCrater::Dug::Split * LandCrater::Dug::Split : 1;
				for (int P = 0; P < Parts; ++P)
				{
					const LandField::Mesh& M = bSplit ? Ground.PartOf({ static_cast<int>(Ti), P }) : Tile.Near;
					for (size_t Tr = 0; Tr + 2 < M.Triangles.size(); Tr += 3)
					{
						const float* A = &M.Positions[M.Triangles[Tr] * 3];
						const float* B = &M.Positions[M.Triangles[Tr + 1] * 3];
						const float* C = &M.Positions[M.Triangles[Tr + 2] * 3];
						if (Px < std::min({ A[0], B[0], C[0] }) - 1e-4 || Px > std::max({ A[0], B[0], C[0] }) + 1e-4 || Py < std::min({ A[1], B[1], C[1] }) - 1e-4 || Py > std::max({ A[1], B[1], C[1] }) + 1e-4) continue;
						const double Ux = B[0] - A[0], Uy = B[1] - A[1], Vx = C[0] - A[0], Vy = C[1] - A[1];
						const double Den = Ux * Vy - Uy * Vx;
						if (std::fabs(Den) < 1e-9) continue;
						const double Wx = Px - A[0], Wy = Py - A[1];
						const double Su = (Wx * Vy - Wy * Vx) / Den, Tv = (Ux * Wy - Uy * Wx) / Den;
						if (Su < -1e-7 || Tv < -1e-7 || Su + Tv > 1.0 + 1e-7) continue;
						// (the highest face over the point: a bank's or a lane's may lie over the ground's own)
						const double Z = A[2] + Su * (B[2] - A[2]) + Tv * (C[2] - A[2]);
						OutZ = bAny ? std::max(OutZ, Z) : Z;
						bAny = true;
					}
				}
			}
			return bAny;
		};
		// (a point within the positions' own rounding of a face, and no face over it: a T-junction's hairline, where a
		// point cut into one face's edge was stored as a float a fraction of a millimetre off the edge its neighbour
		// keeps; counted apart, not as ground gone. In the desert's Normandy, cut 128 of 288 left one 0.06 mm wide,
		// under its own hole's rim, which stands over the ground 8 cm past the cut)
		const auto HairlineAt = [&](double Px, double Py, double& OutZ) -> bool
		{
			const double Tol = 1.5 * std::ldexp(1.0, std::ilogb(std::max({ std::fabs(Px), std::fabs(Py), 1.0 })) - 23);
			bool bAny = false;
			for (size_t Ti = 0; Ti < G.Tiles().size(); ++Ti)
			{
				const LandField::Tile& Tile = G.Tiles()[Ti];
				if (Px < Tile.X0 - 12.0 || Px > Tile.X1 + 12.0 || Py < Tile.Y0 - 12.0 || Py > Tile.Y1 + 12.0) continue;
				const bool bSplit = Ground.IsSplit(static_cast<int>(Ti));
				const int Parts = bSplit ? LandCrater::Dug::Split * LandCrater::Dug::Split : 1;
				for (int P = 0; P < Parts; ++P)
				{
					const LandField::Mesh& M = bSplit ? Ground.PartOf({ static_cast<int>(Ti), P }) : Tile.Near;
					for (size_t Tr = 0; Tr + 2 < M.Triangles.size(); Tr += 3)
					{
						const float* A = &M.Positions[M.Triangles[Tr] * 3];
						const float* B = &M.Positions[M.Triangles[Tr + 1] * 3];
						const float* C = &M.Positions[M.Triangles[Tr + 2] * 3];
						if (Px < std::min({ A[0], B[0], C[0] }) - Tol || Px > std::max({ A[0], B[0], C[0] }) + Tol || Py < std::min({ A[1], B[1], C[1] }) - Tol || Py > std::max({ A[1], B[1], C[1] }) + Tol) continue;
						const double Ux = B[0] - A[0], Uy = B[1] - A[1], Vx = C[0] - A[0], Vy = C[1] - A[1];
						const double Den = Ux * Vy - Uy * Vx;
						if (std::fabs(Den) < 1e-9) continue;
						double Near = 1e9;
						const float* Ends[4] = { A, B, C, A };
						for (int E = 0; E < 3; ++E)
						{
							const double Ex = Ends[E + 1][0] - Ends[E][0], Ey = Ends[E + 1][1] - Ends[E][1];
							const double Long2 = Ex * Ex + Ey * Ey;
							const double Along = Long2 > 0.0 ? std::clamp(((Px - Ends[E][0]) * Ex + (Py - Ends[E][1]) * Ey) / Long2, 0.0, 1.0) : 0.0;
							Near = std::min(Near, std::hypot(Px - (Ends[E][0] + Along * Ex), Py - (Ends[E][1] + Along * Ey)));
						}
						if (Near > Tol) continue;
						const double Wx = Px - A[0], Wy = Py - A[1];
						const double Su = (Wx * Vy - Wy * Vx) / Den, Tv = (Ux * Wy - Uy * Wx) / Den;
						const double Z = A[2] + Su * (B[2] - A[2]) + Tv * (C[2] - A[2]);
						OutZ = bAny ? std::max(OutZ, Z) : Z;
						bAny = true;
					}
				}
			}
			return bAny;
		};
		long OutsideHairline = 0, AwayHairline = 0;
		long Outside = 0, OutsideBare = 0, OutsideOff = 0, Inside = 0, InsideCovered = 0, InsideNoFace = 0, EdgeTests = 0, EdgeUnder = 0;
		double WorstOff = 0.0, WorstEdge = 1e9;
		for (const std::vector<double>& Cut : AllCuts)
		{
			const size_t N = Cut.size() / 2;
			double Mx = 0.0, My = 0.0;
			for (size_t K = 0; K < N; ++K) { Mx += Cut[2 * K] / N; My += Cut[2 * K + 1] / N; }
			for (size_t K = 0; K < N; ++K)
			{
				const double Ex = Cut[2 * K], Ey = Cut[2 * K + 1];
				const double Fx = Cut[2 * ((K + 1) % N)], Fy = Cut[2 * ((K + 1) % N) + 1];
				for (double W : { 0.25, 0.5, 0.75 })
				{
					const double Qx = Ex + (Fx - Ex) * W, Qy = Ey + (Fy - Ey) * W;
					const double Dx = Qx - Mx, Dy = Qy - My, L = std::hypot(Dx, Dy);
					// just inside: no ground; a face to stand on
					const double Ix = Qx - Dx / L * 0.03, Iy = Qy - Dy / L * 0.03;
					double Z = 0.0;
					++Inside;
					if (GroundAt(Ix, Iy, Z)) ++InsideCovered;
					if (!Holes.TopAt(Ix, Iy, Z)) ++InsideNoFace;
					// just outside: the ground as it was (unless a later cut took it), and a hole's face over it
					const double Ox = Qx + Dx / L * 0.03, Oy = Qy + Dy / L * 0.03;
					if (Holes.InCut(Ox, Oy)) continue;
					++Outside;
					if (!GroundAt(Ox, Oy, Z) && HairlineAt(Ox, Oy, Z))
					{
						++OutsideHairline;
					}
					else if (!GroundAt(Ox, Oy, Z))
					{
						++OutsideBare;
						if (std::getenv("LAND_FIELD_BARE"))
						{
							std::printf("  bare just outside a cut at %.4f, %.4f (edge %zu of %zu, %.4f, %.4f to %.4f, %.4f); the cut:", Ox, Oy, K, N, Ex, Ey, Fx, Fy);
							for (size_t J = 0; J < N; ++J) std::printf(" %.4f,%.4f", Cut[2 * J], Cut[2 * J + 1]);
							std::printf("\n");
							for (size_t O = 0; O < AllCuts.size(); ++O)
							{
								const std::vector<double>& Other = AllCuts[O];
								bool bNearIt = false;
								for (size_t J = 0; J + 1 < Other.size(); J += 2) bNearIt = bNearIt || std::hypot(Other[J] - Ox, Other[J + 1] - Oy) < 3.0;
								if (!bNearIt || &Other == &Cut) continue;
								std::printf("    another cut near it (%zu of %zu in order):", O, AllCuts.size());
								for (size_t J = 0; J + 1 < Other.size(); J += 2) std::printf(" %.4f,%.4f", Other[J], Other[J + 1]);
								std::printf("\n");
							}
							std::printf("    this cut is %zu in order\n", static_cast<size_t>(&Cut - &AllCuts[0]));
							// (the nearest faces: how far outside each the point lies, in its own share)
							for (size_t Ti = 0; Ti < G.Tiles().size(); ++Ti)
							{
								const LandField::Tile& Tile = G.Tiles()[Ti];
								if (Ox < Tile.X0 - 12.0 || Ox > Tile.X1 + 12.0 || Oy < Tile.Y0 - 12.0 || Oy > Tile.Y1 + 12.0) continue;
								const bool bSplit = Ground.IsSplit(static_cast<int>(Ti));
								const int Parts = bSplit ? LandCrater::Dug::Split * LandCrater::Dug::Split : 1;
								for (int P = 0; P < Parts; ++P)
								{
									const LandField::Mesh& Mm = bSplit ? Ground.PartOf({ static_cast<int>(Ti), P }) : Tile.Near;
									for (size_t Tr = 0; Tr + 2 < Mm.Triangles.size(); Tr += 3)
									{
										const float* A = &Mm.Positions[Mm.Triangles[Tr] * 3];
										const float* B = &Mm.Positions[Mm.Triangles[Tr + 1] * 3];
										const float* C = &Mm.Positions[Mm.Triangles[Tr + 2] * 3];
										if (Ox < std::min({ A[0], B[0], C[0] }) - 0.05 || Ox > std::max({ A[0], B[0], C[0] }) + 0.05 || Oy < std::min({ A[1], B[1], C[1] }) - 0.05 || Oy > std::max({ A[1], B[1], C[1] }) + 0.05) continue;
										const double Ux = B[0] - A[0], Uy = B[1] - A[1], Vx = C[0] - A[0], Vy = C[1] - A[1];
										const double Den = Ux * Vy - Uy * Vx;
										const double Wx = Ox - A[0], Wy = Oy - A[1];
										const double Su = std::fabs(Den) > 0 ? (Wx * Vy - Wy * Vx) / Den : -9, Tv = std::fabs(Den) > 0 ? (Ux * Wy - Uy * Wx) / Den : -9;
										std::printf("      tile %zu part %d tri %zu: (%.4f %.4f) (%.4f %.4f) (%.4f %.4f) den %.3g shares %.6f %.6f %.6f\n", Ti, P, Tr / 3, A[0], A[1], B[0], B[1], C[0], C[1], Den, 1.0 - Su - Tv, Su, Tv);
									}
								}
							}
						}
						continue;
					}
					double Was = 0.0;
					GroundAt(Ox, Oy, Was, true);
					if (std::fabs(Z - Was) > 2e-3) { ++OutsideOff; WorstOff = std::max(WorstOff, std::fabs(Z - Was)); }
					double Top = 0.0;
					++EdgeTests;
					if (!Holes.TopAt(Ox, Oy, Top) || Top < Z + 0.005) ++EdgeUnder;
					else WorstEdge = std::min(WorstEdge, Top - Z);
				}
			}
		}
		// Far from every hole: the ground there as it was.
		long Away = 0, AwayBare = 0, AwayOff = 0;
		for (int K = 0; K < 3000; ++K)
		{
			const double Qx = 30.0 + U() * (F.Width() - 60.0), Qy = 30.0 + U() * (F.Depth() - 60.0);
			bool bNear = false;
			for (const LandCrater::Field::Hole& H : Holes.All()) bNear = bNear || std::hypot(Qx - H.X, Qy - H.Y) < H.Out + 0.5;
			if (bNear) continue;
			++Away;
			double Z = 0.0;
			if (!GroundAt(Qx, Qy, Z))
			{
				if (!HairlineAt(Qx, Qy, Z)) { ++AwayBare; continue; }
				++AwayHairline;
			}
			double Was = 0.0;
			if (!GroundAt(Qx, Qy, Was, true) || std::fabs(Z - Was) > 2e-3) ++AwayOff;
		}
		int Split = 0;
		for (size_t Ti = 0; Ti < G.Tiles().size(); ++Ti) Split += Ground.IsSplit(static_cast<int>(Ti));
		std::printf("  dug holes: %d dug, %d laid shallow (a grenade's, a small round's, or on a lane or bank), %d tiles split; bowls %.2f m deep at their middles where %.2f dug (alone); %ld points just inside a cut, %ld with ground left, %ld with no face; %ld just outside, %ld bare, %ld off the ground it was (worst %.4f m); the wall over the cut's edge by %.3f m at least (%ld of %ld under 5 mm); %ld away, %ld bare, %ld off; on a hairline under the points' rounding %ld outside, %ld away; laying and cutting %.1f ms for all\n",
			Dug, Shallow, Split, DeepSum / std::max(1, Measured), DeepWant / std::max(1, Measured), Inside, InsideCovered, InsideNoFace, Outside, OutsideBare, OutsideOff, WorstOff, WorstEdge, EdgeUnder, EdgeTests, Away, AwayBare, AwayOff, OutsideHairline, AwayHairline, CutMs);
		Check(Dug > (bCity ? 20 : 150) && Shallow > 20 && InsideCovered == 0 && InsideNoFace == 0 && OutsideBare == 0 && OutsideOff == 0 && AwayBare == 0 && AwayOff == 0
			&& (OutsideHairline + AwayHairline) * 1000 <= Outside + Away,
			"a dug hole cuts the ground over its bowl and nothing else: the ground left is as it was, and a face to stand on wherever it is gone (a hairline under the points' rounding in one point of a thousand at most)",
			Fmt("%.0f inside with ground or with no face, %.0f outside bare or off, %.0f away bare or off, %.0f on a hairline", static_cast<double>(InsideCovered + InsideNoFace), static_cast<double>(OutsideBare + OutsideOff), static_cast<double>(AwayBare + AwayOff), static_cast<double>(OutsideHairline + AwayHairline)));
		Check(EdgeUnder <= EdgeTests / 200 && DeepWant > 0.0 && std::fabs(DeepSum / DeepWant - 1.0) < 0.15,
			"a dug hole's wall stands over the ground's cut edge, and its bowl goes as deep as dug",
			Fmt("%.0f of %.0f edge points with the wall under 5 mm over the ground; depth %.2f of what was dug", static_cast<double>(EdgeUnder), static_cast<double>(EdgeTests), DeepWant > 0.0 ? DeepSum / DeepWant : 0.0));
	}

	// Hedge cutters (release 2; Brian, 22 November 14:19Z, "Let's do 1 and 2": bladed Shermans punch a gap through a
	// hedgerow where the player picks). At a cut the hedge is laid whole: no way opened through it, no tree in the gap.
	// Torn (LandCrater::Field::AddBreach, as the scene tears it when she bursts through), the bank's earth goes down to
	// the field: the ground drawn is cut over it and a face is there to stand on wherever it is gone, the gap's floor is
	// the field's level, her tracks' way through it climbs no step over 30 cm, the cut's seams with the ground left
	// show no step a man would see, and a body laid on it lies on its face.
	if (!G.Crossings().empty())
	{
		LandField::Field FC = F;
		for (const LandField::HedgeCrossing& C : G.Crossings())
		{
			if (C.Kind > 1) continue;
			bool bNear = false;
			for (const LandField::Field::Cut& O : FC.Cuts) bNear = bNear || std::hypot(C.X - O.X, C.Y - O.Y) < 80.0;
			// (as LandSight::CutsFromCrossings: not through a field's gateway)
			for (const LandField::HedgeOpening& O : G.Openings()) bNear = bNear || (O.Kind == 0 && std::hypot(O.X - C.X, O.Y - C.Y) < 0.5 * (O.Width + 4.0) + 3.0);
			if (bNear) continue;
			LandField::Field::Cut Cut;
			Cut.X = C.X;
			Cut.Y = C.Y;
			Cut.Width = 4.0;
			FC.Cuts.push_back(Cut);
			if (FC.Cuts.size() >= 8) break;
		}
		const auto L0 = std::chrono::steady_clock::now();
		const LandField::Ground GC(FC);
		const double LayS = Seconds(L0);
		const LandField::Base Trees[] = { LandField::Base::Oak, LandField::Base::Elm, LandField::Base::Ash, LandField::Base::Beech, LandField::Base::Pollard, LandField::Base::Apple, LandField::Base::Birch };
		LandCrater::Field Br;
		LandCrater::Dug Dg;
		Dg.Begin(&GC.Tiles());
		Br.Begin([&GC](double X, double Y) { return GC.HeightAt(X, Y); }, 0xB4EAC4u, [&GC](double X, double Y) { return GC.ColourAt(X, Y); });
		Br.Lit = [&GC](double X, double Y, double& NX, double& NY, double& NZ) { GC.DrawnUp(X, Y, NX, NY, NZ); };
		const LandCrater::RiseFn Rise = [&GC](double X, double Y) { return GC.BankRise(X, Y); };
		int Standing = 0, Through = 0, Treed = 0, NoBank = 0, Torn = 0, FloorOff = 0, Steep = 0, High = 0;
		double LeastRise = 1e9, OpenRise = 0.0, WorstFloor = 0.0, WorstStep = 0.0, WorstHigh = 0.0;
		double TearMs = 0.0;
		struct Gap { double X, Y, Yaw, CutU, CutV; };
		std::vector<Gap> Gaps;
		std::vector<std::vector<double>> GapCuts;
		for (size_t K = 0; K < FC.Cuts.size(); ++K)
		{
			const LandField::Field::Cut& Cut = FC.Cuts[K];
			// laid whole: the bank stands at the cut, no vehicle's way through it, no tree in the gap
			// (on the bank's middle line nearest the crossing, which may lie a little off it)
			LandField::BankPlace BP;
			const bool bBank = GC.NearestBank(Cut.X, Cut.Y, 6.0, BP) && std::hypot(BP.X - Cut.X, BP.Y - Cut.Y) <= 2.5;
			const double R = bBank ? GC.BankRise(BP.X, BP.Y) : 0.0;
			LeastRise = std::min(LeastRise, R);
			OpenRise += (bBank ? G.BankRise(BP.X, BP.Y) : 0.0) / static_cast<double>(FC.Cuts.size());
			if (R > 0.4) ++Standing;
			for (const LandField::HedgeCrossing& C : GC.Crossings()) Through += std::hypot(C.X - Cut.X, C.Y - Cut.Y) < 0.5 * Cut.Width + 3.0;
			for (LandField::Base B : Trees)
				for (const LandField::Placed& P : GC.Instances(B))
				{
					const bool bIn = std::hypot(P.X - Cut.X, P.Y - Cut.Y) < 0.5 * Cut.Width + 1.5;
					Treed += bIn;
					if (bIn && std::getenv("LAND_FIELD_BREACHES")) std::printf("    cut %zu: a %s at %.1f m\n", K, BaseNames[static_cast<int>(B)], std::hypot(P.X - Cut.X, P.Y - Cut.Y));
				}
			if (std::getenv("LAND_FIELD_BREACHES"))
			{
				LandField::Drawn What = LandField::Drawn::Pasture;
				GC.HeightAt(Cut.X, Cut.Y, &What);
				std::printf("    cut %zu at %.1f, %.1f: bank %.2f m (%.2f opened), drawn %s; nearest bank %.2f m off, kind %d, foot %.2f\n", K, Cut.X, Cut.Y, R, G.BankRise(Cut.X, Cut.Y), DrawnNames[static_cast<int>(What)], bBank ? std::hypot(BP.X - Cut.X, BP.Y - Cut.Y) : -1.0, BP.Kind, BP.Foot);
				for (const LandField::HedgeOpening& O : GC.Openings())
					if (std::hypot(O.X - Cut.X, O.Y - Cut.Y) < 12.0) std::printf("      an opening (kind %d, %.1f m wide, %d men) %.1f m off\n", O.Kind, O.Width, O.Men, std::hypot(O.X - Cut.X, O.Y - Cut.Y));
				for (const LandField::HedgeCrossing& C : G.Crossings())
					if (std::hypot(C.X - Cut.X, C.Y - Cut.Y) < 12.0) std::printf("      a crossing laid without cuts (kind %d, %.1f m wide, way %d) %.1f m off\n", C.Kind, C.Width, C.Way, std::hypot(C.X - Cut.X, C.Y - Cut.Y));
			}
			// torn as the scene tears it
			if (!bBank) { ++NoBank; continue; }
			LandCrater::Breach B;
			B.X = BP.X;
			B.Y = BP.Y;
			B.Yaw = BP.Yaw;
			B.Half = 0.5 * Cut.Width;
			B.Foot = BP.Foot;
			B.Through = K % 2 == 0 ? 1 : -1;
			const auto T0 = std::chrono::steady_clock::now();
			const bool bTorn = Br.AddBreach(B, Rise, "earth");
			for (std::vector<double>& Out : Br.TakeCuts())
			{
				Dg.Cut(Out);
				GapCuts.push_back(std::move(Out));
			}
			TearMs = std::max(TearMs, Seconds(T0) * 1e3);
			if (!bTorn) continue;
			++Torn;
			const LandCrater::Field::Hole& H = Br.All().back();
			Gaps.push_back({ B.X, B.Y, B.Yaw, H.CutU, H.CutV });
			// the gap's floor at its middle: the field's level (the bank's earth gone), churned a few centimetres
			double Z = 0.0;
			const double Field0 = GC.HeightAt(B.X, B.Y) - GC.BankRise(B.X, B.Y);
			if (!Br.BreachFloor(B.X, B.Y, Z) || std::fabs(Z - Field0) > 0.15) ++FloorOff;
			WorstFloor = std::max(WorstFloor, std::fabs(Z - Field0));
			// her two tracks' way across the bank: what she drives on (the gap's floor in its cut, the ground drawn
			// beyond it) a step of 30 cm at most between 20 cm samples, and never 30 cm over the bare field
			const double Cy = std::cos(B.Yaw), Sy = std::sin(B.Yaw);
			for (const double U : { -1.1, 1.1 })
			{
				double Was = std::nan("");
				for (double V = -7.0; V <= 7.0 + 1e-9; V += 0.2)
				{
					const double X = B.X + U * Cy - V * Sy, Y = B.Y + U * Sy + V * Cy;
					double On = 0.0;
					if (!Br.BreachFloor(X, Y, On)) On = GC.HeightAt(X, Y);
					const double Bare = GC.HeightAt(X, Y) - GC.BankRise(X, Y);
					if (On - Bare > 0.3) { ++High; WorstHigh = std::max(WorstHigh, On - Bare); }
					if (!std::isnan(Was) && std::fabs(On - Was) > 0.3) ++Steep;
					if (!std::isnan(Was)) WorstStep = std::max(WorstStep, std::fabs(On - Was));
					Was = On;
				}
			}
		}
		// The ground left, as the dug holes' test reads it: the highest face of the tiles' parts over a point.
		const auto GroundAt = [&](double Px, double Py, double& OutZ, bool bUncut) -> bool
		{
			bool bAny = false;
			for (size_t Ti = 0; Ti < GC.Tiles().size(); ++Ti)
			{
				const LandField::Tile& Tile = GC.Tiles()[Ti];
				if (Px < Tile.X0 - 12.0 || Px > Tile.X1 + 12.0 || Py < Tile.Y0 - 12.0 || Py > Tile.Y1 + 12.0) continue;
				const bool bSplit = !bUncut && Dg.IsSplit(static_cast<int>(Ti));
				const int Parts = bSplit ? LandCrater::Dug::Split * LandCrater::Dug::Split : 1;
				for (int P = 0; P < Parts; ++P)
				{
					const LandField::Mesh& M = bSplit ? Dg.PartOf({ static_cast<int>(Ti), P }) : Tile.Near;
					for (size_t Tr = 0; Tr + 2 < M.Triangles.size(); Tr += 3)
					{
						const float* A = &M.Positions[M.Triangles[Tr] * 3];
						const float* Bv = &M.Positions[M.Triangles[Tr + 1] * 3];
						const float* C = &M.Positions[M.Triangles[Tr + 2] * 3];
						if (Px < std::min({ A[0], Bv[0], C[0] }) - 1e-4 || Px > std::max({ A[0], Bv[0], C[0] }) + 1e-4 || Py < std::min({ A[1], Bv[1], C[1] }) - 1e-4 || Py > std::max({ A[1], Bv[1], C[1] }) + 1e-4) continue;
						const double Ux = Bv[0] - A[0], Uy = Bv[1] - A[1], Vx = C[0] - A[0], Vy = C[1] - A[1];
						const double Den = Ux * Vy - Uy * Vx;
						if (std::fabs(Den) < 1e-9) continue;
						const double Wx = Px - A[0], Wy = Py - A[1];
						const double Su = (Wx * Vy - Wy * Vx) / Den, Tv = (Ux * Wy - Uy * Wx) / Den;
						if (Su < -1e-7 || Tv < -1e-7 || Su + Tv > 1.0 + 1e-7) continue;
						const double Z = A[2] + Su * (Bv[2] - A[2]) + Tv * (C[2] - A[2]);
						OutZ = bAny ? std::max(OutZ, Z) : Z;
						bAny = true;
					}
				}
			}
			return bAny;
		};
		// Round each gap's cut: just inside no ground left and a face to stand on; just outside the ground as it was,
		// and the step between the face inside and the ground outside small (at the bank's cut ends, the faces meet the
		// bank's own top; across it, the floor meets the field)
		long Inside = 0, InsideCovered = 0, InsideNoFace = 0, Outside = 0, OutsideOff = 0, Seams = 0, SeamSteps = 0;
		double WorstSeam = 0.0;
		for (const Gap& Gp : Gaps)
		{
			const double Cy = std::cos(Gp.Yaw), Sy = std::sin(Gp.Yaw);
			for (int Side = 0; Side < 4; ++Side)
			{
				for (double W = -0.9; W <= 0.9 + 1e-9; W += 0.15)
				{
					// (u, v of a point on the cut's edge and the way out of it)
					const double Eu = Side < 2 ? (Side == 0 ? -Gp.CutU : Gp.CutU) : W * Gp.CutU;
					const double Ev = Side < 2 ? W * Gp.CutV : (Side == 2 ? -Gp.CutV : Gp.CutV);
					const double Ou = Side == 0 ? -1.0 : Side == 1 ? 1.0 : 0.0, Ov = Side == 2 ? -1.0 : Side == 3 ? 1.0 : 0.0;
					const auto At = [&](double Du, double Dv, double& X, double& Y) { const double U = Eu + Du, V = Ev + Dv; X = Gp.X + U * Cy - V * Sy; Y = Gp.Y + U * Sy + V * Cy; };
					double Ix = 0.0, Iy = 0.0, Ox = 0.0, Oy = 0.0;
					At(-0.03 * Ou, -0.03 * Ov, Ix, Iy);
					At(0.03 * Ou, 0.03 * Ov, Ox, Oy);
					double Z = 0.0, Face = 0.0;
					++Inside;
					if (GroundAt(Ix, Iy, Z, false)) ++InsideCovered;
					if (!Br.TopAt(Ix, Iy, Face))
					{
						++InsideNoFace;
						if (std::getenv("LAND_FIELD_BREACHES")) std::printf("    no face just inside: gap at %.1f, %.1f, side %d, u %.2f v %.2f\n", Gp.X, Gp.Y, Side, Eu - 0.03 * Ou, Ev - 0.03 * Ov);
						continue;
					}
					if (Br.InCut(Ox, Oy)) continue;
					++Outside;
					double Left = 0.0, Was = 0.0;
					if (!GroundAt(Ox, Oy, Left, false) || !GroundAt(Ox, Oy, Was, true) || std::fabs(Left - Was) > 2e-3) { ++OutsideOff; continue; }
					// (the spoil heaped on her side may stand on the field over the floor: a heap, not a seam)
					++Seams;
					const double Step = Face - Left;
					WorstSeam = std::max(WorstSeam, std::fabs(Step));
					if (Step < -0.12 || Step > 0.5) ++SeamSteps;
				}
			}
		}
		// A body lies on the breach's face: nothing of its torn earth stands above TopAt.
		long Points = 0, Missed = 0, Under = 0;
		double WorstUnder = 0.0;
		const double Bary[3][3] = { { 1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0 }, { 0.7, 0.15, 0.15 }, { 0.15, 0.15, 0.7 } };
		for (int P = 0; P < Br.Patches(); ++P)
		{
			for (const LandField::Mesh& M : Br.PatchAt(P).Sections)
			{
				for (size_t Tr = 0; Tr + 2 < M.Triangles.size(); Tr += 3)
				{
					const float* A = &M.Positions[M.Triangles[Tr] * 3];
					const float* Bv = &M.Positions[M.Triangles[Tr + 1] * 3];
					const float* C = &M.Positions[M.Triangles[Tr + 2] * 3];
					for (const auto& Wt : Bary)
					{
						const double Px = Wt[0] * A[0] + Wt[1] * Bv[0] + Wt[2] * C[0], Py = Wt[0] * A[1] + Wt[1] * Bv[1] + Wt[2] * C[1], Pz = Wt[0] * A[2] + Wt[1] * Bv[2] + Wt[2] * C[2];
						++Points;
						double Top = 0.0;
						if (!Br.TopAt(Px, Py, Top))
						{
							if (std::getenv("LAND_FIELD_BREACHES") && Missed < 40)
								for (const LandCrater::Field::Hole& H : Br.All())
								{
									const double Dx = Px - H.X, Dy = Py - H.Y;
									if (Dx * Dx + Dy * Dy > 64.0) continue;
									const double Uu = Dx * std::cos(H.Yaw) + Dy * std::sin(H.Yaw), Vv = -Dx * std::sin(H.Yaw) + Dy * std::cos(H.Yaw);
									std::printf("    body point with no face at %.2f, %.2f, %.2f: u %.3f v %.3f (grid from %.2f, %.2f, %d by %d, out %.2f, through %d, triangle %zu)\n", Px, Py, Pz, Uu, Vv, H.U0, H.V0, H.NU, H.NV, H.Out, H.Through, Tr / 3);
								}
							++Missed;
							continue;
						}
						if (Top < Pz - 1e-3)
						{
							if (std::getenv("LAND_FIELD_BREACHES") && Under < 12) std::printf("    body point under the face at %.2f, %.2f: %.3f over %.3f (triangle %zu)\n", Px, Py, Pz, Top, Tr / 3);
							++Under;
							WorstUnder = std::max(WorstUnder, Pz - Top);
						}
					}
				}
			}
		}
		std::printf("  hedge cutters: %zu cuts laid (%.2f s); the bank at a cut %.2f m high at the least (%.2f where the way was opened), %d with a way through, %d trees in a gap, %d with no bank found; %d torn (%.2f ms the slowest), floor at the field's level within %.3f m (%d off), her tracks' way a step of %.3f m at most (%d over 30 cm, %d places over 30 cm above the field, worst %.2f); round the cuts %ld just inside, %ld with ground left, %ld with no face; %ld just outside, %ld off the ground; seams %ld, step %.3f m at most, %ld past -12 or +50 cm; a body on its face: %ld points, %ld with no face, %ld under it (worst %.4f m)\n",
			FC.Cuts.size(), LayS, LeastRise, OpenRise, Through, Treed, NoBank, Torn, TearMs, WorstFloor, FloorOff, WorstStep, Steep, High, WorstHigh, Inside, InsideCovered, InsideNoFace, Outside, OutsideOff, Seams, WorstSeam, SeamSteps, Points, Missed, Under, WorstUnder);
		Check(FC.Cuts.size() >= 4 && Standing == static_cast<int>(FC.Cuts.size()) && Through == 0 && Treed == 0, "a hedge cutter's cut: the hedge laid whole there, no way opened through it, no tree in the gap",
			Fmt("%.0f of %.0f standing, %.0f ways through, %.0f trees", Standing, static_cast<double>(FC.Cuts.size()), Through, Treed));
		Check(NoBank == 0 && Torn == static_cast<int>(FC.Cuts.size()) && FloorOff == 0 && Steep == 0 && High == 0 && TearMs < 20.0,
			"a breach torn through the bank: its floor the field's, her way through it no step over 30 cm, torn in under 20 ms",
			Fmt("%.0f torn, %.0f floors off, %.0f steps, %.0f high", Torn, FloorOff, Steep, High) + Fmt(", %.2f ms", TearMs));
		Check(InsideCovered == 0 && InsideNoFace == 0 && OutsideOff == 0 && SeamSteps == 0 && Missed == 0 && Under == 0,
			"a breach cuts the ground over its gap and nothing else, with a face to stand on wherever it is gone and no step at its seams",
			Fmt("%.0f inside with ground, %.0f with no face, %.0f outside off, %.0f seam steps", static_cast<double>(InsideCovered), static_cast<double>(InsideNoFace), static_cast<double>(OutsideOff), static_cast<double>(SeamSteps)) +
				Fmt(", %.0f body points off its face", static_cast<double>(Missed + Under)));
	}

	// A tank's marks (LandCrater::Ruts): Tigers and Shermans driven across the field lay their tracks' strips on the
	// ground: the strips' faded edges the ground's own colour, their pressed middles on the ground drawn (not under it),
	// the corn between a tank's tracks laid flat in a cornfield (and only there), nothing standing where she has not been;
	// cheap enough for every tank every frame.
	{
		LandCrater::Ruts R;
		// (the game's own heights: HeightAt, At's height alone)
		R.Begin([&G](double X, double Y) { return G.HeightAt(X, Y); }, [&G](double X, double Y) { return G.ColourAt(X, Y); }, LandCrater::Ruts::KindOn(G));
		R.Drawn = [&G](double X, double Y) { return G.DrawnZ(X, Y); };
		R.Lit = [&G](double X, double Y, double& NX, double& NY, double& NZ) { G.DrawnUp(X, Y, NX, NY, NZ); };
		R.Snow = G.SnowLying();
		const LandCrater::Ruts::KindFn Kind = LandCrater::Ruts::KindOn(G);
		uint64_t S = 0x7aac5ull;
		auto U = [&S]() { S = S * 6364136223846793005ull + 1442695040888963407ull; return static_cast<double>(S >> 11) / 9007199254740992.0; };
		struct Laid { double LX, LY, RX, RY, PX, PY, Apart, Width; LandCrater::Ruts::Under Mid; };
		std::vector<Laid> Pieces;
		std::map<int, int> ByKind;
		long Drives = 0;
		double DriveSeconds = 0.0;
		std::vector<double> DriveEach; // (each call's own time: the cost read without the machine's own pauses)
		for (int V = 0; V < 16; ++V)
		{
			const bool bTiger = V % 2 == 0;
			const double Apart = bTiger ? 2.83 : 2.108, Width = LandCrater::Ruts::TrackWidthOf(bTiger ? "Tiger" : "M4 Sherman", "tank");
			double X = 60.0 + U() * (F.Width() - 120.0), Y = 60.0 + U() * (F.Depth() - 120.0), Head = U() * 6.283, Turn = 0.0;
			double PX = 0.0, PY = 0.0;
			bool bHad = false;
			for (int K = 0; K < 1600; ++K) // (400 m at 0.25 m a frame: 5 m a second at 20 frames)
			{
				if (K % 80 == 0) Turn = (U() - 0.5) * 0.02;
				Head += Turn;
				X += 0.25 * std::cos(Head);
				Y += 0.25 * std::sin(Head);
				if (X < 20.0 || Y < 20.0 || X > F.Width() - 20.0 || Y > F.Depth() - 20.0) break;
				const double Nx = -std::sin(Head), Ny = std::cos(Head);
				const double LX = X + Nx * 0.5 * Apart, LY = Y + Ny * 0.5 * Apart, RX = X - Nx * 0.5 * Apart, RY = Y - Ny * 0.5 * Apart;
				const auto D0 = std::chrono::steady_clock::now();
				const bool bLaid = R.Drive(V, LX, LY, RX, RY, Width);
				const double Took = Seconds(D0);
				DriveSeconds += Took;
				DriveEach.push_back(Took);
				++Drives;
				if (bLaid && bHad)
				{
					const LandCrater::Ruts::Under Mid = Kind(0.5 * (X + PX), 0.5 * (Y + PY));
					Pieces.push_back({ LX, LY, RX, RY, PX, PY, Apart, Width, Mid });
					++ByKind[static_cast<int>(Mid)];
				}
				if (bLaid || !bHad) { PX = X; PY = Y; bHad = true; }
			}
		}
		// The strips' points: StripAcross at each of the piece's two ends, across her way edge, band, pressed, pressed,
		// band, edge.
		constexpr size_t Across = static_cast<size_t>(LandCrater::Ruts::StripAcross);
		auto Diff = [](const LandField::Rgb8& A, const LandField::Rgb8& B) { return std::abs(A.R - B.R) + std::abs(A.G - B.G) + std::abs(A.B - B.B); };
		auto DrawnTop = [&G](double X, double Y) {
			double Z = std::nan("");
			for (const LandField::Tile& C : G.Tiles())
				if (X >= C.X0 - 4.0 && X < C.X1 + 4.0 && Y >= C.Y0 - 4.0 && Y < C.Y1 + 4.0)
				{
					const double Q = MeshTop(C.Near, X, Y);
					if (!std::isnan(Q) && (std::isnan(Z) || Q > Z)) Z = Q;
				}
			return Z;
		};
		long Points = 0, Edges = 0, Tris = 0;
		int WorstEdge = 0;
		double EdgeOff = 0.0, WorstX = 0.0, WorstY = 0.0;
		std::vector<double> Over, Lit;
		// (the edge and the band no more alike than the band and the pressed strip: a feathered edge, not a stripe)
		double EdgeBand = 0.0, BandPress = 0.0;
		long Bands = 0;
		auto DrawnUp = [&G](double X, double Y, double Up[3]) {
			double Best = -1e30, Z = 0.0, Here[3];
			bool bAny = false;
			for (const LandField::Tile& C : G.Tiles())
				if (X >= C.X0 - 4.0 && X < C.X1 + 4.0 && Y >= C.Y0 - 4.0 && Y < C.Y1 + 4.0 && MeshUp(C.Near, X, Y, Z, Here) && Z > Best)
				{
					Best = Z;
					bAny = true;
					for (int K = 0; K < 3; ++K) Up[K] = Here[K];
				}
			return bAny;
		};
		for (int P = 0; P < R.Patches(); ++P)
			for (const LandField::Mesh& M : R.PatchAt(P).Sections)
			{
				const size_t N = M.Colours.size();
				Points += static_cast<long>(N);
				Tris += static_cast<long>(M.Triangles.size() / 3);
				for (size_t I = 0; I < N; ++I)
				{
					const size_t K = I % Across;
					const double Px = M.Positions[I * 3], Py = M.Positions[I * 3 + 1], Pz = M.Positions[I * 3 + 2];
					if (K == 0 || K == Across - 1)
					{
						const int D = Diff(M.Colours[I], G.ColourAt(Px, Py));
						EdgeOff += D;
						if (D > WorstEdge) { WorstEdge = D; WorstX = Px; WorstY = Py; }
						++Edges;
					}
					else if (K == 1 || K == Across - 2)
					{
						const size_t Edge_ = K == 1 ? I - 1 : I + 1, Press = K == 1 ? I + 1 : I - 1;
						EdgeBand += Diff(M.Colours[Edge_], M.Colours[I]);
						BandPress += Diff(M.Colours[I], M.Colours[Press]);
						++Bands;
					}
					else if (I % 37 == 2 && Over.size() < 2500)
					{
						const double Z = DrawnTop(Px, Py);
						if (!std::isnan(Z)) Over.push_back(Pz - Z);
					}
					double Up[3];
					if (I % 41 == 3 && Lit.size() < 2500 && DrawnUp(Px, Py, Up)) Lit.push_back(DegreesOff(M, I, Up));
				}
			}
		const double Buried = static_cast<double>(std::count_if(Over.begin(), Over.end(), [](double O) { return O < -0.002; })) / std::max<size_t>(1, Over.size());
		// Flat: between a tank's tracks in standing corn, and under each track; not between them on grass or plough, and
		// not 2.5 m beyond her outer edge (some few where two tanks' ways cross).
		int CornMid = 0, CornMidFlat = 0, OtherMid = 0, OtherMidFlat = 0, Under_ = 0, UnderFlat = 0, Beyond = 0, BeyondFlat = 0;
		for (const Laid& L : Pieces)
		{
			if (L.Mid == LandCrater::Ruts::Under::None || L.Mid == LandCrater::Ruts::Under::Street) continue;
			const double MX = 0.25 * (L.LX + L.RX) + 0.5 * L.PX, MY = 0.25 * (L.LY + L.RY) + 0.5 * L.PY;
			const double Ax = (L.LX - L.RX) / L.Apart, Ay = (L.LY - L.RY) / L.Apart; // (right to left, unit)
			const bool bMid = R.Flat(MX, MY);
			if (L.Mid == LandCrater::Ruts::Under::Corn) { ++CornMid; CornMidFlat += bMid; }
			else { ++OtherMid; OtherMidFlat += bMid; }
			const LandCrater::Ruts::Under Side_ = Kind(MX + Ax * 0.5 * L.Apart, MY + Ay * 0.5 * L.Apart);
			if (Side_ != LandCrater::Ruts::Under::None && Side_ != LandCrater::Ruts::Under::Street)
			{
				++Under_;
				UnderFlat += R.Flat(MX + Ax * 0.5 * L.Apart, MY + Ay * 0.5 * L.Apart);
			}
			const double Out = 0.5 * L.Apart + L.Width + 2.5;
			++Beyond;
			BeyondFlat += R.Flat(MX + Ax * Out, MY + Ay * Out);
		}
		const auto F0 = std::chrono::steady_clock::now();
		int FlatHits = 0;
		for (int K = 0; K < 100000; ++K)
		{
			const Laid& L = Pieces[static_cast<size_t>(K) % std::max<size_t>(1, Pieces.size())];
			FlatHits += R.Flat(L.LX + (K % 9 - 4) * 0.7, L.LY + (K % 7 - 3) * 0.7);
		}
		// (a call the machine paused in, swapping this test out for another, is not the marks' cost: the dearest 1 in 100
		// calls are left out of the mean the check reads; the whole mean is printed beside it)
		std::sort(DriveEach.begin(), DriveEach.end());
		double Kept = 0.0;
		const size_t KeepN = DriveEach.size() - DriveEach.size() / 100;
		for (size_t K = 0; K < KeepN; ++K) Kept += DriveEach[K];
		const double FlatUs = Seconds(F0) / 100000.0 * 1e6, DriveUs = Kept / std::max<double>(1.0, static_cast<double>(KeepN)) * 1e6;
		const double DriveAllUs = DriveSeconds / std::max(1L, Drives) * 1e6;
		std::printf("  track marks: %d pieces (corn %d, grass %d, earth %d, sand %d, a city's street %d, none %d) by 16 tanks, %ld points, %ld triangles; edges off the ground's colour by %.2f (worst %d); pressed strip over the drawn ground: 5%% %.3f, median %.3f, 95%% %.3f m, %.1f%% under it (%zu places); flat between the tracks in corn %d of %d, on grass or earth %d of %d, under a track %d of %d, 2.5 m beyond %d of %d; Drive %.2f us a frame, Flat %.2f us (%d)\n",
			R.Pieces(), ByKind[2], ByKind[1], ByKind[3], ByKind[4], ByKind[5], ByKind[0], Points, Tris, EdgeOff / std::max(1L, Edges), WorstEdge, Pctl(Over, 0.05), Pctl(Over, 0.5), Pctl(Over, 0.95), 100.0 * Buried, Over.size(),
			CornMidFlat, CornMid, OtherMidFlat, OtherMid, UnderFlat, Under_, BeyondFlat, Beyond, DriveUs, FlatUs, FlatHits);
		if (bRegion)
			Check(R.Pieces() > 2000, "tanks driven across the field leave their marks", Fmt("%.0f pieces", R.Pieces()));
		else if (G.SnowLying() > 0.0) // (under snow the grass is the snow's: marks in it, or on the grass where it shows)
			Check(R.Pieces() > 2000 && ByKind[1] + ByKind[3] > 100, "tanks driven across the field leave their marks in the snow",
				Fmt("%.0f pieces, %.0f in the snow or on grass through it", R.Pieces(), ByKind[1] + ByKind[3]));
		else if (F.Weather == "mud" || F.Rain > 0.0) // (the thaw, or rain (Field::Rain): a track tears the turf to mud, so none pressed on grass, all torn earth)
			Check(R.Pieces() > 2000 && ByKind[2] > 100 && ByKind[1] == 0 && ByKind[3] >= 1, F.Rain > 0.0 ? "tanks driven across the rain's wet field leave their marks in corn and torn earth, none pressed on grass" : "tanks driven across the thaw's field leave their marks in corn and torn earth, none pressed on grass",
				Fmt("%.0f pieces, %.0f in corn, %.0f torn earth, %.0f on grass", R.Pieces(), ByKind[2], ByKind[3], ByKind[1]));
		else
		Check(R.Pieces() > 2000 && (bCornStands ? ByKind[2] > 100 : ByKind[2] == 0) && ByKind[1] > 100, "tanks driven across the field leave their marks in corn and on grass",
			Fmt("%.0f pieces, %.0f in corn, %.0f on grass", R.Pieces(), ByKind[2], ByKind[1]));
		Check(EdgeOff / std::max(1L, Edges) < 0.5 && WorstEdge <= 3, "a track mark's edge is the ground's own colour", Fmt("off by %.2f, worst %.0f", EdgeOff / std::max(1L, Edges), WorstEdge) + (WorstEdge > 3 ? Fmt(" at %.2f, %.2f", WorstX, WorstY) : ""));
		const double Eb = EdgeBand / std::max(1L, Bands), Bp = BandPress / std::max(1L, Bands);
		std::printf("  track marks feathered and lit: edge to band %.1f, band to pressed %.1f summed RGB steps; normals off the drawn ground's by median %.2f, 95%% %.2f, worst %.2f degrees (%zu points)\n",
			Eb, Bp, Pctl(Lit, 0.5), Pctl(Lit, 0.95), Pctl(Lit, 1.0), Lit.size());
		// (the art director's cut 4, shot 07: "the track marks are hard-edged flat stripes")
		Check(Bands > 1000 && Eb > 4.0 && Bp > 4.0 && Lit.size() > 1000 && Pctl(Lit, 0.95) < 1.0, "a track mark feathers into the ground and is lit as the ground is, not a flat stripe",
			Fmt("edge to band %.1f, band to pressed %.1f, lit 95%% %.2f degrees off", Eb, Bp, Pctl(Lit, 0.95)));
		Check(Over.size() > (bCity ? 300u : 1000u) && Buried < (bCity ? 0.05 : 0.03) && Pctl(Over, 0.95) < 0.12, "a track mark lies on the ground drawn, not under it",
			Fmt("%.1f%% under, 95%% %.3f m over, %zu points measured", 100.0 * Buried, Pctl(Over, 0.95), Over.size()));
		// (a river of water keeps the corn off its banks, so fewer of these tanks' ways cross any)
		const int CornLeast = G.WaterSheet().Empty() ? 50 : 20;
		Check((((bRegion || !bCornStands) && CornMid == 0) || (CornMid > CornLeast && CornMidFlat >= CornMid * 0.98)) && OtherMid > 50 && OtherMidFlat <= OtherMid * 0.03 && UnderFlat >= Under_ * 0.98 && BeyondFlat <= Beyond * 0.03,
			"the corn between a tank's tracks lies flat, and only there", Fmt("corn %.0f of %.0f, grass %.0f of %.0f, ", CornMidFlat, CornMid, OtherMidFlat, OtherMid) + Fmt("under %.0f of %.0f, beyond %.0f of ", UnderFlat, Under_, BeyondFlat) + Fmt("%.0f", Beyond));
		// (on the steppe most of the ground is standing corn, so nearly every piece lays its flattened strip as well: a
		// little more a frame, still a quarter of a millisecond for forty tanks)
		const double DriveMost = bSteppe ? 7.0 : 5.0;
		Check(DriveUs < DriveMost && FlatUs < 3.0, "marks cheap enough for every tank every frame", Fmt("Drive %.2f us (%.2f with the dearest 1 in 100), Flat %.2f us", DriveUs, DriveAllUs, FlatUs));
	}

	// A long fight's marks (Ruts::Fine, Ruts::Room): past the first ones a tank that runs straight on draws her last piece
	// out, and the oldest make room for the newest, so the marks never end part way through a battle (24 December: at the
	// guard every tank left off marking the ground at once). The same marks laid short and thriftily, side by side.
	{
		LandCrater::Ruts Short, Long, Few;
		for (LandCrater::Ruts* R : { &Short, &Long, &Few })
		{
			R->Begin([&G](double X, double Y) { return G.HeightAt(X, Y); }, [&G](double X, double Y) { return G.ColourAt(X, Y); }, LandCrater::Ruts::KindOn(G));
			R->Drawn = [&G](double X, double Y) { return G.DrawnZ(X, Y); };
			R->Lit = [&G](double X, double Y, double& NX, double& NY, double& NZ) { G.DrawnUp(X, Y, NX, NY, NZ); };
			R->Snow = G.SnowLying();
		}
		Long.Fine = Few.Fine = 0;
		Few.Room = 1200;
		// (as if the fight were long: Step more for each Fine again, so the longest from the first)
		uint64_t S = 0x31ffull;
		auto U = [&S]() { S = S * 6364136223846793005ull + 1442695040888963407ull; return static_cast<double>(S >> 11) / 9007199254740992.0; };
		const LandCrater::Ruts::KindFn Kind = LandCrater::Ruts::KindOn(G);
		int Most = 0, Marked = 0, MarkedFlat = 0, Fresh = 0, FreshLaid = 0;
		// (whether a strip lies within half a metre of a point)
		const auto Lies = [](const LandCrater::Ruts& R, double X, double Y) {
			for (int P = 0; P < R.Patches(); ++P)
			{
				if (std::fabs((R.PatchAt(P).I + 0.5) * LandCrater::Ruts::PatchSize - X) > 45.0 || std::fabs((R.PatchAt(P).J + 0.5) * LandCrater::Ruts::PatchSize - Y) > 45.0) continue;
				for (const LandField::Mesh& M : R.PatchAt(P).Sections)
					if (!std::isnan(MeshTop(M, X, Y))) return true;
			}
			return false;
		};
		for (int V = 0; V < 24; ++V)
		{
			double X = 80.0 + U() * (F.Width() - 160.0), Y = 80.0 + U() * (F.Depth() - 160.0), Head = U() * 6.283, Turn = 0.0;
			for (int K = 0; K < 1200; ++K)
			{
				// (straight for 40 m, then a bend)
				if (K % 160 == 0) Turn = 0.0;
				if (K % 160 == 120) Turn = (U() - 0.5) * 0.04;
				Head += Turn;
				X += 0.25 * std::cos(Head);
				Y += 0.25 * std::sin(Head);
				if (X < 20.0 || Y < 20.0 || X > F.Width() - 20.0 || Y > F.Depth() - 20.0) break;
				const double Nx = -std::sin(Head) * 1.2, Ny = std::cos(Head) * 1.2;
				for (LandCrater::Ruts* R : { &Short, &Long, &Few }) R->Drive(V, X + Nx, Y + Ny, X - Nx, Y - Ny, 0.45);
				Most = std::max(Most, Few.Pieces());
				if (K % 50 == 49)
				{
					// (2 m behind her: marked, whoever drove before her; and in the thrifty way as flat as in the other)
					const double Bx = X - 2.0 * std::cos(Head) + Nx, By = Y - 2.0 * std::sin(Head) + Ny;
					Marked += Short.Flat(Bx, By);
					MarkedFlat += Short.Flat(Bx, By) && Long.Flat(Bx, By);
					if (Lies(Short, Bx, By)) { ++Fresh; FreshLaid += Lies(Few, Bx, By) && Lies(Long, Bx, By); }
				}
			}
		}
		// The middle of each pressed strip's triangles over the ground: what a long strip across a rise would sink under, or a
		// dip leave hanging, first.
		struct Lie
		{
			long Tris = 0, All = 0, Under = 0, Over = 0;
		};
		const auto LieOf = [&G](const LandCrater::Ruts& R) {
			Lie L;
			for (int P = 0; P < R.Patches(); ++P)
				for (const LandField::Mesh& M : R.PatchAt(P).Sections)
				{
					L.Tris += static_cast<long>(M.Triangles.size() / 3);
					for (size_t I = 0; I + 2 < M.Triangles.size(); I += 3)
					{
						const size_t A = M.Triangles[I] * 3, B = M.Triangles[I + 1] * 3, C = M.Triangles[I + 2] * 3;
						if (M.Triangles[I] % 6 != 2) continue;
						const double Off = (M.Positions[A + 2] + M.Positions[B + 2] + M.Positions[C + 2]) / 3.0
							- G.HeightAt((M.Positions[A] + M.Positions[B] + M.Positions[C]) / 3.0, (M.Positions[A + 1] + M.Positions[B + 1] + M.Positions[C + 1]) / 3.0);
						++L.All;
						L.Under += Off < -0.002;
						L.Over += Off > 0.08;
					}
				}
			return L;
		};
		const Lie A0 = LieOf(Short), A1 = LieOf(Long);
		std::printf("  a long fight's marks: %d pieces laid short (%ld triangles, %ld of %ld middles under the ground, %ld over 8 cm), %d drawn out %lld times (%ld triangles, %ld of %ld under, %ld over); "
			"with room for %d: the most %d, %lld given up; behind a tank %d of %d places marked\n", Short.Pieces(), A0.Tris, A0.Under, A0.All, A0.Over, Long.Pieces(), static_cast<long long>(Long.DrawnOut()), A1.Tris,
			A1.Under, A1.All, A1.Over, Few.Room, Most, static_cast<long long>(Few.GivenUp()), FreshLaid, Fresh);
		Check(Long.Pieces() < Short.Pieces() * 0.85 && Long.DrawnOut() > 300, "a tank running straight on draws her marks out", Fmt("%.0f pieces for %.0f", Long.Pieces(), Short.Pieces()));
		Check(Most <= Few.Room && Few.GivenUp() > 0 && Fresh > 100 && FreshLaid == Fresh && MarkedFlat >= Marked * 0.99, "the marks never end: the newest are laid, the oldest make room",
			Fmt("%.0f of %.0f places behind a tank marked, %.0f of ", FreshLaid, Fresh, MarkedFlat) + Fmt("%.0f flat", Marked));
		// (the same metres of track, so counted against the short pieces' own: they cross the same banks and ditches)
		Check(A1.All > 1000 && A1.Under <= A0.Under + A0.All / 100 && A1.Over <= A0.Over + A0.All / 100, "a mark drawn out lies on the ground as well as the short ones",
			Fmt("%.0f under and %.0f over, the short ones ", A1.Under, A1.Over) + Fmt("%.0f and %.0f", A0.Under, A0.Over));
	}

	// The marks as real prints (Ruts::bPrints, "trackprints"): the very pieces the painted marks have, each point with its
	// mark and its place on it, the ground's own paint on every one, the links counted on along her track without a break.
	{
		LandCrater::Ruts Painted, Printed;
		const LandCrater::Ruts::KindFn Kind = LandCrater::Ruts::KindOn(G);
		for (LandCrater::Ruts* R : { &Painted, &Printed })
		{
			R->Begin([&G](double X, double Y) { return G.HeightAt(X, Y); }, [&G](double X, double Y) { return G.ColourAt(X, Y); }, Kind);
			R->Drawn = [&G](double X, double Y) { return G.DrawnZ(X, Y); };
			R->Lit = [&G](double X, double Y, double& NX, double& NY, double& NZ) { G.DrawnUp(X, Y, NX, NY, NZ); };
			R->Snow = G.SnowLying();
		}
		Printed.bPrints = true;
		const std::pair<const char*, const char*> Who[4] = { { "Panzer IV", "tank" }, { "T-34", "tank" }, { "M4 Sherman", "tank" }, { "Opel Blitz", "truck" } };
		for (int V = 0; V < 12; ++V)
		{
			const auto& Her = Who[V % 4];
			const double Width = LandCrater::Ruts::TrackWidthOf(Her.first, Her.second);
			double X = F.Width() * (0.2 + 0.05 * V), Y = F.Depth() * (0.15 + 0.06 * V), Head = 0.9 * V;
			for (int K = 0; K < 900; ++K)
			{
				Head += 0.012 * std::sin(0.01 * K + V);
				X += 0.25 * std::cos(Head);
				Y += 0.25 * std::sin(Head);
				if (X < 20.0 || Y < 20.0 || X > F.Width() - 20.0 || Y > F.Depth() - 20.0) break;
				const double Nx = -std::sin(Head) * 1.2, Ny = std::cos(Head) * 1.2;
				for (LandCrater::Ruts* R : { &Painted, &Printed }) R->Drive(V, X + Nx, Y + Ny, X - Nx, Y - Ny, Width, LandCrater::Ruts::PrintOf(Her.first, Her.second));
			}
		}
		const auto Diff3 = [](const LandField::Rgb8& A, const LandField::Rgb8& B) { return std::abs(A.R - B.R) + std::abs(A.G - B.G) + std::abs(A.B - B.B); };
		long Points = 0, Told = 0, Tint = 0, Kinds = 0, Codes = 0, Broken = 0, Pieces = 0, Carried = 0, Tris[2] = {}, Seen[6] = {};
		constexpr size_t Across = static_cast<size_t>(LandCrater::Ruts::StripAcross);
		for (int Of = 0; Of < 2; ++Of)
		{
			const LandCrater::Ruts& R = Of ? Printed : Painted;
			for (int P = 0; P < R.Patches(); ++P)
				for (const LandField::Mesh& M : R.PatchAt(P).Sections)
				{
					Tris[Of] += static_cast<long>(M.Tris());
					if (!Of)
					{
						Told += static_cast<long>(M.Marks.size() + M.Uvs.size()); // (a painted mark says nothing)
						continue;
					}
					Points += static_cast<long>(M.Points());
					Told += M.Marks.size() == M.Points() && M.Uvs.size() == 2 * M.Points() ? 0 : 1;
					for (size_t A = 0; Told == 0 && A + 2 * Across <= M.Points(); A += 2 * Across)
					{
						const size_t B = A + Across;
						// (24 + the print: on sand, gravel or bare stone; 28 + it: on a street's setts under snow)
						const bool bSetts = M.Marks[A] >= 8 * 28 && M.Marks[A] != 255, bSand = !bSetts && M.Marks[A] >= 8 * 24 && M.Marks[A] != 255;
						const int Code = M.Marks[A], Ground = bSetts ? 3 : bSand ? 2 : (Code / 8) % 4, What = bSetts ? Code / 8 - 28 : bSand ? Code / 8 - 24 : Code / 32;
						if (Code == 255) continue;
						if (What == LandCrater::Ruts::Churned) // (none turns on the spot here: the dirt carried onto a city's street)
						{
							++Carried;
							continue;
						}
						++Pieces;
						Seen[std::min(What, 5)]++;
						Codes += Code % 8 != 4 || M.Marks[B] != Code || M.Marks[B + Across - 1] != Code;
						const double MX = 0.25 * (M.Positions[(A + 2) * 3] + M.Positions[(A + 3) * 3] + M.Positions[(B + 2) * 3] + M.Positions[(B + 3) * 3]);
						const double MY = 0.25 * (M.Positions[(A + 2) * 3 + 1] + M.Positions[(A + 3) * 3 + 1] + M.Positions[(B + 2) * 3 + 1] + M.Positions[(B + 3) * 3 + 1]);
						const LandCrater::Ruts::Under Mid = Kind(MX, MY);
						Kinds += What != LandCrater::Ruts::Mat && Ground != 3 && (Mid == LandCrater::Ruts::Under::Corn) != (Ground == 1);
						Kinds += Ground != 3 && (Mid == LandCrater::Ruts::Under::Sand) != bSand;
						for (size_t K = 0; K < 2 * Across; ++K)
						{
							const LandField::Rgb8 Own = G.ColourAt(M.Positions[(A + K) * 3], M.Positions[(A + K) * 3 + 1]);
							Tint += Diff3(Own, M.Colours[A + K]) > 6;
						}
						if (What < LandCrater::Ruts::Mat)
						{
							const double Long = std::hypot(0.5 * (M.Positions[(B + 2) * 3] + M.Positions[(B + 3) * 3] - M.Positions[(A + 2) * 3] - M.Positions[(A + 3) * 3]),
								0.5 * (M.Positions[(B + 2) * 3 + 1] + M.Positions[(B + 3) * 3 + 1] - M.Positions[(A + 2) * 3 + 1] - M.Positions[(A + 3) * 3 + 1]));
							Broken += std::fabs((M.Uvs[B * 2 + 1] - M.Uvs[A * 2 + 1]) * LandCrater::Ruts::LinkOf(What) - Long) > 0.03 || !(M.Uvs[A * 2] < -2.0 && M.Uvs[(A + Across - 1) * 2] > 2.0);
						}
					}
				}
		}
		std::printf("  the marks as prints: %ld pieces (%ld with bars, %ld a waffle, %ld chevrons, %ld a tyre's), %ld triangles for the painted ones' %ld; points off the ground's paint %ld of %ld\n",
			Pieces, Seen[0], Seen[1], Seen[2], Seen[3], Tris[1], Tris[0], Tint, Points);
		Check(Told == 0 && Pieces > 1000 && Seen[0] && Seen[1] && Seen[2] && Seen[3], "every point of a print says its mark and its place on it, a painted mark's none", Fmt("%.0f pieces", static_cast<double>(Pieces)));
		if (Carried > 0) std::printf("  at a city's kerbs %ld patches of dirt carried onto the setts\n", Carried);
		Check(Tris[1] - 10 * Carried == Tris[0] && Carried <= Pieces / 5, "a print takes no triangle more than the painted mark", Fmt("%.0f for %.0f", static_cast<double>(Tris[1]), static_cast<double>(Tris[0])) + Fmt(", %.0f patches at a kerb", static_cast<double>(Carried)));
		Check(Codes == 0 && Broken == 0, "one mark a piece, and its links as many as its metres hold", Fmt("%.0f and %.0f wrong", static_cast<double>(Codes), static_cast<double>(Broken)));
		Check(Kinds <= Pieces / 50, "a print knows corn from grass and earth", Fmt("%.0f of %.0f wrong", static_cast<double>(Kinds), static_cast<double>(Pieces)));
		Check(Tint <= Points / 200, "a print carries the ground's own paint", Fmt("%.0f of %.0f points off", static_cast<double>(Tint), static_cast<double>(Points)));
	}

	// What a track throws up beside it lies behind her (Ruts::LipFrom): she drives 60 m, stands, and the lips under her are as
	// narrow as her track; behind her they are whole, and two strips that meet are as wide as one another there.
	{
		constexpr double Width = 0.5, Behind = 1.8, From = 40.0;
		constexpr size_t Across = static_cast<size_t>(LandCrater::Ruts::StripAcross);
		LandCrater::Ruts R;
		R.Begin([](double X, double Y) { return 0.02 * X + 0.01 * Y; }, [](double, double) { return LandField::Rgb8{ 200, 200, 204 }; }, [](double, double) { return LandCrater::Ruts::Under::Grass; });
		R.bPrints = true;
		R.Snow = 1.0;
		double X = From;
		for (; X < From + 60.0; X += 0.25) R.Drive(0, X, 101.3, X, 98.7, Width, LandCrater::Ruts::Bars, Behind);
		const double Whole = LandCrater::Ruts::PrintRim * Width;
		double Under = 0.0, Heap = 0.0, Least = 1e9, First = 1e9, FirstX = 1e9;
		long Apart = 0, Ends = 0;
		std::vector<std::array<double, 4>> Met; // (an end's place, its width, its lip over its floor)
		for (int P = 0; P < R.Patches(); ++P)
			for (const LandField::Mesh& M : R.PatchAt(P).Sections)
				for (size_t E = 0; E + Across <= M.Points(); E += Across, ++Ends)
				{
					const float* const At = &M.Positions[E * 3];
					const double Ex = At[0], Wide = std::fabs(At[1] - At[(Across - 1) * 3 + 1]), Side = At[1] > 100.0f ? 1.0 : -1.0;
					const double Lip = At[3 + 2] - (0.02 * At[3] + 0.01 * At[3 + 1]) - (At[6 + 2] - (0.02 * At[6] + 0.01 * At[6 + 1]));
					if (Ex > X - 1.45) { Under = std::max(Under, Wide); Heap = std::max(Heap, Lip); }
					if (Ex < X - Behind - LandCrater::Ruts::LipOver - LandCrater::Ruts::Step && Ex > From + 0.5) Least = std::min(Least, Wide);
					if (Ex < FirstX) { FirstX = Ex; First = Wide; }
					for (const std::array<double, 4>& O : Met) Apart += O[0] == Side && std::fabs(O[1] - Ex) < 0.01 && (std::fabs(O[2] - Wide) > 0.002 || std::fabs(O[3] - Lip) > 0.002);
					Met.push_back({ Side, Ex, Wide, Lip });
				}
		std::printf("  a print's lip: %ld ends; under her a strip of %.2f m, a heap of %.3f m; behind her %.2f m of %.2f; at the mark's first end %.2f m\n", Ends, Under, Heap, Least, Whole, First);
		Check(Ends > 150 && Under < 1.2 * Width && Heap < 0.012, "no heap of snow or earth lies beside the track she stands on", Fmt("%.2f m wide, %.3f m high", Under, Heap));
		Check(std::fabs(Least - Whole) < 0.01, "behind her the lip is whole", Fmt("%.2f of %.2f m", Least, Whole));
		Check(Apart == 0, "two strips that meet are as wide and as high there", Fmt("%.0f do not", static_cast<double>(Apart)));
		Check(First < 1.2 * Width, "a mark begins as narrow as her track, not at a straight cut", Fmt("%.2f m", First));
	}

	// One mark is one band: where two of its strips meet they lie at one height, however many machines drive at once (each
	// piece has its own height, and a step of a centimetre between two showed the snow under it as a pale line across her
	// track). And at a city's street a mark ends in the yard's dirt on the setts, or runs on where snow lies on them.
	{
		constexpr double Width = 0.5, From = 40.0, Kerb = 60.0, Over = 72.0;
		constexpr size_t Across = static_cast<size_t>(LandCrater::Ruts::StripAcross);
		for (const bool bSnow : { true, false })
		{
			LandCrater::Ruts R;
			R.Begin([](double, double) { return 0.0; }, [](double, double) { return LandField::Rgb8{ 150, 140, 120 }; },
				[](double X, double) { return X > Kerb && X < Over ? LandCrater::Ruts::Under::Street : LandCrater::Ruts::Under::Sand; });
			R.bPrints = true;
			R.Snow = bSnow ? 1.0 : 0.0;
			for (double X = From; X < From + 60.0; X += 0.25)
				for (int V = 0; V < 12; ++V) R.Drive(V, X, 101.3 + 20.0 * V, X, 98.7 + 20.0 * V, Width, LandCrater::Ruts::Bars, 1.8);
			long Ends = 0, Stepped = 0, Dirt = 0, OnStreet = 0, FarDirt = 0;
			double Highest = 0.0, Lowest = 1e9;
			std::vector<std::array<double, 3>> Met; // (an end's place and its floor's height)
			for (int P = 0; P < R.Patches(); ++P)
				for (const LandField::Mesh& M : R.PatchAt(P).Sections)
					for (size_t A = 0; A + 2 * Across <= M.Points(); A += 2 * Across)
					{
						const bool bDirt = (M.Marks[A] >= 8 * 24 ? M.Marks[A] / 8 - 24 : M.Marks[A] / 32) == LandCrater::Ruts::Churned;
						const float* const At = &M.Positions[(A + 2) * 3];
						const float* const To = &M.Positions[(A + Across + 2) * 3];
						if (bDirt)
						{
							++Dirt;
							const double Mid = 0.5 * (static_cast<double>(At[0]) + To[0]);
							FarDirt += std::min(std::fabs(Mid - Kerb), std::fabs(Mid - Over)) > LandCrater::Ruts::Step;
							continue;
						}
						OnStreet += 0.5 * (At[0] + To[0]) > Kerb && 0.5 * (At[0] + To[0]) < Over;
						for (const float* const E : { At, To })
						{
							++Ends;
							Highest = std::max(Highest, static_cast<double>(E[2]));
							Lowest = std::min(Lowest, static_cast<double>(E[2]));
							for (const std::array<double, 3>& O : Met) Stepped += std::fabs(O[0] - E[0]) < 0.01 && std::fabs(O[1] - E[1]) < 0.01 && std::fabs(O[2] - E[2]) > 0.0005;
							Met.push_back({ E[0], E[1], E[2] });
						}
					}
			std::printf("  marks that meet%s: %ld ends, %.1f to %.1f mm up, %ld with a step; over a street %ld strips, %ld patches of dirt at its kerbs\n", bSnow ? " in snow" : "", Ends, 1000.0 * Lowest, 1000.0 * Highest, Stepped, OnStreet, Dirt);
			Check(Ends > 1000 && Highest - Lowest > 0.01 && Stepped == 0, "two strips of one mark meet at one height", Fmt("%.0f of %.0f ends with a step", static_cast<double>(Stepped), static_cast<double>(Ends)));
			Check(bSnow ? OnStreet > 200 && Dirt == 0 : OnStreet == 0 && Dirt == 48 && FarDirt == 0, "a mark stops at a street's kerb in the dirt she carries onto it, and runs on over snow",
				Fmt("%.0f strips, %.0f patches", static_cast<double>(OnStreet), static_cast<double>(Dirt)));
		}
	}

	if (Argc >= 3)
	{
		const auto P0 = std::chrono::steady_clock::now();
		LandFieldPicture::Sky Sk;
		if (const Json* S = Rec.Get("sky"))
		{
			Sk.Hour = S->Num("hour", Sk.Hour);
			Sk.Cover = S->Num("cover", Sk.Cover);
			Sk.Base = S->Num("base", Sk.Base);
			if (const Json* L = S->Get("latLon"); L && L->A.size() == 2)
			{
				Sk.Lat = L->A[0].N;
				Sk.Lon = L->A[1].N;
			}
		}
		Sk.Day = 15 + static_cast<int>((F.Month - 1) * 30.44); // the middle of the battle's month
		if (std::getenv("LAND_FIELD_LATLON"))
		{
			Sk.Lat = F.Lat;
			Sk.Lon = F.Lon;
			Sk.Zone = std::round(F.Lon / 15.0) + 1.0; // (the armies' clocks: an hour ahead of the sun's zone, as they mostly kept)
		}
		// (the look's own air where its ground is not the bocage's: LandScape::AirOf, as the game sets its haze; the field's
		// place, month and trials, the east's summer its own on trial "eastgold")
		const LandScape::Air Air = LandScape::AirOf(LandScape::LookOf(G.AirWord()), G.SnowLying(), F.Lat, F.Lon, F.Month, F.Trial);
		if (Air.bSet)
		{
			const double Bocage[3] = { 0.62, 0.66, 0.70 };
			for (int C = 0; C < 3; ++C) Sk.HazeTint[C] = Air.HazeInk[C] / Bocage[C];
			Sk.HazeThick = Air.HazeDensity / 0.0069;
			if (Air.Cover >= 0.0) Sk.Cover = Air.Cover;
		}
		Sk.HazeThick *= G.HazeShare();
		std::printf("look laid: %s, snow %.2f%s\n", G.LookWord(), G.SnowLying(), Air.bSet ? Fmt(", haze %.2f %.2f %.2f x%.2f", Air.HazeInk[0], Air.HazeInk[1], Air.HazeInk[2], Sk.HazeThick).c_str() : "");
		if (bFallAsked)
		{
			// (the game's pick once the field is laid, its snow known: LandBattle's PickWeather; the day as HideTheTable lays it)
			FallAsked.SnowLying = G.SnowLying();
			FallAsked.Look = G.LookWord();
			// (LAND_FIELD_DAY_SET="day.snow.sky_dimmer=0.3,...": numbers over the pick's and the day's standing ones, as
			// land-weather.json's over the game's)
			std::map<std::string, double> DayAsked;
			if (const char* Set = std::getenv("LAND_FIELD_DAY_SET"))
			{
				const std::string SetText = Set;
				for (size_t At = 0; At < SetText.size();)
				{
					const size_t End = std::min(SetText.find(',', At), SetText.size()), Eq = SetText.find('=', At);
					if (Eq < End) DayAsked[SetText.substr(At, Eq - At)] = std::atof(SetText.substr(Eq + 1, End - Eq - 1).c_str());
					At = End + 1;
				}
			}
			const LandWeather::Weather W = LandWeather::Pick(FallAsked, [&DayAsked](const char* Path, double& Out)
			{
				const auto It = DayAsked.find(Path);
				if (It == DayAsked.end()) return false;
				Out = It->second;
				return true;
			});
			std::printf("falling: %s", W.Why.c_str());
			if (W.Kind != WeatherFall::Kind::None) std::printf(" (%s at %.2f, the haze x%.2f, the light x%.2f, the ground %.2f wet)", WeatherFall::NameOf(W.Kind), W.Strength, W.HazeTimes, W.LightTimes, F.Rain);
			std::printf("\n");
			if (W.Kind != WeatherFall::Kind::None)
			{
				Sk.Overcast = 1.0;
				Sk.HazeTimes = W.HazeTimes;
				Sk.HazeToward = W.HazeToward;
				for (int C = 0; C < 3; ++C) Sk.FallHaze[C] = W.HazeInk[C];
				Sk.LightTimes = W.LightTimes;
				Sk.SkyTimes = W.SkyTimes;
				Sk.DomeTimes = W.DomeTimes;
				WeatherFallPicture::Asked Drops;
				Drops.Kind = W.Kind;
				Drops.Strength = W.Strength;
				Drops.InkOverHaze = W.InkOverHaze;
				Drops.Seed = F.Seed;
				if (const Json* Sky = Rec.Get("sky"))
					if (const Json* Wind = Sky->Get("wind"); Wind && Wind->A.size() == 2)
					{
						Drops.WindX = Wind->A[0].N;
						Drops.WindY = Wind->A[1].N;
					}
				// (LAND_FIELD_FALL_HIDE: the same day without its drops, to measure what they add)
				// (LAND_FIELD_FALL_SET="strength_alpha=0.2,rain.near.alpha=0.3": numbers over the drops' standing ones, as the
				// game's -TheaterFxSet=fall.... over land-weather.json's)
				WeatherFall::Recipe Recipe = WeatherFall::Recipe::Standing();
				if (const char* Set = std::getenv("LAND_FIELD_FALL_SET"))
				{
					std::map<std::string, double> Asked;
					const std::string SetText = Set;
					for (size_t At = 0; At < SetText.size();)
					{
						const size_t End = std::min(SetText.find(',', At), SetText.size()), Eq = SetText.find('=', At);
						if (Eq < End) Asked[SetText.substr(At, Eq - At)] = std::atof(SetText.substr(Eq + 1, End - Eq - 1).c_str());
						At = End + 1;
					}
					Recipe.ReadOver([&Asked](const char* Path, double& Out)
					{
						const auto It = Asked.find(Path);
						if (It == Asked.end()) return false;
						Out = It->second;
						return true;
					});
				}
				if (!std::getenv("LAND_FIELD_FALL_HIDE")) Sk.Over = WeatherFallPicture::Over(Recipe, Drops);
			}
		}
		if (!LandFieldPicture::Paint(G, F, Sk, Key, Argv[2])) ++Failures;
		std::printf("pictures painted in %.1f s\n", Seconds(P0));
	}
	std::printf("%s\n", Failures ? "SOME CHECKS FAILED" : "all checks passed");
	return Failures ? 1 : 0;
}
