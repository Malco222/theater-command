// tc.Speed.StraightCloth: the dressed men's meshes worked out over the cores and handed straight to the drawing buffers
// (Battle/LandCloth.cpp's MakeReady, Battle/StraightMesh.cpp's Prepare and Finish), held to the way before it, one after
// another through the engine's editing format. Both are the game's own code, cut from the files as they stand by run.sh,
// over a small stand-in for Unreal (stub.h). For every battle given: the same parts in the same order with the same names,
// and in each mesh the same points, facings, colours, coordinates, triangles, precision, bounds and settings to the bit;
// the one difference is the count of nought pairs after a point's own (one for three or more).
// Usage: straight_cloth_test <soldiers folder> <armies.json> <recording.json[,USA=JAP;GER=CHN]> ...
#include "stub.h"

#include "Battle/LandMen.h"
#define private public
#include "Battle/LandCloth.h"
#undef private
#include "cut_cloth.inl" // (Battle/LandCloth.cpp up to its drawing)
#include "Battle/StraightMesh.cpp"

#include <filesystem>
#include <fstream>
#include <sstream>

void FLandCloth::OutAll() {}
int LandClothPlain::Asked() { return 0; } // (tc.Speed.PlainMen as it comes: no plainer body made)

namespace
{
	int Failed = 0;
	void Check(bool bTrue, const std::string& What)
	{
		if (!bTrue && ++Failed <= 20)
		{
			std::printf("FAILED: %s\n", What.c_str());
		}
	}
	std::string ReadFile(const std::string& Path)
	{
		std::ifstream F(Path, std::ios::binary);
		std::stringstream S;
		S << F.rdbuf();
		return S.str();
	}
	/** The recording fought by other armies: "USA=UK;GER=ITA" (neither side's own is among the others'). */
	std::string FoughtBy(std::string Text, const std::string& Swaps)
	{
		std::stringstream List(Swaps);
		for (std::string One; std::getline(List, One, ';');)
		{
			const size_t Eq = One.find('=');
			const std::string From = "\"" + One.substr(0, Eq) + "\"", Into = "\"" + One.substr(Eq + 1) + "\"";
			for (size_t P = Text.find(From); P != std::string::npos; P = Text.find(From, P + Into.size())) Text.replace(P, From.size(), Into);
		}
		return Text;
	}

	template <class T> bool Same(const std::vector<T>& A, const std::vector<T>& B)
	{
		return A.size() == B.size() && (A.empty() || std::memcmp(A.data(), B.data(), A.size() * sizeof(T)) == 0);
	}
	bool Same(const FVector& A, const FVector& B) { return std::memcmp(&A, &B, sizeof(A)) == 0; }

	/** One mesh against the other: Old through the editing format, New straight. */
	void Compare(const UStaticMesh& Old, const UStaticMesh& New, const std::string& Name)
	{
		const FStaticMeshRenderData& A = *Old.GetRenderData();
		const FStaticMeshRenderData& B = *New.GetRenderData();
		Check(A.LODResources.Num() == 1 && B.LODResources.Num() == 1, Name + ": one level");
		const FStaticMeshLODResources& P = A.LODResources[0];
		const FStaticMeshLODResources& Q = B.LODResources[0];
		Check(Same(P.VertexBuffers.PositionVertexBuffer.V, Q.VertexBuffers.PositionVertexBuffer.V), Name + ": the points");
		Check(Same(P.VertexBuffers.ColorVertexBuffer.V, Q.VertexBuffers.ColorVertexBuffer.V), Name + ": the colours");
		const FStaticMeshVertexBuffer& V = P.VertexBuffers.StaticMeshVertexBuffer;
		const FStaticMeshVertexBuffer& W = Q.VertexBuffers.StaticMeshVertexBuffer;
		Check(Same(V.X, W.X) && Same(V.Y, W.Y) && Same(V.Z, W.Z), Name + ": the facings");
		Check(V.bFullUvs == W.bFullUvs && V.bHighTangents == W.bHighTangents, Name + ": the precision");
		Check(W.Pairs == 2 || W.Pairs == 4 || W.Pairs == 5, Name + ": its own pairs and one nought");
		const size_t Count = P.VertexBuffers.PositionVertexBuffer.V.size();
		bool bPairs = V.Uv.size() == Count * V.Pairs && W.Uv.size() == Count * W.Pairs;
		for (size_t I = 0; bPairs && I < Count; ++I)
		{
			// (a pair past the last one kept is read as the last)
			for (uint32 K = 0; K < V.Pairs; ++K)
			{
				const FVector2f& Was = V.Uv[I * V.Pairs + K];
				const FVector2f& Is = W.Uv[I * W.Pairs + std::min(K, W.Pairs - 1)];
				bPairs = bPairs && std::memcmp(&Was, &Is, sizeof(Was)) == 0;
			}
		}
		Check(bPairs, Name + ": the coordinates");
		bool bCorners = P.IndexBuffer.V.Num() == Q.IndexBuffer.V.Num() && P.IndexBuffer.Stride == Q.IndexBuffer.Stride && P.IndexBuffer.bCpu == Q.IndexBuffer.bCpu;
		for (int32 K = 0; bCorners && K < P.IndexBuffer.V.Num(); ++K) bCorners = P.IndexBuffer.V[K] == Q.IndexBuffer.V[K];
		Check(bCorners, Name + ": the triangles");
		Check(P.Sections.Num() == 1 && Q.Sections.Num() == 1, Name + ": one section");
		const FStaticMeshSection& S = P.Sections[0];
		const FStaticMeshSection& T = Q.Sections[0];
		Check(S.MaterialIndex == T.MaterialIndex && S.FirstIndex == T.FirstIndex && S.NumTriangles == T.NumTriangles && S.MinVertexIndex == T.MinVertexIndex && S.MaxVertexIndex == T.MaxVertexIndex
				&& S.bEnableCollision == T.bEnableCollision && S.bCastShadow == T.bCastShadow, Name + ": the section");
		Check(P.bHasColorVertexData == Q.bHasColorVertexData && A.bRays == B.bRays && Same(A.Bounds.Origin, B.Bounds.Origin) && Same(A.Bounds.BoxExtent, B.Bounds.BoxExtent)
				&& A.Bounds.SphereRadius == B.Bounds.SphereRadius && A.ScreenSize[0].Default == B.ScreenSize[0].Default, Name + ": the bounds");
		Check(Old.NeverStream == New.NeverStream && Old.bDoFastBuild == New.bDoFastBuild && Old.bInited && New.bInited && Old.bExtended && New.bExtended
				&& Old.Materials.Num() == New.Materials.Num() && Same(Old.PositiveBoundsExtension, New.PositiveBoundsExtension) && Same(Old.NegativeBoundsExtension, New.NegativeBoundsExtension)
				&& Old.Infos.M.size() == New.Infos.M.size(), Name + ": the settings");
	}

	struct Made
	{
		TArray<TObjectPtr<UObject>> Keep;
		std::unique_ptr<FLandCloth> Cloth;
		FDressClock Clock;
		double Ms = 0.0;
	};
	/** The cloth grown for a crowd, from set From and man FromMan on (as though the ones before had come with an earlier piece). */
	Made Grown(const LandMen::Crowd& Men, bool bStraight, int32 From = 0, int32 FromMan = 0)
	{
		static AActor Owner;
		static UMaterialInterface Near, Far;
		static UMaterialInstance Ink;
		Made Out;
		// (Keep is read by the cloth for as long as it lives, and a Made is moved: its array is only filled here)
		TheaterSpeed::bStraight = bStraight;
		Out.Cloth = std::make_unique<FLandCloth>(&Owner, nullptr, &Near, &Far, &Ink, 100.0, Out.Keep);
		Out.Cloth->SetsMade = From;
		Out.Cloth->GrownTo = FromMan;
		const double Began = FPlatformTime::Seconds();
		Check(Out.Cloth->Grow(Men), "Grow");
		Out.Ms = (FPlatformTime::Seconds() - Began) * 1000.0;
		Out.Clock = DressClock;
		Check(!Out.Cloth->Ready.IsValid(), "what was made ahead let go");
		return Out;
	}

	void CompareAll(const Made& Old, const Made& New, const std::string& Name, bool bAllStraight = true)
	{
		const FLandCloth& A = *Old.Cloth;
		const FLandCloth& B = *New.Cloth;
		Check(A.Parts.Num() > 0 && A.Parts.Num() == B.Parts.Num() && Old.Keep.Num() == New.Keep.Num(), Name + ": as many parts");
		Check(Old.Clock.Straight == 0 && Old.Clock.Meshes == New.Clock.Meshes && Old.Clock.Points == New.Clock.Points && Old.Clock.Triangles == New.Clock.Triangles, Name + ": the counts for the log");
		Check(!bAllStraight || New.Clock.Straight == New.Clock.Meshes, Name + ": every mesh made ahead");
		Check(A.PartOf.Num() == B.PartOf.Num() && A.HatsTried.Num() == B.HatsTried.Num() && A.SetsLost.Num() == 0 && B.SetsLost.Num() == 0, Name + ": the names");
		for (const TPair<int64, int32>& Each : A.PartOf)
		{
			const int32* Other = B.PartOf.Find(Each.Key);
			Check(Other && *Other == Each.Value, Name + ": a part's name");
		}
		for (int32 I = 0; I < std::min(A.Parts.Num(), B.Parts.Num()); ++I)
		{
			const UInstancedStaticMeshComponent* Was = A.Parts[I].Copies.Get();
			const UInstancedStaticMeshComponent* Is = B.Parts[I].Copies.Get();
			Check(Was->bShadow == Is->bShadow && Was->Numbers == Is->Numbers && Same(A.Parts[I].Middle, B.Parts[I].Middle) && A.Parts[I].bOwn == B.Parts[I].bOwn, Name + ": a part's settings");
			Compare(*Was->Mesh, *Is->Mesh, Name + ", part " + std::to_string(I));
		}
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		return 2;
	}
	Stub::Game = std::this_thread::get_id();
	const std::string Folder = Argv[1];
	const std::string Armies = ReadFile(Argv[2]);
	std::string Err;
	std::vector<std::pair<std::string, std::shared_ptr<LandMen::Soldier>>> Files;
	std::map<std::string, LandMen::Soldier> Twins;
	std::vector<std::string> Names;
	for (const auto& F : std::filesystem::directory_iterator(Folder + "/Cloth"))
	{
		const std::string Name = F.path().filename().string();
		// (a "_sailor" is the ships' own man, dressed by ShipCrewDress: no land battle asks for him)
		if (Name.rfind("soldier_", 0) == 0 && F.path().extension() == ".json" && Name.find("_gore.") == std::string::npos && Name.find("_sailor.") == std::string::npos) Names.push_back(Name.substr(8, Name.size() - 13));
	}
	std::sort(Names.begin(), Names.end());
	for (const std::string& Army : Names)
	{
		const std::string Name = "/soldier_" + Army, Text = ReadFile(Folder + Name + ".json");
		if (Text.empty()) continue;
		auto One = std::make_shared<LandMen::Soldier>();
		if (!One->Load(Text, Err) || !One->Dress(ReadFile(Folder + "/Cloth" + Name + ".json"), Err)) { std::printf("cannot dress %s: %s\n", Army.c_str(), Err.c_str()); return 1; }
		const std::string Gore = ReadFile(Folder + Name + "_gore.json"), Torn = ReadFile(Folder + "/Cloth" + Name + "_gore.json");
		if (!Gore.empty() && !Torn.empty())
		{
			LandMen::Soldier& Twin = Twins[Army];
			if (!Twin.Load(Gore, Err) || !Twin.DressTorn(*One, Torn, Err)) { std::printf("cannot dress %s's gore twin: %s\n", Army.c_str(), Err.c_str()); return 1; }
		}
		Files.emplace_back(Army, One);
	}
	std::printf("%zu dressed files, %zu gore twins\n", Files.size(), Twins.size());
	const int Most = static_cast<int>(std::max(1u, std::min(4u, std::thread::hardware_concurrency())));
	for (int A = 3; A < Argc; ++A)
	{
		const std::string Asked = Argv[A], Path = Asked.substr(0, Asked.find(',')), Swaps = Asked.find(',') == std::string::npos ? "" : Asked.substr(Asked.find(',') + 1);
		const std::string Name = std::filesystem::path(Path).stem().string() + (Swaps.empty() ? "" : " by " + Swaps);
		const int FailedBefore = Failed;
		LandMen::Crowd Men;
		for (const auto& Each : Files) Men.AddSoldier(Each.first, Each.second);
		for (const auto& Each : Twins)
		{
			std::string Why;
			if (!Men.AddGore(Each.first, Each.second, Why)) { std::printf("%s's gore twin was not taken: %s\n", Each.first.c_str(), Why.c_str()); return 1; }
		}
		Men.SetGore(true);
		Men.SetRunStyles(true);
		Men.SetCloth(true);
		const LandMen::GroundFn Flat = [](double, double) { LandMen::Ground G; G.Height = 0.0f; G.Normal = { 0.0f, 0.0f, 1.0f }; return G; };
		if (!Men.ReadArmies(Armies, Err) || !Men.Build(FoughtBy(ReadFile(Path), Swaps), Flat, Err)) { std::printf("cannot build %s: %s\n", Name.c_str(), Err.c_str()); return 1; }
		Stub::Cores = Most;
		const Made Old = Grown(Men, false);
		const Made New = Grown(Men, true);
		CompareAll(Old, New, Name);
		// (the later half of the sets and men alone, as a second growth in the middle of a fight has it)
		const int32 Half = Men.ClothSets() / 2, HalfMen = Men.Count() / 2;
		CompareAll(Grown(Men, false, Half, HalfMen), Grown(Men, true, Half, HalfMen), Name + ", the later half");
		// (the wait's own part: the filling on one core and on the machine's, the best of three)
		double Alone = 1e9, All = 1e9;
		for (int K = 0; K < 3; ++K)
		{
			Stub::Cores = 1;
			Alone = std::min(Alone, Grown(Men, true).Clock.Describe * 1000.0);
			Stub::Cores = Most;
			All = std::min(All, Grown(Men, true).Clock.Describe * 1000.0);
		}
		std::printf("%s: %d men, %d sets, %d parts, %d meshes, %d points, %d triangles, %s; worked out and filled in %.0f ms on one core, %.0f ms on %d (%.2f ms a mesh)\n", Name.c_str(), Men.Count(), Men.ClothSets(),
			New.Cloth->Parts.Num(), New.Clock.Meshes, New.Clock.Points, New.Clock.Triangles, Failed == FailedBefore ? "all the same" : "NOT THE SAME", Alone, All, Most, Alone / std::max(1, New.Clock.Meshes));
	}
	std::printf(Failed ? "%d checks failed\n" : "all checks pass\n", Failed);
	return Failed ? 1 : 0;
}
