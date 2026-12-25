// The campaign map's towns (release 2: tc.Map.TrueTowns) without the engine: builds the game's own Township and Civic, cut
// out of CampaignMiniatures.cpp by cut.py, on the stand-ins of Tools/true_land/shim, runs them for every manner of building,
// size of town and gift, and counts faults.
//   town_test             the checks of the painted towns
//   town_test <out file>  every town with its paint off, written point by point: run.sh compares it with an older version's

#include "engine.h"

int32 Warned = 0;
std::string Words;
bool bMaterialsMade = true;

// ---- the rest of the engine's sums that the towns use
template <class T> using TFunction = std::function<T>;
template <class T> using TFunctionRef = std::function<T>;
inline FVector operator-(const FVector& A) { return { -A.X, -A.Y, -A.Z }; }
inline FVector operator*(double S, const FVector& A) { return A * S; }
inline FVector operator*(const FVector& A, const FVector& B) { return { A.X * B.X, A.Y * B.Y, A.Z * B.Z }; }
inline FVector operator/(const FVector& A, double S) { return A * (1.0 / S); }
inline FVector& operator+=(FVector& A, const FVector& B) { return A = A + B; }
inline FVector& operator-=(FVector& A, const FVector& B) { return A = A - B; }
inline double operator|(const FVector& A, const FVector& B) { return FVector::DotProduct(A, B); }
inline FVector2D operator-(const FVector2D& A) { return { -A.X, -A.Y }; }
inline FVector2D& operator+=(FVector2D& A, const FVector2D& B) { return A = A + B; }
inline FVector2D& operator*=(FVector2D& A, double S) { return A = A * S; }
inline double operator|(const FVector2D& A, const FVector2D& B) { return FVector2D::DotProduct(A, B); }
inline double operator^(const FVector2D& A, const FVector2D& B) { return A.X * B.Y - A.Y * B.X; }
struct FRotator
{
	double Pitch, Yaw, Roll;
	FRotator(double InPitch, double InYaw, double InRoll) : Pitch(InPitch), Yaw(InYaw), Roll(InRoll) {}
	static double NormalizeAxis(double Angle)
	{
		Angle = std::fmod(Angle, 360.0);
		Angle += Angle < 0.0 ? 360.0 : 0.0;
		return Angle > 180.0 ? Angle - 360.0 : Angle;
	}
	FVector RotateVector(const FVector& V) const
	{
		const double P = FMath::DegreesToRadians(Pitch), Y = FMath::DegreesToRadians(Yaw), R = FMath::DegreesToRadians(Roll);
		const double SP = std::sin(P), CP = std::cos(P), SY = std::sin(Y), CY = std::cos(Y), SR = std::sin(R), CR = std::cos(R);
		return FVector(CP * CY, CP * SY, SP) * V.X + FVector(SR * SP * CY - CR * SY, SR * SP * SY + CR * CY, -SR * CP) * V.Y + FVector(-(CR * SP * CY + SR * SY), CY * SR - CR * SP * SY, CR * CP) * V.Z;
	}
};
struct FQuat
{
	FRotator Turn;
	explicit FQuat(const FRotator& From) : Turn(From) {}
	FVector RotateVector(const FVector& V) const { return Turn.RotateVector(V); }
};
template <class TDo> struct TOnExit { TDo Do; ~TOnExit() { Do(); } };
struct FOnExit { template <class TDo> TOnExit<TDo> operator+(TDo Do) { return { Do }; } };
#define EXIT_NAME_2(A, B) A##B
#define EXIT_NAME(A, B) EXIT_NAME_2(A, B)
#define ON_SCOPE_EXIT const auto EXIT_NAME(Exit_, __LINE__) = FOnExit() + [&]()

#include "Campaign/GrandCity.h"
#include "Campaign/MapTowns.h"
#include "Campaign/StreetLife.h"

struct FMiniatureMesh
{
	TArray<FVector> Vertices, Normals;
	TArray<int32> Triangles;
	TArray<FColor> Colors;
	TArray<FVector>* Windows = nullptr;
	double DustTop = 0.0, DustFoot = 0.0;
	float DustAmount = 0.0f;
	FColor Dust{ 0, 0, 0 };
	uint8 Finish = 255;
#include "town_members.inc"
};
#include "town_functions.inc"

namespace
{
	int32 Faults = 0;
	void Wants(bool bIs, const std::string& Where, const char* What, double Was = 0.0)
	{
		if (!bIs && ++Faults < 40)
		{
			std::printf("  FAULT: %s: %s (%.4f)\n", Where.c_str(), What, Was);
		}
	}

	struct FBuilt { std::string Name; FMiniatureMesh Mesh; TArray<FVector> Chimneys, Panes; bool bFar = false, bRock = false; };
	/** A town of every manner of building and size, near and far, open and packed, inland and with a quay; and every gift at every stage. */
	void Every(bool bPaint, bool bTreesNoted, const std::function<void(FBuilt&)>& Each)
	{
		auto Ground = [](double X, double Y, double Up) { return FVector((200.0 - Y) * 10.0, (X - 200.0) * 10.0, (1.0 + 0.4 * std::sin(X * 0.13) * std::cos(Y * 0.17) + Up) * 10.0); };
		for (int32 Which = 0; Which < 12 * 4 * 4; ++Which)
		{
			FMiniatureMesh::FTownSite Site;
			Site.Look = Which % 12;
			Site.Tier = Which / 12 % 4;
			const int32 Kind = Which / 48; // 0 near, 1 far, 2 packed, 3 with a quay and wrecks
			Site.Centre = FVector2D(180.0 + 1.7 * Which, 200.0 - 0.9 * Which);
			Site.Radius = Site.Tier == 3 ? 17.7 : Site.Tier == 2 ? 11.9 : Site.Tier == 1 ? 8.0 : 5.3;
			Site.Factories = (Which * 5) % 7;
			Site.Ruined = Kind == 3 ? 2 : 0;
			Site.Seed = 11 + Which * 7;
			Site.Landmark = bPaint && Which % 18 == 16 ? 9 : Which % 9; // (9, Athens' rock, is of the painted towns alone)
			Site.bPacked = Kind == 2 && Site.Tier >= 2;
			Site.bFar = Kind == 1;
			Site.bGrand = Site.bGrandFar = Which % 5 != 0;
			Site.bPlots = Which % 3 == 0;
			Site.PlotsNear = 3.0;
			if (Kind == 3)
			{
				Site.bQuay = true;
				Site.Quay = Site.Centre + FVector2D(0.0, Site.Radius * 0.7);
				Site.SeaBearing = 180.0;
			}
			for (int32 Arm = 0; Arm < 3 + Which % 3; ++Arm) { Site.Arms.Add(Arm * 97.0 + Which * 13.0); }
			Site.Ground = Ground;
			const double Shore = Site.Quay.Y;
			Site.Dry = [Kind, Shore](double, double Y) { return Kind != 3 || Y < Shore; };
			FBuilt Built;
			Built.Name = "look " + std::to_string(Site.Look) + ", size " + std::to_string(Site.Tier) + ", kind " + std::to_string(Kind);
			Built.bFar = Site.bFar;
			Built.bRock = Site.Landmark == 9;
			Built.Mesh.Windows = &Built.Panes;
#ifdef PAINTED
			Built.Mesh.bTrim = bPaint;
			Built.Mesh.bTrimTrees = bPaint && bTreesNoted;
#endif
			Built.Mesh.Township(Site, &Built.Chimneys);
			Each(Built);
		}
		for (int32 Which = 0; Which < 5 * 4 * 2; ++Which)
		{
			FBuilt Built;
			Built.Name = "gift " + std::to_string(Which % 5) + " at stage " + std::to_string(Which / 5 % 4) + (Which >= 20 ? ", building" : "");
			Built.Mesh.Windows = &Built.Panes;
#ifdef PAINTED
			Built.Mesh.bTrim = bPaint;
#endif
			Built.Mesh.Civic(FVector(300.0 + Which * 40.0, -500.0, 12.0), 21.0, Which % 5, Which / 5 % 4, Which >= 20, FLinearColor(FColor(70, 90, 60)));
			Each(Built);
		}
	}

	void Write(const char* To)
	{
		std::FILE* Out = std::fopen(To, "w");
		Every(false, false, [Out](FBuilt& One)
		{
			std::fprintf(Out, "%s: %d points\n", One.Name.c_str(), One.Mesh.Vertices.Num());
			for (int32 K = 0; K < One.Mesh.Vertices.Num(); ++K)
			{
				const FVector &At = One.Mesh.Vertices[K], &Up = One.Mesh.Normals[K];
				const FColor& Ink = One.Mesh.Colors[K];
				std::fprintf(Out, "%.4f %.4f %.4f %.3f %.3f %.3f %d %d %d %d\n", At.X, At.Y, At.Z, Up.X, Up.Y, Up.Z, Ink.R, Ink.G, Ink.B, Ink.A);
			}
			for (int32 Corner : One.Mesh.Triangles) { std::fprintf(Out, "%d ", Corner); }
			for (const FVector& At : One.Chimneys) { std::fprintf(Out, "\nchimney %.3f %.3f %.3f", At.X, At.Y, At.Z); }
			for (const FVector& At : One.Panes) { std::fprintf(Out, "\npane %.3f %.3f %.3f", At.X, At.Y, At.Z); }
			std::fprintf(Out, "\n");
		});
		std::fclose(Out);
	}

#ifdef PAINTED
	/** What an unpainted town and its painted one have to share, for the two to be the same town. */
	struct FPlainOne { int32 Points = 0, Corners = 0; TArray<FVector> Chimneys, Panes; };

	void Check(bool bTreesNoted)
	{
		using namespace TheaterMapTowns;
		TArray<FPlainOne> Plain;
		Every(false, false, [&Plain](FBuilt& One)
		{
			Plain.Add({ One.Mesh.Vertices.Num(), One.Mesh.Triangles.Num(), One.Chimneys, One.Panes });
			Wants(One.Mesh.Trim.Num() == 0 && One.Mesh.TrimPlots.Num() == 0 && One.Mesh.TrimTrees.Num() == 0, One.Name, "a plain town has paint");
		});
		int32 Next = 0, Towns = 0;
		int64 Points = 0, PointsWere = 0, Of[Strips] = {}, Faces = 0;
		int32 Noted = 0, Dearest = 0;
		std::string DearestOne;
		Every(true, bTreesNoted, [&](FBuilt& One)
		{
			const FPlainOne& Was = Plain[Next++];
			const FMiniatureMesh& Mesh = One.Mesh;
			const bool bGift = One.Name[0] == 'g';
			const int32 Many = Mesh.Vertices.Num();
			Wants(Mesh.Trim.Num() == Many && Mesh.Normals.Num() == Many && Mesh.Colors.Num() == Many && Mesh.Triangles.Num() % 3 == 0, One.Name, "its lists are not of one length", Mesh.Trim.Num());
			for (int32 Corner : Mesh.Triangles) { if (Corner < 0 || Corner >= Many) { Wants(false, One.Name, "a corner is no point of it", Corner); break; } }
			for (int32 K = 0; K < Many; ++K)
			{
				const FVector& At = Mesh.Vertices[K];
				const FVector2D& On = Mesh.Trim[K];
				if (!std::isfinite(At.X + At.Y + At.Z + On.X + On.Y) || On.Y < 0.0 || On.Y > 1.0) { Wants(false, One.Name, "a point stands nowhere, or wears nothing of the sheet", On.Y); break; }
			}
			// (no face reaches over from one strip of the sheet into the next)
			auto StripAt = [](double Down) { for (int32 Strip = 0; Strip < Strips; ++Strip) { const FStrip At = StripOf(static_cast<EStrip>(Strip)); if (Down * High >= At.Top && Down * High < At.Top + At.Deep) { return Strip; } } return INDEX_NONE; };
			for (int32 F = 0; F + 2 < Mesh.Triangles.Num(); F += 3)
			{
				const FVector2D &A = Mesh.Trim[Mesh.Triangles[F]], &B = Mesh.Trim[Mesh.Triangles[F + 1]], &C = Mesh.Trim[Mesh.Triangles[F + 2]];
				const int32 Strip = StripAt(A.Y);
				if (Strip == INDEX_NONE || StripAt(B.Y) != Strip || StripAt(C.Y) != Strip) { Wants(false, One.Name, "a face wears two things of the sheet", A.Y); break; }
				++Of[Strip];
				++Faces;
				// (and none stretches the paint out of all measure: less than a dot of the sheet to the size of a window)
				const FVector &P = Mesh.Vertices[Mesh.Triangles[F]], &Q = Mesh.Vertices[Mesh.Triangles[F + 1]], &R = Mesh.Vertices[Mesh.Triangles[F + 2]];
				const double Real = 0.5 * ((Q - P) ^ (R - P)).Size() / (21.0 * 21.0), Laid = 0.5 * std::abs((B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X)) * Wide * High;
				if ((Strip == static_cast<int32>(EStrip::House) || Strip == static_cast<int32>(EStrip::Grand) || Strip == static_cast<int32>(EStrip::Tiles)) && Real > 0.02) { Wants(Laid / Real > 2500.0 && Laid / Real < 400000.0, One.Name, "a wall's or a roof's paint is stretched", Laid / Real); }
			}
			// the same town: its lights and its smoke are where they were, and it is not much dearer
			Wants(One.bRock ? One.Panes.Num() <= Was.Panes.Num() : One.Panes.Num() == Was.Panes.Num(), One.Name, "it has other windows by night", One.Panes.Num() - Was.Panes.Num());
			Wants(One.Chimneys.Num() == Was.Chimneys.Num(), One.Name, "other chimneys smoke", One.Chimneys.Num() - Was.Chimneys.Num());
			for (int32 K = 0; K < FMath::Min(One.Chimneys.Num(), Was.Chimneys.Num()); ++K) { if (!One.Chimneys[K].Equals(Was.Chimneys[K], 0.01)) { Wants(false, One.Name, "a chimney smokes elsewhere"); break; } }
			Wants(Many < 1.8 * Was.Points + 200, One.Name, "the paint makes it much dearer", static_cast<double>(Many) / FMath::Max(Was.Points, 1));
			if (!bGift)
			{
				++Towns;
				Points += Many;
				PointsWere += Was.Points;
				if (Many > Dearest) { Dearest = Many; DearestOne = One.Name; }
				Wants(One.bFar || Mesh.TrimPlots.Num() > 0, One.Name, "its houses dirty no ground", Mesh.TrimPlots.Num());
				Wants(bTreesNoted || Mesh.TrimTrees.Num() == 0, One.Name, "its trees are left out and nobody plants them", Mesh.TrimTrees.Num());
				Noted += Mesh.TrimTrees.Num();
				for (const FVector& Plot : Mesh.TrimPlots) { if (!(Plot.Z > 0.5 && Plot.Z < 60.0)) { Wants(false, One.Name, "a plot is a point or a parish", Plot.Z); break; } }
				for (const FMiniatureMesh::FTrimTree& Tree : Mesh.TrimTrees) { if (!(Tree.High > 3.0 && Tree.High < 60.0)) { Wants(false, One.Name, "a town's tree is a weed or a tower", Tree.High); break; } }
			}
		});
		std::printf("  %d towns: %.1f thousand points, %.1f before; the dearest %d (%s); %d trees noted for the woods\n", Towns, Points / 1000.0, PointsWere / 1000.0, Dearest, DearestOne.c_str(), Noted);
		static const char* Names[Strips] = { "tiles", "slates", "flat roofs", "house fronts", "grand fronts", "works", "paving", "stone", "leaves", "gardens" };
		for (int32 Strip = 0; Strip < Strips; ++Strip)
		{
			std::printf("  %-13s %5.1f%% of the faces\n", Names[Strip], 100.0 * static_cast<double>(Of[Strip]) / static_cast<double>(Faces));
			Wants(Of[Strip] > 0, Names[Strip], "nothing in any town wears it");
		}
	}
#endif
}

int main(int Count, char** Said)
{
	if (Count == 2)
	{
		Write(Said[1]);
		return 0;
	}
#ifdef PAINTED
	std::printf("the painted towns\n");
	Check(true);
	std::printf("the painted towns, their trees their own (without tc.Map.TrueWoods)\n");
	Check(false);
#endif
	std::printf("%d faults\n", Faults);
	return Faults > 0 ? 1 : 0;
}
