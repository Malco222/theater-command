// The way the campaign map's ground is laid in tiles (ACampaignMapActor::UpdateLand and what it asks), the game's own
// code cut out of CampaignMapActor.cpp by cut.py and run over the map's real ground, which sheets.cpp wrote out.
//
//   land_tiles_test <sheets.bin> [seconds]
//
// First every tile of every level of every sheet is asked twice whether it has land in it, and both answers are held
// against a plain reading of its points, with a hole and a box of its own as the game gives them. Then an eye goes on a
// tour of the whole world, high and low, gliding, jumping and standing still, and every tile that is made, moved, put
// away or still to come goes into one sum, printed at the end: run.sh holds it against the same code from before a
// change. With a number of seconds the tour is timed instead: ms a frame, by where the eye is.
//
// The containers below are small ones of our own that keep what the engine's keep (order of adding, holes filled last
// first), with a table to look things up in, so that what the walk costs here is of the same kind as there.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>
#include <vector>

using int32 = int32_t;
using uint8 = uint8_t;
using uint64 = uint64_t;
#define TEXT(X) X
#define MAX_int32 0x7fffffff
#define THEATER_SPEED_SCOPE(Name)
enum EForceInit { ForceInit };

struct FMath
{
	template <class T> static T Max(T A, T B) { return A >= B ? A : B; }
	template <class T> static T Min(T A, T B) { return A <= B ? A : B; }
	template <class T> static T Clamp(T V, T A, T B) { return Max(Min(V, B), A); }
	template <class T> static T Abs(T V) { return V < 0 ? -V : V; }
	static double Sqrt(double V) { return std::sqrt(V); }
	static int32 RoundToInt32(double V) { return static_cast<int32>(std::floor(V + 0.5)); }
	static int32 DivideAndRoundUp(int32 A, int32 B) { return (A + B - 1) / B; }
};

template <class T> std::remove_reference_t<T>&& MoveTemp(T&& V) { return static_cast<std::remove_reference_t<T>&&>(V); }

template <class T> struct TArray
{
	std::vector<T> D;
	int32 Num() const { return static_cast<int32>(D.size()); }
	T& operator[](int64_t I) { return D[static_cast<size_t>(I)]; }
	const T& operator[](int64_t I) const { return D[static_cast<size_t>(I)]; }
	void Add(const T& V) { D.push_back(V); }
	void Add(T&& V) { D.push_back(std::move(V)); }
	template <class... X> void Emplace(X&&... V) { D.push_back(T{ std::forward<X>(V)... }); }
	T& AddDefaulted_GetRef() { D.emplace_back(); return D.back(); }
	void SetNumUninitialized(int64_t N) { D.resize(static_cast<size_t>(N)); }
	void SetNumZeroed(int64_t N) { D.assign(static_cast<size_t>(N), T()); }
	void Reset(int32 = 0) { D.clear(); }
	void Empty(int32 = 0) { D.clear(); }
	T Pop() { T V = std::move(D.back()); D.pop_back(); return V; }
	template <class P> void StableSort(P Before) { std::stable_sort(D.begin(), D.end(), Before); }
	auto begin() const { return D.begin(); }
	auto end() const { return D.end(); }
};

template <class K, class V> struct TPair { K Key; V Value; };

/** What the two below stand on: things in the order they came, a hole filled again by the next, found by a table of chains. */
template <class E> struct TChained
{
	std::vector<E> D;
	std::vector<int32> Next, Head, Free;
	std::vector<uint8> Here;
	int32 Count = 0;
	static uint64 Mix(uint64 Key) { return static_cast<uint32_t>(Key) + static_cast<uint32_t>(Key >> 32) * 23; }
	int32 At(uint64 Key) const
	{
		for (int32 I = Head.empty() ? -1 : Head[Mix(Key) & (Head.size() - 1)]; I >= 0; I = Next[static_cast<size_t>(I)])
		{
			if (D[static_cast<size_t>(I)].Key == Key) { return I; }
		}
		return -1;
	}
	int32 Put(const E& Thing)
	{
		int32 I;
		if (!Free.empty()) { I = Free.back(); Free.pop_back(); D[static_cast<size_t>(I)] = Thing; Here[static_cast<size_t>(I)] = 1; }
		else { I = static_cast<int32>(D.size()); D.push_back(Thing); Next.push_back(-1); Here.push_back(1); }
		++Count;
		if (D.size() > Head.size() * 2)
		{
			Head.assign(std::max<size_t>(8, Head.size() * 2), -1);
			for (size_t K = 0; K < D.size(); ++K) { if (Here[K]) { Link(static_cast<int32>(K)); } }
		}
		else { Link(I); }
		return I;
	}
	void Link(int32 I) { int32& First = Head[Mix(D[static_cast<size_t>(I)].Key) & (Head.size() - 1)]; Next[static_cast<size_t>(I)] = First; First = I; }
	void Take(int32 I)
	{
		int32* From = &Head[Mix(D[static_cast<size_t>(I)].Key) & (Head.size() - 1)];
		while (*From != I) { From = &Next[static_cast<size_t>(*From)]; }
		*From = Next[static_cast<size_t>(I)];
		Here[static_cast<size_t>(I)] = 0;
		Free.push_back(I);
		--Count;
	}
	void Reset() { D.clear(); Next.clear(); Free.clear(); Here.clear(); std::fill(Head.begin(), Head.end(), -1); Count = 0; }
	template <class S> struct TStep
	{
		S* Of; size_t I;
		void Past() { while (I < Of->D.size() && !Of->Here[I]) { ++I; } }
		auto& operator*() const { return Of->D[I]; }
		TStep& operator++() { ++I; Past(); return *this; }
		bool operator!=(const TStep& O) const { return I != O.I; }
	};
	auto begin() const { TStep<const TChained> S{ this, 0 }; S.Past(); return S; }
	auto end() const { return TStep<const TChained>{ this, D.size() }; }
};

template <class K, class V> struct TMap : TChained<TPair<K, V>>
{
	using B = TChained<TPair<K, V>>;
	int32 Num() const { return B::Count; }
	bool Contains(K Key) const { return B::At(Key) >= 0; }
	V* Find(K Key) { const int32 I = B::At(Key); return I < 0 ? nullptr : &B::D[static_cast<size_t>(I)].Value; }
	const V* Find(K Key) const { const int32 I = B::At(Key); return I < 0 ? nullptr : &B::D[static_cast<size_t>(I)].Value; }
	V& Add(K Key, V Value) { if (V* Was = Find(Key)) { *Was = Value; return *Was; } return B::D[static_cast<size_t>(B::Put({ Key, Value }))].Value; }
	struct TIterator
	{
		TMap* Of; size_t I;
		void Past() { while (I < Of->D.size() && !Of->Here[I]) { ++I; } }
		explicit operator bool() const { return I < Of->D.size(); }
		TIterator& operator++() { ++I; Past(); return *this; }
		K Key() const { return Of->D[I].Key; }
		V& Value() const { return Of->D[I].Value; }
		void RemoveCurrent() { Of->Take(static_cast<int32>(I)); }
	};
	TIterator CreateIterator() { TIterator S{ this, 0 }; S.Past(); return S; }
};

template <class K> struct TOnly { K Key; operator K() const { return Key; } };
template <class K> struct TSet : TChained<TOnly<K>>
{
	using B = TChained<TOnly<K>>;
	TSet() {}
	explicit TSet(const TArray<K>& From) { for (const K& Key : From) { Add(Key); } }
	int32 Num() const { return B::Count; }
	bool Contains(K Key) const { return B::At(Key) >= 0; }
	void Add(K Key) { if (!Contains(Key)) { B::Put({ Key }); } }
};

struct FIntPoint { int32 X = 0, Y = 0; FIntPoint() {} FIntPoint(int32 A, int32 B) : X(A), Y(B) {} };
struct FIntVector { int32 X = 0, Y = 0, Z = 0; FIntVector() {} FIntVector(int32 A, int32 B, int32 C) : X(A), Y(B), Z(C) {} };
struct FVector2D { double X = 0.0, Y = 0.0; FVector2D() {} FVector2D(double A, double B) : X(A), Y(B) {} };
struct FVector
{
	double X = 0.0, Y = 0.0, Z = 0.0;
	FVector() {}
	FVector(double A, double B, double C) : X(A), Y(B), Z(C) {}
	FVector operator+(const FVector& O) const { return FVector(X + O.X, Y + O.Y, Z + O.Z); }
	bool Equals(const FVector& O, double Near) const { return std::fabs(X - O.X) <= Near && std::fabs(Y - O.Y) <= Near && std::fabs(Z - O.Z) <= Near; }
};
struct FBox2D
{
	FVector2D Min, Max;
	FBox2D() {}
	FBox2D(EForceInit) {}
	FBox2D(const FVector2D& A, const FVector2D& B) : Min(A), Max(B) {}
	double ComputeSquaredDistanceToPoint(const FVector2D& P) const
	{
		const double X = P.X < Min.X ? P.X - Min.X : P.X > Max.X ? P.X - Max.X : 0.0, Y = P.Y < Min.Y ? P.Y - Min.Y : P.Y > Max.Y ? P.Y - Max.Y : 0.0;
		return X * X + Y * Y;
	}
};

struct UMaterialInterface;
struct FCampaignTerrain
{
	int32 NX = 0, NY = 0;
	double Cell = 0.0, OriginX = 0.0, OriginY = 0.0, ExtentX = 0.0, ExtentY = 0.0;
	TArray<float> Height, Coverage;
};

uint64 AllTold = 1469598103934665603ULL; // (FNV-1a over all that happened)
long long Happened = 0;
void Tell(uint64 What)
{
	AllTold = (AllTold ^ What) * 1099511628211ULL;
	++Happened;
}
double Now()
{
	return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
struct FPlatformTime { static double Seconds() { return 0.0; } }; // (the frame's time for tiles is never spent here: the same every run)
namespace TheaterSpeed { double TileTime() { return 4.0; } }
uint64 GFrameCounter = 1;

/** A tile's mesh, which only remembers where it is. */
struct UProceduralMeshComponent
{
	uint64 Name = 0;
	FVector Place;
	FVector GetRelativeLocation() const { return Place; }
	void SetRelativeLocation(const FVector& To) { Place = To; Tell(Name * 7 + 1); Tell(static_cast<uint64>(static_cast<long long>(To.Y))); }
	void SetVisibility(bool bSeen) { Tell(Name * 7 + (bSeen ? 2 : 3)); }
	void ClearAllMeshSections() {}
};

struct ACampaignMapActor
{
#include "land_sheet.inc"
	struct FData { bool bWorld = true; double Width = 0.0, Height = 0.0, WorldMinX = 0.0, WorldMinY = 0.0, WorldWidth = 0.0, WorldHeight = 0.0; } Data;
	float UnitScale = 10.0f, VerticalScale = 1.0f;
	uint64 TileTimeFrame = 0;
	double TileTimeSpent = 0.0;
	TArray<UProceduralMeshComponent*> SpareLandMeshes;
	static uint64 LandKey(int32 Level, int32 TileX, int32 TileY) { return (static_cast<uint64>(Level) << 48) | (static_cast<uint64>(TileX) << 24) | static_cast<uint64>(TileY); }
	FVector MapToWorld(double X, double Y, double Height = 0.0) const;
	FVector2D WorldToMap(const FVector& World) const;
	int32 TurnFor(double X, double EyeX) const;
	void LevelLand(FLandSheet& Sheet);
	bool LandTileHasLand(const FLandSheet& Sheet, int32 Level, int32 TileX, int32 TileY) const;
	bool UpdateLand(FLandSheet& Sheet, float CameraDistance, const FVector& CameraFocus, bool bAllAtOnce);
	UProceduralMeshComponent* BuildLandTile(FLandSheet& Sheet, int32 Level, int32 TileX, int32 TileY)
	{
		UProceduralMeshComponent* Mesh = SpareLandMeshes.Num() > 0 ? SpareLandMeshes.Pop() : new UProceduralMeshComponent();
		Mesh->Name = LandKey(Level, TileX, TileY) * 31 + static_cast<uint64>(Sheet.WrapMode);
		Mesh->Place = FVector();
		Tell(Mesh->Name * 7);
		return Mesh;
	}
};

#include "land_tiles.inc"

using FSheet = ACampaignMapActor::FLandSheet;
struct FGround { int Kind = 0; FBox2D Box; FCampaignTerrain Shape; FSheet Land; bool bStands = false; };

/** The answer read plainly from the points, whole, every time: what the game's own must be. */
bool Plainly(const FSheet& Sheet, int32 Level, int32 TileX, int32 TileY)
{
	const FIntPoint Size = Sheet.Sizes[Level];
	const int32 I0 = TileX * 64, J0 = TileY * 64;
	if (I0 >= Size.X - 1 || J0 >= Size.Y - 1) { return false; }
	const int32 I1 = std::min(I0 + 64, Size.X - 1), J1 = std::min(J0 + 64, Size.Y - 1);
	const double Span = (1 << Level) * Sheet.Shape->Cell, OX = Sheet.Shape->OriginX, OY = Sheet.Shape->OriginY;
	const double X0 = OX + I0 * Span, Y0 = OY + J0 * Span, X1 = OX + I1 * Span, Y1 = OY + J1 * Span;
	for (const FBox2D& Hole : Sheet.Holes) { if (X0 >= Hole.Min.X && Y0 >= Hole.Min.Y && X1 <= Hole.Max.X && Y1 <= Hole.Max.Y) { return false; } }
	if (Sheet.bKeep && (X1 <= Sheet.Keep.Min.X || Y1 <= Sheet.Keep.Min.Y || X0 >= Sheet.Keep.Max.X || Y0 >= Sheet.Keep.Max.Y)) { return false; }
	bool bLand = false;
	for (int32 J = J0; J <= J1; ++J) { for (int32 I = I0; I <= I1; ++I) { bLand |= Sheet.Cover[Level][J * Size.X + I] >= 0.3f; } }
	return bLand;
}

int main(int argc, char** argv)
{
	FILE* File = argc > 1 ? fopen(argv[1], "rb") : nullptr;
	if (!File) { fprintf(stderr, "land_tiles_test <sheets.bin> [seconds]\n"); return 2; }
	const double Seconds = argc > 2 ? atof(argv[2]) : 0.0;
	static ACampaignMapActor Map;
	auto Get = [&](void* To, size_t Bytes) { return fread(To, 1, Bytes, File) == Bytes; };
	double Head[6];
	if (!Get(Head, sizeof(Head))) { return 2; }
	Map.Data.Width = Head[0]; Map.Data.Height = Head[1]; Map.Data.WorldMinX = Head[2]; Map.Data.WorldMinY = Head[3]; Map.Data.WorldWidth = Head[4]; Map.Data.WorldHeight = Head[5];
	std::vector<FGround*> All;
	int Kind, Size[2];
	while (Get(&Kind, sizeof(Kind)) && Get(Size, sizeof(Size)))
	{
		FGround* G = new FGround();
		double N[9];
		if (!Get(N, sizeof(N))) { return 2; }
		G->Kind = Kind; G->Box = FBox2D(FVector2D(N[5], N[6]), FVector2D(N[7], N[8]));
		FCampaignTerrain& S = G->Shape;
		S.NX = Size[0]; S.NY = Size[1]; S.Cell = N[0]; S.OriginX = N[1]; S.OriginY = N[2]; S.ExtentX = N[3]; S.ExtentY = N[4];
		S.Height.SetNumUninitialized(static_cast<int64_t>(S.NX) * S.NY); S.Coverage.SetNumUninitialized(static_cast<int64_t>(S.NX) * S.NY);
		if (!Get(S.Height.D.data(), S.Height.D.size() * 4) || !Get(S.Coverage.D.data(), S.Coverage.D.size() * 4)) { return 2; }
		G->Land.Shape = &G->Shape;
		// (as PrepareLand, BuildWorld and DressFineSheet set the three kinds up)
		const FBox2D Own(FVector2D(0.0, 0.0), FVector2D(Map.Data.Width, Map.Data.Height));
		if (Kind > 0) { G->Land.Holes.Add(Own); G->Land.WrapMode = Kind; }
		if (Kind == 2) { G->Land.bKeep = true; G->Land.Keep = G->Box; }
		Map.LevelLand(G->Land);
		All.push_back(G);
	}
	fclose(File);
	FGround* Home = nullptr; FGround* World = nullptr;
	std::vector<FGround*> Fine;
	for (FGround* G : All) { (G->Kind == 0 ? Home : G->Kind == 1 ? World : Fine.emplace_back()) = G; }
	if (!Home || !World || Fine.empty()) { fprintf(stderr, "no whole world in %s\n", argv[1]); return 2; }

	if (Seconds <= 0.0)
	{
		long long Asked = 0, Land = 0, Wrong = 0;
		for (int Turn = 0; Turn < 3; ++Turn)
		{
			// (the third time with a hole more in each sheet, as when a fine sheet is stood up in the coarse one: an answer kept must not outlive the hole)
			for (FGround* G : All)
			{
				if (Turn == 2) { G->Land.Holes.Add(FBox2D(FVector2D(G->Box.Min.X, G->Box.Min.Y), FVector2D((G->Box.Min.X + G->Box.Max.X) / 2.0, G->Box.Max.Y))); }
				for (int32 Level = 0; Level <= G->Land.TopLevel; ++Level)
				{
					for (int32 Y = 0; Y * 64 < G->Land.Sizes[Level].Y + 64; ++Y)
					{
						for (int32 X = 0; X * 64 < G->Land.Sizes[Level].X + 64; ++X)
						{
							const bool bTrue = Plainly(G->Land, Level, X, Y);
							++Asked; Land += bTrue; Wrong += Map.LandTileHasLand(G->Land, Level, X, Y) != bTrue;
						}
					}
				}
				if (Turn == 2) { G->Land.Holes.Pop(); }
			}
		}
		printf("tiles: %zu sheets, %lld answers, %lld of them land, %lld wrong\n", All.size(), Asked, Land, Wrong);
		if (Wrong) { return 1; }
	}

	// The tour: from place to place over the whole world, at heights from a battle's to the whole table's; between two
	// places a glide or a jump, and at each a stand. Fine sheets stand where the eye is low, as in the game.
	struct FPlace { const char* Name; double X, Y; float Away; };
	const double W = Map.Data.WorldWidth, H = Map.Data.WorldHeight, X0 = Map.Data.WorldMinX, Y0 = Map.Data.WorldMinY;
	const FPlace Places[] = {
		{ "Europe, close", 0.45 * Map.Data.Width, 0.55 * Map.Data.Height, 700.0f }, { "Europe, as played", 0.5 * Map.Data.Width, 0.5 * Map.Data.Height, 2600.0f },
		{ "the North Sea, close", 0.33 * Map.Data.Width, 0.33 * Map.Data.Height, 900.0f }, { "the Atlantic", X0 + 0.33 * W, Y0 + 0.4 * H, 2600.0f },
		{ "the Pacific, close", X0 + 0.93 * W, Y0 + 0.5 * H, 900.0f }, { "the Pacific, as played", X0 + 0.9 * W, Y0 + 0.5 * H, 2600.0f },
		{ "the Pacific, high", X0 + 0.95 * W, Y0 + 0.45 * H, 6500.0f }, { "Asia, as played", X0 + 0.77 * W, Y0 + 0.4 * H, 2600.0f },
		{ "the whole table", X0 + 0.5 * W, Y0 + 0.5 * H, 12000.0f } };
	const int Many = static_cast<int>(sizeof(Places) / sizeof(Places[0]));
	auto Frame = [&](double X, double Y, float Away)
	{
		++GFrameCounter;
		const FVector Focus = Map.MapToWorld(X, Y);
		bool bComing = Map.UpdateLand(Home->Land, Away, Focus, false);
		bComing |= Map.UpdateLand(World->Land, Away, Focus, false);
		for (FGround* G : Fine)
		{
			const double DX = std::max({ G->Box.Min.X - X, X - G->Box.Max.X, 0.0 }), DY = std::max({ G->Box.Min.Y - Y, Y - G->Box.Max.Y, 0.0 });
			const bool bNear = Away < 4000.0f && DX * DX + DY * DY < 200.0 * 200.0;
			if (!bNear && !G->bStands) { continue; }
			const bool bMore = bNear && Map.UpdateLand(G->Land, Away, Focus, false);
			if (bNear && !bMore && !G->bStands) { G->bStands = true; World->Land.Holes.Add(G->Box); }
			if (!bNear)
			{
				G->bStands = false;
				for (const auto& Tile : G->Land.Tiles) { if (Tile.Value) { Tile.Value->SetVisibility(false); Map.SpareLandMeshes.Add(Tile.Value); } }
				G->Land.Tiles.Reset();
				auto& Holes = World->Land.Holes.D;
				Holes.erase(std::remove_if(Holes.begin(), Holes.end(), [&](const FBox2D& Hole) { return Hole.Min.X == G->Box.Min.X && Hole.Min.Y == G->Box.Min.Y; }), Holes.end());
			}
			Tell(bMore);
		}
		Tell(bComing);
	};
	if (Seconds > 0.0)
	{
		for (const FPlace& P : Places)
		{
			for (int K = 0; K < 400; ++K) { Frame(P.X, P.Y, P.Away); }
			const long long Before = Happened;
			const double Began = Now();
			int Frames = 0;
			while (Now() - Began < Seconds) { Frame(P.X + 0.02 * (Frames % 100), P.Y, P.Away); ++Frames; }
			const double Took = (Now() - Began) * 1000.0 / Frames;
			int Sheets = 0;
			for (FGround* G : Fine) { Sheets += G->bStands; }
			printf("  %-24s %.3f ms a frame, %d fine sheets, %.1f things told a frame\n", P.Name, Took, Sheets, static_cast<double>(Happened - Before) / Frames);
		}
		return 0;
	}
	int Frames = 0;
	for (int Round = 0; Round < 4; ++Round)
	{
		for (int K = 0; K < Many; ++K)
		{
			const FPlace& A = Places[(K * (Round + 1)) % Many]; const FPlace& B = Places[((K + 1) * (Round + 1) + Round) % Many];
			const int Steps = Round % 2 ? 1 : 160;
			for (int S = 1; S <= Steps; ++S) { const double T = static_cast<double>(S) / Steps; Frame(A.X + (B.X - A.X) * T, A.Y + (B.Y - A.Y) * T, static_cast<float>(A.Away + (B.Away - A.Away) * T)); ++Frames; }
			for (int S = 0; S < 60; ++S) { Frame(B.X, B.Y, B.Away); ++Frames; }
		}
	}
	printf("tour: %d frames, %lld things told, sum %016llx\n", Frames, Happened, static_cast<unsigned long long>(AllTold));
	return 0;
}
