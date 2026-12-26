// The meshes cut from the new B-17 (Battle/AirHull.cpp as it stands, over a small stand-in for Unreal): a dead engine's soot,
// her torn parts and ends, the paint laid over her, and that paint cut for a wreck. Each is filled on a thread, and points of
// it that are the same are laid once and shared. Here every one of them is held against the same laid with a point of its own
// for every corner, on one thread: the same triangles in the same order, and of every corner the same place, facing, way,
// side, sheet place and colour, to the bit; only triangles with two corners in one place, of which nothing is ever drawn, are
// left out. And that the soot's thread is the only one it takes, and how many points are left.
// And the tearing itself, the battle's own lines (Battle/AirBattleHull.inl, cut as they stand by run.sh): when a bomber whose
// paint is still being cut may be drawn without a wing.
//   hull_mesh_test <Content>
#include "Battle/StraightMesh.cpp"
#include "Battle/AirHull.cpp"

#include <set>

/** What those lines ask of the battle. */
struct AAirBattle : UObject
{
	struct FPlaneMade { FString Shape; int32 HullGone = 0; };
#include "cut_tears.h"
	TMap<FString, TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>> HullLayings;
	TMap<int32, TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>> HullOwns;
	TArray<TObjectPtr<UMaterialInstanceDynamic>> HullInks;
	TArray<TObjectPtr<UStaticMesh>> HullMeshes, HullInkMeshes;
	uint64 HullFrame = 0;
	double UnitsPerMetre = 100.0;
	UStaticMesh* HullCut(const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>& Laying, int32 Mask);
	bool HullCutReady(const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>& Laying, int32 Mask);
	bool HullMayTear(const FPlaneMade& Made, int32 Key, int32 Gone);
	bool HullTearCut(int32 Key, const FHullTear& Tear);
	void HullTearsTick();
	/** A frame begun, as HullPiecesTick does. */
	void Next() { ++HullFrame; HullTearsTick(); }
};
namespace AirParts { constexpr int32 HullPainted = 0; }
#include "cut_tears.inl"

namespace
{
	int Faults = 0;
	void Check(bool bTrue, const std::string& What)
	{
		if (!bTrue)
		{
			++Faults;
			std::printf("  FAIL %s\n", What.c_str());
		}
	}

	using FCorner = std::array<uint8_t, 52>;
	static_assert(sizeof(FHullLevel::FPoint) == 52);

	/** A level taken apart: a section after the other, its slot's name and each corner of each triangle in full. */
	struct FSoup
	{
		std::vector<std::wstring> Slots;
		std::vector<std::vector<FCorner>> Of;
		size_t Points = 0, Dropped = 0;
	};
	FSoup SoupOf(const FMeshDescription& D)
	{
		FSoup Out;
		Out.Points = D.CornerOf.size();
		for (size_t G = 0; G < D.Triangles.size(); ++G)
		{
			Out.Slots.push_back(D.Slots[G].S);
			std::vector<FCorner>& Into = Out.Of.emplace_back();
			for (size_t T = 0; T + 2 < D.Triangles[G].size(); T += 3)
			{
				FCorner Three[3];
				for (size_t K = 0; K < 3; ++K)
				{
					const size_t C = D.Triangles[G][T + K];
					FHullLevel::FPoint P;
					P.At = D.At[static_cast<size_t>(D.CornerOf[C])];
					P.Out = D.Normal[C];
					P.Along = D.Along[C];
					P.Side = D.Sign[C];
					P.Uv = D.Uv[C];
					P.Colour = D.Colour[C].Of.ToFColor(true);
					std::memcpy(Three[K].data(), &P, sizeof(P));
				}
				if (Three[0] == Three[1] || Three[1] == Three[2] || Three[2] == Three[0])
				{
					++Out.Dropped;
					continue;
				}
				Into.insert(Into.end(), Three, Three + 3);
			}
		}
		return Out;
	}

	size_t Was = 0, Now = 0, Triangles = 0, Meshes = 0;
	/** The same to see, level for level. */
	void Same(const TArray<FHullLevel>& Shared, const TArray<FHullLevel>& Own, const std::string& What)
	{
		Check(Shared.Num() == Own.Num() && Shared.Num() == Levels, What + ": levels");
		for (int32 L = 0; L < Shared.Num() && L < Own.Num(); ++L)
		{
			const FSoup A = SoupOf(Shared[L].D), B = SoupOf(Own[L].D);
			const std::string At = What + ", level " + std::to_string(L);
			size_t Corners = 0;
			for (const std::vector<FCorner>& Each : A.Of) Corners += Each.size();
			Check(A.Slots == B.Slots, At + ": the sections");
			Check(A.Of == B.Of, At + ": the triangles");
			Check(A.Dropped == 0, At + ": a triangle of nothing laid");
			Check(static_cast<size_t>(Shared[L].Triangles) * 3 == Corners && static_cast<size_t>(Own[L].Triangles) * 3 == Corners + B.Dropped * 3, At + ": the count of triangles");
			Check(A.Points <= B.Points, At + ": more points than before");
			// (every point laid is some triangle's, and no two of a group's in a section are the same: her fuselage has her doors
			// and turrets with it, groups of their own, that touch her here and there)
			size_t Unlike = 0;
			for (const std::vector<FCorner>& Each : A.Of) Unlike += std::set<FCorner>(Each.begin(), Each.end()).size();
			Check(A.Points >= Unlike && A.Points <= Unlike + Unlike / 1000 + B.Dropped * 3, At + ": points nobody uses, or the same one twice: " + std::to_string(A.Points) + " for " + std::to_string(Unlike));
			Was += B.Points;
			Now += A.Points;
			Triangles += Corners / 3;
		}
		++Meshes;
	}
	void Tell(const char* What)
	{
		std::printf("  %-34s %4zu meshes, %8zu triangles, %8zu points and now %8zu (%.0f %%)\n", What, Meshes, Triangles, Was, Now, Was > 0 ? 100.0 * static_cast<double>(Now) / static_cast<double>(Was) : 0.0);
		Was = Now = Triangles = Meshes = 0;
	}

	/** Paint filled with a point of its own for every corner. */
	TArray<FHullLevel> InkApart(const AirHullPack::Ink& Near, const AirHullPack::Ink& Far, const AirHull::FFrame& Frame)
	{
		TArray<FHullLevel> Out;
		Out.SetNum(Levels);
		for (int32 L = 0; L < Levels; ++L)
		{
			for (int32 Kind = 0; Kind < Glass; ++Kind)
			{
				const AirHullPack::Ink::Laid& From = (L == 0 ? Near : Far).Of[Kind];
				Out[L].Add(Kind, static_cast<int32>(From.At.size()), From.Corners, [&](int32 I, FVector3f& At, FVector3f& Ways, FVector3f& Along, float& Side, FVector2f& Uv, FColor& Colour)
				{
					const size_t K = static_cast<size_t>(I);
					At = FVector3f(Frame.Place(From.At[K] + From.Out[K] * AirHullPack::LiftOf(L, From.Over[K])));
					Ways = FVector3f(Frame.Way(From.Out[K]));
					Along = FVector3f(Frame.Way(From.Along[K]));
					Side = From.Side[K];
					Uv = FVector2f(From.Uv[K * 2], From.Uv[K * 2 + 1]);
					Colour = FColor(From.Colour[K * 3], From.Colour[K * 3 + 1], From.Colour[K * 3 + 2], 255);
				});
			}
		}
		return Out;
	}
}

int main(int Count, char** Words)
{
	if (Count < 2)
	{
		std::printf("hull_mesh_test <Content>\n");
		return 2;
	}
	const std::string Content = Words[1];
	FPaths::Content = std::wstring(Content.begin(), Content.end());

	// Which points of a list are the same, against every one before it.
	{
		std::vector<std::array<uint8_t, 11>> Few;
		uint32_t Turn = 7;
		for (int I = 0; I < 900; ++I)
		{
			std::array<uint8_t, 11> One{};
			for (uint8_t& Byte : One) { Turn = Turn * 1664525u + 1013904223u; Byte = static_cast<uint8_t>((Turn >> 24) % 7 == 0 ? 1 : 0); }
			Few.push_back(One);
		}
		const std::vector<uint32_t> First = AirHullPack::Alike(Few.data(), Few.size(), 11);
		bool bAll = First.size() == Few.size();
		size_t Shared = 0;
		for (size_t I = 0; bAll && I < Few.size(); ++I)
		{
			size_t Same = 0;
			while (Few[Same] != Few[I]) ++Same;
			bAll = First[I] == Same;
			Shared += Same != I ? 1 : 0;
		}
		Check(bAll && Shared > 100, "Alike: each point's number, or the first one's like it");
		Check(AirHullPack::Alike(nullptr, 0, 52).empty(), "Alike: of nothing");
	}

	FString Why;
	const AirHull::FPackRef Pack = AirHull::Read(Why);
	if (!Pack.IsValid())
	{
		std::printf("  FAIL %ls\n", *Why);
		return 1;
	}
	const AirHull::FFrame Frame{ FVector::ZeroVector, 100.0 };
	UObject Owner;
	TArray<UMaterialInterface*> Inks;
	UMaterialInterface Paper;
	for (int32 K = 0; K < Kinds; ++K) Inks.Add(&Paper);

	// Her body, for the measure, and as it always was: her file shares its points already.
	TArray<const AirHullPack::Group*> Body;
	Body.Add(&Pack->Hull.Groups[0]);
	const UStaticMesh* Whole = AirHull::MeshOf(&Owner, Body, Frame, Inks);
	Check(Whole && Whole->GetRenderData()->LODResources.Num() == Levels, "her body");

	// A dead engine's soot, each engine at each stage.
	double Soots = 0.0;
	for (int32 Engine = 1; Engine <= 4; ++Engine)
	{
		for (int32 Stage = 1; Stage <= AirHull::SootStages; ++Stage)
		{
			const std::string What = "soot of engine " + std::to_string(Engine) + ", stage " + std::to_string(Stage);
			const int Spread = StubSpread;
			const TSharedPtr<AirHull::FSooting, ESPMode::ThreadSafe> Sooting = AirHull::LaySoot(Pack, Engine, Stage, Frame);
			Sooting->Done.Wait();
			Check(StubSpread == Spread, What + ": more threads than its own");
			AirHullPack::Group Soot;
			AirHullTear::Soot(Pack->Hull, Engine, AirHull::SootAt[Stage], Soot);
			Check(Sooting->Filled.IsValid(), What + ": nothing filled");
			if (!Sooting->Filled.IsValid()) continue;
			Same(Sooting->Filled->Of, AirHull::FillOf({ &Soot }, Frame)->Of, What);
			Check(AirHull::FilledMeshOf(&Owner, *Sooting->Filled, Inks, Whole) != nullptr, What + ": no mesh");
			Soots += Sooting->Ms;
		}
	}
	Check(Was > 0 && Now * 4 < Was, "soot: a quarter of the points or fewer");
	Tell("soot");
	std::printf("  %-34s %.0f ms each on a thread\n", "", Soots / (4.0 * AirHull::SootStages));

	// Her parts and torn ends.
	const TSharedPtr<AirHull::FTearing, ESPMode::ThreadSafe> Tearing = AirHull::TearAside(Pack, Frame);
	Tearing->Done.Wait();
	Check(Tearing->Torn.IsValid() && Tearing->Pieces.Num() == AirHullTear::Parts + AirHullTear::Breaks * 2, "her torn parts");
	for (int32 K = 0; K < Tearing->Pieces.Num(); ++K)
	{
		TArray<const AirHullPack::Group*> Groups;
		if (K >= AirHullTear::Parts)
		{
			Groups.Add(&Tearing->Torn->Shows[(K - AirHullTear::Parts) / 2][(K - AirHullTear::Parts) % 2]);
		}
		else
		{
			Groups.Add(&Tearing->Torn->Of[K]);
			for (const AirHullPack::Group& Each : Pack->Hull.Groups)
			{
				if (Each.Name != "body" && AirHullTear::PartOf({ Each.Pivot[0], Each.Pivot[1], Each.Pivot[2] }) == K) Groups.Add(&Each);
			}
		}
		Same(Tearing->Pieces[K]->Of, AirHull::FillOf(Groups, Frame)->Of, "torn piece " + std::to_string(K));
		Check(AirHull::FilledMeshOf(&Owner, *Tearing->Pieces[K], Inks, Whole) != nullptr, "torn piece " + std::to_string(K) + ": no mesh");
	}
	Check(Was > 0 && Now * 2 < Was, "torn: half the points or fewer");
	Tell("torn parts and ends");
	std::printf("  %-34s %.0f ms in all on threads\n", "", Tearing->Ms);

	// What a bomber wears of her own, whole and cut for a wreck by the parts it has.
	size_t Cuts = 0;
	double Cutting = 0.0;
	std::vector<TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>> Worn;
	for (int32 N = 0; N < 2; ++N)
	{
		Worn.push_back(AirHull::LayOwn(Pack, AirHullOwn::Of(N, 5 + N * 9), N, 100.0, true));
		Worn.back()->Done.Wait();
		const AirHull::FLaying& Laying = *Worn.back();
		Check(Laying.Ink.Triangles() > 1000 && Laying.Cut.IsValid(), "her own paint laid and cut");
		Same(Laying.Filled->Of, InkApart(Laying.Ink, Laying.Far, Frame), "her own paint " + std::to_string(N));
	}
	Tell("her own paint, whole");
	for (const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>& Laying : Worn)
	{
		for (int32 Mask = 1; Mask <= AirHullTear::AllParts; ++Mask)
		{
			const TSharedPtr<AirHull::FCutting, ESPMode::ThreadSafe> Cut = AirHull::CutAside(Laying, Mask, 100.0);
			Cut->Done.Wait();
			AirHullPack::Ink Of, Far;
			for (int32 K = 0; K < AirHullTear::Parts; ++K)
			{
				if ((Mask >> K & 1) != 0)
				{
					AirHullTear::Join(Of, Laying->Cut[K]);
					AirHullTear::Join(Far, Laying->CutFar[K]);
				}
			}
			const std::string What = "paint cut for parts " + std::to_string(Mask);
			Same(Cut->Filled->Of, InkApart(Of, Far.Triangles() > 0 ? Far : Of, Frame), What);
			Check((AirHull::InkMeshOf(&Owner, Cut->Filled.Get(), Inks, Whole) != nullptr) == (Of.Triangles() > 0), What + ": a mesh where there is paint");
			Cutting = std::max(Cutting, Cut->Ms);
			++Cuts;
		}
		StubKept::All.clear();
		Whole = AirHull::MeshOf(&Owner, Body, Frame, Inks);
	}
	Tell("her own paint, cut");
	std::printf("  %-34s %.0f ms at most on a thread, %zu cuts\n", "", Cutting, Cuts);
	// When she may tear. Two bombers of one shape, each with a number of its own, that have met.
	{
		UMaterialInstanceDynamic Ink;
		AAirBattle Of;
		Of.HullInks = { &Ink, &Ink };
		Of.HullMeshes = { const_cast<UStaticMesh*>(Whole) };
		const FString Shape(L"B17New#group");
		constexpr int32 Wing = 1 << AirHullTear::PortTip, All = AirHullTear::AllParts, Tail = 1 << AirHullTear::Tail;
		const auto Laid = [&Pack](int32 N)
		{
			const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe> One = AirHull::LayOwn(Pack, AirHullOwn::Of(1, N), 1, 100.0, true);
			One->Done.Wait();
			One->bMade = true;
			return One;
		};
		const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe> Coat = Laid(3);
		Of.HullLayings.Add(Shape, Coat);
		for (const int32 Key : { 10, 20, 30, 40, 50 }) Of.HullOwns.Add(Key, Laid(Key));
		const AAirBattle::FPlaneMade Whole10{ Shape, 0 };
		const auto Wait = [&Of]()
		{
			StubHold = false;
			for (auto& Pair : Of.HullLayings) for (auto& Cut : Pair.Value->Cuttings) Cut.Value->Done.Wait();
			for (auto& Pair : Of.HullOwns) for (auto& Cut : Pair.Value->Cuttings) Cut.Value->Done.Wait();
		};
		// (the first one's paint cut long before the second's)
		Of.Next();
		bool bEarly = Of.HullMayTear(Whole10, 10, Wing);
		Wait();
		StubHold = true;
		bEarly = Of.HullMayTear(Whole10, 20, Tail) || bEarly;
		Of.Next();
		for (int32 K = 0; K < 5; ++K, Of.Next()) bEarly = Of.HullMayTear(Whole10, 10, Wing) || Of.HullMayTear(Whole10, 20, Tail) || bEarly;
		Check(!bEarly, "tears: she is drawn torn before her paint is cut");
		Wait();
		int32 A = -1, B = -1;
		for (int32 K = 0; K < 12 && (A < 0 || B < 0); ++K)
		{
			A = A < 0 && Of.HullMayTear(Whole10, 10, Wing) ? K : A;
			B = B < 0 && Of.HullMayTear(Whole10, 20, Tail) ? K : B;
			Check(A == B, "tears: two that have met do not come apart in one frame");
			if (A < 0 || B < 0) Of.Next();
		}
		Check(A >= 0 && A <= 5, "tears: not in five frames after the cut: " + std::to_string(A));
		Check(Of.HullCut(Of.HullOwns.FindOrAdd(10), All & ~Wing) && Of.HullCut(Coat, All & ~Wing) && Of.HullCut(Of.HullOwns.FindOrAdd(20), All & ~Tail) && Of.HullCut(Coat, All & ~Tail) && Of.HullCut(Coat, Tail),
			"tears: paint missing in the frame she tears");
		Check(Of.HullTears.Num() == 0, "tears: one kept that is done");

		// A second hit before the first one's cut is in: the last one counts, and she never tears by the first.
		StubHold = true;
		Of.Next();
		Check(!Of.HullMayTear(Whole10, 30, Wing), "tears: a third, at once");
		Of.Next();
		Check(!Of.HullMayTear(Whole10, 30, Wing | Tail) && Of.HullTears.Num() == 1 && Of.HullTears.Find(30)->Gone == (Wing | Tail), "tears: a second hit");
		Wait();
		int32 Frames = 0;
		do Of.Next(); while (++Frames < 9 && !Of.HullMayTear(Whole10, 30, Wing | Tail));
		Check(Frames <= 5 && Of.HullCut(Of.HullOwns.FindOrAdd(30), All & ~(Wing | Tail)), "tears: the second hit's cut");

		// A machine too busy to cut it: eight frames and no more, and her paint as soon as it is there.
		StubHold = true;
		Of.Next();
		Frames = 0;
		while (Frames < 20 && !Of.HullMayTear(Whole10, 40, Wing)) { Of.Next(); ++Frames; }
		Check(Frames == 8, "tears: held for " + std::to_string(Frames) + " frames");
		Check(Of.HullCut(Of.HullOwns.FindOrAdd(40), All & ~Wing) == nullptr, "tears: paint that is not cut");
		Wait();
		Of.Next();
		Check(Of.HullCut(Of.HullOwns.FindOrAdd(40), All & ~Wing) != nullptr, "tears: her paint once it is cut");

		// One no longer asked for is forgotten, a mesh is made once, and nothing over her is nothing to wait for.
		StubHold = true;
		Of.Next();
		Check(!Of.HullMayTear(Whole10, 50, Wing) && Of.HullTears.Num() == 1, "tears: a fifth");
		Of.Next();
		Check(Of.HullTears.Num() == 1, "tears: forgotten too soon");
		Of.Next();
		Check(Of.HullTears.Num() == 0, "tears: one not asked for kept");
		Wait();
		const int32 Had = Of.HullInkMeshes.Num();
		Of.Next();
		Check(Of.HullCut(Coat, All & ~Wing) && Of.HullInkMeshes.Num() == Had, "tears: a mesh made twice");
		Check(Of.HullCutReady(TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>(), Wing) && !Of.HullCut(TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>(), Wing), "tears: nothing laid");
		// (a battle left while a thread still cuts: it holds what it reads)
		StubHold = true;
		Of.HullOwns.FindOrAdd(50)->Cuttings = {};
		TSharedPtr<AirHull::FCutting, ESPMode::ThreadSafe> Late = AirHull::CutAside(Of.HullOwns.FindOrAdd(50), Wing, 100.0);
		Of.HullOwns = {};
		StubHold = false;
		Late->Done.Wait();
		Check(Late->Filled.IsValid(), "tears: a battle left meanwhile");
	}
	std::printf(Faults == 0 ? "pass: the meshes cut from the new B-17, every corner the same, and torn only once their paint is cut\n" : "%d faults\n", Faults);
	return Faults == 0 ? 0 : 1;
}
