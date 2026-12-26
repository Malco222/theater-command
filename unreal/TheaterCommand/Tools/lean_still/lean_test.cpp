// The cloud test of tc.Speed.LeanStill (Campaign/TheaterStillMesh.cpp; Waste, 25 December 2026): the game's own file,
// built on the stand-ins of shim/, plays the same life of the map's models four times over (the switch off, at 1, at 2,
// where the pieces' models give their editing copy back too, and flipped among them while it plays) and must draw the
// same picture in every frame of each.
//
// A life is thousands of frames in which models of the map's kinds are made, laid, laid again, cleared, shown, hidden,
// given other inks, put away as the map puts a tile of ground away, filled as it fills a square of a town, taken out of
// the world, thrown away and cleared out, with the drawing thread now level with the game and now frames behind it,
// and the render state made now on the game thread and now on a worker. What is compared, frame by frame:
//   the picture: every drawing order in the scene, read through to the chip's buffers (points, ways, texture places,
//     inks, corners, the ink it is drawn with);
//   what the game can ask: each section's points and corners (PointsOf, CornersOf, against what was laid), the model's
//     bounds, what would be stood on (the collision's points), and the whole editing copy of every kind that keeps it.
// And what must never happen in any of them: a buffer filled or let go off the drawing thread, let go twice, thrown
// away while the chip still holds it, drawn from after it was let go or through a binding to an older sending of it,
// or left over when everything is gone (the build also runs under the address checker, which sees a read of freed
// memory). And the chip's memory in every frame drawn: with the switch on it must be to the byte what it is with the
// switch off, so that a hidden map (under a battle, or the woods out of sight) holds nothing on the chip, as before.
//
// Usage: Tools/lean_still/run.sh

#include "Campaign/TheaterSpeed.h"
#include "Campaign/TheaterStillMesh.h"

#include <cinttypes>
#include <cstdlib>

namespace
{
	struct FDice
	{
		uint64 State;
		uint64 Next()
		{
			State ^= State << 13;
			State ^= State >> 7;
			State ^= State << 17;
			return State;
		}
		/** 0 to Sides - 1. */
		uint32 Roll(uint32 Sides) { return static_cast<uint32>((Next() >> 11) % Sides); }
		double Unit() { return static_cast<double>(Next() >> 11) / 9007199254740992.0; }
	};

	const char* const Kinds[] = { "LandTile", "TownSquare", "TownSquareFar", "TreeSquare", "Body", "Troops", "ParkedPlanes", "Works", "Border", "River" };
	const int32 LeanKinds = 4; // (the first four are the kinds that give their editing copy back with the switch at 1 and at 2)
	const int32 LeanPieceKinds = 7; // (and the three after them with the switch at 2)
	const int32 PlainKind = 10; // (a procedural mesh that is no still mesh)
	enum EPlay { Off, One, Two, Flipped }; // (how the switch stands while a life is played)

	struct FLive
	{
		UProceduralMeshComponent* Mesh = nullptr;
		int32 Kind = 0;
		std::vector<std::pair<int32, int32>> Laid; // (what the test laid: each section's points and corners)
	};

	/** What one playing told. */
	struct FTold
	{
		std::vector<uint64> Pictures, Ways; // by the frame drawn
		std::vector<uint8> bStillWay; // whether tc.Speed.StillMeshes was on as that frame was sent
		std::vector<int64> Chips; // by the frame drawn: the chip's memory held as it was drawn
		std::vector<uint64> Sides, Copies; // by the frame, on the game's side
		std::vector<int64> Owed; // by the frame: the points still to be turned over or filled when all is next shown
		int64 Fills = 0, PointsSent = 0, PointsDrawn = 0, Uploads = 0, PointsUploaded = 0;
		int64 CopyBytes = 0, CopyPeak = 0; // the lean kinds' editing copy held, the pieces' too, summed over the frames, and at its most
		int64 ChipBytes = 0, ChipPeak = 0;
		int64 Frames = 0;
	};

	int64 Wrong = 0;
	void Expect(bool bHolds, const char* What, long long A = 0, long long B = 0)
	{
		if (!bHolds)
		{
			++Wrong;
			if (Wrong <= 20)
			{
				std::printf("WRONG: %s (%lld, %lld)\n", What, A, B);
			}
		}
	}

	void Lay(FLive& One, int32 Section, FDice& Dice)
	{
		const int32 Points = Dice.Roll(12) == 0 ? 0 : 3 + static_cast<int32>(Dice.Roll(40));
		const bool bNormals = Dice.Roll(5) != 0, bSpots = Dice.Roll(5) != 0, bInks = Dice.Roll(5) != 0, bTangents = Dice.Roll(3) != 0;
		TArray<FVector> Places, Normals;
		TArray<int32> Corners;
		TArray<FVector2D> Spots;
		TArray<FColor> Inks;
		TArray<FProcMeshTangent> Tangents;
		for (int32 Point = 0; Point < Points; ++Point)
		{
			Places.Add(FVector{ Dice.Unit() * 4000.0 - 2000.0, Dice.Unit() * 4000.0 - 2000.0, Dice.Unit() * 300.0 });
			const FVector Way{ Dice.Unit() * 2.0 - 1.0, Dice.Unit() * 2.0 - 1.0, Dice.Unit() };
			const FVector2D Spot{ Dice.Unit() * 8.0, Dice.Unit() * 8.0 };
			const FColor Ink{ static_cast<uint8>(Dice.Roll(256)), static_cast<uint8>(Dice.Roll(256)), static_cast<uint8>(Dice.Roll(256)), static_cast<uint8>(Dice.Roll(256)) };
			FProcMeshTangent Tangent;
			Tangent.TangentX = FVector{ Dice.Unit() * 2.0 - 1.0, Dice.Unit() * 2.0 - 1.0, Dice.Unit() * 2.0 - 1.0 };
			Tangent.bFlipTangentY = Dice.Roll(4) == 0;
			if (bNormals) { Normals.Add(Way); }
			if (bSpots) { Spots.Add(Spot); }
			if (bInks) { Inks.Add(Ink); }
			if (bTangents) { Tangents.Add(Tangent); }
		}
		// (now and then a list of corners that is no whole number of triangles, or none at all)
		const uint32 Shape = Dice.Roll(10);
		const int32 Count = Points == 0 ? 0 : Shape == 0 ? static_cast<int32>(Dice.Roll(5)) : 3 * (1 + static_cast<int32>(Dice.Roll(30)));
		for (int32 Corner = 0; Corner < Count; ++Corner)
		{
			Corners.Add(static_cast<int32>(Dice.Roll(static_cast<uint32>(Points))));
		}
		// (the map lays its ground, towns and woods with nothing to stand on; the file must be right also when it does not)
		const bool bCollision = Dice.Roll(One.Kind < LeanPieceKinds ? 12 : 4) == 0;
		One.Mesh->CreateMeshSection(Section, Places, Corners, Normals, Spots, Inks, Tangents, bCollision);
		if (static_cast<size_t>(Section) >= One.Laid.size())
		{
			One.Laid.resize(static_cast<size_t>(Section) + 1, { 0, 0 });
		}
		One.Laid[static_cast<size_t>(Section)] = { Points, (Count / 3) * 3 };
	}

	uint64 MixWay(uint64 Sum, const FVector& Way) { return Stand::MixBytes(Sum, &Way, sizeof(Way)); }

	/** What the game can ask of a model, whatever has become of its editing copy. */
	uint64 SideOf(FLive& One)
	{
		UProceduralMeshComponent* Mesh = One.Mesh;
		uint64 Sum = Stand::Mix(static_cast<uint64>(Mesh->Serial), static_cast<uint64>(Mesh->GetNumSections()));
		Expect(static_cast<size_t>(Mesh->GetNumSections()) == One.Laid.size(), "a model has another number of sections than were laid", Mesh->GetNumSections(), static_cast<long long>(One.Laid.size()));
		for (int32 Section = 0; Section < Mesh->GetNumSections(); ++Section)
		{
			const int32 Points = UTheaterStillMesh::PointsOf(Mesh, Section), Corners = UTheaterStillMesh::CornersOf(Mesh, Section);
			const std::pair<int32, int32> Laid = static_cast<size_t>(Section) < One.Laid.size() ? One.Laid[static_cast<size_t>(Section)] : std::pair<int32, int32>{ -1, -1 };
			Expect(Points == Laid.first, "PointsOf is not what was laid", Points, Laid.first);
			Expect(Corners == Laid.second, "CornersOf is not what was laid", Corners, Laid.second);
			const FProcMeshSection* Its = Mesh->GetProcMeshSection(Section);
			Sum = Stand::Mix(Sum, (static_cast<uint64>(static_cast<uint32>(Points)) << 32) | static_cast<uint32>(Corners));
			Sum = Stand::Mix(Sum, (Its->bEnableCollision ? 2u : 0u) | (Its->bSectionVisible ? 1u : 0u) | (Its->SectionLocalBox.IsValid ? 4u : 0u));
			Sum = MixWay(MixWay(Sum, Its->SectionLocalBox.Min), Its->SectionLocalBox.Max);
		}
		Expect(UTheaterStillMesh::PointsOf(Mesh, Mesh->GetNumSections()) == 0 && UTheaterStillMesh::PointsOf(Mesh, -1) == 0 && UTheaterStillMesh::CornersOf(nullptr, 0) == 0, "PointsOf of a section that is not there");
		Sum = Stand::Mix(Sum, Mesh->LocalBounds.IsValid);
		Sum = MixWay(MixWay(Sum, Mesh->LocalBounds.Min), Mesh->LocalBounds.Max);
		Sum = Stand::Mix(Sum, Mesh->CollisionSum);
		Sum = Stand::Mix(Sum, (Mesh->IsVisible() ? 1u : 0u) | (Mesh->IsRegistered() ? 2u : 0u));
		return Sum;
	}

	/** The whole editing copy of a model, point by point. */
	uint64 CopyOf(UProceduralMeshComponent* Mesh)
	{
		uint64 Sum = static_cast<uint64>(Mesh->Serial);
		for (int32 Section = 0; Section < Mesh->GetNumSections(); ++Section)
		{
			const FProcMeshSection* Its = Mesh->GetProcMeshSection(Section);
			Sum = Stand::Mix(Sum, (static_cast<uint64>(static_cast<uint32>(Its->ProcVertexBuffer.Num())) << 32) | static_cast<uint32>(Its->ProcIndexBuffer.Num()));
			for (const FProcMeshVertex& Point : Its->ProcVertexBuffer)
			{
				Sum = MixWay(MixWay(MixWay(Sum, Point.Position), Point.Normal), Point.Tangent.TangentX);
				Sum = Stand::Mix(Sum, Point.Tangent.bFlipTangentY ? 1 : 0);
				Sum = Stand::MixBytes(Sum, &Point.Color, sizeof(Point.Color));
				for (const FVector2D* Spot : { &Point.UV0, &Point.UV1, &Point.UV2, &Point.UV3 })
				{
					Sum = Stand::MixBytes(Sum, Spot, sizeof(*Spot));
				}
			}
			Sum = Stand::MixBytes(Sum, Its->ProcIndexBuffer.GetData(), static_cast<size_t>(Its->ProcIndexBuffer.Num()) * 4);
		}
		return Sum;
	}

	int64 CopyBytesOf(UProceduralMeshComponent* Mesh)
	{
		int64 Bytes = 0;
		for (int32 Section = 0; Section < Mesh->GetNumSections(); ++Section)
		{
			const FProcMeshSection* Its = Mesh->GetProcMeshSection(Section);
			Bytes += static_cast<int64>(Its->ProcVertexBuffer.GetAllocatedSize() + Its->ProcIndexBuffer.GetAllocatedSize());
		}
		return Bytes;
	}

	/** The engine's clear-out: what was thrown away is told so and goes. */
	void ClearOut()
	{
		std::vector<UObject*> Stay;
		for (UObject* Each : Stand::Objects)
		{
			if (Each->bGarbage)
			{
				Each->BeginDestroy();
				delete Each;
			}
			else
			{
				Stay.push_back(Each);
			}
		}
		Stand::Objects.swap(Stay);
	}

	/** The frame's end on the game's side: every registered component something has changed gets its render state
	 * anew, on the game thread or on a worker. */
	void EndOfFrame(Stand::EThread Where, FDice* Dice)
	{
		const std::vector<UObject*> Now = Stand::Objects;
		for (UObject* Each : Now)
		{
			UActorComponent* Part = dynamic_cast<UActorComponent*>(Each);
			if (Part && Part->bRegistered && Part->bRenderStateDirty)
			{
				Stand::Thread = Where;
				Part->RecreateRenderState_Concurrent();
				Stand::Thread = Stand::Game;
				if (Dice && Dice->Roll(6) == 0)
				{
					Stand::Pump(Dice->Roll(6)); // (the drawing thread goes on meanwhile)
				}
			}
		}
	}

	/** The frame is sent to be drawn: when the drawing thread comes to it, the scene takes what came and went, and the
	 * picture is read. */
	void SendFrame(FTold& Told)
	{
		Told.bStillWay.push_back(TheaterSpeed::bStillMeshes ? 1 : 0);
		FTold* To = &Told;
		Stand::Enqueue([To](FRHICommandListImmediate&)
		{
			Stand::SceneUpdate();
			int64 Points = 0;
			uint64 Way = 0;
			To->Pictures.push_back(Stand::Picture(Points, Way));
			To->Ways.push_back(Way);
			To->PointsDrawn += Points;
			To->Chips.push_back(Stand::ChipBytes);
			To->ChipBytes += Stand::ChipBytes;
			To->ChipPeak = std::max(To->ChipPeak, Stand::ChipBytes);
		});
	}

	void NothingLeft(const char* Where)
	{
		Expect(Stand::Orders.empty() && Stand::Coming.empty() && Stand::Going.empty() && Stand::Scene.empty(), Where, static_cast<long long>(Stand::Scene.size()));
		Expect(Stand::Proxies == 0, "proxies left over", Stand::Proxies);
		Expect(Stand::Resources == 0, "buffers left on the chip", Stand::Resources);
		Expect(Stand::Factories == 0, "sections' buffers never thrown away", Stand::Factories);
		Expect(Stand::ChipBytes == 0, "chip memory left over", Stand::ChipBytes);
	}

	/** One life of the map's models. */
	FTold Play(uint64 Seed, EPlay Lean, int32 Frames)
	{
		FTold Told;
		FDice Dice{ Seed * 0x9e3779b97f4a7c15ull + 1 };
		Stand::Made = 0;
		Stand::Fills = Stand::PointsSent = Stand::Uploads = Stand::PointsUploaded = 0;
		TheaterSpeed::bStillMeshes = TheaterSpeed::bStillShade = true;
		TheaterSpeed::bLogging = false;
		Stand::Set("tc.Speed.LeanStill", Lean == EPlay::One ? 1 : Lean == EPlay::Two ? 2 : 0);

		UObject World;
		std::vector<UMaterialInterface*> Inks;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Inks.push_back(NewObject<UMaterialInterface>(&World, FName("Ink")));
		}
		Inks[3]->bMasked = true;
		Inks.push_back(nullptr);

		std::vector<FLive> Live;
		const auto Leave = [&Live](size_t Which)
		{
			Live[Which] = Live.back();
			Live.pop_back();
		};

		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Stand::bThrowAwayLate = Dice.Roll(2) == 0;
			const uint32 Ops = 1 + Dice.Roll(7);
			for (uint32 Op = 0; Op < Ops; ++Op)
			{
				const uint32 What = Dice.Roll(100);
				const size_t Which = Live.empty() ? 0 : Dice.Roll(static_cast<uint32>(Live.size()));
				const uint32 Section = Dice.Roll(4), More = Dice.Roll(1000);
				if (What < 12 || Live.empty())
				{
					if (Live.size() < 48)
					{
						FLive One;
						One.Kind = static_cast<int32>(More % 11);
						One.Mesh = One.Kind == PlainKind ? NewObject<UProceduralMeshComponent>(&World, FName("Plain")) : UTheaterStillMesh::Make(&World, Kinds[One.Kind]);
						One.Mesh->bUseAsyncCooking = true;
						// (laid and then put into the world, or put into the world empty and laid later: the map does both)
						if (More % 2 == 0)
						{
							Lay(One, 0, Dice);
						}
						if (More % 5 != 0)
						{
							One.Mesh->RegisterComponent();
						}
						Live.push_back(One);
					}
				}
				else if (What < 38)
				{
					Lay(Live[Which], static_cast<int32>(Section), Dice);
				}
				else if (What < 44)
				{
					Live[Which].Mesh->ClearMeshSection(static_cast<int32>(Section));
					if (Section < Live[Which].Laid.size())
					{
						Live[Which].Laid[Section] = { 0, 0 };
					}
				}
				else if (What < 48)
				{
					Live[Which].Mesh->ClearAllMeshSections();
					Live[Which].Laid.clear();
				}
				else if (What < 60)
				{
					Live[Which].Mesh->SetVisibility(!Live[Which].Mesh->IsVisible());
				}
				else if (What < 66)
				{
					Live[Which].Mesh->SetMaterial(static_cast<int32>(Section), Inks[More % 5]);
				}
				else if (What < 69)
				{
					Live[Which].Mesh->SetCastShadow(More % 2 == 0);
				}
				else if (What < 72)
				{
					Live[Which].Mesh->MarkRenderStateDirty();
				}
				else if (What < 77)
				{
					// (as the map puts a tile of ground away: hidden, then emptied)
					Live[Which].Mesh->SetVisibility(false);
					Live[Which].Mesh->ClearAllMeshSections();
					Live[Which].Laid.clear();
				}
				else if (What < 83)
				{
					// (as the map fills a square of a town from its pool: emptied, laid, shown)
					Live[Which].Mesh->ClearAllMeshSections();
					Live[Which].Laid.clear();
					for (uint32 Each = 0; Each <= More % 3; ++Each)
					{
						Lay(Live[Which], static_cast<int32>(Each), Dice);
					}
					Live[Which].Mesh->SetVisibility(true);
				}
				else if (What < 87)
				{
					if (Live[Which].Mesh->IsRegistered())
					{
						Live[Which].Mesh->UnregisterComponent();
					}
					else
					{
						Live[Which].Mesh->RegisterComponent();
					}
				}
				else if (What < 92)
				{
					Live[Which].Mesh->DestroyComponent();
					Leave(Which);
				}
				else if (What < 94)
				{
					// (out of the world and forgotten, never told that it is destroyed: the clear-out finds it)
					Live[Which].Mesh->UnregisterComponent();
					Live[Which].Mesh->bGarbage = true;
					Leave(Which);
				}
				else if (What < 95)
				{
					TheaterSpeed::bStillMeshes = !TheaterSpeed::bStillMeshes;
					UTheaterStillMesh::RemakeAll();
				}
				else if (What < 96)
				{
					TheaterSpeed::bStillShade = !TheaterSpeed::bStillShade;
					UTheaterStillMesh::RemakeAll();
				}
				else if (What < 97)
				{
					TheaterSpeed::bLogging = !TheaterSpeed::bLogging;
				}
				else if (Lean == EPlay::Flipped)
				{
					Stand::Set("tc.Speed.LeanStill", static_cast<int32>(More % 3));
				}
				if (Dice.Roll(3) == 0)
				{
					Stand::Pump(Dice.Roll(10));
				}
			}

			EndOfFrame(Dice.Roll(3) == 0 ? Stand::Worker : Stand::Game, &Dice);

			uint64 Side = 0, Copy = 0;
			int64 Bytes = 0, Owed = 0;
			for (FLive& One : Live)
			{
				Side = Stand::Mix(Side, SideOf(One));
				const UTheaterStillMesh* Still = One.Kind == PlainKind ? nullptr : static_cast<const UTheaterStillMesh*>(One.Mesh);
				int64 Laid = 0;
				for (const std::pair<int32, int32>& Each : One.Laid)
				{
					Laid += Each.first;
				}
				const int64 Its = UTheaterStillMesh::OwedOf(One.Mesh);
				Owed += Its;
				// (a lean model in the scene owes nothing for buffers on the chip; out of the scene it counts every point,
				// as with the switch off, so that the map shows squares at the same pace: tc.Speed.LeanStillResend 100)
				Expect(Still && Still->Keeps && Still->SceneProxy ? Its <= Laid : Its == Laid, "OwedOf is not what the next showing costs", Its, Laid);
				if (One.Kind >= LeanPieceKinds)
				{
					Copy = Stand::Mix(Copy, CopyOf(One.Mesh));
					Expect(!Still || !Still->Keeps, "a model of another kind gives its editing copy back");
					continue;
				}
				const bool bPiece = One.Kind >= LeanKinds;
				Bytes += CopyBytesOf(One.Mesh);
				Expect(Lean != EPlay::Off || !Still->Keeps, "a model keeps something with the switch off");
				Expect(Lean != EPlay::One || !bPiece == (Still->Keeps != nullptr), "with the switch at 1 the ground, towns and woods are lean and a piece is not");
				Expect(Lean != EPlay::Two || Still->Keeps, "a model of a lean kind keeps nothing with the switch at 2");
				// (what the switch is for: from the end of the frame it is laid in, a model of a lean kind that is in
				// the world holds no editing copy of any section that can be drawn and that nothing stands on, shown
				// or not; and one that is not shown owes all of that to its next showing or none of it)
				if (Still->Keeps && One.Mesh->HasRenderState())
				{
					for (int32 Section = 0; Section < One.Mesh->GetNumSections(); ++Section)
					{
						const FProcMeshSection* Section0 = One.Mesh->GetProcMeshSection(Section);
						Expect(Section0->bEnableCollision || Section0->ProcIndexBuffer.Num() == 0 || Section0->ProcVertexBuffer.Num() == 0, "a lean model in the world still holds an editing copy", Section0->ProcVertexBuffer.Num());
					}
				}
			}
			Told.Owed.push_back(Owed);
			Told.Sides.push_back(Side);
			Told.Copies.push_back(Copy);
			Told.CopyBytes += Bytes;
			Told.CopyPeak = std::max(Told.CopyPeak, Bytes);

			SendFrame(Told);
			// (the drawing thread: level with the game, a little behind, or not come to this frame at all yet)
			const uint32 Pace = Dice.Roll(6);
			Stand::Pump(Pace < 2 ? SIZE_MAX : Pace == 2 ? 0 : Pace == 3 ? Dice.Roll(60) : Dice.Roll(12));
			if (Dice.Roll(9) == 0)
			{
				ClearOut();
			}
		}

		// The end: everything thrown away, cleared out and drawn once more. Nothing may be left.
		for (FLive& One : Live)
		{
			One.Mesh->DestroyComponent();
		}
		EndOfFrame(Stand::Game, nullptr);
		SendFrame(Told);
		ClearOut();
		Stand::Pump(SIZE_MAX);
		for (UMaterialInterface* Ink : Inks)
		{
			if (Ink)
			{
				Ink->bGarbage = true;
			}
		}
		ClearOut();
		Expect(Stand::Objects.empty(), "objects left over");
		NothingLeft("orders or proxies left over at the end");
		Told.Fills = Stand::Fills;
		Told.PointsSent = Stand::PointsSent;
		Told.Uploads = Stand::Uploads;
		Told.PointsUploaded = Stand::PointsUploaded;
		Told.Frames = static_cast<int64>(Told.Pictures.size());
		return Told;
	}

	void Compare(const FTold& Off, const FTold& On, const char* Which, uint64 Seed)
	{
		const long long S = static_cast<long long>(Seed);
		Expect(Off.Pictures.size() == On.Pictures.size() && Off.Sides.size() == On.Sides.size(), "another number of frames", static_cast<long long>(Off.Pictures.size()), static_cast<long long>(On.Pictures.size()));
		for (size_t Frame = 0; Frame < Off.Pictures.size() && Frame < On.Pictures.size(); ++Frame)
		{
			if (Off.Pictures[Frame] != On.Pictures[Frame])
			{
				Expect(false, Which, S, static_cast<long long>(Frame));
				std::printf("  the PICTURE differs in frame %zu of life %lld\n", Frame, S);
				break;
			}
			if (Off.Chips[Frame] != On.Chips[Frame])
			{
				Expect(false, Which, S, static_cast<long long>(Frame));
				std::printf("  the CHIP'S MEMORY differs in frame %zu of life %lld: %lld bytes off, %lld on\n", Frame, S, static_cast<long long>(Off.Chips[Frame]), static_cast<long long>(On.Chips[Frame]));
				break;
			}
			if (Off.bStillWay[Frame] && Off.Ways[Frame] != On.Ways[Frame])
			{
				Expect(false, Which, S, static_cast<long long>(Frame));
				std::printf("  how a model is drawn (its shape stands or not) differs in frame %zu of life %lld\n", Frame, S);
				break;
			}
		}
		for (size_t Frame = 0; Frame < Off.Sides.size() && Frame < On.Sides.size(); ++Frame)
		{
			if (Off.Sides[Frame] != On.Sides[Frame] || Off.Copies[Frame] != On.Copies[Frame])
			{
				Expect(false, Which, S, static_cast<long long>(Frame));
				std::printf("  what the game can ask (%s) differs in frame %zu of life %lld\n", Off.Sides[Frame] != On.Sides[Frame] ? "points, corners, bounds, collision" : "another kind's editing copy", Frame, S);
				break;
			}
		}
		Expect(Off.PointsDrawn == On.PointsDrawn, "another number of points drawn", Off.PointsDrawn, On.PointsDrawn);
		Expect(On.Uploads <= Off.Uploads && On.PointsUploaded <= Off.PointsUploaded, "more is sent to the chip with the switch on", Off.PointsUploaded, On.PointsUploaded);
		for (size_t Frame = 0; Frame < Off.Owed.size() && Frame < On.Owed.size(); ++Frame)
		{
			Expect(On.Owed[Frame] <= Off.Owed[Frame], "more is owed to the next showing with the switch on", Off.Owed[Frame], On.Owed[Frame]);
		}
	}

	/** The map's own habits, one by one, with what each must cost. Switch: tc.Speed.LeanStill. */
	void Habits(int32 Switch)
	{
		Stand::Made = 0;
		Stand::Fills = Stand::PointsSent = Stand::Uploads = Stand::PointsUploaded = 0;
		TheaterSpeed::bStillMeshes = TheaterSpeed::bStillShade = true;
		TheaterSpeed::bLogging = false;
		Stand::Set("tc.Speed.LeanStill", Switch);
		const bool bLean = Switch != 0;
		FDice Dice{ 0x5eed5eedull };
		FTold Told;
		UObject World;
		const auto Frame = [&Told]()
		{
			EndOfFrame(Stand::Game, nullptr);
			SendFrame(Told);
			Stand::Pump(SIZE_MAX);
		};
		const auto Square = [&Dice](FLive& One, int32 Side)
		{
			// (a square of ground: Side by Side points, two triangles a cell)
			TArray<FVector> Places, Normals;
			TArray<int32> Corners;
			TArray<FVector2D> Spots;
			TArray<FColor> Inks;
			TArray<FProcMeshTangent> Tangents;
			for (int32 Y = 0; Y < Side; ++Y)
			{
				for (int32 X = 0; X < Side; ++X)
				{
					Places.Add(FVector{ X * 100.0, Y * 100.0, Dice.Unit() * 50.0 });
					Normals.Add(FVector{ 0.0, 0.0, 1.0 });
					Spots.Add(FVector2D{ X * 0.1, Y * 0.1 });
					Inks.Add(FColor{ 90, 120, 80, 255 });
				}
			}
			for (int32 Y = 0; Y + 1 < Side; ++Y)
			{
				for (int32 X = 0; X + 1 < Side; ++X)
				{
					const int32 At = Y * Side + X;
					for (int32 Corner : { At, At + Side, At + 1, At + 1, At + Side, At + Side + 1 })
					{
						Corners.Add(Corner);
					}
				}
			}
			One.Mesh->CreateMeshSection(0, Places, Corners, Normals, Spots, Inks, Tangents, false);
			One.Laid.assign(1, { Side * Side, (Side - 1) * (Side - 1) * 6 });
		};

		// A square of woods, laid out of sight as the map lays every square of the country.
		FLive Tile;
		Tile.Mesh = UTheaterStillMesh::Make(&World, "TreeSquare");
		Tile.Mesh->RegisterComponent();
		Tile.Mesh->SetVisibility(false);
		Square(Tile, 65);
		const int64 Points = 65 * 65;
		Expect(CopyBytesOf(Tile.Mesh) >= Points * 152, "a square just laid has its editing copy");
		Frame();
		Expect(Stand::Fills == 0 && Stand::Uploads == 0 && Stand::ChipBytes == 0 && Stand::Proxies == 0, "a square laid out of sight is not filled into buffers nor sent to the chip", Stand::Fills, Stand::ChipBytes);
		Expect(bLean ? CopyBytesOf(Tile.Mesh) == 0 : CopyBytesOf(Tile.Mesh) >= Points * 152, "the editing copy of a square laid out of sight, after that frame", CopyBytesOf(Tile.Mesh));
		Expect(UTheaterStillMesh::OwedOf(Tile.Mesh) == Points, "a square not yet shown owes all its points to its first showing", UTheaterStillMesh::OwedOf(Tile.Mesh));
		SideOf(Tile);

		// first shown
		Tile.Mesh->SetVisibility(true);
		Frame();
		Expect(Stand::Fills == 1 && Stand::PointsSent == Points && Stand::Uploads == 1, "a square first shown is filled and sent once", Stand::Fills, Stand::Uploads);
		Expect(bLean ? CopyBytesOf(Tile.Mesh) == 0 : CopyBytesOf(Tile.Mesh) >= Points * 152, "the editing copy after the square is shown", CopyBytesOf(Tile.Mesh));
		Expect(UTheaterStillMesh::OwedOf(Tile.Mesh) == (bLean ? 0 : Points), "what a square that has been shown owes its next showing", UTheaterStillMesh::OwedOf(Tile.Mesh));
		SideOf(Tile);
		const int64 ChipShown = Stand::ChipBytes;
		const uint64 Seen = Told.Pictures.back();
		Expect(ChipShown > 0, "a shown square is on the chip");

		// hidden: what its next showing counts in the map's pacing. As it comes, every point, switch off or on.
		Tile.Mesh->SetVisibility(false);
		Frame();
		Expect(UTheaterStillMesh::OwedOf(Tile.Mesh) == Points, "a hidden square counts every point in the pacing, the switch off or on", UTheaterStillMesh::OwedOf(Tile.Mesh), Points);
		Stand::Set("tc.Speed.LeanStillResend", 50);
		Expect(UTheaterStillMesh::OwedOf(Tile.Mesh) == (bLean ? (Points + 1) / 2 : Points), "a hidden square at half its share", UTheaterStillMesh::OwedOf(Tile.Mesh));
		Stand::Set("tc.Speed.LeanStillResend", 0);
		Expect(UTheaterStillMesh::OwedOf(Tile.Mesh) == (bLean ? 0 : Points), "a hidden square at no share", UTheaterStillMesh::OwedOf(Tile.Mesh));
		Stand::Set("tc.Speed.LeanStillResend", 100);
		Tile.Mesh->SetVisibility(true);
		Frame();
		Expect(Told.Pictures.back() == Seen && Stand::ChipBytes == ChipShown, "a square shown again is the same picture from the same memory", Stand::ChipBytes, ChipShown);

		// hidden and shown again, five times; then its shadow switched and an ink changed
		for (int32 Time = 0; Time < 5; ++Time)
		{
			Tile.Mesh->SetVisibility(false);
			Frame();
			Expect(Stand::Proxies == 0 && Stand::ChipBytes == 0, "a hidden square has no proxy and holds nothing on the chip, the switch off or on", Stand::Proxies, Stand::ChipBytes);
			Tile.Mesh->SetVisibility(true);
			Frame();
			Expect(Told.Pictures.back() == Seen && Stand::ChipBytes == ChipShown, "a square shown again is the same picture from the same memory", Stand::ChipBytes, ChipShown);
		}
		Tile.Mesh->SetCastShadow(false);
		Frame();
		UMaterialInterface* Ink = NewObject<UMaterialInterface>(&World, FName("Ink"));
		Tile.Mesh->SetMaterial(0, Ink);
		Frame();
		Expect(Stand::Fills == (bLean ? 1 : 9), "a square shown again is filled again only with the switch off", Stand::Fills);
		Expect(Stand::Uploads == (bLean ? 7 : 9), "a square shown again is sent to the chip again; one only made anew while shown is not, with the switch on", Stand::Uploads);
		Expect(Stand::ChipBytes == ChipShown, "the chip holds the square once", Stand::ChipBytes, ChipShown);
		SideOf(Tile);

		// put away as the map puts a tile of ground away: hidden and emptied. What was kept goes at that frame's end.
		Tile.Mesh->SetVisibility(false);
		Tile.Mesh->ClearAllMeshSections();
		Tile.Laid.clear();
		Frame();
		Expect(Stand::Resources == 0 && Stand::Factories == 0 && Stand::ChipBytes == 0, "a square put away holds no buffers", Stand::Resources, Stand::Factories);

		// taken from the spares, laid anew and shown
		const int64 FillsBefore = Stand::Fills;
		Square(Tile, 33);
		Tile.Mesh->SetVisibility(true);
		Frame();
		Expect(Stand::Fills == FillsBefore + 1, "a square laid anew is filled once", Stand::Fills);
		SideOf(Tile);
		// laid again while shown: the new shape is drawn, the old buffers go
		const uint64 Before = Told.Pictures.back();
		Square(Tile, 33);
		Frame();
		Expect(Told.Pictures.back() != Before, "a square laid again draws its new shape");
		Expect(Stand::Resources == 5 && Stand::Factories == 1, "a square laid again holds one set of buffers", Stand::Resources, Stand::Factories);
		Expect(bLean ? CopyBytesOf(Tile.Mesh) == 0 : CopyBytesOf(Tile.Mesh) > 0, "the editing copy after a square is laid again and shown", CopyBytesOf(Tile.Mesh));
		// laid again while hidden: the old buffers go, the new points wait aside
		Tile.Mesh->SetVisibility(false);
		Frame();
		Expect(Stand::Factories == (bLean ? 1 : 0) && Stand::Resources == 0, "a hidden square keeps its buffers off the chip, with the switch on", Stand::Factories, Stand::Resources);
		Square(Tile, 17);
		Frame();
		Expect(Stand::Factories == 0 && Stand::Resources == 0, "a square laid again out of sight holds no buffers", Stand::Factories, Stand::Resources);
		Expect(bLean ? CopyBytesOf(Tile.Mesh) == 0 : CopyBytesOf(Tile.Mesh) > 0, "the editing copy after a square is laid again out of sight", CopyBytesOf(Tile.Mesh));
		const uint64 Hidden = Told.Pictures.back();
		Tile.Mesh->SetVisibility(true);
		Frame();
		Expect(Told.Pictures.back() != Hidden && Told.Pictures.back() != Before && UTheaterStillMesh::PointsOf(Tile.Mesh, 0) == 17 * 17, "a square laid out of sight and then shown draws its new shape");
		SideOf(Tile);

		// A piece on the map, an army's body: laid and shown, then shaded and bared again as the eye goes down and up past
		// it, moved, its ink changed, hidden and shown by the eye's height. The switch at 1 leaves it as it was.
		const bool bLeanPiece = Switch >= 2;
		FLive Piece;
		Piece.Mesh = UTheaterStillMesh::Make(&World, "Body");
		Piece.Mesh->RegisterComponent();
		Piece.Kind = 4;
		Square(Piece, 40);
		const int64 PieceFills = Stand::Fills, PieceUploads = Stand::Uploads;
		Frame();
		Expect(bLeanPiece ? CopyBytesOf(Piece.Mesh) == 0 : CopyBytesOf(Piece.Mesh) >= 40 * 40 * 152, "a piece's editing copy after the frame it is laid in", CopyBytesOf(Piece.Mesh));
		const uint64 Standing = Told.Pictures.back();
		for (int32 Time = 0; Time < 6; ++Time)
		{
			Piece.Mesh->SetCastShadow(Time % 2 != 0);
			Frame();
		}
		Expect(Told.Pictures.back() == Standing, "a piece shaded as it was is the same picture");
		Expect(Stand::Fills - PieceFills == (bLeanPiece ? 1 : 7), "a piece shaded and bared is turned over again only while it keeps its editing copy", Stand::Fills - PieceFills);
		Expect(Stand::Uploads - PieceUploads == (bLeanPiece ? 1 : 7), "and is sent to the chip again only then", Stand::Uploads - PieceUploads);
		for (int32 Time = 0; Time < 3; ++Time)
		{
			Piece.Mesh->SetVisibility(false);
			Frame();
			Piece.Mesh->SetVisibility(true);
			Frame();
		}
		Expect(Told.Pictures.back() == Standing && Stand::Fills - PieceFills == (bLeanPiece ? 1 : 10), "a piece hidden and shown is the same picture, turned over again only while it keeps its editing copy", Stand::Fills - PieceFills);
		// (another nation's streamer is hung beside a flag that is up already: a section more, a gap before it)
		{
			TArray<FVector> Places, Normals;
			TArray<int32> Corners;
			TArray<FVector2D> Spots;
			TArray<FColor> StreamerInks;
			TArray<FProcMeshTangent> Tangents;
			for (int32 Corner = 0; Corner < 3; ++Corner)
			{
				Places.Add(FVector{ Corner * 10.0, Corner * Corner * 5.0, 400.0 });
				Corners.Add(Corner);
			}
			Piece.Mesh->CreateMeshSection(4, Places, Corners, Normals, Spots, StreamerInks, Tangents, false);
			Piece.Laid.resize(5, { 0, 0 });
			Piece.Laid[4] = { 3, 3 };
		}
		Frame();
		Expect(Told.Pictures.back() != Standing && Stand::Fills - PieceFills == (bLeanPiece ? 2 : 12), "a section laid beside one that has given its editing copy back is filled alone", Stand::Fills - PieceFills);
		Expect((bLeanPiece ? 0 : 40 * 40 + 3) == Piece.Mesh->GetProcMeshSection(0)->ProcVertexBuffer.Num() + Piece.Mesh->GetProcMeshSection(4)->ProcVertexBuffer.Num(), "both sections' editing copies");
		SideOf(Piece);
		Piece.Mesh->DestroyComponent();
		Frame();

		// thrown away: everything goes at once, before any clear-out
		Tile.Mesh->DestroyComponent();
		Frame();
		NothingLeft("a square thrown away leaves something behind before the clear-out");
		Ink->bGarbage = true;
		ClearOut();
		Expect(Stand::Objects.empty(), "objects left over");
	}
}

int main(int ArgC, char** ArgV)
{
	const int32 Lives = ArgC > 1 ? std::atoi(ArgV[1]) : 120, Frames = ArgC > 2 ? std::atoi(ArgV[2]) : 400;
	Habits(0);
	Habits(1);
	Habits(2);
	std::printf("the map's habits (a square laid out of sight, shown, hidden, shown, put away, laid anew, thrown away; a piece shaded, bared, hidden and shown): %s\n", Wrong == 0 && Stand::Faults == 0 ? "as they must be, switch at 0, 1 and 2" : "WRONG");

	FTold SumOff, SumOn, SumTwo, SumFlip;
	const auto Add = [](FTold& To, const FTold& One)
	{
		To.Frames += One.Frames;
		To.Fills += One.Fills;
		To.PointsSent += One.PointsSent;
		To.Uploads += One.Uploads;
		To.PointsUploaded += One.PointsUploaded;
		To.PointsDrawn += One.PointsDrawn;
		To.CopyBytes += One.CopyBytes;
		To.ChipBytes += One.ChipBytes;
		To.CopyPeak = std::max(To.CopyPeak, One.CopyPeak);
		To.ChipPeak = std::max(To.ChipPeak, One.ChipPeak);
	};
	for (int32 Life = 1; Life <= Lives; ++Life)
	{
		const uint64 Seed = static_cast<uint64>(Life);
		const FTold Was = Play(Seed, EPlay::Off, Frames), On = Play(Seed, EPlay::One, Frames), Both = Play(Seed, EPlay::Two, Frames), Flip = Play(Seed, EPlay::Flipped, Frames);
		Compare(Was, On, "the switch at 1 draws or tells something else than the switch off", Seed);
		Compare(Was, Both, "the switch at 2 draws or tells something else than the switch off", Seed);
		Compare(Was, Flip, "the switch FLIPPED while playing draws or tells something else than the switch off", Seed);
		Add(SumOff, Was);
		Add(SumOn, On);
		Add(SumTwo, Both);
		Add(SumFlip, Flip);
	}
	std::printf("%d lives of %d frames, each played four times (the switch off, at 1, at 2, flipped): %lld frames drawn and compared\n", Lives, Frames, static_cast<long long>(SumOff.Frames) * 4);
	const auto Average = [](int64 Sum, const FTold& Of) { return static_cast<long long>(Sum / std::max<int64>(1, Of.Frames)); };
	std::printf("  points filled into buffers on the game's side: %lld off, %lld at 1, %lld at 2 (in %lld sections, %lld, %lld)\n", static_cast<long long>(SumOff.PointsSent), static_cast<long long>(SumOn.PointsSent),
		static_cast<long long>(SumTwo.PointsSent), static_cast<long long>(SumOff.Fills), static_cast<long long>(SumOn.Fills), static_cast<long long>(SumTwo.Fills));
	std::printf("  points sent to the chip on the drawing thread: %lld off, %lld at 1, %lld at 2\n", static_cast<long long>(SumOff.PointsUploaded), static_cast<long long>(SumOn.PointsUploaded), static_cast<long long>(SumTwo.PointsUploaded));
	std::printf("  editing copy held by the lean kinds and the pieces, a frame's average: %lld bytes off, %lld at 1, %lld at 2\n", Average(SumOff.CopyBytes, SumOff), Average(SumOn.CopyBytes, SumOn), Average(SumTwo.CopyBytes, SumTwo));
	std::printf("  the chip's memory, a frame's average (the same in every frame): %lld bytes off, %lld at 1, %lld at 2\n", Average(SumOff.ChipBytes, SumOff), Average(SumOn.ChipBytes, SumOn), Average(SumTwo.ChipBytes, SumTwo));
	// (the test must have had something to find: models did keep buffers and were shown again from them)
	Expect(SumOn.Fills < SumOff.Fills && SumOn.CopyBytes < SumOff.CopyBytes && SumFlip.Fills < SumOff.Fills && SumFlip.Fills > SumTwo.Fills, "the switch saved nothing in these lives, so nothing was tried");
	Expect(SumTwo.Fills < SumOn.Fills && SumTwo.CopyBytes < SumOn.CopyBytes, "the switch at 2 saved no more than at 1, so the pieces were not tried");
	if (Wrong != 0 || Stand::Faults != 0)
	{
		std::printf("FAILED: %lld wrong, %lld faults\n", static_cast<long long>(Wrong), static_cast<long long>(Stand::Faults));
		return 1;
	}
	std::printf("PASS: the same picture and the same answers in every frame, nothing let go wrongly, nothing left over\n");
	return 0;
}
