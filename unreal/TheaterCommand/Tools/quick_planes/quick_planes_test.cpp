// tc.Speed.QuickPlanes, checked in the cloud: every mesh of an air battle's aircraft made both ways, through Unreal's editing
// format (0) and straight into the drawing buffers (1), and held against each other to the bit: every point's place, its three
// ways, its first pair of sheet places (the editing format's seven further pairs are nought: no aircraft's paint reads them) and
// its colour; every triangle's corners in their order, the sections and their materials; the box, the sphere, what is added to
// them, and from how far each level is drawn. Battle/AirHull.cpp, Battle/StraightMesh.cpp and the copies' meshes of
// Battle/AirBattle.cpp (cut by run.sh) are the game's as they stand; only the engine is a stand-in (Tools/air_hull_mesh).
//   quick_planes_test <Content> [quick] <painted aircraft>...
#include "Battle/StraightMesh.cpp"
#include "Battle/AirHull.cpp"
#include "Battle/AirLooks.h"
#include "Battle/AirScrew.h"

namespace AirParts
{
	/** What the copies' meshes read of a shape (AirBattle.cpp's FShape has more). */
	struct FShape
	{
		TArray<FVector> Points, Normals;
		TArray<int32> Triangles;
		TArray<FColor> Colors;
		TArray<FVector2D> Sheen;
		struct FScrewAt { FVector Hub; double Radius = 0.0; int32 Blades = 3; };
		TArray<FScrewAt> Screws;
		bool bBlurDisc = false, bCloudVeil = false;
		AirLooks::CloudLaw CloudVeil;
	};
#include "cut_stills.inl"
}

namespace
{
	int Faults = 0;
	size_t Meshes = 0, Triangles = 0, Points = 0;
	void Check(bool bTrue, const std::string& What)
	{
		if (!bTrue && ++Faults <= 40) std::printf("  FAIL %s\n", What.c_str());
	}
	template <class T> bool Alike(const std::vector<T>& A, const std::vector<T>& B)
	{
		return A.size() == B.size() && (A.empty() || std::memcmp(A.data(), B.data(), A.size() * sizeof(T)) == 0);
	}
	bool Alike(const FVector& A, const FVector& B) { return std::memcmp(&A, &B, sizeof(FVector)) == 0; }

	/** Edited the mesh by way of the editing format, Straight the same laid straight. */
	void Same(const UStaticMesh* Edited, const UStaticMesh* Straight, const std::string& What)
	{
		Check((Edited == nullptr) == (Straight == nullptr), What + ": one way makes a mesh and the other none");
		if (!Edited || !Straight) return;
		++Meshes;
		const UStaticMesh &A = *Edited, &B = *Straight;
		bool bInks = A.Materials.Num() == B.Materials.Num();
		for (int32 K = 0; bInks && K < A.Materials.Num(); ++K) bInks = A.Materials[K].Ink == B.Materials[K].Ink && A.Materials[K].Slot == B.Materials[K].Slot;
		Check(bInks, What + ": the materials");
		Check(A.NeverStream == B.NeverStream && A.bDoFastBuild == B.bDoFastBuild && A.bInited && B.bInited && A.bExtended && B.bExtended && A.bAllowCPUAccess == B.bAllowCPUAccess && A.Drawn->bRays == B.Drawn->bRays, What + ": the mesh's own settings");
		Check(Alike(A.More, B.More) && Alike(A.Less, B.Less), What + ": what is added to its box");
		const FBoxSphereBounds &Box = A.Drawn->Bounds, &Other = B.Drawn->Bounds;
		Check(Alike(Box.Origin, Other.Origin) && Alike(Box.BoxExtent, Other.BoxExtent) && Box.SphereRadius == Other.SphereRadius && Box.SphereRadius > 0.0, What + ": its box and sphere");
		const TArray<FStaticMeshLODResources> &Ones = A.Drawn->LODResources, &Twos = B.Drawn->LODResources;
		Check(Ones.Num() == Twos.Num() && Ones.Num() > 0, What + ": its levels");
		Check(A.Infos.M.size() == B.Infos.M.size(), What + ": its sections' list");
		for (const auto& Each : A.Infos.M)
		{
			const auto Its = B.Infos.M.find(Each.first);
			Check(Its != B.Infos.M.end() && Its->second.MaterialIndex == Each.second.MaterialIndex && Its->second.bCastShadow == Each.second.bCastShadow && Its->second.bEnableCollision == Each.second.bEnableCollision, What + ": a section in its list");
		}
		for (int32 L = 0; L < Ones.Num() && L < Twos.Num(); ++L)
		{
			const std::string At = What + ", level " + std::to_string(L);
			const FStaticMeshLODResources &X = Ones[L], &Y = Twos[L];
			Check(A.Drawn->ScreenSize[L].Default == B.Drawn->ScreenSize[L].Default, At + ": from how far it is drawn");
			Check(Alike(X.VertexBuffers.PositionVertexBuffer.V, Y.VertexBuffers.PositionVertexBuffer.V), At + ": the places");
			Check(Alike(X.VertexBuffers.ColorVertexBuffer.V, Y.VertexBuffers.ColorVertexBuffer.V) && X.bHasColorVertexData && Y.bHasColorVertexData, At + ": the colours");
			const FStaticMeshVertexBuffer &P = X.VertexBuffers.StaticMeshVertexBuffer, &Q = Y.VertexBuffers.StaticMeshVertexBuffer;
			Check(P.bFullUvs == Q.bFullUvs && P.bHighTangents == Q.bHighTangents, At + ": how finely it is kept");
			Check(Alike(P.Z, Q.Z), At + ": the facings");
			Check(Alike(P.X, Q.X), At + ": the ways along");
			Check(Alike(P.Y, Q.Y), At + ": the ways across");
			bool bPlaces = P.Pairs == 8 && Q.Pairs == 1 && P.Uv.size() == Q.Uv.size() * 8, bNought = true;
			for (size_t I = 0; bPlaces && I < Q.Uv.size(); ++I)
			{
				bPlaces = std::memcmp(&P.Uv[I * 8], &Q.Uv[I], sizeof(FVector2f)) == 0;
				for (size_t K = 1; K < 8; ++K) bNought = bNought && P.Uv[I * 8 + K].X == 0.0f && P.Uv[I * 8 + K].Y == 0.0f;
			}
			Check(bPlaces, At + ": the sheet places");
			Check(bNought, At + ": a second sheet place");
			bool bCorners = X.IndexBuffer.V.Num() == Y.IndexBuffer.V.Num() && X.IndexBuffer.Stride == Y.IndexBuffer.Stride && X.IndexBuffer.bCpu == Y.IndexBuffer.bCpu;
			for (int32 I = 0; bCorners && I < X.IndexBuffer.V.Num(); ++I) bCorners = X.IndexBuffer.V[I] == Y.IndexBuffer.V[I];
			Check(bCorners, At + ": the triangles");
			bool bSections = X.Sections.Num() == Y.Sections.Num();
			for (int32 S = 0; bSections && S < X.Sections.Num(); ++S)
			{
				const FStaticMeshSection &M = X.Sections[S], &N = Y.Sections[S];
				bSections = M.MaterialIndex == N.MaterialIndex && M.FirstIndex == N.FirstIndex && M.NumTriangles == N.NumTriangles && M.MinVertexIndex == N.MinVertexIndex && M.MaxVertexIndex == N.MaxVertexIndex && M.bEnableCollision == N.bEnableCollision && M.bCastShadow == N.bCastShadow;
			}
			Check(bSections, At + ": the sections");
			Triangles += static_cast<size_t>(X.IndexBuffer.V.Num() / 3);
			Points += X.VertexBuffers.PositionVertexBuffer.V.size();
		}
	}

	std::atomic<int32>* Switch = nullptr;
	double Filling = 0.0, Handing = 0.0; // (straight: on whatever threads, and on the game's)
	double Now() { return FPlatformTime::Seconds() * 1000.0; }
	/** Make done with the switch off and on. Each gives what it filled, and Take the mesh of it on the game's thread. */
	template <class M, class T> void Both(const std::string& What, const M& Make, const T& Take)
	{
		*Switch = 0;
		auto Old = Make();
		*Switch = 1;
		double Began = Now();
		auto New = Make();
		Filling += Now() - Began;
		// (turned back between the filling and the making, as a player may: each is made as it was filled)
		UStaticMesh* One = Take(Old);
		*Switch = 0;
		Began = Now();
		UStaticMesh* Two = Take(New);
		Handing += Now() - Began;
		Same(One, Two, What);
	}
	void Tell(const std::string& What)
	{
		std::printf("  %-42s %4zu meshes, %8zu triangles, %8zu points: filled in %.0f ms, handed over in %.1f", What.c_str(), Meshes, Triangles, Points, Filling, Handing);
		// (sections whose material is not the one of their place among the mesh's own: a mesh may have paint on sheet B alone)
		std::printf(UStaticMesh::OtherNumbers > 0 ? ", %d sections out of their number\n" : "\n", UStaticMesh::OtherNumbers);
		UStaticMesh::OtherNumbers = 0;
		Check(Meshes > 0, What + ": nothing compared");
		Meshes = Triangles = Points = 0;
		Filling = Handing = 0.0;
		StubKept::All.clear();
	}

	AirHullPack::V3 PlaceOf(const AirHullPack::Piece& Of, size_t I) { return { Of.At[I * 3], Of.At[I * 3 + 1], Of.At[I * 3 + 2] }; }
	AirHullPack::V3 WayOf(const AirHullPack::Piece& Of, size_t I) { return { Of.Out[I * 4] / 32767.0, Of.Out[I * 4 + 1] / 32767.0, Of.Out[I * 4 + 2] / 32767.0 }; }

	/** Paint for a skin out of her own triangles: every Step-th, a little off her, in a few colours. */
	AirHull::FPaint PaintFrom(const AirHullPack::Group& Body, const AirHull::FFrame& Frame, size_t Step, float Size)
	{
		AirHull::FPaint Out;
		const AirHullPack::Piece& From = Body.Of[2][0].At.empty() ? Body.Of[2][1] : Body.Of[2][0];
		for (size_t T = 0; T + 2 < From.Corners.size(); T += 3 * Step)
		{
			const FColor Tone(static_cast<uint8>(T % 251), static_cast<uint8>(T % 83), static_cast<uint8>(T % 199), 255);
			for (size_t K = 0; K < 3; ++K)
			{
				const size_t C = From.Corners[T + K], Mid = From.Corners[T];
				const AirHullPack::V3 At = PlaceOf(From, Mid) + (PlaceOf(From, C) - PlaceOf(From, Mid)) * static_cast<double>(Size);
				Out.Points.Add(Frame.Place(At));
				Out.Facings.Add(Frame.Way(WayOf(From, C)));
				Out.Colours.Add(Tone);
			}
		}
		return Out;
	}
}

int main(int Count, char** Words)
{
	if (Count < 2)
	{
		std::printf("quick_planes_test <Content> [quick] <painted aircraft>...\n");
		return 2;
	}
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	const std::string Content = Words[1];
	const bool bQuick = Count > 2 && std::string(Words[2]) == "quick";
	FPaths::Content = std::wstring(Content.begin(), Content.end());
	Switch = StubVars::All[L"tc.Speed.QuickPlanes"];
	Check(Switch && *Switch == 0 && !AirHull::Straight(), "the switch: 0 as it comes");
	if (!Switch) return 1;

	UObject Owner;
	UMaterialInterface Papers[4];
	TArray<UMaterialInterface*> Inks, FarInks;
	for (int32 K = 0; K < Kinds; ++K) Inks.Add(&Papers[K]);
	for (int32 K = 0; K < AirFar::Parts; ++K) FarInks.Add(&Papers[K]);
	const auto Hang = [&Owner, &Inks](const UStaticMesh* Over) { return [&Owner, &Inks, Over](auto& Filled) { return AirHull::FilledMeshOf(&Owner, *Filled, Inks, Over); }; };

	// Every painted aircraft: her body, each of her doors, turrets and flaps measured by it, all of them at once; a group's
	// colours and marks laid on her; and her far skin at each of its levels in the same paint.
	std::vector<std::string> Names = { "B17New" };
	for (int32 K = bQuick ? 3 : 2; K < Count; ++K)
	{
		if (std::string(Words[K]) != Names[0]) Names.push_back(Words[K]);
	}
	FString Why;
	const AirHull::FFrame Frame{ FVector(12.5, -3.25, 40.0), 100.0 };
	AirHull::FPackRef Boeing;
	size_t Far = 0;
	for (const std::string& Kind : Names)
	{
		const std::wstring Wide(Kind.begin(), Kind.end());
		const AirHull::FPackRef Pack = Kind == "B17New" ? AirHull::Read(Why) : AirHull::ReadKind(FString(Wide.c_str()), Why);
		if (!Pack.IsValid())
		{
			std::printf("  FAIL %s: %ls\n", Kind.c_str(), *Why);
			return 1;
		}
		if (Kind == "B17New") Boeing = Pack;
		const auto Of = [&Pack, &Frame](std::vector<int> Which) { return [&Pack, &Frame, Which]() { TArray<const AirHullPack::Group*> Groups; for (const int W : Which) Groups.Add(&Pack->Hull.Groups[static_cast<size_t>(W)]); return AirHull::FillOf(Groups, Frame); }; };
		Both(Kind + ": her body", Of({ 0 }), Hang(nullptr));
		*Switch = 0;
		TArray<const AirHullPack::Group*> Body;
		Body.Add(&Pack->Hull.Groups[0]);
		const UStaticMesh* Whole = AirHull::MeshOf(&Owner, Body, Frame, Inks);
		std::vector<int> All;
		for (size_t G = 0; G < Pack->Hull.Groups.size(); ++G)
		{
			All.push_back(static_cast<int>(G));
			if (G > 0) Both(Kind + ": her " + Pack->Hull.Groups[G].Name, Of({ static_cast<int>(G) }), Hang(Whole));
		}
		Both(Kind + ": all of her", Of(All), Hang(Whole));
		Tell(Kind);
		*Switch = 0;
		Whole = AirHull::MeshOf(&Owner, Body, Frame, Inks);
		for (const bool bEarned : { true, false })
		{
			Both(Kind + ": paint", [&]() {
				const auto Laying = AirHull::Lay(Pack, Frame, bEarned ? PaintFrom(Pack->Hull.Groups[0], Frame, 41, 1.0f) : AirHull::FPaint(), PaintFrom(Pack->Hull.Groups[0], Frame, 173, 2.5f), false);
				Laying->Done.Wait();
				return Laying->Filled; }, [&](auto& Filled) { return AirHull::InkMeshOf(&Owner, Filled.Get(), Inks, Whole); });
		}
		const AirHull::FPackRef Skin = AirHull::ReadKind(FString((L"Far/" + Wide).c_str()), Why);
		if (Skin.IsValid())
		{
			++Far;
			for (const bool bTwo : { false, true })
			{
				const auto Lay = [&](int32 On) { *Switch = On; const auto Laying = AirHull::LayFar(Skin, Frame, PaintFrom(Pack->Hull.Groups[0], Frame, 43, 1.0f), PaintFrom(Pack->Hull.Groups[0], Frame, 179, 2.0f), 24.0, bTwo); Laying->Done.Wait(); return Laying; };
				const auto Old = Lay(0);
				double Began = Now();
				const auto New = Lay(1);
				Filling += Now() - Began;
				for (int32 L = 0; L < AirFar::Levels; ++L)
				{
					Check(Old->Triangles[L] == New->Triangles[L], Kind + ": far, the count of triangles");
					UStaticMesh* One = AirHull::FarMeshOf(&Owner, *Old, L, FarInks);
					Began = Now();
					UStaticMesh* Two = AirHull::FarMeshOf(&Owner, *New, L, FarInks);
					Handing += Now() - Began;
					Same(One, Two, Kind + ": far, level " + std::to_string(L));
				}
			}
		}
		Tell(Kind + "'s paint and far skin");
	}
	Check(Far > 0 || bQuick, "no far skins");

	// The new B-17 torn, sooty, in her own paint and that cut for a wreck.
	{
		const AirHull::FPackRef& Pack = Boeing;
		*Switch = 0;
		TArray<const AirHullPack::Group*> Body;
		Body.Add(&Pack->Hull.Groups[0]);
		const UStaticMesh* Whole = AirHull::MeshOf(&Owner, Body, Frame, Inks);
		const auto Tear = [&](int32 On) { *Switch = On; const auto Tearing = AirHull::TearAside(Pack, Frame); Tearing->Done.Wait(); return Tearing; };
		const auto Old = Tear(0);
		double Began = Now();
		const auto New = Tear(1);
		Filling += Now() - Began;
		Check(Old->Pieces.Num() == New->Pieces.Num() && Old->Pieces.Num() == AirHullTear::Parts + AirHullTear::Breaks * 2, "torn: the pieces");
		for (int32 K = 0; K < Old->Pieces.Num(); ++K)
		{
			UStaticMesh* One = AirHull::FilledMeshOf(&Owner, *Old->Pieces[K], Inks, Whole);
			Began = Now();
			UStaticMesh* Two = AirHull::FilledMeshOf(&Owner, *New->Pieces[K], Inks, Whole);
			Handing += Now() - Began;
			Same(One, Two, "torn piece " + std::to_string(K));
			// (made once: what was filled is the mesh's now)
			Check(AirHull::FilledMeshOf(&Owner, *New->Pieces[K], Inks, Whole) == nullptr, "torn piece " + std::to_string(K) + ": made a second time");
		}
		Tell("the B-17's torn parts and ends");
		Whole = (*Switch = 0, AirHull::MeshOf(&Owner, Body, Frame, Inks));
		for (int32 Engine = 1; Engine <= 4; ++Engine)
		{
			for (int32 Stage = 1; Stage <= AirHull::SootStages; ++Stage)
			{
				const int Spread = StubSpread;
				Both("soot " + std::to_string(Engine) + " " + std::to_string(Stage), [&]() { const auto Sooting = AirHull::LaySoot(Pack, Engine, Stage, Frame); Sooting->Done.Wait(); return Sooting->Filled; }, Hang(Whole));
				Check(StubSpread == Spread, "soot: more threads than its own");
			}
		}
		Tell("the B-17's soot");
		Whole = (*Switch = 0, AirHull::MeshOf(&Owner, Body, Frame, Inks));
		const auto Take = [&](auto& Filled) { return AirHull::InkMeshOf(&Owner, Filled.Get(), Inks, Whole); };
		for (int32 N = 0; N < 2; ++N)
		{
			Both("her own paint " + std::to_string(N), [&]() { const auto Laying = AirHull::LayOwn(Pack, AirHullOwn::Of(N, 5 + N * 9), N, 100.0, false); Laying->Done.Wait(); return Laying->Filled; }, Take);
			const auto Laying = AirHull::LayOwn(Pack, AirHullOwn::Of(N, 5 + N * 9), N, 100.0, true);
			Laying->Done.Wait();
			for (int32 Mask = 1; Mask <= AirHullTear::AllParts; Mask += bQuick ? 9 : 1)
			{
				Both("her own paint, cut for " + std::to_string(Mask), [&]() { const auto Cut = AirHull::CutAside(Laying, Mask, 100.0); Cut->Done.Wait(); return Cut->Filled; }, Take);
			}
		}
		// (nothing in it: no mesh, either way)
		for (const int32 On : { 0, 1 })
		{
			*Switch = On;
			const auto None = AirHull::FillInk(AirHullPack::Ink(), AirHullPack::Ink(), Frame);
			Check(AirHull::InkMeshOf(&Owner, None.Get(), Inks, Whole) == nullptr, "nothing laid, and a mesh of it");
		}
		Tell("the B-17's own paint, whole and cut");
	}

	// The copies: a shape's points, facings, colours and finish as they are, its airscrews' haze a section of its own.
	{
		const AirHullPack::Piece& From = Boeing->Hull.Groups[0].Of[2][0];
		for (int32 N = 0; N < 24; ++N)
		{
			AirParts::FShape Shape;
			const size_t Many = From.At.size() / 3 / (N % 5 == 4 ? 60 : 1);
			for (size_t I = 0; I < Many; ++I)
			{
				Shape.Points.Add(Frame.Place(PlaceOf(From, I)));
				// (facings of no length, of half of one, and in the last shapes one short)
				if (N % 6 != 5 || I + 1 < Many) Shape.Normals.Add(I % 97 == 0 ? FVector::ZeroVector : Frame.Way(WayOf(From, I)) * (I % 3 == 0 ? 0.5 : 1.0));
				Shape.Colors.Add(FColor(static_cast<uint8>(I * 7), static_cast<uint8>(I * 13), static_cast<uint8>(I * 29), static_cast<uint8>(255 - I % 40)));
				if (N % 3 == 1) Shape.Sheen.Add(FVector2D(static_cast<double>(I % 90) / 100.0, static_cast<double>(I % 7) / 7.0));
			}
			for (size_t C = 0; C + 2 < From.Corners.size(); C += 3)
			{
				// (and triangles with a corner that is not there, or two in one place)
				const int32 A = static_cast<int32>(From.Corners[C]), B = static_cast<int32>(From.Corners[C + 1]), D = static_cast<int32>(From.Corners[C + 2]);
				Shape.Triangles.Add(C % 303 == 0 ? -1 : A);
				Shape.Triangles.Add(C % 501 == 0 ? A : B);
				Shape.Triangles.Add(D);
			}
			if (N % 4 != 0)
			{
				for (int32 S = 0; S < N % 4 + 1; ++S) Shape.Screws.Add({ FVector(-300.0, 250.0 * S - 400.0, 20.0), 150.0 + 11.0 * S, 2 + (S + N) % 3 });
			}
			Shape.bBlurDisc = N % 8 >= 4;
			Shape.bCloudVeil = N % 8 >= 6;
			for (const bool bHaze : { true, false })
			{
				const auto Still = [&]() { return AirParts::StillOf(&Owner, Shape, &Papers[0], bHaze ? &Papers[1] : nullptr); };
				Both("copy " + std::to_string(N), Still, [](UStaticMesh* Made) { return Made; });
			}
			Both("haze " + std::to_string(N), [&]() { return AirParts::HazeStillOf(&Owner, Shape, &Papers[1]); }, [](UStaticMesh* Made) { return Made; });
			Shape.Triangles = TArray<int32>{ 5, 5, 6, 1, -1, 2 };
			Both("copy of nothing " + std::to_string(N), [&]() { return AirParts::StillOf(&Owner, Shape, &Papers[0], &Papers[1]); }, [](UStaticMesh* Made) { return Made; });
		}
		Tell("copies and their airscrews' haze");
	}
	std::printf(Faults == 0 ? "pass: every mesh of an air battle's aircraft the same both ways, to the bit\n" : "%d faults\n", Faults);
	return Faults == 0 ? 0 : 1;
}
