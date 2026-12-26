// tc.Speed.SettleAhead: a land battle's torn ground (shell holes, vehicles' marks, dug earth) settling into static meshes
// worked out on another core (ALandBattle::SettleTorn and TornMadeAhead, Battle/LandBattle.cpp, cut as they stand by
// settle_cut.py) against the same settled on the game thread, over a small stand-in for Unreal (settle_stub.h).
// A recorded fight is played, its shells dig their holes and some tanks drive over the field, frame by frame. Of every piece
// that settles made ahead the same is settled the old way at once, twice: by tc.Speed.StraightMesh's way and by the editing
// format before it. The mesh laid is the same to the bit in all three, its levels, its sections and its bounds, and so is
// what draws it. And in every frame each piece of torn ground is drawn once: as it was sent or as it settled, never both,
// never neither; no more than two are asked of the other cores at once; none is laid that was torn again while it was worked
// on; with the switch turned back in the middle nothing stays asked; and a battle that ends first leaves the workers to it.
//   settle_test <Content> <trial words> [recording ...]     (SETTLE_UNTIL: the fight played no longer than so many seconds)
#include "settle_stub.h"

#include "Battle/LandBattle.h"
#include "Battle/LandCrater.h"
#include "Battle/LandCraterFar.h"
#include "Battle/LandFeed.h"
#include "Battle/LandField.h"
#include "Battle/LandHulk.h"
#include "Battle/LandPlay.h"
#include "Battle/LandScape.h"
#include "Battle/LandSight.h"
#include "Battle/LandTree.h"
#include "Battle/StraightMesh.cpp"

#include <array>
#include <fstream>
#include <sstream>

#include "cut_ahead.inl"

// What the settling reads of the battle's own state (Battle/LandBattleState.h has the rest).
struct FLandBattleState
{
	LandFeed::Recording Rec;
	std::unique_ptr<LandField::Ground> Field;
	LandCrater::Field Holes;
	LandCrater::Ruts Ruts;
	LandCrater::Dug Dug;
	std::map<std::array<int32, 3>, LandField::ThinPaint> Thinned;
	TArray<TSharedPtr<FLandTornAhead, ESPMode::ThreadSafe>> TornAhead;
	LandField::Rgb8 Thrown;
};

namespace TheaterSpeed
{
	inline bool bAhead = false;
	inline bool SettleAhead() { return bAhead; }
}
namespace LandCraterFar
{
	static int Far = 0;
	int Asked() { return Far; }
}
namespace LandParts
{
#include "cut_parts.inl"
}
#include "cut_settle.inl"

ALandBattle::ALandBattle() = default;

namespace
{
	int Faults = 0;
	long long Checks = 0;
	void Check(bool bTrue, const std::string& What)
	{
		++Checks;
		if (!bTrue && ++Faults <= 20) std::printf("  FAULT  %s\n", What.c_str());
	}
	template <class T> bool Same(const std::vector<T>& A, const std::vector<T>& B) { return A.size() == B.size() && (A.empty() || std::memcmp(A.data(), B.data(), A.size() * sizeof(T)) == 0); }
	template <class T> bool SameBytes(const T& A, const T& B) { return std::memcmp(&A, &B, sizeof(T)) == 0; }

	void CompareMesh(const UStaticMesh& Old, const UStaticMesh& New, const std::string& Name)
	{
		const FStaticMeshRenderData& A = *Old.GetRenderData();
		const FStaticMeshRenderData& B = *New.GetRenderData();
		Check(A.LODResources.Num() == B.LODResources.Num(), Name + ": as many levels");
		for (int32 L = 0; L < std::min(A.LODResources.Num(), B.LODResources.Num()); ++L)
		{
			const std::string At = Name + ", level " + std::to_string(L);
			const FStaticMeshLODResources& P = A.LODResources[L];
			const FStaticMeshLODResources& Q = B.LODResources[L];
			Check(!P.VertexBuffers.PositionVertexBuffer.V.empty() && Same(P.VertexBuffers.PositionVertexBuffer.V, Q.VertexBuffers.PositionVertexBuffer.V), At + ": the points");
			Check(Same(P.VertexBuffers.ColorVertexBuffer.V, Q.VertexBuffers.ColorVertexBuffer.V) && P.bHasColorVertexData == Q.bHasColorVertexData, At + ": the colours");
			const FStaticMeshVertexBuffer& V = P.VertexBuffers.StaticMeshVertexBuffer;
			const FStaticMeshVertexBuffer& W = Q.VertexBuffers.StaticMeshVertexBuffer;
			Check(Same(V.X, W.X) && Same(V.Y, W.Y) && Same(V.Z, W.Z) && V.bFullUvs == W.bFullUvs && V.bHighTangents == W.bHighTangents, At + ": the facings");
			// (its own pair of coordinates; the editing format keeps seven of nought behind it)
			const size_t Count = P.VertexBuffers.PositionVertexBuffer.V.size();
			bool bPairs = V.Uv.size() == Count * V.Pairs && W.Uv.size() == Count * W.Pairs;
			for (size_t I = 0; bPairs && I < Count; ++I) bPairs = SameBytes(V.Uv[I * V.Pairs], W.Uv[I * W.Pairs]);
			Check(bPairs, At + ": the coordinates");
			bool bCorners = P.IndexBuffer.V.Num() == Q.IndexBuffer.V.Num() && P.IndexBuffer.Stride == Q.IndexBuffer.Stride;
			for (int32 K = 0; bCorners && K < P.IndexBuffer.V.Num(); ++K) bCorners = P.IndexBuffer.V[K] == Q.IndexBuffer.V[K];
			Check(bCorners, At + ": the triangles");
			bool bSections = P.Sections.Num() == Q.Sections.Num();
			for (int32 K = 0; bSections && K < P.Sections.Num(); ++K)
			{
				const FStaticMeshSection& S = P.Sections[K];
				const FStaticMeshSection& T = Q.Sections[K];
				bSections = S.MaterialIndex == T.MaterialIndex && S.FirstIndex == T.FirstIndex && S.NumTriangles == T.NumTriangles && S.MinVertexIndex == T.MinVertexIndex && S.MaxVertexIndex == T.MaxVertexIndex
					&& S.bEnableCollision == T.bEnableCollision && S.bCastShadow == T.bCastShadow;
			}
			Check(bSections, At + ": the sections");
			Check(A.ScreenSize[L].Default == B.ScreenSize[L].Default, At + ": from where it is drawn");
		}
		Check(SameBytes(A.Bounds.Origin, B.Bounds.Origin) && SameBytes(A.Bounds.BoxExtent, B.Bounds.BoxExtent) && A.Bounds.SphereRadius == B.Bounds.SphereRadius, Name + ": the bounds");
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		std::ostringstream All;
		All << In.rdbuf();
		Out = All.str();
		return static_cast<bool>(In);
	}

	/** A fight and its torn ground, drawn by a battle that settles it ahead and, piece by piece, by one that does not. */
	struct FPlayed
	{
		TSharedPtr<FLandBattleState> State;
		ALandBattle* Battle = nullptr;
		ALandBattle* Old = nullptr;
		/** Which pieces have their procedural section filled; and the marks as they were sent, since what is driven in the
		 * quarter of a second between two sends lies in them already. */
		std::map<int64, bool> Sent;
		std::map<int64, LandField::Mesh> MarksSent;
		std::map<UProceduralMeshComponent*, size_t> Read;
		int Settled = 0, SettledAhead = 0, Kinds[3] = { 0, 0, 0 }, Levelled = 0, Stale = 0, Between = 0;
		long long Points = 0;
		double Ahead = 0.0, Now[2] = { 0.0, 0.0 };

		static ALandBattle* Make(const TSharedPtr<FLandBattleState>& Of, UMaterialInstanceDynamic* Ground, UMaterialInstanceDynamic* Tracks, UTexture2D* Rows)
		{
			ALandBattle* B = new ALandBattle(); // (never let go: its header names types that are not here)
			B->State = Of;
			B->GroundInk = Ground;
			B->TracksInk = Tracks;
			B->FieldRowsMap = Rows;
			B->TornBakeMs = 1.0e9; // (every piece of the frame: how many it takes at once is the clock's)
			return B;
		}
		void Send(int32 Kind, int32 A, int32 B, const LandField::Mesh& M)
		{
			if (!M.Empty() && !(Kind == 1 && State->Ruts.bPrints)) Battle->ThinOf(Kind, A, B, M); // (its colours, worked out as it is sent)
			const int64 Key = ALandBattle::TornKey(Kind, A, B);
			Sent[Key] = !M.Empty();
			if (Kind == 1) MarksSent[Key] = M;
			Battle->TornChanged(Kind, A, B);
		}
		UProceduralMeshComponent* Procedural(TArray<TObjectPtr<UProceduralMeshComponent>>& Of, int32 At)
		{
			while (Of.Num() <= At) Of.Add(StubNew<UProceduralMeshComponent>());
			return Of[At].Get();
		}
		/** What was dug since the last frame, and four times a second what was driven, sent as the game sends it. */
		void SendTorn(bool bMarks)
		{
			FLandBattleState& S = *State;
			for (const std::vector<double>& Cut : S.Holes.TakeCuts())
			{
				S.Dug.Cut(Cut);
				S.Ruts.Cut(Cut);
			}
			for (const int Tile : S.Dug.TakeSplit())
			{
				Battle->Tiles[Tile].bNearShown = true;
				Battle->Tiles[Tile].NearParts.SetNum(LandCrater::Dug::Split * LandCrater::Dug::Split);
				for (int32 Part = 0; Part < Battle->Tiles[Tile].NearParts.Num(); ++Part)
				{
					if (S.Dug.PartOf({ Tile, Part }).Empty()) continue;
					Battle->Tiles[Tile].NearParts[Part] = StubNew<UProceduralMeshComponent>();
					Send(2, Tile, Part, S.Dug.PartOf({ Tile, Part }));
				}
			}
			for (const LandCrater::Dug::Place& Where : S.Dug.TakeChanged())
				if (Battle->Tiles[Where.Tile].NearParts[Where.Part].IsValid()) Send(2, Where.Tile, Where.Part, S.Dug.PartOf(Where));
			for (const LandCrater::Field::Place& Where : S.Holes.TakeChanged())
			{
				Procedural(Battle->CraterMeshes, Where.Patch);
				Send(0, Where.Patch, Where.Section, S.Holes.Section(Where));
			}
			if (!bMarks) return;
			for (const LandCrater::Ruts::Place& Where : S.Ruts.TakeChanged())
			{
				Procedural(Battle->RutMeshes, Where.Patch);
				Send(1, Where.Patch, Where.Section, S.Ruts.Section(Where));
			}
		}
		UProceduralMeshComponent* ProcOf(const ALandBattle::FTornPiece& Piece) const
		{
			return Piece.Kind == 0 ? Battle->CraterMeshes[Piece.A].Get() : Piece.Kind == 1 ? Battle->RutMeshes[Piece.A].Get() : Battle->Tiles[Piece.A].NearParts[Piece.B].Get();
		}
		/** One piece settled by the old way, now: its component. */
		UStaticMeshComponent* OldWay(const ALandBattle::FTornPiece& Piece, bool bStraight, double& OutMs)
		{
			TArray<TSharedPtr<FLandTornAhead, ESPMode::ThreadSafe>> Asked = MoveTemp(State->TornAhead); // (the other battle's)
			State->TornAhead.Reset();
			TheaterSpeed::bAhead = false;
			TheaterSpeed::bStraightMesh = bStraight;
			Old->CraterMeshes = Battle->CraterMeshes;
			Old->RutMeshes = Battle->RutMeshes;
			Old->Tiles = Battle->Tiles;
			Old->FarHolesAsked = Battle->FarHolesAsked;
			Old->RealT = Battle->RealT;
			const int64 Key = ALandBattle::TornKey(Piece.Kind, Piece.A, Piece.B);
			ALandBattle::FTornPiece& Its = Old->TornPieces.FindOrAdd(Key);
			Its = Piece;
			Its.bHot = true;
			Its.Baked.Reset();
			Old->TornHot.Reset();
			Old->TornHot.Add(Key);
			UProceduralMeshComponent* Proc = ProcOf(Piece);
			const std::vector<int32> Were = Proc->Cleared;
			const double Began = FPlatformTime::Seconds();
			Old->SettleTorn();
			OutMs += (FPlatformTime::Seconds() - Began) * 1000.0;
			Proc->Cleared = Were;
			TheaterSpeed::bAhead = true;
			TheaterSpeed::bStraightMesh = false;
			State->TornAhead = MoveTemp(Asked);
			return Old->TornPieces.Find(Key)->Baked.Get();
		}
		/** A frame's settling, and what it left. */
		void Settle(const std::string& Name)
		{
			std::map<int64, const UStaticMeshComponent*> Was;
			for (const auto& Each : Battle->TornPieces) Was[Each.Key] = Each.Value.Baked.Get();
			const int32 AheadWas = Battle->TornAheadCount;
			const int AskedWas = StubPool::Get().Asked;
			for (const auto& One : State->TornAhead)
			{
				const ALandBattle::FTornPiece* Of = Battle->TornPieces.Find(One->PieceKey);
				if (Of->ChangedAt != One->Of) ++Stale;
			}
			const double Began = FPlatformTime::Seconds();
			Battle->SettleTorn();
			Ahead += TheaterSpeed::bAhead ? (FPlatformTime::Seconds() - Began) * 1000.0 : 0.0;
			SettledAhead += Battle->TornAheadCount - AheadWas;
			Check(State->TornAhead.Num() <= 2, Name + ": more than two pieces asked at once");
			Check(TheaterSpeed::bAhead || (State->TornAhead.Num() == 0 && StubPool::Get().Asked == AskedWas), Name + ": asked of another core with the switch at 0");
			for (const auto& One : State->TornAhead)
			{
				const ALandBattle::FTornPiece* Of = Battle->TornPieces.Find(One->PieceKey);
				Check(Of && Of->bHot && Of->ChangedAt == One->Of, Name + ": a piece torn again is still asked for");
			}
			const bool bAheadNow = TheaterSpeed::bAhead, bStraightNow = TheaterSpeed::bStraightMesh;
			for (const auto& Each : Battle->TornPieces)
			{
				const ALandBattle::FTornPiece Piece = Each.Value;
				const std::string At = Name + ", piece " + std::to_string(Piece.Kind) + "." + std::to_string(Piece.A) + "." + std::to_string(Piece.B);
				UProceduralMeshComponent* Proc = ProcOf(Piece);
				size_t& From = Read[Proc];
				for (; From < Proc->Cleared.size(); ++From) Sent[Piece.Kind == 2 ? Each.Key : ALandBattle::TornKey(Piece.Kind, Piece.A, Proc->Cleared[From])] = false;
			}
			for (const auto& Each : Battle->TornPieces)
			{
				const ALandBattle::FTornPiece Piece = Each.Value;
				const std::string At = Name + ", piece " + std::to_string(Piece.Kind) + "." + std::to_string(Piece.A) + "." + std::to_string(Piece.B);
				UStaticMeshComponent* Lies = Piece.Baked.Get();
				const LandField::Mesh& M = Piece.Kind == 0 ? State->Holes.Section({ Piece.A, Piece.B }) : Piece.Kind == 1 ? State->Ruts.Section({ Piece.A, Piece.B }) : State->Dug.PartOf({ Piece.A, Piece.B });
				Check((Lies != nullptr) + (Sent[Each.Key] ? 1 : 0) == ((Piece.Kind == 1 ? MarksSent[Each.Key] : M).Empty() ? 0 : 1), At + ": drawn twice, or not at all");
				if (!Lies || Was[Each.Key] == Lies) continue;
				Check(Lies->bRegistered && !Lies->bGone && !Piece.bHot && Battle->RealT - Piece.ChangedAt >= Battle->TornSettleAfter, At + ": settled too soon, or not laid");
				++Settled;
				++Kinds[Piece.Kind];
				Points += static_cast<long long>(M.Points());
				Levelled += Lies->GetStaticMesh()->GetNumLODs() > 1 ? 1 : 0;
				if (Piece.Kind == 1)
				{
					const LandField::Mesh& W = MarksSent[Each.Key];
					if (!(Same(W.Positions, M.Positions) && Same(W.Triangles, M.Triangles) && Same(W.Colours, M.Colours) && Same(W.Marks, M.Marks) && Same(W.Uvs, M.Uvs) && Same(W.Normals, M.Normals)))
					{
						++Between; // (driven over since: the old way would lay what is not sent yet, and both lay it again in a moment)
						continue;
					}
				}
				for (int Way = 0; Way < 2; ++Way)
				{
					const size_t Kept = StubKept::All.size(), Named = StubNamed::All.size();
					const UStaticMeshComponent* Before = OldWay(Piece, Way == 0, Now[Way]);
					Check(Before != nullptr, At + ": the old way lays none");
					if (Before)
					{
						const std::string By = At + (Way == 0 ? ", against tc.Speed.StraightMesh" : ", against the editing format");
						CompareMesh(*Before->GetStaticMesh(), *Lies->GetStaticMesh(), By);
						Check(Before->Paints == Lies->Paints && Before->bShadow == Lies->bShadow && Before->bVisible == Lies->bVisible && Before->Forced == Lies->Forced
								&& Before->ShadowCacheInvalidationBehavior == Lies->ShadowCacheInvalidationBehavior, By + ": its settings");
					}
					StubKept::All.resize(Kept);
					StubNamed::All.resize(Named);
				}
			}
			TheaterSpeed::bAhead = bAheadNow;
			TheaterSpeed::bStraightMesh = bStraightNow;
		}
	};
}

int main(int Argc, char** Argv)
{
	if (Argc < 4) return 2;
	Stub::Game = std::this_thread::get_id();
	Stub::bTell = std::getenv("TELL") != nullptr;
	const std::string Content = Argv[1];
	for (int A = 3; A < Argc; ++A)
	{
		std::string Text, Error;
		LandFeed::Recording Rec;
		if (!ReadText(Content + "/Data/LandBattles/" + Argv[A] + ".json", Text) || !LandFeed::ReadRecording(Text, Rec, Error))
		{
			std::printf("%s: not read: %s\n", Argv[A], Error.c_str());
			return 1;
		}
		LandField::Field Words = LandSight::FieldOf(Rec);
		Words.Trial = Argv[2];
		Words.Share = [](int Pieces, const std::function<void(int)>& Make) { ParallelFor(Pieces, [&Make](int32 Piece) { Make(Piece); }); };
		FPlayed Played;
		Played.State = MakeShared<FLandBattleState>();
		FLandBattleState& S = *Played.State;
		S.Rec = Rec;
		S.Field = std::make_unique<LandField::Ground>(Words);
		const LandField::Ground* Fp = S.Field.get();
		// (the holes, the marks and the dug ground as ALandBattle::BeginBattle sets them up)
		S.Holes.Begin([Fp](double X, double Y) { return Fp->HeightAt(X, Y); }, Rec.Seed ? Rec.Seed : 1, [Fp](double X, double Y) { return Fp->ColourAt(X, Y); });
		const LandCrater::UpFn Lit = [Fp](double X, double Y, double& NX, double& NY, double& NZ) { Fp->DrawnUp(X, Y, NX, NY, NZ); };
		S.Holes.Lit = Lit;
		S.Holes.Drawn = [Fp](double X, double Y) { return Fp->DrawnZ(X, Y); };
		S.Holes.Bank = [Fp](double X, double Y) { return Fp->BankRise(X, Y); };
		S.Holes.bVariety = S.Holes.bLoose = true;
		S.Holes.Dig = LandCrater::Field::DigOn(*Fp, true);
		S.Holes.Worn = [Fp](const LandField::Rgb8& C) { return Fp->Worn(C); };
		S.Thrown = LandCrater::ThrownOn(*Fp, Rec.Ground.Steppe.bOn);
		S.Dug.Begin(&Fp->Tiles());
		if (Rec.Ground.Steppe.bOn) S.Holes.SetEarth("blackearth");
		else if (*Fp->EarthWord()) S.Holes.SetEarth(Fp->EarthWord());
		S.Ruts.Begin([Fp](double X, double Y) { return Fp->HeightAt(X, Y); }, [Fp](double X, double Y) { return Fp->ShownAt(X, Y); }, LandCrater::Ruts::KindOn(*Fp));
		S.Ruts.Drawn = S.Holes.Drawn;
		S.Ruts.Lit = Lit;
		const LandCrater::Field* DugHoles = &S.Holes;
		S.Ruts.DugAt = [DugHoles](double X, double Y) { return DugHoles->InCut(X, Y); };
		S.Ruts.bPrints = A % 2 != 0; // (one fight with the marks' own ink, the next with the ground's)
		UMaterialInstanceDynamic* Ground = StubNew<UMaterialInstanceDynamic>();
		UMaterialInstanceDynamic* Tracks = StubNew<UMaterialInstanceDynamic>();
		UTexture2D* Rows = StubNew<UTexture2D>();
		Played.Battle = FPlayed::Make(Played.State, Ground, Tracks, Rows);
		Played.Old = FPlayed::Make(Played.State, Ground, Tracks, Rows);
		Played.Battle->Tiles.SetNum(static_cast<int32>(Fp->Tiles().size()));
		LandPlay::World Seen;
		Seen.Height = [Fp](double X, double Y) { return Fp->HeightAt(X, Y); };
		Seen.GroundWord = [Fp](double X, double Y) { return std::string(Fp->At(X, Y).Fx); };
		LandPlay::Replay Replay;
		Replay.Begin(Rec, Seen);
		std::vector<LandPlay::Effect> Fx;
		std::vector<LandPlay::Noise> Noises;
		std::vector<LandPlay::Loss> Losses;
		const int Before = Faults;
		double Battle = 0.0;
		int Frame = 0, Turns = 0;
		TheaterSpeed::bAhead = true;
		LandCraterFar::Far = 0;
		const double Until = std::getenv("SETTLE_UNTIL") ? std::atof(std::getenv("SETTLE_UNTIL")) : Rec.End + 12.0;
		while (Battle < std::min(Until, Rec.End + 12.0))
		{
			const double From = Battle;
			Battle += 0.05;
			Played.Battle->RealT = Battle * 2.0;
			++Frame;
			Fx.clear();
			Noises.clear();
			Losses.clear();
			Replay.Step(From, Battle, Fx, Noises, Losses);
			for (const LandPlay::Effect& E : Fx)
			{
				if ((E.Kind != LandPlay::FxKind::Shell && E.Kind != LandPlay::FxKind::Size) || E.bArmour) continue;
				const LandField::Surface Under = Fp->At(E.At.X, E.At.Y);
				if (Under.What == LandField::Drawn::Floor || Under.What == LandField::Drawn::Wall || Under.What == LandField::Drawn::Water) continue;
				S.Holes.Add(E.At.X, E.At.Y, E.Name, E.CalibreMm, std::string(Under.Fx), E.Way.X, E.Way.Y);
			}
			// (six tanks that drive, stand for a while and drive on, each on a way of its own through the field's middle)
			for (int V = 0; V < 6; ++V)
			{
				const double T = 60.0 * std::floor(Battle / 60.0) + std::min(35.0, std::fmod(Battle, 60.0)), Way = 1.05 * V + 0.012 * T, Off = 5.0 * T - 700.0;
				const double X = Words.Cols * Words.Cell * 0.5 + 40.0 * V - 100.0 + Off * std::sin(1.05 * V), Y = Words.Rows * Words.Cell * 0.5 + Off * std::cos(1.05 * V);
				S.Ruts.Drive(V, X - 1.3 * std::cos(Way), Y + 1.3 * std::sin(Way), X + 1.3 * std::cos(Way), Y - 1.3 * std::sin(Way), 0.5, LandCrater::Ruts::Bars);
			}
			Played.SendTorn(Frame % 3 == 0);
			// (the far level off, on, and made but never drawn; the switch turned back and on again; the workers now quick, now slow)
			const int Part = static_cast<int>(Battle / 25.0);
			const int Far = Part % 3;
			if (Far != LandCraterFar::Far)
			{
				S.TornAhead.Reset(); // (what is asked in that frame has the far level it was asked with)
				LandCraterFar::Far = Far;
			}
			const bool bOn = Part % 5 != 4;
			Turns += bOn != TheaterSpeed::bAhead;
			TheaterSpeed::bAhead = bOn;
			StubPool::Get().WaitMs = Frame % 200 < 100 ? 0 : 8;
			if (Frame % 4 == 0) std::this_thread::sleep_for(std::chrono::microseconds(200));
			Played.Settle(std::string(Argv[A]) + " at " + std::to_string(static_cast<int>(Battle)) + " s");
		}
		// (the end: the last pieces settle; none is left procedural)
		TheaterSpeed::bAhead = true;
		StubPool::Get().WaitMs = 0;
		Played.SendTorn(true);
		for (int K = 0; K < 4000 && Played.Battle->TornHot.Num() > 0; ++K)
		{
			Played.Battle->RealT += 0.1;
			std::this_thread::sleep_for(std::chrono::microseconds(500));
			Played.Settle(std::string(Argv[A]) + " after its end");
		}
		Check(Played.Battle->TornHot.Num() == 0 && S.TornAhead.Num() == 0, std::string(Argv[A]) + ": pieces left that never settled");
		Check(Played.SettledAhead > 100 && Played.Stale > 0 && Turns > 1 && Played.Levelled > 0 && Played.Kinds[0] > 0 && Played.Kinds[1] > 0 && Played.Kinds[2] > 0,
			std::string(Argv[A]) + ": not every case was played");
		Check(StubPool::Get().MostAtOnce <= 3, "more jobs at once than workers");
		std::printf("%-18s %d holes; %d pieces settled (%d of holes, %d of marks, %d of dug ground; %d with a far level), %d of them made ahead, %d torn again while worked on, %d marks driven over since they were sent; %lld points; %s; the game's thread %.2f ms a piece ahead, %.2f by tc.Speed.StraightMesh, %.2f by the editing format\n",
			Argv[A], S.Holes.Count(), Played.Settled, Played.Kinds[0], Played.Kinds[1], Played.Kinds[2], Played.Levelled, Played.SettledAhead, Played.Stale, Played.Between, Played.Points,
			Faults == Before ? "all the same" : "NOT THE SAME", Played.Ahead / std::max(1, Played.SettledAhead), Played.Now[0] / std::max(1, Played.Settled), Played.Now[1] / std::max(1, Played.Settled));
		// (a battle that ends with a piece still worked on: its state goes, the worker keeps what it reads)
		StubPool::Get().WaitMs = 30;
		for (const auto& Each : Played.Battle->TornPieces)
		{
			const ALandBattle::FTornPiece Piece = Each.Value;
			if (Piece.Kind != 0 || S.Holes.Section({ Piece.A, Piece.B }).Empty()) continue;
			Played.Battle->TornChanged(Piece.Kind, Piece.A, Piece.B);
		}
		Played.Battle->RealT += 10.0;
		Played.Battle->SettleTorn();
		Check(S.TornAhead.Num() == 2, std::string(Argv[A]) + ": nothing worked on as the battle ended");
		Played.Battle->State.Reset();
		Played.Old->State.Reset();
		Played.State.Reset();
		StubPool::Get().Drain();
		StubKept::All.clear();
		StubNamed::All.clear();
	}
	std::printf("%lld checks: %s\n", Checks, Faults ? "NOT THE SAME GROUND" : "the same torn ground, settled ahead or not");
	return Faults ? 1 : 0;
}
