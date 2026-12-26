// tc.Speed.RestSpread (waste, 26 December 2026), its cloud proof: see run.sh. The controller's and the map's own functions
// (cut.py) on a table that only remembers what it was last told, with a clock that is moved by hand.
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

using int32 = std::int32_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
using TCHAR = char;
#define TEXT(Words) Words
#define THEATER_SPEED_SCOPE(Name)
#define ECVF_Default 0
constexpr int32 INDEX_NONE = -1;
template <class T> using TFunction = std::function<T>;
template <class T> std::remove_reference_t<T>&& MoveTemp(T&& Of) { return static_cast<std::remove_reference_t<T>&&>(Of); }

template <class T> struct TArray
{
	std::vector<T> D;
	int32 Num() const { return static_cast<int32>(D.size()); }
	void Add(T&& Of) { D.push_back(std::move(Of)); }
	void Add(const T& Of) { D.push_back(Of); }
	void Insert(T&& Of, int32 At)
	{
		if (++Inserted > 1000000) { printf("FAULT  a step goes back on the list for ever\n"); exit(1); }
		D.insert(D.begin() + At, std::move(Of));
	}
	static inline long Inserted = 0;
	void RemoveAt(int32 At) { D.erase(D.begin() + At); }
	void Reset() { D.clear(); }
	bool Contains(const char* Of) const { return std::find(D.begin(), D.end(), Of) != D.end(); }
	T& operator[](int32 At) { return D.at(static_cast<size_t>(At)); }
	const T& operator[](int32 At) const { return D.at(static_cast<size_t>(At)); }
	bool operator==(const TArray&) const = default;
};
struct FString
{
	std::string S;
	void Reset() { S.clear(); }
	const char* operator*() const { return S.c_str(); }
	FString& operator+=(const FString& With) { S += With.S; return *this; }
	static FString Printf(const char* Format, ...) __attribute__((format(printf, 1, 2)))
	{
		char Words[4096];
		va_list Args;
		va_start(Args, Format);
		vsnprintf(Words, sizeof(Words), Format, Args);
		va_end(Args);
		return { Words };
	}
};
struct FVector { double X = 0.0; };
struct FCorpsMove {};
using FIntVector4 = int32; // (a province's works: one number here)

namespace
{
	int32 Faults = 0;
	long Checks = 0;
	void Check(bool bGood, const std::string& What)
	{
		++Checks;
		if (!bGood && ++Faults <= 12)
		{
			printf("FAULT  %s\n", What.c_str());
		}
	}
	double Clock = 100.0; // the hand-moved clock, in seconds
	std::vector<std::string> Said;
	void Say(const char* Format, ...) __attribute__((format(printf, 1, 2)));
	void Say(const char* Format, ...)
	{
		char Words[8192];
		va_list Args;
		va_start(Args, Format);
		vsnprintf(Words, sizeof(Words), Format, Args);
		va_end(Args);
		Said.push_back(Words);
	}
}
#define UE_LOG(Category, Level, Format, ...) Say(Format, ##__VA_ARGS__)
struct FPlatformTime { static double Seconds() { return Clock; } };
uint64 GFrameCounter = 1000;
template <class T> struct TAutoConsoleVariable
{
	T Now;
	TAutoConsoleVariable(const char*, T As, const char*, int) : Now(As) {}
	T GetValueOnGameThread() const { return Now; }
};
namespace TheaterSpeed
{
	bool bMonthQuick = true, bMonthSpread = true;
	bool MonthQuick() { return bMonthQuick; }
	bool MonthSpread() { return bMonthSpread; }
}

/** A picture of the war: one number for each thing the table is told, so that an old one is told from a new one. */
struct FCampaignView
{
	int32 Turn = 0;
	int32 Human = 0;
	TArray<std::string> PageIds;
	TArray<int32> RegionHolder, League, RegionOwner, SiegePaint;
	int32 BridgesDown = 0, RailsCut = 0, Cuts = 0, Civic = 0, Scars = 0, Sieges = 0, Bombed = 0, WorksLeft = 0, Wrecked = 0, Blackout = 0, Fronts = 0, Wars = 0,
		Wrecks = 0, Cold = 0, Prizes = 0, Going = 0, Airfields = 0, Lanes = 0, Columns = 0, Dumps = 0, FreeCapitals = 0, Unseen = 0, Glimpsed = 0, Skies = 0, RegionStanding = 0;
	int32 Factories = 0, Bargains = 0; // (what NoteTownStanding and the bargains read out of the rules)
	TArray<int32> RegionWorks;
	bool bMud = false;
	TArray<int32> WeatherGround;
};
struct FCampaignSession
{
	FCampaignView View;
	const FCampaignView& GetView() const { return View; }
	int32 Land() const { return 1; }
	int32 Towns() const { return 1; }
	int32 Delivered = 0;
	void Deliver(bool = false) { ++Delivered; }
};

/** The table: what each thing was last laid from, and what was done to lay it. */
struct ACampaignMapActor
{
	std::map<std::string, std::vector<int32>> Table; // what lies on it
	std::vector<std::string> Done; // the parts that had something to lay, in their order
	std::map<std::string, int32> Laid; // how often each was laid
	std::map<std::string, double> Cost; // the seconds each takes when it has something to lay
	std::vector<std::string> Told; // every call, in its order, whatever came of it

	bool Lay(const char* Name, std::vector<int32> What)
	{
		Told.push_back(Name);
		if (auto Was = Table.find(Name); Was != Table.end() && Was->second == What)
		{
			return false;
		}
		Table[Name] = std::move(What);
		Work(Name);
		return true;
	}
	void Work(const char* Name)
	{
		Done.push_back(Name);
		++Laid[Name];
		Clock += Cost.count(Name) ? Cost[Name] : 0.0005;
	}

	struct FRegions { int32 Num() const { return 1000; } };
	struct FData { FRegions Regions; int32 FirstBeyond = 0; } Data;
	const FData& GetData() const { return Data; }
	bool HasLand() const { return true; }
	bool HasTowns() const { return true; }
	void SetLand(int32) {}
	void SetTowns(int32) {}
	void SetTownPlots(bool) {}
	void SetInkAllowed(bool) {}
	// ---- the borders: put off to the third frame after the ground changed hands (SetHolders)
	uint64 BordersDue = 0;
	int32 BordersDrawn = 0;
	bool DrawsBordersNow() const;
	void SetHolders(const TArray<int32>& Holder, const TArray<int32>&, const TArray<int32>&, const TArray<int32>&) 
	{
		const bool bLandLaid = Table.count("holders") > 0; // (a war that opens draws them at once)
		if (Lay("holders", Holder.D) && bLandLaid) { BordersDue = GFrameCounter + 3; }
	}
	void BuildBorders() { ++BordersDrawn; Clock += Cost.count("borders") ? Cost["borders"] : 0.0; }
	bool IsSeasonDue(int32 Turn) const { const auto Was = Table.find("season"); return Was == Table.end() || Was->second != std::vector<int32>{ Turn % 12 }; }
	void ShowArmies(const FCampaignView& View, const TArray<FCorpsMove>&, const FVector*) { Lay("armies", { View.Turn, View.Cuts }); }
	void ShowAgents(const FCampaignView&) {}

	// ---- the rivers: painted for the winter, the haze and the hour (RecolourRivers and BuildWaterways as they read them)
	int32 Winter = 0, Haze = 0, Hour = 0;
	std::vector<int32> Rivers{ 0, 0, 0 };
	int32 RiversHazedFor = 0, RiverPaintings = 0, RiverLayings = 0;
	bool bInksKept = true;
	uint64 InPartsUntil = 0;
	bool bRiverInksOwed = false;
	bool RecolourRivers()
	{
		if (!bInksKept)
		{
			return false;
		}
		Rivers = { Winter, Haze, Hour };
		RiversHazedFor = Haze;
		bRiverInksOwed = false;
		++RiverPaintings;
		Work("rivers");
		return true;
	}
	void BuildWaterways()
	{
		Rivers = { Winter, Haze, Hour };
		RiversHazedFor = Haze;
		bRiverInksOwed = false;
		++RiverLayings;
		Work("rivers laid");
	}
	bool RecolourRiversOrOwe();
	void LayInParts(bool bParts);
	void LayRiverInksOwed();
	void SetSeason(int32 Turn)
	{
		if (Lay("season", { Turn % 12 }) && Winter != (Turn % 12 + 2) / 3)
		{
			Winter = (Turn % 12 + 2) / 3; // (four winters a year here: some months change nothing)
			if (!RecolourRiversOrOwe()) { BuildWaterways(); }
		}
	}
	void SetNight(int32 To)
	{
		if (Hour != To)
		{
			Hour = To;
			if (!RecolourRivers()) { BuildWaterways(); }
		}
	}
	void ShowShroud(int32 Unseen, int32 Glimpsed)
	{
		if (Lay("shroud", { Unseen, Glimpsed }))
		{
			Haze = Unseen + 1000 * Glimpsed;
			if (RiversHazedFor != Haze && !RecolourRiversOrOwe()) { BuildWaterways(); }
		}
	}

	// ---- the works: the great factories first, then the provinces' works, the airfields and what is parked on them
	int32 FactoriesTold = 0, FactoriesStood = 0, Wreck = 0, WreckStood = 0, GoingIn = 0, Used = 0, BigWorksShown = 1;
	bool bBigWorksStale = false;
	TArray<int32> LastWorks;
	std::vector<int32> WorksStood;
	int32 WorksLaid = 0;
	bool BigWorksWanted() const { return true; }
	bool TendBigWorks()
	{
		bBigWorksStale = false;
		const bool bMoved = FactoriesStood != FactoriesTold || WreckStood != Wreck;
		FactoriesStood = FactoriesTold;
		WreckStood = Wreck;
		return bMoved;
	}
	struct FShown { bool bReset = true; void Reset() { bReset = true; } } ShownBuildings;
	void ShowFactories(int32 Count) { if (Count != FactoriesTold) { FactoriesTold = Count; bBigWorksStale = true; } }
	void ShowWrecked(int32 Of) { if (Lay("wrecked", { Of })) { Wreck = Of; bBigWorksStale = true; } }
	void ShowWorksGoing(int32 Going, bool bAgain)
	{
		Told.push_back("going");
		if (Going != GoingIn) { GoingIn = Going; ShownBuildings.Reset(); if (bAgain && LastWorks.Num() > 0) { ShowBuildings(TArray<int32>(LastWorks)); } }
	}
	void UseAirfields(int32 Fields, bool bAgain = true)
	{
		if (Fields != Used) { Used = Fields; if (LastWorks.Num() > 0) { ShownBuildings.Reset(); if (bAgain) { ShowBuildings(TArray<int32>(LastWorks)); } } }
	}
	void ShowBuildings(const TArray<int32>& Works)
	{
		Told.push_back("buildings");
		std::vector<int32> Now = Works.D;
		LastWorks = Works;
		if (TendBigWorks()) { ShownBuildings.Reset(); }
		if (!ShownBuildings.bReset && Now == WorksStood) { return; }
		ShownBuildings.bReset = false;
		WorksStood = Now;
		Table["works"] = Now;
		Table["works as"] = { FactoriesStood, WreckStood, GoingIn, Used };
		++WorksLaid;
		Work("works");
	}
	void ShowAirfieldSigns(int32 Fields) { UseAirfields(Fields); Lay("signs", { Fields, WorksLaid > 0 }); }

	void ShowWorks(int32 Down, int32 Cut) { Lay("bridges", { Down, Cut }); }
	void ShowCuts(int32 Of) { Lay("cuts", { Of }); }
	void ShowCivic(int32 Of) { Lay("civic", { Of }); }
	void ShowScars(int32 Of) { Lay("scars", { Of }); }
	void ShowSieges(int32 Of) { Lay("sieges", { Of }); }
	void ShowBombed(int32 Of) { Lay("bombed", { Of }); }
	void ShowWorksLeft(int32 Of) { Lay("left", { Of }); }
	void SetWarAtNight(int32 Blackout, int32 Fronts) { Lay("lights", { Blackout, Fronts }); }
	void ShowFrontLine(int32 Wars, int32 Human) { Lay("front", { Wars, Human }); }
	void ShowWrecks(int32 Of, int32 Turn) { Lay("wrecks", { Of, Turn }); }
	void ShowIdle(int32 Of) { Lay("idle", { Of }); }
	void ShowPrizes(int32 Of) { Lay("prizes", { Of }); }
	void ShowLanes(int32 Of) { Lay("lanes", { Of }); }
	void ShowColumns(int32 Of, int32 Dumps) { Lay("columns", { Of, Dumps }); }
	void ShowFreeCapitals(int32 Of) { Lay("capitals", { Of }); }
	void ShowMud(const TArray<int32>& Of) { Lay("mud", Of.D); }
	void ShowSkies(int32 Of) { Lay("skies", { Of }); }
	bool bSides = true;
	bool AreSidesShown() const { return bSides; }
	void ShowSides(bool, int32 Of) { Lay("sides", { Of }); }

	void UpdateForCamera(float, float, int32)
	{
#include "tick_borders.inc"
#include "tick_rivers.inc"
#include "tick_works.inc"
	}
	/** Everything that can be seen on it. */
	std::string Seen() const
	{
		std::string Words;
		const auto Works = Table.find("works");
		for (const auto& [Name, What] : Table)
		{
			if (Name == "works as" && (Works == Table.end() || Works->second.empty())) { continue; } // (where none stands, none stands some way)
			Words += Name + ":";
			for (const int32 One : What) { Words += std::to_string(One) + ","; }
			Words += " ";
		}
		Words += "rivers:";
		for (const int32 One : Rivers) { Words += std::to_string(One) + ","; }
		return Words;
	}
};
#include "map.inc"

namespace
{
#include "switch.inc"
	TAutoConsoleVariable<int32> CVarPictureFirst("", 1, "", 0);
}

struct ACampaignGameMode
{
	FCampaignSession* Its = nullptr;
	FCampaignSession* GetSession() const { return Its; }
};
struct FMapPointer
{
	ACampaignMapActor* To = nullptr;
	bool IsValid() const { return To != nullptr; }
	ACampaignMapActor* operator->() const { return To; }
};
struct ACampaignPlayerController;
namespace BargainLayer { void ShowOnMap(ACampaignPlayerController* Of); }

struct ACampaignPlayerController
{
	FCampaignSession War;
	bool bWar = true;
	ACampaignMapActor TheMap;
	FMapPointer Map{ &TheMap };
	FString StormFavourKey;
	int32 TurnLaid = -1, HumanLaid = -1, AgentInHand = INDEX_NONE;
	struct FMonthStep { FCampaignView View; };
	struct FMonth
	{
		struct FSteps : TArray<FMonthStep> { bool IsValidIndex(int32 At) const { return At >= 0 && At < Num(); } } Steps;
	} Month;
	int32 WatchIndex = 0;
	bool bNextStop = false; // the watch's clock says that the next stop is due
	bool bScripted = false;
	FCampaignSession* GetSession() { return bWar ? &War : nullptr; }
	const FCampaignSession* GetSession() const { return bWar ? &War : nullptr; }
	ACampaignGameMode TheMode{ &War };
	const ACampaignGameMode* GetMode() const { return &TheMode; }
	bool GetAgentInHand() const { return false; }
	void PutDownAgent() {}
	bool WantsTownRows() const { return true; }
	void NoteTownStanding(const FCampaignView& View)
	{
		TheMap.Lay("standing", { View.Turn, View.Factories, View.Cuts });
		TheMap.ShowFactories(View.Factories);
	}
	TArray<TFunction<void()>> Afterwards;
	void Later(TFunction<void()>&& Step);
	void FinishAnswer();
	// (a battle still seen being fought on the map, tc.Map.TrueFight: told at once here, and Tools/map_fight's to prove)
	bool bNoHolding = false;
	void TellHeldFight(bool) {}
	void ShowWar(const FCampaignView& View, const TArray<FCorpsMove>& Marches, const FVector* CarriedFrom = nullptr, bool bPictureFirst = false);
	void ShowWarRest(const FCampaignView& View);
#include "declared.inc"

	// ---- what is around them
	int32 Saves = 0, TornSaves = 0;
	std::vector<double> FrameWork; // the seconds each frame worked
	double Idle = 0.016; // what a frame takes beside
	void FinishMonth()
	{
		if (Map.IsValid())
		{
			const FCampaignView& View = War.View;
#include "month.inc"
		}
		Later([this]()
		{
			++Saves;
			TornSaves += IsWhole(War.View) ? 0 : 1;
		});
	}
	void WatchNextStep() // (with LayWatchedStep in it, which lays the stop)
	{
		if (!Month.Steps.IsValidIndex(WatchIndex))
		{
			FinishMonth();
			return;
		}
		const FMonthStep& Step = Month.Steps[WatchIndex++];
		TArray<FCorpsMove> Marches;
#include "stop.inc"
	}
	void Order()
	{
		ShowWar(War.View, TArray<FCorpsMove>(), nullptr, true);
		Later([this]() { Clock += 0.002; }); // (the army in hand's orders, then the card: LaterOrders)
		Later([this]() { Clock += 0.001; });
	}
	void PlayerTick()
	{
#include "tell.inc"
		const int32 PartsWere = RestNext;
		const uint32 LayingWas = RestLaying;
#include "step.inc"
		if (bNextStop)
		{
			bNextStop = false;
			WatchNextStep();
		}
		// (the borders have their frame to themselves, but where END MONTH runs the whole list out in one)
		const int32 Drawn = TheMap.BordersDrawn;
#include "camera.inc"
		const bool bPart = RestNext > PartsWere && LayingWas == RestLaying;
		if (TheMap.BordersDrawn > Drawn && bPart)
		{
			(SpreadsRest() ? BesideBorders : BesideBordersAtOnce) += 1;
		}
	}
	struct FEye { float GetDistance() const { return 0.0f; } float GetYaw() const { return 0.0f; } int32 GetFocus() const { return 0; } } TheEye;
	const FEye* Eye = &TheEye;
	int32 BesideBorders = 0, BesideBordersAtOnce = 0;
	/** One frame: whatever was pressed in it, and its tick. */
	void Frame(const std::function<void()>& Pressed = {})
	{
		++GFrameCounter;
		const double Began = Clock;
		if (Pressed) { Pressed(); }
		PlayerTick();
		FrameWork.push_back(Clock - Began);
		Clock += Idle;
	}
	/** Until nothing is owed, and one frame more, in which a month is told. */
	int32 Settle()
	{
		int32 Frames = 0;
		for (; Afterwards.Num() > 0 && Frames < 200; ++Frames) { Frame(); }
		Frame();
		return Frames;
	}
	/** Whether the table shows this war, all of it. */
	bool IsWhole(const FCampaignView& Of) const;
};
namespace BargainLayer { void ShowOnMap(ACampaignPlayerController* Of) { Of->TheMap.Lay("bargains", { Of->War.View.Bargains }); } }
#include "later.inc"
#include "finish.inc"
#include "show_war.inc"
#include "rest.inc"

bool ACampaignPlayerController::IsWhole(const FCampaignView& Of) const
{
	// (a table laid from nothing in one go, with the switch off, shows the same)
	const double Kept = Clock;
	const std::vector<std::string> KeptSaid = Said;
	const int32 KeptSwitch = CVarRestSpread.Now;
	CVarRestSpread.Now = 0;
	ACampaignPlayerController Fresh;
	Fresh.War = War; // (the bargains are read out of the war as it stands, whatever is shown)
	Fresh.TheMap.Hour = TheMap.Hour;
	Fresh.TheMap.bSides = TheMap.bSides;
	Fresh.ShowWar(Of, TArray<FCorpsMove>());
	Fresh.TheMap.RecolourRivers();
	const bool bSame = Fresh.TheMap.Seen() == TheMap.Seen();
	if (!bSame && getenv("SHOW")) { printf("  fresh %s\n  here  %s\n", Fresh.TheMap.Seen().c_str(), TheMap.Seen().c_str()); }
	Clock = Kept;
	Said = KeptSaid;
	CVarRestSpread.Now = KeptSwitch;
	return bSame;
}

namespace
{
	using FRandom = std::mt19937;
	int32 Any(FRandom& R, int32 Below) { return static_cast<int32>(R() % static_cast<unsigned>(Below)); }

	/** The war goes on: some of it changes, more at a month's end than by an order. */
	void Change(FCampaignView& View, FRandom& R, bool bMonth)
	{
		const int32 In = bMonth ? 2 : 6;
		for (int32* One : { &View.BridgesDown, &View.RailsCut, &View.Cuts, &View.Civic, &View.Scars, &View.Sieges, &View.Bombed, &View.WorksLeft, &View.Wrecked, &View.Blackout,
			&View.Fronts, &View.Wars, &View.Wrecks, &View.Cold, &View.Prizes, &View.Going, &View.Airfields, &View.Lanes, &View.Columns, &View.Dumps, &View.FreeCapitals, &View.Unseen,
			&View.Glimpsed, &View.Skies, &View.RegionStanding, &View.Factories, &View.Bargains })
		{
			if (Any(R, In) == 0) { *One = Any(R, 5); }
		}
		if (Any(R, In) == 0) { View.RegionHolder.D = { Any(R, 9), Any(R, 9) }; }
		if (Any(R, In) == 0) { View.RegionWorks.D = { 1 + Any(R, 5), Any(R, 5) }; }
		if (bMonth)
		{
			++View.Turn;
			View.bMud = Any(R, 2) == 0;
			View.WeatherGround.D = { Any(R, 4) };
		}
	}
	/** The seconds each part takes, about as the Mac has them on the whole world. */
	void Weigh(ACampaignMapActor& Map)
	{
		Map.Cost = { { "holders", 0.05 }, { "armies", 0.2 }, { "season", 0.04 }, { "standing", 0.014 }, { "bridges", 0.02 }, { "civic", 0.0014 }, { "scars", 0.0011 }, { "left", 0.0034 },
			{ "wrecked", 0.001 }, { "lights", 0.011 }, { "front", 0.016 }, { "works", 0.017 }, { "signs", 0.0019 }, { "lanes", 0.0014 }, { "columns", 0.018 }, { "bargains", 0.0073 },
			{ "shroud", 0.019 }, { "rivers", 0.023 }, { "rivers laid", 0.16 }, { "mud", 0.048 }, { "skies", 0.002 }, { "borders", 0.06 } };
	}

	/**
	 * One war, played the same way by the same dice under a way of the switch (0, 1, 2, or -1: turned now and then), with
	 * presses and stops of the tour that fall while the table is still being laid. What stands at the end is told.
	 */
	std::vector<std::string> Play(unsigned Seed, int32 Way, int32 Presses, long& Months, long& Hurried)
	{
		FRandom R(Seed), Turned(Seed + 77);
		CVarRestSpread.Now = Way < 0 ? 0 : Way;
		ACampaignPlayerController P;
		Weigh(P.TheMap);
		P.TheMap.bInksKept = Any(R, 5) > 0;
		P.TheMap.bSides = Any(R, 2) == 0;
		TheaterSpeed::bMonthQuick = Any(R, 5) > 0;
		TheaterSpeed::bMonthSpread = Any(R, 8) > 0;
		Change(P.War.View, R, true);
		P.ShowWar(P.War.View, TArray<FCorpsMove>());
		P.Settle();
		std::vector<std::string> Stood;
		for (int32 Press = 0; Press < Presses; ++Press)
		{
			const int32 Kind = Any(R, 10), Wait = Any(R, 4) == 0 ? Any(R, 9) : 200;
			auto Turn = [&]() { if (Way < 0 && Any(Turned, 5) == 0) { CVarRestSpread.Now = Any(Turned, 3); } };
			if (Kind < 5)
			{
				// END MONTH: what an order still owes is finished first, and the month is laid.
				Hurried += P.Afterwards.Num() > 0 ? 1 : 0;
				const int32 Stops = Any(R, 2) * (1 + Any(R, 3));
				P.Frame([&]()
				{
					P.FinishAnswer();
					FCampaignView Going = P.War.View;
					P.Month.Steps.Reset();
					P.WatchIndex = 0;
					const int32 TurnsAt = Any(R, Stops + 1); // (the month may turn at a stop or at its end)
					for (int32 Stop = 0; Stop < Stops; ++Stop)
					{
						Change(Going, R, Stop == TurnsAt);
						P.Month.Steps.Add({ Going });
					}
					Change(Going, R, Stops == TurnsAt);
					P.War.View = Going;
					P.bNextStop = true;
				});
				++Months;
				for (int32 Stop = 0; Stop < Stops; ++Stop)
				{
					// (a stop is some seconds long, but a watch in a hurry, or a press that skips it, does not wait for the parts)
					const int32 Looked = Any(R, 3) == 0 ? Any(R, 8) : 40;
					for (int32 Frames = 0; Frames < Looked; ++Frames)
					{
						Turn();
						P.Frame();
					}
					Hurried += P.Afterwards.Num() > 0 ? 1 : 0;
					Check(P.Afterwards.Num() > 0 || P.IsWhole(P.Month.Steps[Stop].View), "seed " + std::to_string(Seed) + " way " + std::to_string(Way) + " press " + std::to_string(Press) + ": a stop of the tour does not show the war as it stood then");
					P.WatchIndex = Any(R, 6) == 0 ? Stops : P.WatchIndex; // (skipped)
					const bool bOver = P.WatchIndex >= Stops;
					P.bNextStop = true;
					P.Frame();
					if (bOver) { break; }
				}
			}
			else if (Kind < 8)
			{
				// An order: none is taken while a step is owed (IsAnswering).
				const bool bTaken = Any(R, 2) == 0;
				if (P.Afterwards.Num() > 0) { P.Settle(); }
				P.Frame([&]() { Change(P.War.View, R, false); (void)bTaken; P.Order(); });
			}
			else if (Kind == 8)
			{
				// A page's button: the whole table at once, also where steps are still owed.
				P.Frame([&]() { Change(P.War.View, R, false); P.ShowWar(P.War.View, TArray<FCorpsMove>()); });
			}
			else
			{
				P.Frame([&]() { P.TheMap.SetNight(1 - P.TheMap.Hour); });
			}
			for (int32 Frames = 0; Frames < Wait && P.Afterwards.Num() > 0; ++Frames)
			{
				Turn();
				P.Frame();
			}
			if (P.Afterwards.Num() == 0)
			{
				P.Frame();
				Check(P.IsWhole(P.War.View), "seed " + std::to_string(Seed) + " way " + std::to_string(Way) + " press " + std::to_string(Press) + ": something of the table is not the war as it stands");
				Check(!P.TheMap.bRiverInksOwed && !P.TheMap.bBigWorksStale, "seed " + std::to_string(Seed) + ": something is still owed when nothing is to come");
			}
		}
		P.Settle();
		Stood.push_back(P.TheMap.Seen());
		Check(P.IsWhole(P.War.View), "seed " + std::to_string(Seed) + " way " + std::to_string(Way) + ": the last table is not the war as it stands");
		Check(P.BesideBorders == 0, "seed " + std::to_string(Seed) + " way " + std::to_string(Way) + ": a part is laid beside the borders in " + std::to_string(P.BesideBorders) + " frames");
		Check(P.TornSaves == 0, "seed " + std::to_string(Seed) + " way " + std::to_string(Way) + ": the war was kept before the whole table was laid");
		return Stood;
	}

	/** One month's end, everything in it new, from a table at rest. */
	struct FMonth
	{
		std::vector<double> Work;
		std::vector<std::string> Done, Told;
		int32 Rivers = 0, Works = 0, Steps = 0;
		std::string Line;
	};
	FMonth OneMonth(int32 Way, bool bQuick = true)
	{
		CVarRestSpread.Now = Way;
		TheaterSpeed::bMonthQuick = bQuick;
		TheaterSpeed::bMonthSpread = true;
		ACampaignPlayerController P;
		P.War.View.Turn = 3;
		P.War.View.RegionWorks.D = { 1 };
		P.ShowWar(P.War.View, TArray<FCorpsMove>());
		P.Settle();
		Weigh(P.TheMap);
		FCampaignView& View = P.War.View;
		for (int32* One : { &View.BridgesDown, &View.RailsCut, &View.Cuts, &View.Civic, &View.Scars, &View.Sieges, &View.Bombed, &View.WorksLeft, &View.Wrecked, &View.Blackout, &View.Fronts, &View.Wars,
			&View.Wrecks, &View.Cold, &View.Prizes, &View.Going, &View.Airfields, &View.Lanes, &View.Columns, &View.Dumps, &View.FreeCapitals, &View.Unseen, &View.Glimpsed, &View.Skies,
			&View.RegionStanding, &View.Factories, &View.Bargains })
		{
			*One = 7;
		}
		View.Turn = 4; // (a new winter: the rivers' ice)
		View.RegionHolder.D = { 3, 3 }; // (ground taken: the borders, three frames after)
		View.bMud = true;
		View.WeatherGround.D = { 3 };
		View.RegionWorks.D = { 2, 2 };
		P.TheMap.Done.clear();
		P.TheMap.Told.clear();
		P.FrameWork.clear();
		Said.clear();
		const int32 Paintings = P.TheMap.RiverPaintings, WorksWere = P.TheMap.WorksLaid;
		P.bNextStop = true; // (no stop in it: the watch lays the month, where the game does)
		P.Frame();
		FMonth Out;
		Out.Steps = P.Settle();
		Out.Work = P.FrameWork;
		Out.Done = P.TheMap.Done;
		Out.Told = P.TheMap.Told;
		Out.Rivers = P.TheMap.RiverPaintings - Paintings;
		Out.Works = P.TheMap.WorksLaid - WorksWere;
		Check(Said.size() == 1, "a month's end is told in " + std::to_string(Said.size()) + " lines, not one");
		Out.Line = Said.empty() ? "" : Said[0];
		return Out;
	}
	std::vector<std::string> Without(std::vector<std::string> From, const std::string& What)
	{
		From.erase(std::remove(From.begin(), From.end(), What), From.end());
		return From;
	}
}

int main(int Count, char** Args)
{
	const int32 Wars = Count > 1 ? atoi(Args[1]) : 24;
	Check(CVarRestSpread.Now == 0, "the switch is not off as it comes");

	// ---- 1. the same war both ways, and with the switch turned while it is played
	long Months = 0, Hurried = 0;
	for (int32 Seed = 1; Seed <= Wars; ++Seed)
	{
		const auto One = static_cast<unsigned>(Seed);
		const auto Off = Play(One, 0, 40, Months, Hurried), On = Play(One, 1, 40, Months, Hurried), Tour = Play(One, 2, 40, Months, Hurried), Turned = Play(One, -1, 40, Months, Hurried);
		Check(Off == On && Off == Tour && Off == Turned, "seed " + std::to_string(Seed) + ": the wars end on other tables");
	}

	// ---- 2. one month's end with everything new in it
	std::string Stops;
	const FMonth Off = OneMonth(0), On = OneMonth(1);
	auto Worst = [](const FMonth& Of) { return *std::max_element(Of.Work.begin() + 1, Of.Work.end()); }; // (after the armies' frame and the season's)
	Check(Without(Off.Done, "rivers") == Without(On.Done, "rivers"), "the parts are not laid in the order they were, or one is laid twice or not at all");
	Check(Off.Told == On.Told, "the table is not told the same things in the same order");
	Check(Off.Rivers == 2 && On.Rivers == 1, "the rivers are painted " + std::to_string(Off.Rivers) + " times at 0 and " + std::to_string(On.Rivers) + " at 1, not 2 and 1");
	Check(Off.Works == 1 && On.Works == 1, "the works are stood " + std::to_string(Off.Works) + " times at 0 and " + std::to_string(On.Works) + " at 1, not once");
	Check(Off.Steps == 3, "at 0 a month's end takes " + std::to_string(Off.Steps) + " frames after its own, not 3 (the season, the rest, the save)");
	Check(Worst(Off) > 0.2 && Worst(On) < 0.0605, "the longest frame of the rest works " + std::to_string(Worst(Off) * 1000) + " ms at 0 and " + std::to_string(Worst(On) * 1000) + " at 1");
	Check(On.Steps <= 14, "at 1 a month's end takes " + std::to_string(On.Steps) + " frames after its own");
	double AllOff = 0.0, AllOn = 0.0;
	for (const double One : Off.Work) { AllOff += One; }
	for (const double One : On.Work) { AllOn += One; }
	Check(AllOn < AllOff - 0.02, "all the work of a month's end is " + std::to_string(AllOn * 1000) + " ms at 1 and " + std::to_string(AllOff * 1000) + " at 0: the rivers' second painting is not spared");
	// (no part is begun once a frame has worked for 8 ms, and every frame lays one)
	for (size_t Index = 1; Index + 2 < On.Work.size(); ++Index)
	{
		Check(On.Work[Index] > 0.0, "a frame laid nothing");
	}
	// (the borders are as long as the mud, and stand alone: at 0 in the save's frame, at 1 in one of their own)
	Check(Off.Line.find(", 76 (the borders 60)") != std::string::npos && On.Line.find(", 76 (the borders 60), ") != std::string::npos, "the borders' frame is not told, or not alone: " + Off.Line + " / " + On.Line);
	Check(Off.Line.find("tc.Speed.RestSpread 0: the rest of the table in 1 frames, the longest ") != std::string::npos && Off.Line.find("(the mud 48)") != std::string::npos, "at 0 the line reads: " + Off.Line);
	Check(On.Line.find("tc.Speed.RestSpread 1: the rest of the table in ") != std::string::npos && On.Line.find("(the mud 48); all of it ") != std::string::npos
		&& On.Line.find("(the ground and the armies 2") != std::string::npos && On.Line.find("(the season 40)") != std::string::npos && On.Line.find("(the rivers 23)") != std::string::npos, "at 1 the line reads: " + On.Line);

	// ---- 2b. a stop of the tour with everything new in it: at 0 and 1 all of it in the stop's own frame, at 2 in parts
	for (int32 Way = 0; Way < 3; ++Way)
	{
		CVarRestSpread.Now = Way;
		ACampaignPlayerController P;
		P.War.View.Turn = 3;
		P.War.View.RegionWorks.D = { 1 };
		P.ShowWar(P.War.View, TArray<FCorpsMove>());
		P.Settle();
		Weigh(P.TheMap);
		FCampaignView Then = P.War.View;
		Then.Turn = 4;
		Then.BridgesDown = Then.Cuts = Then.Blackout = Then.Wars = Then.Columns = Then.Bargains = Then.Unseen = 5;
		Then.RegionWorks.D = { 2, 2 };
		Then.bMud = true;
		Then.WeatherGround.D = { 3 };
		Then.RegionHolder.D = { 3, 3 };
		P.War.View.Turn = 4;
		P.War.View.Unseen = 9; // (the war as it stands is further on than the stop)
		P.Month.Steps.Add({ Then });
		P.WatchIndex = 0;
		P.bNextStop = true;
		P.FrameWork.clear();
		Said.clear();
		const int32 Paintings = P.TheMap.RiverPaintings;
		P.Frame();
		const int32 Frames = P.Settle();
		const double Longest = *std::max_element(P.FrameWork.begin() + 1, P.FrameWork.end());
		Check(P.IsWhole(Then), "a stop shows another war than its own");
		Check(Way < 2 ? Frames == 0 && P.FrameWork[0] > 0.4 : Frames > 5 && P.FrameWork[0] < 0.26 && Longest < 0.0605, "a stop at " + std::to_string(Way) + " takes " + std::to_string(Frames) + " frames after its own, the first "
			+ std::to_string(P.FrameWork[0] * 1000) + " ms and the longest after it " + std::to_string(Longest * 1000));
		Check(P.TheMap.RiverPaintings - Paintings == (Way < 2 ? 2 : 1), "a stop paints the rivers " + std::to_string(P.TheMap.RiverPaintings - Paintings) + " times at " + std::to_string(Way));
		Check(Said.size() == 1 && Said[0].find("A stop of the tour laid on the table, tc.Speed.RestSpread " + std::to_string(Way) + ": the rest of the table in " + (Way < 2 ? "1 frames" : "")) == 0, "a stop's line reads: " + (Said.empty() ? std::string("nothing") : Said[0]));
		if (Way != 1) { Stops += "  " + Said[0] + "\n"; }
	}

	// ---- 3. an order that changes next to nothing takes no frame more
	for (int32 Way = 0; Way < 2; ++Way)
	{
		CVarRestSpread.Now = Way;
		TheaterSpeed::bMonthQuick = true;
		ACampaignPlayerController P;
		P.ShowWar(P.War.View, TArray<FCorpsMove>());
		P.Settle();
		Said.clear();
		P.War.View.RegionHolder.D = { 4 };
		P.Frame([&]() { P.Order(); });
		Check(P.Settle() == 2, "an order that changes next to nothing takes other frames than before (the switch at " + std::to_string(Way) + ")");
		Check(Said.empty(), "an order is told as a month's end");
	}

	// ---- 4. pictures and steps: all of it in the frame that asks
	{
		CVarRestSpread.Now = 1;
		ACampaignPlayerController P;
		Weigh(P.TheMap);
		P.bScripted = true;
		P.War.View.Turn = 5;
		P.FinishMonth();
		Check(P.Afterwards.Num() == 0 && P.IsWhole(P.War.View) && !P.TheMap.bRiverInksOwed, "a run that takes pictures is owed something");
		CVarPictureFirst.Now = 0;
		ACampaignPlayerController Q;
		Weigh(Q.TheMap);
		Q.War.View.Turn = 5;
		Q.FinishMonth();
		Check(Q.Afterwards.Num() == 0 && Q.IsWhole(Q.War.View), "with tc.Speed.PictureFirst at 0 something is owed");
		CVarPictureFirst.Now = 1;
	}

	// ---- 5. a page pressed while the table is still being laid: the page lays all of it, and the older step finds nothing left
	{
		CVarRestSpread.Now = 1;
		ACampaignPlayerController P;
		P.ShowWar(P.War.View, TArray<FCorpsMove>());
		P.Settle();
		Weigh(P.TheMap);
		P.War.View.Turn = 5;
		P.War.View.BridgesDown = P.War.View.Fronts = P.War.View.Columns = P.War.View.Unseen = 3;
		P.Frame([&]() { P.FinishMonth(); });
		P.Frame();
		P.Frame([&]() { P.War.View.Scars = 4; P.ShowWar(P.War.View, TArray<FCorpsMove>()); P.TheMap.Told.clear(); });
		Check(P.IsWhole(P.War.View) && P.TheMap.Told.empty(), "an older picture's step lays the table over again after a page has");
		P.Settle();
		Check(P.Saves == 1 && P.IsWhole(P.War.View), "the save is lost where a page was pressed while the table was being laid");
	}

	// ---- 6. the list dropped on the way, for the door: the rivers are painted two seconds after all the same
	{
		CVarRestSpread.Now = 1;
		TheaterSpeed::bMonthQuick = true;
		ACampaignPlayerController P;
		Weigh(P.TheMap);
		P.ShowWar(P.War.View, TArray<FCorpsMove>());
		P.Settle();
		P.War.View.Turn = 5;
		P.War.View.Unseen = 3;
		P.Frame([&]() { P.FinishMonth(); });
		P.Frame();
		Check(P.TheMap.bRiverInksOwed, "the season's paints are not owed");
		P.Afterwards.Reset();
		for (int32 Frames = 0; Frames < 119; ++Frames) { P.Frame(); }
		const bool bStill = P.TheMap.bRiverInksOwed;
		P.Frame();
		P.Frame();
		Check(bStill && !P.TheMap.bRiverInksOwed && P.TheMap.Rivers[0] == P.TheMap.Winter, "paints owed by a list that was dropped are never laid");
	}

	printf("%s: %ld checks, %d faults. %d wars four ways (%ld months' ends; %ld stops, months' ends and orders that came while the table was still being laid).\n", Faults ? "BROKEN" : "PASS", Checks, Faults, Wars, Months, Hurried);
	printf("  a month's end with everything new, the longest frame of the rest %.0f ms of work at 0 and %.0f at 1, all of it %.0f and %.0f ms, in %d and %d frames\n", Worst(Off) * 1000, Worst(On) * 1000, AllOff * 1000, AllOn * 1000,
		Off.Steps + 1, On.Steps + 1);
	printf("  %s\n  %s\n%s", Off.Line.c_str(), On.Line.c_str(), Stops.c_str());
	return Faults ? 1 : 0;
}
