// The convoys of the campaign map's sea lanes (row trueconvoys, tc.Map.TrueConvoys) on the game's own maps: every stretch of every
// lane looked at from near by and an attack on each convoy of a raided one, laid, made, moved, drawn and told by the game's own code
// (Campaign/CampaignConvoys.cpp, MapConvoy.h), compiled against the stand-ins of Tools/true_armies. In every frame each ship is on
// the water, whole, clear of every other and of the fleets, and nobody jumps; and when the eye is gone nothing is left behind.
// Usage: convoy_test -Lanes=<file: state flow x y x y ...> [-TheaterWorld -TheaterFar] [-Eye=2000] [-From=100: the clock as it begins] [-Strikes=2: each at once, 1 as in the game] [-Fleets] [-Say]
#include "fight_scene.h"
#include "Campaign/CampaignConvoys.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignRaids.h"
#include "Campaign/CampaignSounds.h"
#include "Campaign/TheaterStillMesh.h"

#include <chrono>
#include <fstream>
#include <sstream>

static int32 Heard = 0;
void CampaignSounds::Play(const UObject*, const TCHAR*, float, float) { ++Heard; }
void CampaignSounds::PlayLater(const UObject*, const TCHAR*, float, float) { ++Heard; }
void ACampaignMapActor::LayWakes(int32) {}
void ACampaignMapActor::BuildGunLines() {}

namespace Convoy = TheaterMapConvoy;

namespace
{
	/** How near two ships' hulls lie, by their middle lines. */
	double Gap(const Convoy::FLies& A, double LongA, const Convoy::FLies& B, double LongB)
	{
		double Least = 1e9;
		for (int32 I = -4; I <= 4; ++I)
		{
			for (int32 J = -4; J <= 4; ++J)
			{
				const Convoy::FSpot P = A.At + Convoy::FSpot{ std::cos(A.Heads), std::sin(A.Heads) } * (LongA * I / 8.0), Q = B.At + Convoy::FSpot{ std::cos(B.Heads), std::sin(B.Heads) } * (LongB * J / 8.0);
				Least = std::min(Least, Convoy::Size(P - Q));
			}
		}
		return Least;
	}
	double Took(const std::chrono::steady_clock::time_point& Since) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Since).count(); }
}

int main(int Words, char** Word)
{
	for (int K = 1; K < Words; ++K) { GCommandLine += std::string(Word[K]) + " "; }
	GCommandLine += "-TheaterTrueShips -TheaterFleetBerths -TheaterFleetHeading -TheaterShipsSail -TheaterTrueConvoys ";
	ConsoleByName()["tc.Map.ConvoyStrikes"](Asked("Strikes=", 2.0));
	GProjectDir = PROJECT;
	GContentDir = PROJECT "Content/";
	const double Eye = Asked("Eye=", 2000.0);
	const bool bSay = FParse::Param(FCommandLine::Get(), TEXT("Say")), bFleets = FParse::Param(FCommandLine::Get(), TEXT("Fleets"));
	ACampaignMapActor* Map = LayMap(Eye);
	if (!Map) { return 2; }
	UWorld* World = Map->W;
	const FCampaignMapData& Data = Map->Data;
	static UMaterialInstanceDynamic Foam;
	Map->WakeInk = Map->LaceWakeInk = &Foam;
	Map->CrowdFriends = { TEXT("UK") };
	FMiniatureMesh::bLaceWake = Map->bLaceWakes = true;
	World->Now = Asked("From=", 100.0);
	if (bFleets)
	{
		// (a fleet on patrol in every sea, some of them two)
		FCampaignView View;
		View.Human = TEXT("UK");
		View.Turn = 1;
		for (int32 K = 0; K < Data.Seas.Num() * 3 / 2; ++K)
		{
			FViewFleet Fleet;
			Fleet.Id = K + 1;
			Fleet.Nation = K % 3 == 0 ? TEXT("GER") : TEXT("UK");
			Fleet.Zone = K % Data.Seas.Num();
			Fleet.Base = INDEX_NONE;
			Fleet.Stance = TEXT("patrol");
			Fleet.Battleships = K % 4;
			Fleet.Cruisers = 2 + K % 3;
			Fleet.Destroyers = 6;
			View.Fleets.Add(Fleet);
		}
		Map->ShowFleets(View);
	}
	FString File;
	FParse::Value(FCommandLine::Get(), TEXT("Lanes="), File);
	std::ifstream In(*File);
	TArray<FViewLane> Lanes;
	for (std::string Text; std::getline(In, Text);)
	{
		std::stringstream Parts(Text);
		std::string State;
		FViewLane Lane;
		double X, Y;
		Parts >> State >> Lane.Flow;
		Lane.State = State.c_str();
		while (Parts >> X >> Y) { Lane.Path.Add(FVector2D(X, Y)); }
		Lanes.Add(Lane);
	}
	if (Lanes.Num() == 0) { std::printf("no lanes\n"); return 2; }
	auto Parts = [&]()
	{
		int32 Many = 0;
		for (const UActorComponent* Part : Map->Comps) { Many += Part->bGone ? 0 : 1; }
		return Many;
	};
	const int32 Bare = Parts();
	const double U = Map->UnitScale;
	auto Look = [&](const FVector2D& At, double From, double Step)
	{
		World->Now += Step;
		Map->LastAskedDistance = static_cast<float>(From);
		Map->UpdateConvoys(Map->MapToWorld(At.X, At.Y), static_cast<float>(From));
	};
	// ---- The ways are laid and the models made while the eye is somewhere else: one a frame.
	std::vector<double> LayMs, MakeMs, MoveMs, DrawMs, Lumps, Tops, Draws, Points, UntilThere, Untils;
	Map->AskConvoys(Lanes);
	FTheaterConvoys& Now = *Map->Convoys;
	for (int32 K = 0; K < 40; ++K)
	{
		const auto Since = std::chrono::steady_clock::now();
		Look(FVector2D(Data.Width * 0.5, 1.0), 20000.0, 0.05);
		LayMs.push_back(Took(Since));
	}
	int32 Open = 0, Stretches = 0, Seen = 0, Attacks = 0, Raided = 0, Rose = 0, Bends = 0;
	for (const FTheaterConvoys::FLane& Lane : Now.Lanes) { Check(Lane.bLaid, "a lane has no way", *Lane.Guards); Stretches += static_cast<int32>(Lane.Way.Stretches.size()); ++Open; }
	Check(Now.Sails.Num() == 0 && Parts() == Bare, "a convoy is made that nobody looks at");
	for (int32 L = 0; L < Now.Lanes.Num(); ++L)
	{
		for (size_t S = 0; S < Now.Lanes[L].Way.Stretches.size(); ++S)
		{
			const FTheaterConvoys::FLane& Lane = Now.Lanes[L];
			const Convoy::FStretch Stretch = Lane.Way.Stretches[S];
			const std::string Here = "lane " + std::to_string(L) + " stretch " + std::to_string(S) + (Stretch.bBroad ? " broad" : " narrow");
			// (the eye goes with the one that has the most of its way before it)
			const int32 Many = Convoy::ManyOn(Stretch, Lane.Flow);
			int32 Nth = 0;
			double Least = 1e30;
			uint32 Own = 0;
			for (int32 N = 0; N < Many; ++N)
			{
				uint32 Its = 0;
				const double Far = Convoy::Along(Stretch, Many, N, World->Now + Lane.Early, Lane.Seed + static_cast<uint32>(S) * 17u, Its);
				if (Far < Least) { Least = Far; Nth = N; Own = Its; }
			}
			// (and if it is about to go into its port, after that)
			if (Stretch.To - Least < 8.0) { for (int32 K = 0; K < 340; ++K) { Look(FVector2D(Data.Width * 0.5, 1.0), 20000.0, 0.05); } }
			Convoy::Along(Stretch, Many, Nth, World->Now + Now.Lanes[L].Early, Lane.Seed + static_cast<uint32>(S) * 17u, Own);
			// (-Strikes=2: one is called to wherever the eye is, which stays)
			const Convoy::FSpot Middle = Convoy::On(Lane.Way.At, 0.4 * Stretch.From + 0.6 * Stretch.To);
			auto Target = [&]()
			{
				if (Asked("Strikes=", 2.0) > 1.0) { return FVector2D(Middle.X, Middle.Y); }
				uint32 Its = 0;
				const Convoy::FSpot At = Convoy::On(Now.Lanes[L].Way.At, Convoy::Along(Stretch, Many, Nth, World->Now + Now.Lanes[L].Early, Lane.Seed + static_cast<uint32>(S) * 17u, Its));
				return FVector2D(At.X, At.Y);
			};
			std::map<std::pair<uint32, int32>, Convoy::FLies> Was, Is; // (in the frame before this one, and in this one)
			double Top = 0.0, All = 0.0, Drawn = 0.0, SeenAt = -1.0, Until = 0.0;
			const double Began = World->Now;
			int32 HeardWas = Heard;
			bool bAttacked = false;
			constexpr double Step = 0.05;
			// (where one is into its port before a submarine finds room beside it, the next is waited for)
			double Watch = Lane.bRaided ? 130.0 : 25.0;
			const FConvoySail* Mine = nullptr;
			while (World->Now - Began < Watch)
			{
				const int32 Before = Parts();
				const auto Since = std::chrono::steady_clock::now();
				Look(Target(), Eye, Step);
				(Parts() != Before ? MakeMs : MoveMs).push_back(Took(Since));
				int32 Shown = 0;
				double Corners = 0.0;
				for (const TSharedPtr<FConvoySail>& Each : Now.Sails)
				{
					const FConvoySail& Sail = *Each;
					if (Sail.Lane == L && (Sail.Own == Own || (Asked("Strikes=", 2.0) > 1.0 && Sail.Stretch == static_cast<int32>(S)))) { Mine = &Sail; }
					if (Sail.Made < Sail.Parts || Sail.Shown <= 0.02f) { continue; }
					if (Mine == &Sail && SeenAt < 0.0) { SeenAt = World->Now - Began; ++Seen; }
					if (Sail.StruckAt >= 0.0 && Sail.Lane == L && !bAttacked)
					{
						bAttacked = true;
						++Attacks;
						Rose += Sail.Strike.bRises ? 1 : 0;
						Until = Sail.Strike.Until;
						Untils.push_back(Until);
					}
					// ---- Every ship: on the water, clear of the others, and no leap from where she was.
					struct FShip { Convoy::FLies Lies; double Long; int32 Which; };
					std::vector<FShip> Ships;
					const int32 Merchants = static_cast<int32>(Sail.Form.Ships.size()), Every = Merchants + static_cast<int32>(Sail.Form.Guard.size());
					for (int32 K = 0; K < Every; ++K)
					{
						if (K == Sail.Form.Marked && Sail.IsStruck(World->Now) && World->Now - Sail.StruckAt > Sail.Strike.UnderAt - 4.0) { continue; }
						const int32 Kind = K < Merchants ? Sail.Form.Ships[static_cast<size_t>(K)].Kind : Convoy::Destroyer;
						FShip She{ Sail.Ship(K, World->Now), Convoy::LongOf(Kind) * Convoy::Metre, K };
						for (const double Part : { -0.5, 0.0, 0.5 })
						{
							const double X = She.Lies.At.X + std::cos(She.Lies.Heads) * Part * She.Long, Y = She.Lies.At.Y + std::sin(She.Lies.Heads) * Part * She.Long;
							Check(std::isfinite(X) && std::isfinite(Y) && Map->GroundAt(Map->LaidX(X), Y) <= 0.0f, "a ship is on land", Here + " at " + std::to_string(World->Now - Began) + ": " + std::to_string(X) + ", " + std::to_string(Y));
						}
						const auto Old = Was.find({ Sail.Own, K });
						if (Old != Was.end())
						{
							const double Went = Convoy::Size(She.Lies.At - Old->second.At) / Step, Turned = std::fabs(Convoy::Turned(She.Lies.Heads - Old->second.Heads)) / Step;
							Check(Went < 1.4 * Convoy::Sprint, "a ship leaps", Here + " at " + std::to_string(World->Now - Began) + ": ship " + std::to_string(K) + ", " + std::to_string(Went) + " units a second");
							Check(Turned < 1.6, "a ship spins", Here + " at " + std::to_string(World->Now - Began) + ": ship " + std::to_string(K) + ", " + std::to_string(Turned));
						}
						Is[{ Sail.Own, K }] = She.Lies;
						for (const FShip& Other : Ships)
						{
							const double Off = Gap(She.Lies, She.Long, Other.Lies, Other.Long);
							Check(Off > 0.62, "two ships run into each other", Here + " at " + std::to_string(World->Now - Began) + ": " + std::to_string(K) + " and " + std::to_string(Other.Which) + ", " + std::to_string(Off));
						}
						Ships.push_back(She);
						for (const FVector& Fleet : Now.Lying)
						{
							const double Off = FVector2D::Distance(FVector2D(Map->NearX(Fleet.X, She.Lies.At.X), Fleet.Y), FVector2D(She.Lies.At.X, She.Lies.At.Y));
							// (only where there is no room between a fleet and the shore does a convoy pass close to it)
							Bends += Off < Fleet.Z ? 1 : 0;
						}
					}
				}
				Was = std::move(Is);
				Is.clear();
				for (const UActorComponent* Part : Map->Comps)
				{
					if (Part->bGone) { continue; }
					const UProceduralMeshComponent* Mesh = dynamic_cast<const UProceduralMeshComponent*>(Part);
					if (!Mesh || !Mesh->IsVisible()) { continue; }
					const FTransform At = Mesh->GetComponentTransform();
					Check(Whole(At.GetLocation()) && Whole(At.GetScale3D()) && At.GetScale3D().Z > 0.0, "a ship lies nowhere", Here);
					++Shown;
					Corners += const_cast<UProceduralMeshComponent*>(Mesh)->GetProcMeshSection(0) ? const_cast<UProceduralMeshComponent*>(Mesh)->GetProcMeshSection(0)->ProcVertexBuffer.Num() : 0;
				}
				Draws.push_back(Shown);
				Points.push_back(Corners);
				// ---- All that is drawn of them.
				double Marks = 0.0;
				auto Sound = [&](const FVector& At, double Radius, double Alpha, const char* What) { Marks += 1.0; Check(Whole(At) && std::isfinite(Radius) && Radius > 0.0 && Radius < 12.0 * U && Alpha >= 0.0 && Alpha <= 1.5, What, Here + ": " + std::to_string(Radius / U) + " units, " + std::to_string(Alpha)); };
				auto NewHeap = [&](const FVector& At) { Check(Whole(At), "a heap is nowhere", Here); };
				auto Lump = [&](const FVector& At, double Radius, const FLinearColor&, float Alpha, double Worn, uint32) { Sound(At, Radius, Alpha, "a billow is nowhere"); Check(Worn >= 0.0 && Worn <= 1.0, "a billow is older than old", Here + ": " + std::to_string(Worn)); };
				auto Tongue = [&](const FVector& At, double Broad, double High, double, int32, float Strength) { Sound(At, Broad + High, Strength, "a flame is nowhere"); };
				auto Blaze = [&](const FVector& At, int32, double Size, float Strength) { Marks += 5.0; Sound(At, Size, Strength, "a fire is nowhere"); };
				auto Fume = [&](const FVector& At, int32, double Size, const TheaterMapSmoke::FPlume& Plume, float Strength, double, float) { Marks += Plume.Count - 1; Sound(At, Size, Strength, "a smoke is nowhere"); };
				auto Light = [&](const FVector& At, double Radius, const FLinearColor&, float Strength) { Sound(At, Radius, Strength, "a light is nowhere"); };
				auto Shade = [&](const FVector& At, double Radius, float Alpha) { Sound(At, Radius, Alpha, "a shadow is nowhere"); };
				auto Streak = [&](const FVector& At, const FVector& Way, double Long, double Wide, const FLinearColor&, float Alpha) { Sound(At, Long + Wide, Alpha, "a streak is nowhere"); Check(std::fabs(Way.Size() - 1.0) < 1e-3, "a streak has no way", Here); };
				FRaidBrush Brush{ NewHeap, Lump, Tongue, Blaze, Fume, Light, Shade, Streak, Streak };
				Brush.Now = World->Now;
				Brush.Distance = Eye;
				Brush.Focus = Map->MapToWorld(Target().X, Target().Y);
				Brush.Downwind = FVector(0.25, 0.9, 0.0).GetSafeNormal();
				const auto Drew = std::chrono::steady_clock::now();
				if (Map->ConvoysSeen()) { Map->DrawConvoys(Brush); }
				DrawMs.push_back(Took(Drew));
				if (Lane.bRaided && !bAttacked && World->Now - Began > Watch - 1.0 && Watch < 600.0) { Watch += 130.0; }
				Top = std::max(Top, Marks);
				All += Marks;
				Drawn += 1.0;
			}
			// (from high up there may be four others in the picture already: tc.Map.ConvoysMost)
			Check((SeenAt >= 0.0 && SeenAt < 3.0) || (SeenAt < 0.0 && Now.Sails.Num() >= 4), "a convoy does not come", Here + ": " + std::to_string(SeenAt));
			UntilThere.push_back(SeenAt);
			Lumps.push_back(All / std::max(Drawn, 1.0));
			Tops.push_back(Top);
			if (Lane.bRaided && Asked("Strikes=", 2.0) > 1.0) { ++Raided; }
			if (!Lane.bRaided) { Check(!bAttacked && Heard == HeardWas, "a convoy is attacked on a lane that is open", Here); }
			Check(Heard - HeardWas <= 6, "an attack is a drum roll", Here + ": " + std::to_string(Heard - HeardWas));
			if (bSay) { std::printf("  %s: seen after %.2f s, %s until %.0f s, %.0f marks a frame, at most %.0f, %d sounds\n", Here.c_str(), SeenAt, bAttacked ? "attacked" : "at peace", Until, All / std::max(Drawn, 1.0), Top, Heard - HeardWas); }
			// ---- The eye goes: so do they.
			for (int32 K = 0; K < 40; ++K) { Look(FVector2D(Data.Width * 0.5, 1.0), 20000.0, Step); }
			Check(Now.Sails.Num() == 0 && Parts() == Bare, "something is left behind", Here + ": " + std::to_string(Parts() - Bare));
		}
	}
	Check(Raided == 0 || Attacks > 0, "nobody is ever attacked", std::to_string(Raided));
	// ---- A lane is cut while one of its convoys is looked at: it goes, and the others stay.
	{
		int32 L = INDEX_NONE;
		for (int32 K = 0; K < Now.Lanes.Num(); ++K) { if (Now.Lanes[K].Way.Stretches.size() > 0) { L = K; break; } }
		if (L != INDEX_NONE)
		{
			const Convoy::FStretch& Stretch = Now.Lanes[L].Way.Stretches[0];
			uint32 Its = 0;
			const Convoy::FSpot At = Convoy::On(Now.Lanes[L].Way.At, Convoy::Along(Stretch, Convoy::ManyOn(Stretch, Now.Lanes[L].Flow), 0, World->Now + Now.Lanes[L].Early, Now.Lanes[L].Seed, Its));
			for (int32 K = 0; K < 60; ++K) { Look(FVector2D(At.X, At.Y), Eye, 0.05); }
			Check(Now.Sails.Num() > 0, "no convoy to cut off");
			const size_t Ways = Now.Lanes.Num();
			for (FViewLane& Lane : Lanes) { if (Lane.Path == Now.Lanes[L].Path) { Lane.State = TEXT("cut"); Lane.Flow = 0.0f; } }
			Map->AskConvoys(Lanes);
			Check(static_cast<size_t>(Now.Lanes.Num()) == Ways - 1, "a cut lane is sailed");
			for (const FTheaterConvoys::FLane& Lane : Now.Lanes) { Check(Lane.bLaid && !Lane.Way.Laid.empty(), "a lane loses its way as another is cut"); }
			for (int32 K = 0; K < 40; ++K) { Look(FVector2D(At.X, At.Y), Eye, 0.05); }
			for (const TSharedPtr<FConvoySail>& Sail : Now.Sails) { Check(Sail->Lane >= 0, "a convoy sails on a lane that is cut"); }
		}
		for (int32 K = 0; K < 40; ++K) { Look(FVector2D(Data.Width * 0.5, 1.0), 20000.0, 0.05); }
		Check(Parts() == Bare, "something is left behind at the end");
	}
	std::printf("%d lanes sailed, %d stretches, %d convoys looked at, %d attacked, %d submarines blown up; an attack lasts %.0f to %.0f s; ships closer to a fleet than they should be: %d times\n", Open, Stretches, Seen, Attacks, Rose, Middle(Untils, 0.0), Middle(Untils, 1.0), Bends);
	std::printf("there after %.2f s, at most %.2f; a frame that lays or makes: %.1f ms, at most %.1f and %.1f; one that moves: %.3f ms, at most %.2f; one that draws: %.3f ms, at most %.2f\n", Middle(UntilThere, 0.5), Middle(UntilThere, 1.0), Middle(MakeMs, 0.5), Middle(LayMs, 1.0), Middle(MakeMs, 1.0),
		Middle(MoveMs, 0.5), Middle(MoveMs, 0.99), Middle(DrawMs, 0.5), Middle(DrawMs, 0.99));
	std::printf("%.0f draws (at most %.0f) of %.0f thousand points (at most %.0f); %.0f marks a frame, at most %.0f\n", Middle(Draws, 0.5), Middle(Draws, 1.0), Middle(Points, 0.5) / 1000.0, Middle(Points, 1.0) / 1000.0, Middle(Lumps, 0.5), Middle(Tops, 1.0));
	for (const auto& [Fault, Many] : Said) { std::printf("  %d times %s\n", Many, Fault.c_str()); }
	Check(UProceduralMeshComponent::Refused == 0, "a mesh is to change without its points: the engine does nothing", std::to_string(UProceduralMeshComponent::Refused));
	std::printf("%lld checks, %lld faults\n", static_cast<long long>(Checks), static_cast<long long>(Faults));
	return Faults ? 1 : 0;
}
