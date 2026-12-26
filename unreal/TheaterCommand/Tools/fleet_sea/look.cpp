// The cloud's own picture of the fleet sea (Tools/fleet_sea): the waves of Battle/FleetSwell, the sheet's points and the
// water's light of Battle/FleetSeaInk.inl (the shader's text, compiled as C++), a ship's own model on it, the lamps and
// the camera's film as the battle has them, drawn without a graphics chip; burning oil and burning decks as the effects kit
// lays them and M_SeaFire draws them (kit_fires.h). What it leaves out: shadows (but on one ship and her crew, "shadows=1"), the clouds' shade, the engine's own sharpening. Usage: see Say below.
#include "Battle/FleetSeaCore.h"
#include "Battle/FleetSwell.h"
#include "Battle/FleetWake.h"
#include "Battle/HullSea.h"
#include "Battle/HullWash.h"
#include "Battle/SeaCaps.h"
#include "Battle/SeaClosing.h"
#include "Battle/SeaDayCore.h"
#include "Battle/SeaFace.h"
#include "Battle/SeaFilmSky.h"
#include "Battle/SeaFoam.h"
#include "Battle/SeaOil.h"
#include "Battle/ShipDecks.h"
#include "Battle/ShipEnd.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipGritCore.h"
#include "Battle/ShipGunMounts.h"
#include "Battle/ShipGunPlaces.h"
#include "Battle/ShipOpenings.h"
#include "Battle/ShipRock.h"
#include "Battle/ShipSideGuns.h"
#include "Battle/ShipTorn.h"
#include "chip.h"
#include "kit_fires.h"
#include "scar_ink.h"

#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>

using Chip::float2;
using Chip::float3;
using Chip::float4;

namespace Chip
{
#include "Battle/SeaOilInk.inl"
}
#include "stage_sea.h"

namespace
{
	constexpr double Deg = FleetSwell::Pi / 180.0;

	struct Asked
	{
		std::map<std::string, double> Numbers;
		std::string Out = "sea.ppm", Ship, Scene, Film, Kind = "sunk", Guns, Over, Shells, Flak, Water, Debris, Hits, Oil, Slick, Marks, Sky, SkyIs, Men, Swimmers, Without, Flyer, Laid, Rides, Ends;
		double Of(const char* Name, double Else) const
		{
			const auto It = Numbers.find(Name);
			return It == Numbers.end() ? Else : It->second;
		}
	};

	void Every(int Count, const std::function<void(int)>& Do)
	{
		const int Hands = std::max(1u, std::thread::hardware_concurrency());
		std::atomic<int> Next{ 0 };
		std::vector<std::thread> All;
		for (int H = 0; H < Hands; ++H)
		{
			All.emplace_back([&]()
			{
				for (int I = Next++; I < Count; I = Next++)
				{
					Do(I);
				}
			});
		}
		for (std::thread& T : All)
		{
			T.join();
		}
	}

	// ---- The camera's film: the engine's own grade and curve with the battle's numbers (Campaign/CampaignBattleLook.cpp:
	// contrast 1.42, darks 0.55, middles 0.72; the sea's gains 1.0, 1.0, 0.97), held to the owner's screenshot of 23
	// December: the sky's 0.57, 0.62, 0.71 comes out at 220, 222, 226, as it does there.
	double Curve(double C)
	{
		constexpr double Slope = 0.88, Toe = 0.55, Shoulder = 0.26, WhiteClip = 0.04;
		const double L = std::log10(std::max(C, 1e-9));
		constexpr double ToeScale = 1.0 - Toe, ShoulderScale = 1.0 + WhiteClip - Shoulder, Mid = 0.18;
		static const double Bt = Mid / ToeScale - 1.0;
		static const double ToeAt = std::log10(Mid) - 0.5 * std::log((1.0 + Bt) / (1.0 - Bt)) * (ToeScale / Slope);
		static const double StraightAt = (1.0 - Toe) / Slope - ToeAt, ShoulderAt = Shoulder / Slope - StraightAt;
		const double Straight = Slope * (L + StraightAt);
		const double T = L < ToeAt ? 2.0 * ToeScale / (1.0 + std::exp((-2.0 * Slope / ToeScale) * (L - ToeAt))) : Straight;
		const double S = L > ShoulderAt ? 1.0 + WhiteClip - 2.0 * ShoulderScale / (1.0 + std::exp((2.0 * Slope / ShoulderScale) * (L - ShoulderAt))) : Straight;
		double K = std::clamp((L - ToeAt) / (ShoulderAt - ToeAt), 0.0, 1.0);
		K = ShoulderAt < ToeAt ? 1.0 - K : K;
		K = (3.0 - 2.0 * K) * K * K;
		return T + (S - T) * K;
	}
	// (a film night's lens, "moon=": stops more open, and a softer contrast than the day's)
	double LensOpens = 1.0, LensHard = 1.42;
	void Film(const float3& Seen, uint8_t* Out)
	{
		const float3 Light = Seen * static_cast<float>(LensOpens);
		static const double To[3][3] = { { 0.6131324224, 0.3395380158, 0.0474166960 }, { 0.0701243808, 0.9163940113, 0.0134515240 }, { 0.0205876575, 0.1095745716, 0.8697854040 } };
		static const double Back[3][3] = { { 1.70505, -0.62179, -0.08326 }, { -0.13026, 1.14080, -0.01055 }, { -0.02400, -0.12897, 1.15297 } };
		static const double Luma[3] = { 0.2722287168, 0.6740817658, 0.0536895174 }, Gain[3] = { 1.0, 1.0, 0.97 };
		double C[3];
		for (int I = 0; I < 3; ++I)
		{
			C[I] = std::max(0.0, To[I][0] * Light.x + To[I][1] * Light.y + To[I][2] * Light.z);
		}
		const double Y = C[0] * Luma[0] + C[1] * Luma[1] + C[2] * Luma[2];
		auto Step = [](double A, double B, double X) { const double T = std::clamp((X - A) / (B - A), 0.0, 1.0); return T * T * (3.0 - 2.0 * T); };
		const double Darks = 1.0 - Step(0.0, 0.09, Y), Brights = Step(0.5, 1.0, Y), Middles = 1.0 - Darks - Brights;
		double G[3];
		for (int I = 0; I < 3; ++I)
		{
			auto Graded = [&](double Much) { return std::pow(std::max(Y + (C[I] - Y) * Much, 0.0) / 0.18, LensHard) * 0.18 * Gain[I]; };
			G[I] = Graded(0.55) * Darks + Graded(0.72) * Middles + Graded(1.0) * Brights;
		}
		double Y1 = G[0] * Luma[0] + G[1] * Luma[1] + G[2] * Luma[2];
		for (double& V : G)
		{
			V = Curve(Y1 + (V - Y1) * 0.96);
		}
		Y1 = G[0] * Luma[0] + G[1] * Luma[1] + G[2] * Luma[2];
		for (double& V : G)
		{
			V = Y1 + (V - Y1) * 0.93;
		}
		for (int I = 0; I < 3; ++I)
		{
			const double V = std::clamp(Back[I][0] * G[0] + Back[I][1] * G[1] + Back[I][2] * G[2], 0.0, 1.0);
			Out[I] = static_cast<uint8_t>(255.0 * (V <= 0.0031308 ? 12.92 * V : 1.055 * std::pow(V, 1.0 / 2.4) - 0.055) + 0.5);
		}
	}

	/** The film sky behind the ships (Battle/SeaFilmSky, Battle/LandDome): one of Tools/land_look's T_LandSky pictures, its
	 * dots as they stand in the file (sky=: "wide high" on one line, then four bytes a dot), drawn as M_LandFilmSky does. */
	struct FilmSky
	{
		int Wide = 0, High = 0;
		std::vector<uint8_t> Bytes;
		SeaFilmSky::Day Day;
		bool Read(const std::string& From)
		{
			std::ifstream In(From, std::ios::binary);
			std::string Line;
			if (!In || !std::getline(In, Line) || std::sscanf(Line.c_str(), "%d %d", &Wide, &High) != 2 || Wide < 2 || High < 2) { Wide = 0; return false; }
			Bytes.resize(static_cast<size_t>(Wide) * High * 4);
			In.read(reinterpret_cast<char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size()));
			if (!In) { Wide = 0; }
			return Wide > 0;
		}
		/** Its light and how much of it there is, Around the way round from the sun, clockwise from above (a share of a turn),
		 * Height in degrees, over the light behind it; Haze what the air between turns it to. */
		float3 Over(const float3& Behind, const float4& Haze, double Around, double Height) const
		{
			Around = Day.bTurned ? -Around : Around;
			const double X = (Around - std::floor(Around)) * Wide - 0.5, Y = std::clamp((1.0 - LandDome::UpAt(Height)) * High - 0.5, 0.0, High - 1.0);
			const int X0 = static_cast<int>(std::floor(X)), Y0 = static_cast<int>(Y), Y1 = std::min(High - 1, Y0 + 1);
			const double Rx = X - X0, Ry = Y - Y0;
			double Is[4];
			for (int K = 0; K < 4; ++K)
			{
				auto Dot = [&](int Dx, int Dy) { return Bytes[(static_cast<size_t>(Dy) * Wide + (Dx % Wide + Wide) % Wide) * 4 + K] / 255.0; };
				Is[K] = (Dot(X0, Y0) * (1.0 - Rx) + Dot(X0 + 1, Y0) * Rx) * (1.0 - Ry) + (Dot(X0, Y1) * (1.0 - Rx) + Dot(X0 + 1, Y1) * Rx) * Ry;
			}
			const double Lit = std::pow(4.0 * Is[0] * Is[0], Day.Depth), Shade = Is[1] * Is[1], Clear = std::pow(Is[2], Day.Haze), Melt = std::clamp((Height - 0.35) / 1.65, 0.0, 1.0);
			const double Seen = Is[3] * Melt * Melt * (3.0 - 2.0 * Melt);
			auto One = [&](double Back, double Air, int C) { const double Cloud = Lit * Day.Inks.Sun[C] + Shade * Day.Inks.Sky[C]; return static_cast<float>(Back + (Air + (Cloud - Air) * Clear - Back) * Seen); };
			return float3(One(Behind.x, Haze.x, 0), One(Behind.y, Haze.y, 1), One(Behind.z, Haze.z, 2));
		}
	};

	void Load(const std::vector<uint16_t>& Halves, Chip::Picture& Out)
	{
		if (Out.Side != FleetSwell::N)
		{
			Out.Shape(FleetSwell::N, FleetSwell::Levels, true);
		}
		for (size_t I = 0; I < Out.At.size(); ++I)
		{
			Out.At[I] = FleetSwell::Whole(Halves[I]);
		}
	}
	void LoadBytes(const std::vector<uint8_t>& Bytes, int Side, bool bRepeats, Chip::Picture& Out)
	{
		int Levels = 1;
		while ((Side >> Levels) > 0)
		{
			++Levels;
		}
		Out.Shape(Side, Levels, bRepeats);
		for (size_t I = 0; I < static_cast<size_t>(Side) * Side * 4; ++I)
		{
			Out.At[I] = static_cast<float>(Bytes[I]) / 255.0f;
		}
		Out.Shrink();
	}

	/** A wake window as the chip holds it. */
	void LoadWindow(const FleetWake::Window& From, Chip::Picture& Marks, Chip::Picture& Shapes)
	{
		Marks.Shape(From.Side(), From.Levels(), false);
		Shapes.Shape(From.Side(), From.Levels(), false);
		for (size_t I = 0; I < Marks.At.size(); ++I)
		{
			Marks.At[I] = static_cast<float>(From.Marks()[I]) / 255.0f;
			Shapes.At[I] = FleetSwell::Whole(From.Shapes()[I]);
		}
	}

	std::vector<uint8_t> Bytes(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::vector<uint8_t>((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}

	/** A ship's own model, painted: her points in the board's way about her middle (x ahead, y to starboard, z up). */
	struct Hull
	{
		struct Corner { float3 At, Facing, Paint; int Group = 0; float3 Rest, RestFacing; int Kind = 0; }; // (Rest: as she is built, before she is laid over)
		std::vector<Corner> Corners;
		/** Her turrets as her .json has them (ahead, starboard, up): group 1 + 2K of her mesh is one's house, 2 + 2K its guns. */
		struct Turret { double Rest = 0.0, Back = 0.0; std::array<double, 3> Pivot{}, GunPivot{}; std::vector<std::array<double, 3>> Muzzles; };
		std::vector<Turret> Turrets;
		std::vector<uint32_t> Index;
		float Long = 100.0f, Beam = 10.0f;
		double Rake = -1.0; // (how far behind the tip of her deck her stem meets the water: her socket "wake.bow")
		std::string Name; // (her model's)
		std::vector<ShipGunPlaces::Place> Light; // (her light guns' muzzles: "aa.1" and on)
		uint32_t Own = 0;                        // (the points of her own form: men laid on her come after them)
	};
	std::vector<std::string> Strings(const std::string& Json, const std::string& Name)
	{
		std::vector<std::string> Out;
		size_t At = Json.find("\"" + Name + "\":[");
		if (At == std::string::npos) { return Out; }
		At = Json.find('[', At) + 1;
		const size_t End = Json.find(']', At);
		while (At < End)
		{
			const size_t A = Json.find('"', At), B = Json.find('"', A + 1);
			if (A == std::string::npos || A > End) { break; }
			Out.push_back(Json.substr(A + 1, B - A - 1));
			At = B + 1;
		}
		return Out;
	}
	double Value(const std::string& Json, const std::string& Name, double Else)
	{
		const size_t At = Json.find("\"" + Name + "\":");
		return At == std::string::npos ? Else : std::atof(Json.c_str() + At + Name.size() + 3);
	}
	bool bEvenShade = false; // "evenshade=1": her corners' shade kept in the corners (ShipFineCore::EvenShade)
	bool ReadHull(const std::string& Stem, const std::string& Form, Hull& Out)
	{
		const std::vector<uint8_t> Packed = Bytes(Stem + "." + Form + ".shp"), Told = Bytes(Stem + ".json");
		uint32_t Whole = 0;
		const size_t Head = Packed.empty() ? 0 : ShipFineCore::PackedHead(Packed.data(), Packed.size(), Whole);
		if (Head == 0) { return false; }
		std::vector<uint8_t> Raw(Whole);
		uLongf Got = Whole;
		ShipFineCore::Mesh Mesh;
		if (uncompress(Raw.data(), &Got, Packed.data() + Head, Packed.size() - Head) != Z_OK || !ShipFineCore::Read(Raw.data(), Raw.size(), Mesh)) { return false; }
		if (bEvenShade) { ShipFineCore::EvenShade(Mesh); }
		const std::string Json(Told.begin(), Told.end());
		ShipFineCore::Paints Paints;
		for (const std::string& Hex : Strings(Json, "colours"))
		{
			const long V = std::strtol(Hex.c_str(), nullptr, 16);
			auto Lin = [](long C) { const double S = static_cast<double>(C) / 255.0; return static_cast<float>(S <= 0.04045 ? S / 12.92 : std::pow((S + 0.055) / 1.055, 2.4)); };
			ShipPaintCore::Linear L;
			L.R = Lin((V >> 16) & 255); L.G = Lin((V >> 8) & 255); L.B = Lin(V & 255);
			Paints.Colours.push_back(L);
		}
		Paints.Names(Strings(Json, "paint_names"));
		std::vector<ShipFineCore::Coat> Coats;
		ShipPaintCore::Options As;
		As.bShade = true; // (as FShipFineStore lays it: the file's own shade in her corners)
		ShipFineCore::PaintAll(Mesh, Paints, As, Coats);
		std::vector<int> Kinds;
		for (const std::string& Name : Strings(Json, "paint_names")) { Kinds.push_back(static_cast<int>(ShipGritCore::KindOf(Name))); }
		Out.Long = static_cast<float>(Value(Json, "length", 100.0));
		Out.Beam = static_cast<float>(Value(Json, "beam", 10.0));
		Out.Name = Stem.substr(Stem.find_last_of('/') + 1);
		if (const size_t Bow = Json.find("\"wake.bow\""); Bow != std::string::npos)
		{
			Out.Rake = 0.5 * Out.Long - std::atof(Json.c_str() + Json.find('[', Bow) + 1);
		}
		for (size_t At = Json.find("\"aa."); At != std::string::npos; At = Json.find("\"aa.", At + 1))
		{
			const size_t Opens = Json.find('[', At), Ends = Json.find('}', At), Ways = Json.find("\"facing\"", At), Way = Ways < Ends ? Json.find('[', Ways) : std::string::npos;
			ShipGunPlaces::Place P;
			P.N = std::atoi(Json.c_str() + At + 4);
			if (Opens == std::string::npos || std::sscanf(Json.c_str() + Opens, " [ %lf , %lf , %lf", &P.Fore, &P.Right, &P.Up) != 3) { continue; }
			if (Way != std::string::npos) { std::sscanf(Json.c_str() + Way, " [ %lf , %lf", &P.WayFore, &P.WayRight); }
			Out.Light.push_back(P);
		}
		for (uint32_t I = 0; I < Mesh.Points; ++I)
		{
			Hull::Corner C;
			C.At = float3(-Mesh.At[3 * I], -Mesh.At[3 * I + 1], Mesh.At[3 * I + 2]);
			C.Facing = float3(-static_cast<float>(Mesh.Facing[3 * I]) / 127.0f, -static_cast<float>(Mesh.Facing[3 * I + 1]) / 127.0f, static_cast<float>(Mesh.Facing[3 * I + 2]) / 127.0f);
			C.Paint = float3(Coats[I].Colour.R, Coats[I].Colour.G, Coats[I].Colour.B);
			C.Rest = C.At;
			C.RestFacing = C.Facing;
			C.Kind = Mesh.Paint[I] < Kinds.size() ? Kinds[Mesh.Paint[I]] : 0;
			Out.Corners.push_back(C);
		}
		for (size_t G = 1; G < Mesh.Groups.size(); ++G)
		{
			for (uint32_t I = 0; I < Mesh.Groups[G].Indices; ++I) { Out.Corners[Mesh.Index[Mesh.Groups[G].FirstIndex + I]].Group = static_cast<int>(G); }
		}
		LandJson::Json Whole2;
		std::string Error;
		if (LandJson::Parse(Json, Whole2, Error))
		{
			auto Three = [](const LandJson::Json& J) { return std::array<double, 3>{ J.At(0).Num(), J.At(1).Num(), J.At(2).Num() }; };
			for (const LandJson::Json& One : Whole2["turrets"].Items)
			{
				Hull::Turret T;
				T.Rest = One["rest"].Num();
				T.Pivot = Three(One["pivot"]);
				T.GunPivot = Three(One["guns"]["pivot"]);
				T.Back = One["guns"]["back"].Num();
				for (const LandJson::Json& M : One["muzzles"].Items) { T.Muzzles.push_back(Three(M)); }
				Out.Turrets.push_back(T);
			}
		}
		Out.Index = Mesh.Index;
		Out.Own = Mesh.Points;
		return true;
	}

	/** Men on her or about her (Tools/ship_crew/crew_moment.cpp writes them): "TCM1", how many points and corners, then nine
	 * floats a point (ahead, starboard, up; its facing; its paint, linear) and the corners, added to the hull's. */
	bool ReadMen(const std::string& Path, Hull& Into)
	{
		const std::vector<uint8_t> File = Bytes(Path);
		uint32_t Counts[2] = {};
		if (File.size() < 12 || std::memcmp(File.data(), "TCM1", 4) != 0) { return false; }
		std::memcpy(Counts, File.data() + 4, 8);
		const size_t Points = Counts[0], Corners = Counts[1], First = Into.Corners.size();
		if (File.size() != 12 + Points * 36 + Corners * 4) { return false; }
		for (size_t I = 0; I < Points; ++I)
		{
			float V[9];
			std::memcpy(V, File.data() + 12 + I * 36, 36);
			Hull::Corner C;
			C.At = float3(V[0], V[1], V[2]);
			C.Facing = float3(V[3], V[4], V[5]);
			C.Paint = float3(V[6], V[7], V[8]);
			Into.Corners.push_back(C);
		}
		for (size_t I = 0; I < Corners; ++I)
		{
			uint32_t V = 0;
			std::memcpy(&V, File.data() + 12 + Points * 36 + I * 4, 4);
			if (V >= Points) { return false; }
			Into.Index.push_back(static_cast<uint32_t>(First) + V);
		}
		return true;
	}

	/** A ship where she stands (the board's metres; Way the way her bow points, radians from east toward north). */
	/** Her light guns as the battle has them ("aa", so many mounts), played from "aafrom" to the moment drawn, a sixtieth of a
	 * second at a time: ShipGuns' two rows along her decks, or with "real" each at a gun of her own model (ShipGunPlaces), and
	 * with "turns" those that turn (her file in Ships/Mounts, ShipGunMounts) laid on the plane as AAirStage::PickLightGun lays them.
	 * They fire in bursts at a plane on the bearing "aim" off her bow, "foe" metres off and "rise" degrees up, that goes round
	 * her "swing" degrees a second; or with "fly" flies straight at so many metres a second, "flyto" degrees off her bow and
	 * "climb" down (below 0) or up a second, and is there at "flyat". With "laid=FILE" those that turn lie as it says (lines "N TURN
	 * RAISE"; Tools/ship_crew/crew_moment writes them beside the men) and none fires. And with "sides" the guns of her second battery
	 * (Battle/ShipSideGuns) fight an enemy ship there on the water, from "sidesfrom" on. Metres in her own frame: fore of her middle, right of her
	 * keel, up from the water. */
	struct LightFire
	{
		struct Spot { double Fore = 0.0, Right = 0.0, Up = 0.0; };
		struct Shot { int Key = 0; bool bFires = false, b40 = false; Spot Muzzle, Aim; };
		struct Frame { double Now = 0.0; std::vector<Shot> Shots; };
		std::vector<Frame> Frames;
		struct Side { double Now = 0.0, Mm = 0.0; Spot Muzzle, Way; };
		std::vector<Side> Sides; // (a round of her second battery each)
		ShipGunMounts::File File;
		std::vector<ShipGunMounts::Lay> Lays; // (at the moment drawn)

		static Spot FoeAt(const Asked& Ask, double Now)
		{
			const double Fly = Ask.Of("fly", 0.0), Off = Ask.Of("foe", 900.0), Rise = Ask.Of("rise", 14.0) * Deg, Bears = (Ask.Of("aim", 90.0) + (Fly > 0.0 ? 0.0 : Ask.Of("swing", 0.0) * Now)) * Deg;
			Spot At{ std::cos(Bears) * Off * std::cos(Rise), std::sin(Bears) * Off * std::cos(Rise), 10.0 + Off * std::sin(Rise) };
			if (Fly > 0.0)
			{
				const double To = Ask.Of("flyto", 180.0) * Deg, Since = Now - Ask.Of("flyat", 0.0);
				At.Fore += Fly * Since * std::cos(To);
				At.Right += Fly * Since * std::sin(To);
				At.Up += Ask.Of("climb", 0.0) * Since;
			}
			return At;
		}

		void Play(const Asked& Ask, const Hull& Her, double Ends)
		{
			const int Mounts = static_cast<int>(std::clamp(Ask.Of("aa", 0.0), 0.0, 40.0));
			ShipGunPlaces::Ship Guns(Her.Light);
			const bool bReal = Ask.Of("real", 0.0) > 0.0;
			std::vector<int> MountOf(Her.Light.size(), -1);
			if (bReal && Ask.Of("turns", 0.0) > 0.0)
			{
				const std::vector<uint8_t> Told = Bytes(Ask.Ship.substr(0, Ask.Ship.find_last_of('/') + 1) + "../Mounts/" + Ask.Ship.substr(Ask.Ship.find_last_of('/') + 1) + ".json");
				if (!ShipGunMounts::Read(std::string(Told.begin(), Told.end()), File) || File.Near != Her.Own)
				{
					std::printf("no guns of hers were measured on this form: they stand as built\n");
					File = ShipGunMounts::File();
				}
				Lays.resize(File.Many());
				for (size_t G = 0; G < Her.Light.size(); ++G)
				{
					for (size_t K = 0; K < File.Mounts.size(); ++K)
					{
						if (File.Mounts[K].N == Her.Light[G].N)
						{
							MountOf[G] = static_cast<int>(K);
							Guns.SetTurns(G, &File.Mounts[K]);
						}
					}
				}
			}
			if (!Ask.Laid.empty())
			{
				std::ifstream Told(Ask.Laid);
				double Turn = 0.0, Raise = 0.0;
				for (int N = 0; Told >> N >> Turn >> Raise;)
				{
					for (size_t K = 0; K < File.Mounts.size(); ++K)
					{
						if (File.Mounts[K].N != N) { continue; }
						Lays[K].Turn = Turn;
						Lays[K].Raise = Raise;
					}
				}
				return;
			}
			const double Long = Her.Long, Beam = Her.Beam, Deck = Ask.Of("aadeck", Long > 200.0 ? 12.0 : Long > 150.0 ? 9.0 : 6.0) + 1.5;
			const double From = Ask.Of("aafrom", std::floor((Ends - Ask.Of("aafor", 6.0)) * 60.0) / 60.0); // (a film gives all its pictures one "aafrom")
			for (double Now = From; Mounts > 0 && Now < Ends - 1.0e-9;)
			{
				const double Before = Now;
				Now = std::min(Ends, Now + 1.0 / 60.0);
				Frame& One = Frames.emplace_back();
				One.Now = Now;
				const Spot Foe = FoeAt(Ask, Now);
				const double Level = std::max(1.0e-6, std::hypot(Foe.Fore, Foe.Right)), Ahead = Foe.Fore / Level, Star = Foe.Right / Level;
				for (int Mo = 0; Mo < Mounts; ++Mo)
				{
					// (ShipGuns::Gunnery::Fire: along her length, port and starboard by turns)
					Spot At{ Long * (-0.42 + 0.84 * (Mo + 0.5) / Mounts), (Mo % 2 == 0 ? 0.42 : -0.42) * Beam, Deck };
					const double Sends = (Mo * 0.61803 - std::floor(Mo * 0.61803)) * 4.0, Beat = std::fmod(Now + Sends + 40.0, 4.0);
					const bool bBears = Star * (Mo % 2 == 0 ? 1.0 : -1.0) > -0.3, bFires = bBears && Beat <= 2.9, b40 = Mo % 3 == 0;
					const int Gun = bReal && bBears && (bFires || !Lays.empty()) ? Guns.Of(Mo, At.Fore, At.Right, Ahead, Star, Now, (Foe.Up - At.Up) / Level, bFires) : -1;
					const int Laid = Gun < 0 ? -1 : MountOf[static_cast<size_t>(Gun)];
					bool bHolds = !bFires || (bReal && Gun < 0);
					if (Gun >= 0) { At = { Her.Light[static_cast<size_t>(Gun)].Fore, Her.Light[static_cast<size_t>(Gun)].Right, Her.Light[static_cast<size_t>(Gun)].Up }; }
					if (Laid >= 0)
					{
						const ShipGunMounts::Mount& Of = File.Mounts[static_cast<size_t>(Laid)];
						ShipGunMounts::Lay& Lay = Lays[static_cast<size_t>(Laid)];
						const bool bOwn = ShipGunMounts::Claims(Lay, Mo, bFires, Now);
						if (bOwn) { ShipGunMounts::Follow(Lay, Of, Foe.Fore - Of.Fore, Foe.Right - Of.Right, Foe.Up - Of.Up, Now); }
						bHolds = !bOwn || !ShipGunMounts::Fires(Lay, Of) || bHolds;
					}
					for (int K = 0; K < (b40 ? 2 : 1); ++K)
					{
						Shot& Each = One.Shots.emplace_back();
						Each.Key = 400 + 2 * Mo + K;
						Each.b40 = b40;
						Each.bFires = !bHolds;
						Each.Muzzle = { At.Fore + (b40 ? (K - 0.5) * 0.6 : 0.0), At.Right, At.Up };
						Each.Aim = Foe;
						if (Laid >= 0 && Each.bFires)
						{
							const ShipGunMounts::Mount& Of = File.Mounts[static_cast<size_t>(Laid)];
							const ShipGunMounts::Lay& Lay = Lays[static_cast<size_t>(Laid)];
							ShipGunMounts::Muzzle(Lay, Of, K * 0.3, Each.Muzzle.Fore, Each.Muzzle.Right, Each.Muzzle.Up);
							Spot To{ Foe.Fore - Each.Muzzle.Fore, Foe.Right - Each.Muzzle.Right, Foe.Up - Each.Muzzle.Up };
							ShipGunMounts::Goes(Lay, Of, To.Fore, To.Right, To.Up);
							Each.Aim = { Each.Muzzle.Fore + To.Fore, Each.Muzzle.Right + To.Right, Each.Muzzle.Up + To.Up };
						}
					}
				}
				for (size_t K = 0; K < Lays.size(); ++K) { ShipGunMounts::Move(Lays[K], File.At(K), Now - Before, Now); }
			}
			std::vector<ShipSideGuns::Gun> Crewed(Lays.empty() ? 0 : File.Second.size());
			uint32_t Mix = 2463534242u;
			for (double Now = Ask.Of("sidesfrom", Ends - 20.0); Ask.Of("sides", 0.0) > 0.0 && !Crewed.empty() && Now < Ends - 1.0e-9;)
			{
				const double Before = Now;
				Now = std::min(Ends, Now + 1.0 / 60.0);
				const Spot Foe = FoeAt(Ask, Now);
				const std::vector<ShipSideGuns::Seen> About = { { 1, Foe.Fore, Foe.Right, false } };
				for (size_t K = 0; K < Crewed.size(); ++K)
				{
					Mix ^= Mix << 13; Mix ^= Mix >> 17; Mix ^= Mix << 5;
					const ShipGunMounts::Mount& Of = File.Second[K];
					ShipGunMounts::Lay& Lay = Lays[File.Mounts.size() + K];
					if (ShipSideGuns::Step(Of, Lay, Crewed[K], About, Now, (Mix % 1000u) / 1000.0))
					{
						Side& One = Sides.emplace_back();
						One.Now = Now;
						One.Mm = Of.Mm;
						ShipGunMounts::Muzzle(Lay, Of, 0.0, One.Muzzle.Fore, One.Muzzle.Right, One.Muzzle.Up);
						ShipGunMounts::Way(Lay, Of, One.Way.Fore, One.Way.Right, One.Way.Up);
					}
					ShipGunMounts::Move(Lay, Of, Now - Before, Now);
				}
			}
		}

		/** Her points as her guns lie now. */
		void Lay(Hull& Her) const
		{
			for (size_t K = 0; K < Lays.size(); ++K)
			{
				for (const bool bGuns : { false, true })
				{
					const ShipGunMounts::Stance By = ShipGunMounts::Stands(Lays[K], File.At(K), bGuns);
					// (the mesh's frame has x aft and y to port, this one x ahead and y to starboard)
					auto Turned = [&By](const float3& V)
					{
						const double X = -V.x, Y = -V.y, Z = V.z;
						const double Tx = 2.0 * (By.QY * Z - By.QZ * Y), Ty = 2.0 * (By.QZ * X - By.QX * Z), Tz = 2.0 * (By.QX * Y - By.QY * X);
						return std::array<double, 3>{ X + By.QW * Tx + By.QY * Tz - By.QZ * Ty, Y + By.QW * Ty + By.QZ * Tx - By.QX * Tz, Z + By.QW * Tz + By.QX * Ty - By.QY * Tx };
					};
					for (const std::pair<uint32_t, uint32_t>& Run : bGuns ? File.At(K).Lifts : File.At(K).Turns)
					{
						for (uint32_t I = Run.first; I < Run.first + Run.second; ++I)
						{
							Hull::Corner& C2 = Her.Corners[I];
							const std::array<double, 3> At = Turned(C2.At), To = Turned(C2.Facing);
							C2.At = float3(static_cast<float>(-At[0] - By.X), static_cast<float>(-At[1] - By.Y), static_cast<float>(At[2] + By.Z));
							C2.Facing = float3(static_cast<float>(-To[0]), static_cast<float>(-To[1]), static_cast<float>(To[2]));
						}
					}
				}
			}
		}
	};

	struct Stood
	{
		const Hull* Of = nullptr;
		double X = 0.0, Y = 0.0, Z = 0.0, Way = 0.0;
		const std::vector<ShipScarCore::Four>* Scars = nullptr; // (the holes and the soot on her hull, in the ink's frame)
	};
	/** A moment of a battle, as scene_test.cpp writes it from the game's own code. */
	struct Moment
	{
		FleetWake::Scene Marks;
		std::vector<FleetSea::Fire> Fires;
		double Wind = 9.0, Toward = 0.0, X = 0.0, Y = 0.0, Up = 20.0, Facing = 0.0, Pitch = 0.0, Lens = 40.0, Subject = 0.0;
		struct Ship { std::string Class, Nation; double X, Y, Z, Way, Long; };
		std::vector<Ship> Ships;
	};
	bool ReadMoment(const std::string& Path, Moment& Out)
	{
		std::ifstream In(Path);
		std::string Line;
		while (std::getline(In, Line))
		{
			std::istringstream At(Line);
			std::string Kind;
			At >> Kind;
			if (Kind == "now") { At >> Out.Marks.Now; }
			else if (Kind == "wind") { At >> Out.Wind >> Out.Toward; }
			else if (Kind == "eye") { At >> Out.X >> Out.Y >> Out.Up >> Out.Facing >> Out.Pitch >> Out.Lens >> Out.Subject; }
			else if (Kind == "ship")
			{
				FleetWake::Ship One;
				size_t Count = 0;
				At >> One.Key >> One.X >> One.Y >> One.AheadX >> One.AheadY >> One.Long >> One.Beam >> One.Speed >> One.Made >> One.bUnderWay >> Count;
				One.Path.resize(Count);
				for (FleetWake::Step& P : One.Path) { At >> P.X >> P.Y >> P.T >> P.Along >> P.Made >> P.Speed; }
				Out.Marks.Ships.push_back(One);
			}
			else if (Kind == "track")
			{
				FleetWake::Track T;
				At >> T.HeadX >> T.HeadY >> T.WayX >> T.WayY >> T.Run >> T.Strong >> T.Along;
				Out.Marks.Tracks.push_back(T);
			}
			else if (Kind == "patch")
			{
				FleetWake::Patch P;
				At >> P.X >> P.Y >> P.WayX >> P.WayY >> P.A >> P.B >> P.Fresh >> P.Old >> P.Smooth >> P.Oil >> P.Up >> P.Hollow >> P.Ragged >> P.Seed;
				Out.Marks.Patches.push_back(P);
			}
			else if (Kind == "scar")
			{
				FleetWake::Scar& P = Out.Marks.Scars.emplace_back();
				At >> P.X >> P.Y >> P.T >> P.Reach >> P.Down >> P.Lasts >> P.bBoil >> P.Seed;
			}
			else if (Kind == "oilat")
			{
				FleetWake::OilPoint& P = Out.Marks.Oil.Points.emplace_back();
				At >> P.X >> P.Y >> P.Thick >> P.Thin >> P.Old;
			}
			else if (Kind == "oilof")
			{
				int32_t A = 0, B = 0, C = 0;
				At >> A >> B >> C;
				for (const int32_t K : { A, B, C }) { Out.Marks.Oil.Index.push_back(K); }
			}
			else if (Kind == "fire")
			{
				FleetSea::Fire F;
				At >> F.X >> F.Y >> F.High >> F.Ax >> F.Ay >> F.Bx >> F.By >> F.Bright;
				Out.Fires.push_back(F);
			}
			else if (Kind == "hull")
			{
				Moment::Ship H;
				double North = 0.0, Heel = 0.0, Pitch = 0.0;
				At >> H.X >> H.Y >> H.Z >> North >> Heel >> Pitch >> H.Long >> H.Class >> H.Nation;
				H.Way = (90.0 - North) * FleetSwell::Pi / 180.0;
				Out.Ships.push_back(H);
			}
		}
		return Out.Lens > 0.0 && Out.Marks.Now != 0.0;
	}

	struct Point
	{
		float X = 0, Y = 0, W = 0;     // the picture's place and the distance ahead
		float3 At;                     // its place from the eye's foot
		float2 Rest;                   // on the still sea
		float3 Facing, Paint;          // a ship's
	};

	struct Canvas
	{
		int Wide = 0, High = 0;
		std::vector<float> Deep;       // 1 / the distance ahead
		std::vector<float3> Light;
	};
}

namespace
{
	/** The sea drawn, for her to ride (Battle/HullSea). */
	struct RealWater final : HullSea::Water
	{
		const FleetSwell::Field& Sea;
		FleetSwell::Sheet Frames[4];
		explicit RealWater(const FleetSwell::Field& In) : Sea(In) {}
		void SetTime(double T)
		{
			for (int B = 0; B < 4; ++B) { if (Sea.Longest(B) > 7.0) { Sea.Make(B, T, nullptr, Frames[B]); } }
		}
		double At(double X, double Y) const override
		{
			const FleetSwell::Sheet* All[4] = { &Frames[0], &Frames[1], &Frames[2], &Frames[3] };
			return Sea.HeightAt(All, X, Y, 7.0, 2);
		}
	};
	/** False when there is nothing to draw: a film's rides were written. */
	bool SeaRide(const Asked& Ask, const FleetSwell::Field& Sea, const FleetSwell::Weather& Told, const Hull& Her, double ShipX, double ShipY, double Head, double Speed, double T, HullSea::Ship& Out)
	{
		const double Until = Ask.Of("until", 0.0);
		if (!Ask.Rides.empty() && Until <= 0.0)
		{
			std::ifstream In(Ask.Rides, std::ios::binary);
			In.seekg(static_cast<std::streamoff>(Ask.Of("frame", 0.0)) * static_cast<std::streamoff>(sizeof(Out)));
			return static_cast<bool>(In.read(reinterpret_cast<char*>(&Out), sizeof(Out)));
		}
		const bool bStage = Ask.Of("stage", 0.0) > 0.0;
		RealWater Real(Sea);
		HullSea::Swells Level;
		Level.Begin(Told.Wind, Told.Toward, Told.Seed);
		HullSea::Fleet Fleet;
		Fleet.Begin(bStage ? static_cast<const HullSea::Water*>(&Level) : &Real, Told.Toward);
		HullSea::Ask By;
		By.Key = 3;
		By.Heading = 0.5 * FleetSwell::Pi - Head;
		By.Speed = Speed;
		By.Long = Her.Long;
		By.Beam = Her.Beam;
		By.Rake = Ask.Of("rake", Her.Rake);
		HullSea::Usual(By, bStage ? Level.Significant() : Sea.Significant());
		std::ofstream File;
		if (Until > 0.0) { File.open(Ask.Rides, std::ios::binary); }
		const double Fps = Ask.Of("fps", 30.0), Step = 1.0 / Fps, From = T - 30.0, Ends = Until > 0.0 ? Until : T;
		const int Steps = static_cast<int>(std::lround((Ends - From) * Fps)), Begin = static_cast<int>(std::lround(30.0 * Fps));
		std::vector<HullSea::Hit> Hits, New;
		double Took = 0.0;
		for (int K = 0; K <= Steps; ++K)
		{
			const double Now = From + K * Step;
			if (bStage) { Level.SetTime(Now); } else { Real.SetTime(Now); }
			By.X = ShipX + Speed * (Now - T) * std::cos(Head);
			By.Y = ShipY + Speed * (Now - T) * std::sin(Head);
			const auto Began = std::chrono::steady_clock::now();
			Fleet.Look(!bStage, By.X, By.Y, By.Key);
			Fleet.Move(Now, By);
			Took += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
			Fleet.TakeHits(New);
			Hits.insert(Hits.end(), New.begin(), New.end());
			Out = *Fleet.Of(By.Key);
			if (Until > 0.0 && K >= Begin) { File.write(reinterpret_cast<const char*>(&Out), sizeof(Out)); }
		}
		std::printf("rides: heel %.2f, pitch %.2f, up %.2f m; %zu hits in %.0f s; %.4f ms a step\n", Out.Lies.Heel, Out.Lies.Pitch, Out.Lies.Heave, Hits.size(), Ends - From, Took / (Steps + 1));
		return Until <= 0.0;
	}
}

int main(int Argc, char** Argv)
{
	Asked Ask;
	for (int I = 1; I < Argc; ++I)
	{
		const std::string Word = Argv[I];
		const size_t Eq = Word.find('=');
		if (Eq == std::string::npos)
		{
			std::printf("look out=PIC.ppm [ship=MODEL] [scene=FILE (scene_test's) models=FOLDER] wide= high= up= pitch= facing= lens= wind= toward= t= seed= sunfrom= sunup= moon=0..1 (a night battle, the moon where the sun would stand) super= kept=\n");
			return 2;
		}
		const std::string Name = Word.substr(0, Eq), Value = Word.substr(Eq + 1);
		if (Name == "out") { Ask.Out = Value; }
		else if (Name == "ship") { Ask.Ship = Value; }
		else if (Name == "scene") { Ask.Scene = Value; }
		else if (Name == "film") { Ask.Film = Value; }
		else if (Name == "kind") { Ask.Kind = Value; }
		else if (Name == "guns") { Ask.Guns = Value; }
		else if (Name == "over") { Ask.Over = Value; }
		else if (Name == "shells") { Ask.Shells = Value; }
		else if (Name == "flak") { Ask.Flak = Value; }
		else if (Name == "water") { Ask.Water = Value; }
		else if (Name == "debris") { Ask.Debris = Value; }
		else if (Name == "hits") { Ask.Hits = Value; }
		else if (Name == "oil") { Ask.Oil = Value; }
		else if (Name == "slick") { Ask.Slick = Value; }
		else if (Name == "marks") { Ask.Marks = Value; }
		else if (Name == "sky") { Ask.Sky = Value; }
		else if (Name == "skyis") { Ask.SkyIs = Value; }
		else if (Name == "men") { Ask.Men = Value; }
		else if (Name == "swimmers") { Ask.Swimmers = Value; }
		else if (Name == "flyer") { Ask.Flyer = Value; }
		else if (Name == "without") { Ask.Without = Value; }
		else if (Name == "laid") { Ask.Laid = Value; }
		else if (Name == "rides") { Ask.Rides = Value; }
		else if (Name == "ends") { Ask.Ends = Value; }
		else { Ask.Numbers[Name] = std::atof(Value.c_str()); }
	}
	const int Super = static_cast<int>(Ask.Of("super", 2)), Wide = static_cast<int>(Ask.Of("wide", 1280)) * Super, High = static_cast<int>(Ask.Of("high", 720)) * Super;
	Moment Told0;
	const bool bMoment = !Ask.Scene.empty();
	if (bMoment && !ReadMoment(Ask.Scene, Told0))
	{
		std::printf("cannot read %s\n", Ask.Scene.c_str());
		return 1;
	}
	const double EyeUp = Ask.Of("up", bMoment ? Told0.Up : 20.0), Pitch = Ask.Of("pitch", bMoment ? Told0.Pitch / Deg : -1.0) * Deg, Facing = Ask.Of("facing", bMoment ? Told0.Facing / Deg : 90.0) * Deg;
	const double HalfWide = 0.5 * Ask.Of("lens", bMoment ? Told0.Lens : 20.0) * Deg, HalfHigh = std::atan(std::tan(HalfWide) * High / Wide);
	const double T = Ask.Of("t", 60.0);
	// (a film: the ship and the eye stand where they are asked for at "begins" and go on from there, she at her speed on her course,
	// the eye with her by the share "track")
	const double Head = Ask.Of("heading", 0.0) * Deg, Speed = Ask.Of("speed", 15.0), Went = Speed * (T - Ask.Of("begins", T)), Track = Ask.Of("track", 1.0);
	const double EyeX0 = Ask.Of("x", bMoment ? Told0.X : 3000.0), EyeY0 = Ask.Of("y", bMoment ? Told0.Y : 3000.0), EyeX = EyeX0 + Track * Went * std::cos(Head), EyeY = EyeY0 + Track * Went * std::sin(Head);
	// (the row "hullsea": the ship carried by the sea, and that against her side)
	const bool bRides = Ask.Of("hullsea", 0.0) > 0.0;

	FleetSwell::Weather Told;
	Told.Wind = Ask.Of("wind", bMoment ? std::max(Told0.Wind, 0.5) : 9.0);
	Told.Toward = Ask.Of("toward", bMoment ? Told0.Toward / Deg : 200.0) * Deg;
	Told.Seed = static_cast<uint64_t>(Ask.Of("seed", 5));
	Told.Choppy = Ask.Of("choppy", Told.Choppy);
	Told.Foam = Ask.Of("foam", Told.Foam);
	Told.Swell = Ask.Of("swell", bRides ? HullSea::LeastSwell : 0.0);
	Told.SwellLong = Ask.Of("swelllong", bRides ? HullSea::SwellLong : 0.0);
	FleetSwell::Field Sea;
	Sea.Begin(Told);
	std::vector<Chip::Picture> Place(4), Lean(4);
	FleetSwell::Sheet Frames[4];
	Every(4, [&](int B)
	{
		FleetSwell::Sheet Before;
		// (the old foam gathers for some fifteen seconds; the last two in steps like the game's)
		for (int K = 90; K >= 0; --K)
		{
			Sea.Make(B, T - (K < 60 ? K / 30.0 : 2.0 + 0.5 * (K - 60)), &Before, Frames[B]);
			if (K > 0) { std::swap(Before, Frames[B]); }
		}
		Load(Frames[B].Place, Place[static_cast<size_t>(B)]);
		Load(Frames[B].Lean, Lean[static_cast<size_t>(B)]);
	});
	std::vector<uint8_t> LaceBytes;
	constexpr int LaceSide = 512;
	FleetSwell::MakeLace(LaceSide, LaceBytes);
	Chip::Picture Lace, Mark0, Mark1, Shape0, Shape1;
	LoadBytes(LaceBytes, LaceSide, true, Lace);
	const int Rows = static_cast<int>(Ask.Of("rows", 560)), Columns = static_cast<int>(Ask.Of("columns", 144));
	FleetSea::Light By;
	By.SunFrom = Ask.Of("sunfrom", 250.0) * Deg;
	By.SunUp = Ask.Of("sunup", 32.0) * Deg;
	// (the film sky, and the light that is left under it: a clear day's whole without one)
	FilmSky Clouds;
	if (!Ask.Sky.empty())
	{
		if (!Clouds.Read(Ask.Sky)) { std::fprintf(stderr, "no sky in %s\n", Ask.Sky.c_str()); return 1; }
		for (const LandDome::Kind K : { LandDome::Kind::Fair, LandDome::Kind::Towers, LandDome::Kind::Low, LandDome::Kind::Deck })
		{
			if (Ask.SkyIs == LandDome::NameOf(K)) { Clouds.Day = SeaFilmSky::Under(K, Ask.Of("turned", 0.0) > 0.5, By.SunUp / Deg); }
		}
		for (int C = 0; C < 3; ++C)
		{
			By.SkyLow[C] *= Clouds.Day.Horizon;
			By.SkyHigh[C] = Clouds.Day.Over[C];
		}
		By.SkyFalls = Clouds.Day.Falls;
		By.SunShare = Clouds.Day.Sun;
	}
	// "moon=": a night battle's light (the row "seanights"; SeaDay::FilmNight), so much of a full moon standing where the sun does;
	// 0: a night without one. The moon lights as the day's sun does, so her blue is in the lamps here.
	const bool bNight = Ask.Of("moon", -1.0) >= 0.0;
	SeaDay::NightFilm Night;
	SeaDay::Look NightIs;
	if (bNight)
	{
		SeaDay::Field Dark;
		Dark.bLight = true;
		Dark.SunUp = -30.0;
		Dark.MoonUp = By.SunUp / Deg;
		Dark.MoonLit = Ask.Of("moon", 1.0);
		Night = SeaDay::FilmNightOf(Dark);
		SeaDay::CloudsLeave Left;
		Left.Key = Clouds.Day.Sun;
		Left.Above = Clouds.Day.Above;
		Left.Horizon = Clouds.Day.Horizon;
		NightIs = SeaDay::FilmNight(SeaDay::LookOf(Dark, SeaDay::StageSun(), SeaDay::Asked(), SeaDay::BuiltInScene(100.0)), Night, SeaDay::BuiltInScene(100.0), Left, 100.0);
		const double Edge[3] = { Night.KeyTint.R, Night.KeyTint.G, Night.KeyTint.B }, Body[3] = { Night.SkyTint.R, Night.SkyTint.G, Night.SkyTint.B };
		for (int C = 0; C < 3; ++C)
		{
			Clouds.Day.Inks.Sun[C] *= Night.Key * Night.CloudEdge * Edge[C];
			Clouds.Day.Inks.Sky[C] *= Night.Sky * Body[C];
			By.SkyLow[C] *= Body[C] * Night.Sky * 0.5 * (1.0 + Clouds.Day.Horizon) / Clouds.Day.Horizon;
		}
		By.SunShare = NightIs.KeyShare; // (as ASeaBattle::OpenRealSea has it)
		LensOpens = std::exp2(Night.Stops);
		LensHard = Night.Contrast;
	}
	// (the light on the unlit inks, and the white of the foam in it)
	const double Unlit = bNight ? NightIs.UnlitShare : Clouds.Day.Unlit;
	const SeaDay::Rgb FoamIs = NightIs.FoamTint;
	const float3 FoamWhite(static_cast<float>(0.60 * FoamIs.R), static_cast<float>(0.66 * FoamIs.G), static_cast<float>(0.68 * FoamIs.B));
	FleetSea::Numbers Nums;
	FleetSea::NumbersOf(Sea, By, Rows, Columns, Nums);
	const FleetSwell::Fan Laid = FleetSwell::FanFor(EyeUp, Facing, Pitch, HalfWide, HalfHigh, 1.2 * Sea.Significant()); // (as Battle/FleetSea.cpp)
	// The ship: Away metres off along the line of sight (or the middle of the picture), her heading, her speed; she has
	// come a long way, turning a little where "turn" says.
	const double Away = Ask.Of("away", 600.0), Aside = Ask.Of("aside", 0.0);
	const double Turn = Ask.Of("turn", 0.0) * Deg;
	Hull Her;
	bEvenShade = Ask.Of("evenshade", Ask.Of("sealight", 0.0)) > 0.0; // (with the sea's light, as the game has it)
	const bool bShip = !Ask.Ship.empty() && ReadHull(Ask.Ship, Ask.Of("mid", Away < 900.0 ? 0.0 : 1.0) > 0.5 ? "mid" : "near", Her);
	// Her crew: "without=FILE" leaves out of her near form the points the file names (a first and a count a line: the still
	// figures her modeller stood on her); "men=FILE" stands others on her, who go with her as she rocks and breaks; and
	// "swimmers=FILE" puts men about her on the sea.
	if (bShip && !Ask.Without.empty())
	{
		std::vector<bool> Out(Her.Corners.size(), false);
		std::ifstream In(Ask.Without);
		for (size_t First = 0, Many = 0; In >> First >> Many;) { for (size_t I = First; I < First + Many && I < Out.size(); ++I) { Out[I] = true; } }
		std::vector<uint32_t> Left;
		for (size_t K = 0; K + 2 < Her.Index.size(); K += 3)
		{
			if (!Out[Her.Index[K]]) { Left.insert(Left.end(), Her.Index.begin() + static_cast<std::ptrdiff_t>(K), Her.Index.begin() + static_cast<std::ptrdiff_t>(K) + 3); }
		}
		Her.Index = std::move(Left);
	}
	Hull Afloat;
	if ((!Ask.Men.empty() && !ReadMen(Ask.Men, Her)) || (!Ask.Swimmers.empty() && !ReadMen(Ask.Swimmers, Afloat)))
	{
		std::printf("the men cannot be read\n");
		return 1;
	}
	const double ShipX = EyeX0 + Went * std::cos(Head) + std::cos(Facing) * Away + std::sin(Facing) * Aside, ShipY = EyeY0 + Went * std::sin(Head) + std::sin(Facing) * Away - std::cos(Facing) * Aside;
	LightFire Crews; // (her light guns; "flyer=FILE", a model as "men" are, is the plane they fire at)
	Hull Plane;
	if (bShip)
	{
		Crews.Play(Ask, Her, Ask.Of("burnt", 60.0));
		Crews.Lay(Her);
		if (!Ask.Flyer.empty() && !ReadMen(Ask.Flyer, Plane))
		{
			std::printf("the plane cannot be read\n");
			return 1;
		}
	}
	// She rides the sea that is drawn ("hullsea=1"): run in from half a minute before, in steps like the game's. "rides=FILE" with
	// "until=": every frame of a film from now to then ("fps") is written there and nothing drawn; with "frame=": that one is read.
	HullSea::Ship Rides;
	HullWash::Shape Sided;
	if (bShip && bRides && !SeaRide(Ask, Sea, Told, Her, ShipX, ShipY, Head, Speed, T, Rides))
	{
		return Ask.Of("until", 0.0) > 0.0 ? 0 : 1;
	}
	if (bShip && bRides)
	{
		std::vector<float> At;
		At.reserve(3 * Her.Corners.size());
		for (const Hull::Corner& C2 : Her.Corners) { At.insert(At.end(), { -C2.At.x, -C2.At.y, C2.At.z }); }
		const ShipDecks::Grid Decks = ShipDecks::Of(At.data(), Her.Corners.size(), Her.Index.data(), Her.Index.size());
		HullWash::Take(Decks, Rides.Stem, Rides.Waterline, Sided);
	}
	{
		// (the men in the water ride the waves that are drawn)
		const FleetSwell::Sheet* All[4] = { &Frames[0], &Frames[1], &Frames[2], &Frames[3] };
		for (Hull::Corner& C2 : Afloat.Corners)
		{
			C2.At.z += static_cast<float>(Sea.HeightAt(All, ShipX + C2.At.x * std::cos(Head) + C2.At.y * std::sin(Head), ShipY + C2.At.x * std::sin(Head) - C2.At.y * std::cos(Head), 3.0));
		}
	}
	FleetWake::Scene Marks = Told0.Marks;
	std::map<std::string, Hull> Models;
	std::vector<Stood> Standing;
	if (bShip)
	{
		Standing.push_back({ &Her, ShipX, ShipY, 0.0, Head });
		if (!Afloat.Index.empty()) { Standing.push_back({ &Afloat, ShipX, ShipY, 0.0, Head }); }
		if (!Plane.Index.empty())
		{
			const LightFire::Spot At = LightFire::FoeAt(Ask, Ask.Of("burnt", 60.0));
			Standing.push_back({ &Plane, ShipX + At.Fore * std::cos(Head) + At.Right * std::sin(Head), ShipY + At.Fore * std::sin(Head) - At.Right * std::cos(Head), At.Up, Head - Ask.Of("flyto", 180.0) * Deg });
		}
	}
	// Her big guns fired ("guns=ROW", a row of the recipe's muzzle table; "over=FILE,...", recipes laid over it): her turrets
	// trained "aim" degrees off her bow and lifted "lift", one after another "ripple" seconds apart, "since" seconds before
	// this picture, by the way she has made since; run back "back" of their stroke, and she leans "lean" (her starboard side
	// down). The flash's light on her and on the water is not drawn here: the game's lamps are the engine's. "every=S": and the
	// same salvoes before that one, S seconds apart, as far back as "sidesfrom"; "swing": the enemy, and every gun after it, goes on
	// round her at so many degrees a second. "lost=K": her K-th turret from the bow was hit
	// "lostfor" seconds ago, stands "lostturn" degrees off the others with its guns down, and is silent since.
	const bool bSides = bShip && Ask.Of("sides", 0.0) > 0.0;
	const int Lost = static_cast<int>(Ask.Of("lost", 0.0)) - 1;
	const double LostFor = Ask.Of("lostfor", 1.0e6), LostTurn = Lost >= 0 ? Ask.Of("lostturn", 24.0) * std::clamp(LostFor / 0.7, 0.0, 1.0) * Deg : 0.0;
	const double Aim = (Ask.Of("aim", 90.0) + (bSides ? Ask.Of("swing", 0.0) * Ask.Of("burnt", 60.0) : 0.0)) * Deg, Lift = Ask.Of("lift", 12.0) * Deg, Since = Ask.Of("since", 0.05), Lean2 = Ask.Of("lean", 0.0) * Deg;
	const bool bGuns = bShip && !Ask.Guns.empty() && !Her.Turrets.empty();
	if (bGuns)
	{
		for (Hull::Corner& C2 : Her.Corners)
		{
			auto Turn = [](double& A, double& B, double By) { const double A0 = A; A = A0 * std::cos(By) - B * std::sin(By); B = A0 * std::sin(By) + B * std::cos(By); };
			double At[3] = { C2.At.x, C2.At.y, C2.At.z }, To[3] = { C2.Facing.x, C2.Facing.y, C2.Facing.z };
			if (C2.Group > 0 && static_cast<size_t>(C2.Group - 1) / 2 < Her.Turrets.size())
			{
				const Hull::Turret& T = Her.Turrets[static_cast<size_t>(C2.Group - 1) / 2];
				const bool bOut = (C2.Group - 1) / 2 == Lost;
				const double By = std::remainder(Aim + (bOut ? LostTurn : 0.0) - T.Rest * Deg, 2.0 * FleetSwell::Pi), Fore = std::cos(T.Rest * Deg);
				if (C2.Group % 2 == 0)
				{
					const double Up = bOut ? Lift + (-1.0 * Deg - Lift) * std::clamp(LostFor / 1.4, 0.0, 1.0) : Lift, Run = bOut ? 0.0 : T.Back * Ask.Of("back", 0.0);
					double X = (At[0] - T.GunPivot[0]) * Fore, Z = At[2] - T.GunPivot[2], Nx = To[0] * Fore;
					Turn(X, Z, Up);
					Turn(Nx, To[2], Up);
					X -= Run * std::cos(Up);
					Z -= Run * std::sin(Up);
					At[0] = T.GunPivot[0] + X * Fore;
					At[2] = T.GunPivot[2] + Z;
					To[0] = Nx * Fore;
				}
				double X = At[0] - T.Pivot[0], Y = At[1] - T.Pivot[1];
				Turn(X, Y, By);
				Turn(To[0], To[1], By);
				At[0] = T.Pivot[0] + X;
				At[1] = T.Pivot[1] + Y;
			}
			// (leaning about her length at the waterline: starboard is +y, and goes down)
			Turn(At[1], At[2], -Lean2);
			Turn(To[1], To[2], -Lean2);
			C2.At = float3(static_cast<float>(At[0]), static_cast<float>(At[1]), static_cast<float>(At[2]));
			C2.Facing = float3(static_cast<float>(To[0]), static_cast<float>(To[1]), static_cast<float>(To[2]));
		}
	}
	// Hits on the ship ("hits=ROW:ALONG:ACROSS:UP:AGE,...": a sizes row, where on her in metres, her bow and starboard plus, and
	// seconds since), as Battle/ShipLooks bursts them, a torpedo's column "torpedo" in her side; where the recipes laid over have rows
	// for it (battle-fx-sea-shipbits.json), what each tears off her too; and "rock=1": she rolls and pitches with them as she does
	// in the game (Battle/ShipRock.h). And "whole=AGE": she burns from end to end, her fire lit so many seconds ago at
	// "from" (a share of half her length, her bow plus) on a deck "deckup" metres over the sea, as AAirStage::BurnWhole lights it,
	// going on with her at "go" metres a second, and at "slows" more for each second before that.
	// (Smokes: the openings of hers that the smoke of it leaves by, in the game's frame; bCave: a torpedo's hole is one of them)
	struct Blow { std::string Row; double Along, Across, Up, Age; std::vector<ShipOpenings::Opening> Smokes = {}; bool bCave = false; };
	std::vector<Blow> Bursts;
	for (std::stringstream Each(Ask.Hits); bShip && Each.good();)
	{
		std::string One, Part;
		std::getline(Each, One, ',');
		std::vector<std::string> Parts;
		for (std::stringstream In(One); std::getline(In, Part, ':');) { Parts.push_back(Part); }
		if (Parts.size() < 5) { continue; }
		Bursts.push_back({ Parts[0], std::atof(Parts[1].c_str()), std::atof(Parts[2].c_str()), std::atof(Parts[3].c_str()), std::atof(Parts[4].c_str()) });
	}
	std::sort(Bursts.begin(), Bursts.end(), [](const Blow& A, const Blow& B) { return A.Age > B.Age; });
	// (and what they leave on her, on the deck and the side she has there, as FShipLooks::Mark puts it: the torn hole in her deck,
	// the smaller one a shell went in by, a torpedo's cave at her waterline. "holes=0": none)
	ShipDecks::Grid Decks;
	double TornHigh = 30.0; // (metres: her masts' top, for a ship a magazine tore in two)
	ShipScarCore::Scars Torn;
	std::vector<ShipScarCore::Four> Holes;
	if (!Bursts.empty() && Ask.Of("holes", 1.0) > 0.0)
	{
		// (and where the smoke of it comes out of her: FShipLooks::Smoke, her own openings and the hole in her side)
		ShipOpenings::Table Openings;
		{
			std::ifstream File("../../Content/Data/Battle/ship-openings.json", std::ios::binary);
			std::string Wrong;
			if (!Openings.Read(std::string((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>()), Wrong)) { std::fprintf(stderr, "ship-openings.json: %s\n", Wrong.c_str()); }
		}
		const std::string Model = Ask.Ship.substr(Ask.Ship.find_last_of('/') + 1);
		auto Smokes = [&](Blow& B, uint32_t Mix, const ShipDecks::Place* Side, double Hand, double Radius)
		{
			const bool bFish = B.Row == "torpedo";
			ShipOpenings::Blow By;
			By.X = -B.Along;
			By.Y = bFish && Side ? Side->Y : -B.Across;
			By.Z = bFish ? -ShipScarCore::TorpedoDeep : B.Up;
			By.Row = B.Row;
			By.Seed = Mix;
			B.Smokes = Openings.Struck(Model, By);
			std::erase_if(B.Smokes, [](const ShipOpenings::Opening& One) { return One.What == ShipOpenings::Kind::Hole; });
			if (!Side || !(Radius > 0.3)) { return; }
			ShipOpenings::Opening One;
			One.X = Side->X;
			One.Y = Side->Y;
			One.Z = bFish ? 0.5 * (Radius - ShipScarCore::TorpedoDeep) : Side->Z;
			One.WayY = Hand;
			One.WayZ = 0.0;
			One.Wide = 1.6 * Radius;
			One.High = bFish ? std::max(0.6, Radius - ShipScarCore::TorpedoDeep) : 1.6 * Radius;
			One.Over = std::max(0.0, B.Up - One.Z);
			One.After = bFish ? 1.2 : 0.2;
			B.Smokes.insert(B.Smokes.begin(), One);
			B.bCave = bFish;
		};
		std::vector<float> At;
		for (const Hull::Corner& C2 : Her.Corners) { At.insert(At.end(), { -C2.Rest.x, -C2.Rest.y, C2.Rest.z }); }
		Decks = ShipDecks::Of(At.data(), Her.Corners.size(), Her.Index.data(), Her.Index.size());
		for (size_t K = 0; K < Bursts.size(); ++K)
		{
			Blow& B = Bursts[K];
			const double Chance = std::fmod(0.37 + 0.41 * static_cast<double>(K), 1.0), Hand = B.Across > 0.0 ? -1.0 : 1.0;
			ShipDecks::Place Found;
			if (B.Row == "magazine") { continue; }
			if (B.Row == "torpedo")
			{
				const bool bSide = ShipDecks::Plating(Decks, -B.Along, 0.5, Hand, Found);
				if (bSide) { Torn.Take(static_cast<float>(-Found.X), static_cast<float>(-Found.Y + ShipScarCore::SideIn * Hand), -ShipScarCore::TorpedoDeep, 0, ShipScarCore::TorpedoOf(Chance), 0.0); }
				Smokes(B, 77u + static_cast<uint32_t>(K), bSide ? &Found : nullptr, Hand, ShipScarCore::TorpedoOf(Chance).Hole);
				continue;
			}
			const ShipScarCore::Size Burst = ShipScarCore::BurstOf(B.Row, false, Chance);
			ShipDecks::DeckAt(Decks, -B.Along, -B.Across, B.Up);
			Torn.Take(static_cast<float>(B.Along), static_cast<float>(B.Across), static_cast<float>(B.Up), 0, Burst, 0.0);
			const bool bSide = ShipDecks::Plating(Decks, -B.Along - 1.5, ShipScarCore::EntryHigh(B.Up, Chance), Hand, Found);
			Smokes(B, 77u + static_cast<uint32_t>(K), bSide ? &Found : nullptr, Hand, ShipScarCore::EntryOf(Burst).Hole);
			if (bSide)
			{
				Torn.Take(static_cast<float>(-Found.X), static_cast<float>(-Found.Y + ShipScarCore::SideIn * Hand), static_cast<float>(Found.Z), 0, ShipScarCore::EntryOf(Burst), 0.0);
			}
		}
		Torn.Stir(0.0);
		for (int K = 0; K < Torn.Num(); ++K) { Holes.push_back(Torn.Of(K)); }
		Standing.front().Scars = &Holes;
	}
	if (bShip && Ask.Of("rock", 0.0) > 0.0)
	{
		const ShipRock::Body Body{ Her.Long, Her.Beam, true, 3 };
		ShipRock::Rock Rocks;
		for (const Blow& B : Bursts)
		{
			const std::string Word = B.Row == "torpedo" ? "torpedo" : B.Row == "bomb500" ? "shell_heavy" : B.Row == "how150" ? "shell_medium" : B.Row == "how105" ? "shell_light" : "dive";
			Rocks.Take({ 100.0 - B.Age, ShipRock::BlowOf(Word), B.Across > 0.0 ? -1.0 : 1.0, -B.Along / Her.Long, 1.0 });
		}
		// (its list goes down to port, its trim down by the bow: here x is ahead, y to starboard)
		const ShipRock::Lean Lies = Rocks.Lies(Body, 100.0, 0.0);
		auto Turned = [](float& A, float& B, double By) { const double A0 = A; A = static_cast<float>(A0 * std::cos(By) - B * std::sin(By)); B = static_cast<float>(A0 * std::sin(By) + B * std::cos(By)); };
		for (Hull::Corner& C2 : Her.Corners)
		{
			for (float3* V : { &C2.At, &C2.Facing })
			{
				Turned(V->y, V->z, Lies.List * Deg);
				Turned(V->x, V->z, -Lies.Trim * Deg);
			}
			C2.At.z += static_cast<float>(Lies.Heave);
		}
		// (and the ship a magazine tore in two lies as Battle/ShipTorn.h has it: her triangles go with the part their middle is
		// in, and each part turns about its torn end at the waterline)
		const auto Went = std::find_if(Bursts.begin(), Bursts.end(), [](const Blow& B) { return B.Row == "magazine"; });
		if (Went != Bursts.end())
		{
			const double Cut = (Went->Along < 0.0 ? -1.0 : 1.0) * ShipTorn::Place * Her.Long, High = std::max_element(Her.Corners.begin(), Her.Corners.end(), [](const Hull::Corner& A, const Hull::Corner& B) { return A.At.z < B.At.z; })->At.z;
			TornHigh = High;
			std::vector<Hull::Corner> Parted;
			std::vector<uint32_t> Order;
			std::map<std::pair<uint32_t, bool>, uint32_t> Seen;
			for (size_t K = 0; K + 2 < Her.Index.size(); K += 3)
			{
				double Middle = 0.0;
				for (size_t C = 0; C < 3; ++C) { Middle += Her.Corners[static_cast<size_t>(Her.Index[K + C])].At.x / 3.0; }
				const bool bFore = Middle > Cut;
				for (size_t C = 0; C < 3; ++C)
				{
					const auto [It, bNew] = Seen.try_emplace({ Her.Index[K + C], bFore }, static_cast<uint32_t>(Parted.size()));
					if (bNew)
					{
						Hull::Corner Of = Her.Corners[static_cast<size_t>(Her.Index[K + C])];
						const float3 Was = Of.At;
						const double Long = bFore ? 0.5 * Her.Long - Cut : 0.5 * Her.Long + Cut;
						const ShipTorn::Part Lie = ShipTorn::Lies(Went->Age, Long < 0.5 * Her.Long, Long, High);
						Of.At.x -= static_cast<float>(Cut);
						for (float3* V : { &Of.At, &Of.Facing })
						{
							Turned(V->y, V->z, Lie.Roll * Deg);
							Turned(V->x, V->z, (bFore ? 1.0 : -1.0) * Lie.Rise * Deg);
						}
						Of.At.x += static_cast<float>(Cut);
						Of.At.z -= static_cast<float>(Lie.Depth);
						// (and burnt black about the wound, as AAirStage::Blast has her ink do it)
						const double Soot = std::max(1.0 - std::hypot(Was.x - Cut, Was.z - 0.2 * High) / (0.5 * Her.Beam + 7.0), std::min(1.0, Went->Age / 4.0) * (1.0 - std::hypot(Was.x - 0.5 * Cut, Was.z - 0.2 * High) / (0.5 * Her.Beam + 3.0)));
						Of.Paint = Of.Paint * static_cast<float>(1.0 - 0.93 * std::clamp(3.0 * Soot, 0.0, 1.0));
						Parted.push_back(Of);
					}
					Order.push_back(It->second);
				}
			}
			Her.Corners = std::move(Parted);
			Her.Index = std::move(Order);
		}
	}
	// Her end as the game plays it (Battle/ShipEnd, ShipTorn): "ends=sink|capsize|explode|torn|break|settle", "endat" seconds
	// since it began, "endfirst" 1 her bow first, -1 her stern, "endside" 1 or -1, the side she lists to (1: her port side);
	// "sinkfoam=1": and the sea closing over her (the row "sinkfoam", Battle/SeaClosing).
	if (bShip && !Ask.Ends.empty())
	{
		const double High = std::max_element(Her.Corners.begin(), Her.Corners.end(), [](const Hull::Corner& A, const Hull::Corner& B) { return A.At.z < B.At.z; })->At.z, Ago = Ask.Of("endat", 20.0);
		ShipEnd::Hers Is;
		Is.bTorn = Ask.Ends == "torn";
		Is.How = Is.bTorn ? "explode" : Ask.Ends;
		Is.Side = Ask.Of("endside", 1.0);
		Is.Down = Ask.Of("endfirst", 1.0);
		Is.Beam = Her.Beam;
		Is.High = High;
		const bool bBroken = Is.bTorn || Is.How == "break";
		const double Cut = Is.bTorn ? Is.Down * ShipTorn::Place * Her.Long : 0.0;
		// (how she, or a part of her, lies: x ahead, y to starboard, z up; turned about a point on her line at the water)
		struct Part { double Ahead[3], Right[3], Up[3], At[3]; };
		auto Laid = [](double Down, double Port, double Depth, double About)
		{
			const double Cp = std::cos(Down * Deg), Sp = std::sin(Down * Deg), Cr = std::cos(Port * Deg), Sr = std::sin(Port * Deg);
			return Part{ { Cp, 0.0, -Sp }, { Sr * Sp, Cr, Sr * Cp }, { Cr * Sp, -Sr, Cr * Cp }, { About - Cp * About, 0.0, Sp * About - Depth } };
		};
		auto PartsAt = [&](double Then, Part& Rest, Part& Fore)
		{
			const ShipEnd::Pose P = ShipEnd::Lies(Is, Then);
			if (Is.bTorn)
			{
				const double ForeLong = 0.5 * Her.Long - Cut, RestLong = 0.5 * Her.Long + Cut;
				const ShipTorn::Part A = ShipTorn::Lies(Then, RestLong < ForeLong, RestLong, High), B = ShipTorn::Lies(Then, ForeLong < RestLong, ForeLong, High);
				Rest = Laid(A.Rise, Is.Side * A.Roll, A.Depth, Cut);
				Fore = Laid(-B.Rise, Is.Side * B.Roll, B.Depth, Cut);
				return;
			}
			Rest = Laid(bBroken ? P.Break : P.Pitch, P.Roll, P.Depth, 0.0);
			Fore = Laid(bBroken ? -P.Break : P.Pitch, P.Roll, P.Depth, 0.0);
		};
		if (Ask.Of("sinkfoam", 0.0) > 0.0)
		{
			std::vector<float> At;
			At.reserve(3 * Her.Corners.size());
			for (const Hull::Corner& C2 : Her.Corners) { At.insert(At.end(), { -C2.At.x, -C2.At.y, C2.At.z }); }
			SeaClosing::Skin Skin;
			SeaClosing::Take(ShipDecks::Of(At.data(), Her.Corners.size(), Her.Index.data(), Her.Index.size()), Skin);
			SeaClosing::Water Round;
			const double Fps = Ask.Of("fps", 30.0);
			const int Steps = static_cast<int>(std::lround(Ago * Fps));
			const auto Began = std::chrono::steady_clock::now();
			for (int K = 0; K <= Steps; ++K)
			{
				const double Then = Ago - (Steps - K) / Fps;
				Part A, B;
				PartsAt(Then, A, B);
				auto OnBoard = [&](const Part& Of)
				{
					SeaClosing::Lie Is2;
					auto Way = [&](const double (&V)[3], double (&Out)[3], double X, double Y) { Out[0] = X + V[0] * std::cos(Head) + V[1] * std::sin(Head); Out[1] = Y + V[0] * std::sin(Head) - V[1] * std::cos(Head); Out[2] = V[2]; };
					Way(Of.At, Is2.At, ShipX + Speed * (Then - Ago) * std::cos(Head), ShipY + Speed * (Then - Ago) * std::sin(Head));
					Way(Of.Ahead, Is2.Ahead, 0.0, 0.0);
					Way(Of.Right, Is2.Right, 0.0, 0.0);
					Way(Of.Up, Is2.Up, 0.0, 0.0);
					return Is2;
				};
				Round.Step(T + Then - Ago, Skin, { OnBoard(A), OnBoard(B), bBroken, Cut }, Then);
			}
			const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
			float Highest = 0.0f;
			for (const auto& One : Round.Net().Leaps) { Highest = std::max(Highest, One.Up); }
			std::printf("the sea closing over her: %zu points of her skin, a net of %d by %d, %.3f ms a step; %zu leaps of water at her edge, up to %.1f m\n", Skin.Ahead.size(), Round.Net().Down, Round.Net().Over, Took / (Steps + 1), Round.Net().Leaps.size(), Highest);
			if (Round.Any()) { Marks.Closings.push_back(Round.Net()); }
		}
		Part Rest, Fore;
		PartsAt(Ago, Rest, Fore);
		std::vector<Hull::Corner> Parted;
		std::vector<uint32_t> Order;
		std::map<std::pair<uint32_t, bool>, uint32_t> Seen;
		for (size_t K = 0; K + 2 < Her.Index.size(); K += 3)
		{
			double Middle = 0.0;
			for (size_t C = 0; C < 3; ++C) { Middle += Her.Corners[static_cast<size_t>(Her.Index[K + C])].At.x / 3.0; }
			const bool bFore = bBroken && Middle > Cut;
			for (size_t C = 0; C < 3; ++C)
			{
				const auto [It, bNew] = Seen.try_emplace({ Her.Index[K + C], bFore }, static_cast<uint32_t>(Parted.size()));
				if (bNew)
				{
					Hull::Corner Of = Her.Corners[static_cast<size_t>(Her.Index[K + C])];
					const Part& Lies = bFore ? Fore : Rest;
					auto Way = [&Lies](const float3& V, bool bPlace)
					{
						double W[3];
						for (int I = 0; I < 3; ++I) { W[I] = Lies.Ahead[I] * V.x + Lies.Right[I] * V.y + Lies.Up[I] * V.z + (bPlace ? Lies.At[I] : 0.0); }
						return float3(static_cast<float>(W[0]), static_cast<float>(W[1]), static_cast<float>(W[2]));
					};
					Of.At = Way(Of.At, true);
					Of.Facing = Way(Of.Facing, false);
					Parted.push_back(Of);
				}
				Order.push_back(It->second);
			}
		}
		Her.Corners = std::move(Parted);
		Her.Index = std::move(Order);
	}
	// A ship going down in one piece ("list", degrees, her starboard side down; "trim", her bow down; "sunk", metres).
	if (bShip && (Ask.Of("list", 0.0) != 0.0 || Ask.Of("trim", 0.0) != 0.0 || Ask.Of("sunk", 0.0) != 0.0))
	{
		const double List = -Ask.Of("list", 0.0) * Deg, Trim = -Ask.Of("trim", 0.0) * Deg;
		auto Turned = [](float& A, float& B, double By2) { const double A0 = A; A = static_cast<float>(A0 * std::cos(By2) - B * std::sin(By2)); B = static_cast<float>(A0 * std::sin(By2) + B * std::cos(By2)); };
		for (Hull::Corner& C2 : Her.Corners)
		{
			for (float3* V : { &C2.At, &C2.Facing })
			{
				Turned(V->y, V->z, List);
				Turned(V->x, V->z, Trim);
			}
			C2.At.z -= static_cast<float>(Ask.Of("sunk", 0.0));
		}
	}
	// (how the sea has her: x is ahead, y to starboard here; heeled to starboard, her bow up, risen)
	auto Carried = [&Rides](float3 V, bool bPlace)
	{
		const double H = Rides.Lies.Heel * (FleetSwell::Pi / 180.0), P = Rides.Lies.Pitch * (FleetSwell::Pi / 180.0);
		const double Y = V.y * std::cos(H) + V.z * std::sin(H), Z = V.z * std::cos(H) - V.y * std::sin(H);
		return float3(static_cast<float>(V.x * std::cos(P) - Z * std::sin(P)), static_cast<float>(Y), static_cast<float>(V.x * std::sin(P) + Z * std::cos(P) + (bPlace ? Rides.Lies.Heave : 0.0)));
	};
	if (bShip && bRides)
	{
		for (Hull::Corner& C2 : Her.Corners)
		{
			C2.At = Carried(C2.At, true);
			C2.Facing = Carried(C2.Facing, false);
		}
	}
	for (const Moment::Ship& One : Told0.Ships)
	{
		const double Off = std::hypot(One.X - EyeX, One.Y - EyeY);
		if (Off > 14000.0) { continue; }
		const std::string Kind = One.Class == "bb" ? "Battleship" : One.Class == "cv" ? "Carrier" : One.Class == "ca" || One.Class == "cl" ? "Cruiser" : "Destroyer", Form = Off < 900.0 ? "near" : Off < 3000.0 ? "mid" : "far";
		const std::string Folder = "../../Content/Models/Ships/Fine/";
		Hull& Of = Models[Kind + One.Nation + Form];
		if (Of.Index.empty() && !ReadHull(Folder + Kind + "_" + One.Nation, Form, Of) && !ReadHull(Folder + Kind, Form, Of)) { continue; }
		Standing.push_back({ &Of, One.X, One.Y, One.Z, One.Way });
	}
	if (!bMoment) { Marks.Now = T; }
	if (bShip)
	{
		FleetWake::Ship One;
		One.Key = 3;
		One.X = ShipX;
		One.Y = ShipY;
		One.AheadX = std::cos(Head);
		One.AheadY = std::sin(Head);
		One.Long = Her.Long;
		One.Beam = Her.Beam;
		One.Rake = Ask.Of("rake", Her.Rake);
		One.Speed = Speed;
		One.Made = Ask.Of("made", 1.0);
		double X = ShipX - One.AheadX * 0.48 * Her.Long, Y = ShipY - One.AheadY * 0.48 * Her.Long, H = Head;
		std::vector<FleetWake::Step> Back;
		const double Far = 9000.0;
		for (double S = 0.0; S < Far; S += 15.0)
		{
			Back.push_back({ X, Y, T - S / std::max(Speed, 0.05), Far - S, One.Made, Speed });
			H -= Turn * 15.0 / 100.0 * std::sin(S / 420.0);
			X -= std::cos(H) * 15.0;
			Y -= std::sin(H) * 15.0;
		}
		One.Path.assign(Back.rbegin(), Back.rend());
		HullSea::Tell(bRides ? &Rides : nullptr, Ask.Of("stage", 0.0) <= 0.0, One);
		Marks.Ships.push_back(One);
	}
	// Burning oil on the water ("fire=1"): a slick of the reach asked for ("reach", metres), its light on the water as
	// SeaBattle.cpp's LayRealSea and LightRealSea give them.
	std::vector<FleetSea::Fire> Fires = Told0.Fires;
	// ("five=1": the five fires the stage lays along the deck of a ship lost to fire without her row, AAirStage::Sink)
	for (const auto& [Along, Wide] : { std::pair{ -0.4, 0.7 }, std::pair{ 0.4, 0.9 }, std::pair{ 0.0, 0.45 }, std::pair{ -0.2, 1.0 }, std::pair{ 0.2, 0.6 } })
	{
		if (Ask.Of("five", 0.0) > 0.0 && Her.Long > 0.0)
		{
			FleetSea::Fire F;
			F.X = ShipX + 0.5 * Along * Her.Long * std::cos(Head);
			F.Y = ShipY + 0.5 * Along * Her.Long * std::sin(Head);
			F.High = 16.0;
			F.Ax = 0.5 * Wide * Her.Beam; // (Deck takes twice this across)
			F.Bright = 0.8;
			Fires.push_back(F);
		}
	}
	// ("firewide=": and one fire so many metres wide, "fireat" ahead of her middle and "fireabeam" to starboard)
	if (bShip && Ask.Of("firewide", 0.0) > 0.0)
	{
		const double Ahead = Ask.Of("fireat", 0.0), Star = Ask.Of("fireabeam", 0.0);
		FleetSea::Fire F;
		F.X = ShipX + Ahead * std::cos(Head) + Star * std::sin(Head);
		F.Y = ShipY + Ahead * std::sin(Head) - Star * std::cos(Head);
		F.High = 16.0;
		F.Ax = 0.5 * Ask.Of("firewide", 0.0);
		F.Bright = std::min(0.8, 0.03 * Ask.Of("firewide", 0.0));
		Fires.push_back(F);
	}
	std::sort(Fires.begin(), Fires.end(), [&](const FleetSea::Fire& A, const FleetSea::Fire& B) { return std::hypot(A.X - EyeX, A.Y - EyeY) < std::hypot(B.X - EyeX, B.Y - EyeY); });
	Fires.resize(std::min<size_t>(Fires.size(), FleetSea::MostFires));
	if (Ask.Of("fire", 0.0) > 0.0)
	{
		const double Fa = Ask.Of("fireaway", 220.0), Fs = Ask.Of("fireaside", 0.0), Reach = Ask.Of("reach", 70.0);
		FleetSea::Fire Burning;
		Burning.X = EyeX + std::cos(Facing) * Fa + std::sin(Facing) * Fs;
		Burning.Y = EyeY + std::sin(Facing) * Fa - std::cos(Facing) * Fs;
		Burning.High = std::clamp(0.25 * Reach, 5.0, 12.0);
		Burning.Ax = Burning.By = 0.4 * Reach;
		Burning.Bright = Ask.Of("fire", 1.0);
		FleetWake::Patch Oil;
		Oil.X = Burning.X;
		Oil.Y = Burning.Y;
		Oil.Seed = 11;
		Marks.Patches.push_back(Oil);
		Fires.assign(1, Burning);
	}
	// The effects kit lights them, and tells where their flames stand; the oil lies under those.
	const FleetSwell::Sheet* All[4] = { &Frames[0], &Frames[1], &Frames[2], &Frames[3] };
	auto Kit = std::make_unique<KitFires::Scene>();
	// Shells in the sea ("shells=ROW:AWAY:ASIDE:AGE[:INBOARD[:DYE]],...": a sizes row, metres off and to the right, seconds since; INBOARD
	// the bearing of a ship it stands against, or nothing; DYE the dye of the ship that fired it, sea_splash.dyes; "water=FILE" shows their columns as moving pictures out of that sheet, "debris=FILE" what they throw off her).
	struct Struck { std::string Row; double East, North, Age, Inboard; std::string Dye; };
	std::vector<Struck> Shells;
	for (std::stringstream Each(Ask.Shells); Each.good();)
	{
		std::string One, Part;
		std::getline(Each, One, ',');
		std::vector<std::string> Parts;
		for (std::stringstream In(One); std::getline(In, Part, ':');) { Parts.push_back(Part); }
		if (Parts.size() < 4) { continue; }
		const double Off = std::atof(Parts[1].c_str()), Right = std::atof(Parts[2].c_str());
		Shells.push_back({ Parts[0], EyeX + std::cos(Facing) * Off + std::sin(Facing) * Right, EyeY + std::sin(Facing) * Off - std::cos(Facing) * Right, std::atof(Parts[3].c_str()), Parts.size() > 4 && !Parts[4].empty() ? std::atof(Parts[4].c_str()) : -1.0, Parts.size() > 5 ? Parts[5] : std::string() });
	}
	std::sort(Shells.begin(), Shells.end(), [](const Struck& A, const Struck& B) { return A.Age > B.Age; });
	// Anti-aircraft shells bursting in the air ("flak=AWAY:ASIDE:UP:AGE,...": metres off, to the right and over the sea, seconds since).
	struct Aloft { double East, North, Up, Age; };
	std::vector<Aloft> Flak;
	for (std::stringstream Each(Ask.Flak); Each.good();)
	{
		std::string One;
		std::getline(Each, One, ',');
		double Off = 0.0, Right = 0.0, High = 0.0, Age = 0.0;
		if (std::sscanf(One.c_str(), "%lf:%lf:%lf:%lf", &Off, &Right, &High, &Age) != 4) { continue; }
		Flak.push_back({ EyeX + std::cos(Facing) * Off + std::sin(Facing) * Right, EyeY + std::sin(Facing) * Off - std::cos(Facing) * Right, High, Age });
	}
	std::sort(Flak.begin(), Flak.end(), [](const Aloft& A, const Aloft& B) { return A.Age > B.Age; });
	const double Whole = bShip ? Ask.Of("whole", -1.0) : -1.0;
	const double Light = Ask.Of("light", 0.0); // ("light": so many of her light guns fire tracer, out over the sea on the bearing "aim", climbing "rise")
	if (!Fires.empty() || bGuns || bSides || Light > 0.0 || Ask.Of("aa", 0.0) > 0.0 || !Shells.empty() || !Flak.empty() || !Bursts.empty() || Whole >= 0.0)
	{
		const std::string Root = "../../";
		if (!Kit->Begin(Root + "Content/Effects/battle-fx.json", Ask.Film.empty() ? Root + "Tools/sea_fire/T_SeaFire.png" : Ask.Film, [&](double X, double Y) { return Sea.HeightAt(All, X, Y); }, Told.Wind * std::cos(Told.Toward), Told.Wind * std::sin(Told.Toward), Ask.Over))
		{
			std::printf("the fires' recipe or sheet cannot be read (run from Tools/fleet_sea)\n");
			return 1;
		}
		if (!Ask.Water.empty() && !Kit->Film(Ask.Water))
		{
			std::printf("%s cannot be read\n", Ask.Water.c_str());
			return 1;
		}
		if (!Ask.Debris.empty() && !Kit->FilmWreck(Ask.Debris))
		{
			std::printf("%s cannot be read\n", Ask.Debris.c_str());
			return 1;
		}
		// The foam their columns leave: painted into the new sea's water, as ASeaBattle does it. Another kit lets the same shells fall
		// first, since the pictures of the water are drawn before anything on it. ("keepfoam=1": laid as flat pieces, as before)
		if (Ask.Of("stage", 0.0) <= 0.0 && !Shells.empty() && Ask.Of("keepfoam", 0.0) <= 0.0)
		{
			const auto Falls = std::make_unique<KitFires::Scene>();
			if (Falls->Begin(Root + "Content/Effects/battle-fx.json", Ask.Film.empty() ? Root + "Tools/sea_fire/T_SeaFire.png" : Ask.Film, [](double, double) { return 0.0; }, 0.0, 0.0, Ask.Over) && (Ask.Water.empty() || Falls->Film(Ask.Water)))
			{
				Kit->Kit.SetSeaTakesFoam(true);
				Falls->Kit.SetSeaTakesFoam(true);
				std::vector<TheaterFx::Battle::SeaFoamLeft> Left;
				for (const Struck& S : Shells)
				{
					Falls->Kit.Shell(0.0, TheaterFx::Vec(S.North, S.East, 0.0), S.Row.c_str(), "water", false, S.Inboard < 0.0 ? TheaterFx::Vec() : TheaterFx::Vec(std::sin(S.Inboard * Deg), std::cos(S.Inboard * Deg), 0.0));
					Left.clear();
					Falls->Kit.TakeSeaFoam(Left);
					for (const TheaterFx::Battle::SeaFoamLeft& Is : Left)
					{
						Marks.Scars.push_back({ Is.At.Y, Is.At.X, Marks.Now - S.Age, Is.Reach, Is.Down, Is.Lasts, Is.bBoil, static_cast<int>(Marks.Scars.size()) });
						std::printf("foam left by %s: %.0f m out, the column down after %.1f s, white for %.1f s, gone after %.0f s\n", S.Row.c_str(), Is.Reach, Is.Down, Is.Lasts, Marks.Scars.back().Ends() - Marks.Scars.back().T);
					}
				}
			}
		}
		int Id = static_cast<int>(Ask.Of("lit", 1.0));
		for (FleetSea::Fire& Burning : Fires)
		{
			// (LightRealSea's: a burning deck's flames are 16 m high, burning oil's 12 at most)
			if (Burning.High > 14.0) { Kit->Deck(Id++, Burning.X, Burning.Y, Ask.Of("deckup", 9.0), std::max(2.0 * std::hypot(Burning.Ax, Burning.Ay), 2.0), Ask.Of("lasts", 1.0e6)); continue; }
			Kit->Oil(Id, Burning.X, Burning.Y, Ask.Of("reach", std::max(std::hypot(Burning.Ax, Burning.Ay) / 0.4, 20.0)), Ask.Kind.c_str(), 60.0);
			Kit->Stands(Id++, Burning.Ax, Burning.Ay, Burning.Bx, Burning.By);
			for (FleetWake::Patch& Oil : Marks.Patches)
			{
				if (std::hypot(Oil.X - Burning.X, Oil.Y - Burning.Y) < 0.5) { FleetWake::UnderFlames(Oil, Burning.Ax, Burning.Ay, Burning.Bx, Burning.By, 1.0); }
			}
		}
	}
	// (a ship ablaze from end to end lights the water as burning oil of her length does: LightRealSea)
	if (Whole >= 0.0 && Fires.size() < static_cast<size_t>(FleetSea::MostFires))
	{
		FleetSea::Fire Lights;
		Lights.X = ShipX;
		Lights.Y = ShipY;
		Lights.High = 12.0;
		Lights.Ax = 0.43 * Her.Long * std::cos(Head); // (oil_fires.wall.line: that much of her burns)
		Lights.Ay = 0.43 * Her.Long * std::sin(Head);
		Lights.Bx = -0.42 * Her.Beam * std::sin(Head);
		Lights.By = 0.42 * Her.Beam * std::cos(Head);
		Lights.Bright = 0.9 * std::clamp(Whole / 4.0, 0.0, 1.0);
		Fires.push_back(Lights);
	}
	// "stage=1": the stage's own sea as the battle has it without the real water, a stand-in for M_StageSea (level, in its
	// colours of the Mac's pictures of 23 December) with the ships' foam laid on it as the game lays it (Battle/SeaFoam).
	// "stage=2": that sea by M_StageSea's own sums, its waves, its sky and its paint (stage_sea.h), as today's battles show it.
	const bool bStage = Ask.Of("stage", 0.0) > 0.0, bMade = Ask.Of("stage", 0.0) > 1.0;
	const FleetWake::Scene Foamed = Marks;
	if (bStage)
	{
		Marks.Ships.clear();
		Marks.Tracks.clear();
		Marks.Patches.clear();
	}
	// Ships' oil (Battle/SeaOil, the same net for both seas): "oil=SIDE:ALONG:RATE:AGO,...", holes in the ship (1 starboard, -1
	// port; a share of her length from amidships, plus toward her bow; 1 a torpedo's; seconds since), and "slick=AWAY:ASIDE:LONG:
	// WIDE:DARK:HEADING:AGE,...", as the show tells of those where ships went down. Without either, a moment's own.
	SeaOil::Trails Oiled;
	SeaOil::Sheet Sheet = Foamed.Oil;
	if (!Ask.Oil.empty() || !Ask.Slick.empty())
	{
		auto Parts = [](const std::string& All2, size_t Least)
		{
			std::vector<std::vector<double>> Out;
			for (std::stringstream Each(All2); Each.good();)
			{
				std::string One, Part;
				std::getline(Each, One, ',');
				std::vector<double> Is;
				for (std::stringstream In(One); std::getline(In, Part, ':');) { Is.push_back(std::atof(Part.c_str())); }
				if (Is.size() >= Least) { Out.push_back(Is); }
			}
			return Out;
		};
		std::vector<SeaShow::OilLeak> Leaks;
		for (const std::vector<double>& Is : Parts(Ask.Oil, 4))
		{
			SeaShow::OilLeak& L = Leaks.emplace_back();
			L.Ship = 3;
			L.Side = Is[0];
			L.Along = Is[1];
			L.Rate0 = Is[2];
			L.From = Foamed.Now - Is[3];
			L.Life = 1200.0;
		}
		std::vector<SeaShow::SlickOut> Slicks;
		for (const std::vector<double>& Is : Parts(Ask.Slick, 7))
		{
			SeaShow::SlickOut& L = Slicks.emplace_back();
			L.Key = static_cast<int>(Slicks.size());
			L.At = SeaShow::Vec(EyeX + std::cos(Facing) * Is[0] + std::sin(Facing) * Is[1], EyeY + std::sin(Facing) * Is[0] - std::cos(Facing) * Is[1], 0.0);
			L.Long = Is[2];
			L.Wide = Is[3];
			L.Dark = Is[4];
			L.Heading = Is[5] * Deg;
			L.Age = Is[6];
		}
		const SeaOil::Wind Blow{ Told.Wind * std::cos(Told.Toward), Told.Wind * std::sin(Told.Toward) };
		const auto Began = std::chrono::steady_clock::now();
		Oiled.Take(Foamed, Leaks, Blow);
		SeaOil::Lay(Oiled, Slicks, EyeX, EyeY, Sheet);
		std::printf("oil: %zu points, %zu triangles, %.2f ms\n", Sheet.Points.size(), Sheet.Index.size() / 3, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count());
	}
	Marks.Oil = bStage ? SeaOil::Sheet() : Sheet;
	FleetSea::Window Wins[2];
	{
		// (as Battle/FleetSea.cpp lays them)
		FleetSea::WindowsFor(EyeX, EyeY, EyeUp, Facing, Pitch, HalfWide, bMoment ? Told0.Subject : bShip ? Away : !Fires.empty() ? Ask.Of("fireaway", 220.0) : 0.0, Wins);
		FleetWake::Window Fine(Wins[0].Side), Broad(Wins[1].Side);
		const auto Began = std::chrono::steady_clock::now();
		// ("kept=1": the near window over two kept pictures of the wakes astern, half way from the one to the next, as the battle draws it)
		FleetWake::Rota Turns(Wins[0].Side);
		FleetWake::Rota::Pair Pair;
		if (Ask.Of("kept", 0.0) > 0.0)
		{
			if (const auto Job = Turns.Next(Marks.Now, 1.0, Wins[0].X, Wins[0].Y, Wins[0].Size, 0.0, 0.0, Marks))
			{
				Job->Draw();
				Turns.Done(Job);
			}
			FleetWake::Ahead(Marks, 0.5 * FleetWake::Rota::Slowest);
			Pair = Turns.For(Marks.Now, Wins[0].X, Wins[0].Y, Wins[0].Size);
			std::printf("over kept wakes: %s\n", Pair.Any() ? "yes" : "no");
		}
		if (Pair.Any())
		{
			const FleetWake::Parting Shared = Pair.Shared();
			FleetWake::Window::Strip All;
			Fine.Begin(Wins[0].X, Wins[0].Y, Wins[0].Size);
			Fine.Lay(Marks, 0, Fine.Side(), All, &Shared);
			Fine.LayKept(*Pair.First, *Pair.Second, Pair.Share, All);
			Fine.Finish(&All, 1);
		}
		else
		{
			Fine.Draw(Marks, Wins[0].X, Wins[0].Y, Wins[0].Size);
		}
		const auto Half = std::chrono::steady_clock::now();
		Broad.Draw(Marks, Wins[1].X, Wins[1].Y, Wins[1].Size);
		const auto Ended = std::chrono::steady_clock::now();
		std::printf("windows: %.0f m (%.1f ms) and %.0f m (%.1f ms)\n", Wins[0].Size, std::chrono::duration<double, std::milli>(Half - Began).count(), Wins[1].Size, std::chrono::duration<double, std::milli>(Ended - Half).count());
		Wins[0].X = Fine.MiddleX(); Wins[0].Y = Fine.MiddleY(); Wins[0].bOn = Fine.Any();
		Wins[1].X = Broad.MiddleX(); Wins[1].Y = Broad.MiddleY(); Wins[1].bOn = Broad.Any();
		LoadWindow(Fine, Mark0, Shape0);
		LoadWindow(Broad, Mark1, Shape1);
		if (const std::string& To = Ask.Marks; !To.empty())
		{
			// ("marks=NAME": the two windows as pictures from above, north up: NAME-0.ppm and NAME-1.ppm, red the fresh foam, green the old
			// and the smooth, blue the oil)
			for (const FleetWake::Window* Pane : { &Fine, &Broad })
			{
				std::ofstream Out(To + (Pane == &Fine ? "-0.ppm" : "-1.ppm"), std::ios::binary);
				Out << "P6\n" << Pane->Side() << ' ' << Pane->Side() << "\n255\n";
				for (int Row = Pane->Side() - 1; Row >= 0; --Row)
				{
					for (int Col = 0; Col < Pane->Side(); ++Col)
					{
						const uint8_t* Is = &Pane->Marks()[4 * (static_cast<size_t>(Row) * static_cast<size_t>(Pane->Side()) + static_cast<size_t>(Col))];
						const char Point[3] = { static_cast<char>(Is[0]), static_cast<char>(std::max(Is[1], Is[2])), static_cast<char>(Is[3]) };
						Out.write(Point, 3);
					}
				}
			}
		}
	}
	FleetSea::NumbersNow(Sea, Laid, EyeX, EyeY, EyeUp, Wins, Nums);
	FleetSea::NumbersLain(EyeX - 3000.0, EyeY - 3000.0, SeaOil::Goes * Told.Wind * Marks.Now, Nums);
	for (int K = 0; K < FleetSea::MostFires; ++K)
	{
		FleetSea::NumbersFire(K, static_cast<size_t>(K) < Fires.size() ? Fires[static_cast<size_t>(K)] : FleetSea::Fire(), EyeX, EyeY, Nums);
	}
	// (the ships the water mirrors, as SeaBattle.cpp's LightRealSea gives them; "mirrored=0": none)
	std::vector<FleetSea::Hull> Hulls;
	for (const Stood& One : Standing)
	{
		if (Ask.Of("mirrored", 1.0) > 0.0 && One.Of != &Afloat) { Hulls.push_back({ One.X, One.Y, std::cos(One.Way), std::sin(One.Way), One.Of->Long, One.Of->Beam, FleetSea::StandsOf(One.Of->Long) }); }
	}
	FleetSea::NumbersHulls(Hulls.data(), static_cast<int>(Hulls.size()), EyeX, EyeY, Nums);
	auto Num = [&Nums, bStage](FleetSea::Number Which)
	{
		const float* V = Nums[Which];
		// (the stage's sea has whitecaps of its own, below: none of the real water's)
		if (bStage && (Which == FleetSea::Number::Foam || Which == FleetSea::Number::Kept)) { return float4(-50.0f, -51.0f, 0.0f, Which == FleetSea::Number::Foam ? V[3] : 0.0f); }
		return float4(V[0], V[1], V[2], V[3]);
	};
	using FN = FleetSea::Number;
	std::printf("sea: wind %.1f, waves %.2f m, foam %.4f of it; fan %.1f deg wide from %.1f m, grows %.2f\n", Told.Wind, Sea.Significant(), Sea.Cover(), Laid.Span / Deg, Laid.Near, Laid.Grow);

	// The camera.
	const double Fx = std::cos(Facing) * std::cos(Pitch), Fy = std::sin(Facing) * std::cos(Pitch), Fz = std::sin(Pitch);
	const double Rx = std::sin(Facing), Ry = -std::cos(Facing);
	const double Ux = Ry * Fz, Uy = -Rx * Fz, Uz = Rx * Fy - Ry * Fx;
	const double Scale = 0.5 * Wide / std::tan(HalfWide);
	auto See = [&](Point& P)
	{
		const double X = P.At.x, Y = P.At.y, Z = P.At.z - EyeUp;
		const double Ahead = X * Fx + Y * Fy + Z * Fz;
		P.W = static_cast<float>(Ahead);
		if (Ahead > 0.05)
		{
			P.X = static_cast<float>(0.5 * Wide + (X * Rx + Y * Ry) / Ahead * Scale);
			P.Y = static_cast<float>(0.5 * High - (X * Ux + Y * Uy + Z * Uz) / Ahead * Scale);
		}
	};

	Canvas C;
	C.Wide = Wide;
	C.High = High;
	C.Deep.assign(static_cast<size_t>(Wide) * High, 0.0f);
	C.Light.assign(static_cast<size_t>(Wide) * High, float3());
	Chip::FleetSeaFns Fns;
	// (the plain sky behind the clouds, which also lights the ships: a clear day's, whatever the water mirrors)
	const float4 Sky = Num(FN::Sky), Hi(Sky.x * 0.17f, Sky.y * 0.20f, Sky.z * 0.23f, 1.0f);
	const float3 Sun(Num(FN::Sun).x, Num(FN::Sun).y, Num(FN::Sun).z);

	// The sheet's points.
	const float Bump = static_cast<float>(Ask.Of("flat", bStage ? 1.0 : 0.0)) > 0.5f ? 0.0f : 1.0f;
	std::vector<Point> Points(static_cast<size_t>(Rows + 1) * (Columns + 1));
	Every(Rows + 1, [&](int R)
	{
		for (int K = 0; K <= Columns; ++K)
		{
			Point& P = Points[static_cast<size_t>(R * (Columns + 1) + K)];
			const float2 Uv(static_cast<float>(K) / static_cast<float>(Columns), static_cast<float>(R) / static_cast<float>(Rows));
			P.Rest = Fns.Rest(Uv, Num(FN::Fan0), Num(FN::Fan1), Num(FN::Foot));
			const float3 Push = Fns.Push(P.Rest, Fns.Apart(Uv, Num(FN::Fan0), Num(FN::Fan1)), Num(FN::Turn0), Num(FN::Turn1), Num(FN::Per0), Num(FN::Per1), Num(FN::Cells), Place[0], Place[1], Place[2], Place[3]);
			P.At = float3(P.Rest.x + Push.x * Bump, P.Rest.y + Push.y * Bump, Push.z * Bump);
			P.At.z += Fns.Heaped(float2(P.At.x, P.At.y), Fns.Apart(Uv, Num(FN::Fan0), Num(FN::Fan1)), Num(FN::Win0), Num(FN::Win1), Num(FN::Lift), Shape0, Shape1);
			See(P);
		}
	});

	// A triangle's points, one after another: Shade is told the three shares.
	auto Fill = [&](const Point& A, const Point& B, const Point& D, int From, int To, const auto& Shade)
	{
		if (A.W < 0.05f || B.W < 0.05f || D.W < 0.05f) { return; }
		const float Area = (B.X - A.X) * (D.Y - A.Y) - (D.X - A.X) * (B.Y - A.Y);
		if (std::fabs(Area) < 1e-9f) { return; }
		const int X0 = std::max(0, static_cast<int>(std::ceil(std::min({ A.X, B.X, D.X }) - 0.5f))), X1 = std::min(Wide - 1, static_cast<int>(std::floor(std::max({ A.X, B.X, D.X }) - 0.5f)));
		const int Y0 = std::max(From, static_cast<int>(std::ceil(std::min({ A.Y, B.Y, D.Y }) - 0.5f))), Y1 = std::min(To - 1, static_cast<int>(std::floor(std::max({ A.Y, B.Y, D.Y }) - 0.5f)));
		const float Ia = 1.0f / A.W, Ib = 1.0f / B.W, Id = 1.0f / D.W, Over = 1.0f / Area;
		for (int Y = Y0; Y <= Y1; ++Y)
		{
			for (int X = X0; X <= X1; ++X)
			{
				const float Px = static_cast<float>(X) + 0.5f, Py = static_cast<float>(Y) + 0.5f;
				const float Wa = ((B.X - Px) * (D.Y - Py) - (D.X - Px) * (B.Y - Py)) * Over, Wb = ((D.X - Px) * (A.Y - Py) - (A.X - Px) * (D.Y - Py)) * Over, Wd = 1.0f - Wa - Wb;
				if (Wa < 0.0f || Wb < 0.0f || Wd < 0.0f) { continue; }
				const float Deep = Wa * Ia + Wb * Ib + Wd * Id;
				float& Held = C.Deep[static_cast<size_t>(Y) * Wide + X];
				if (Deep <= Held) { continue; }
				Held = Deep;
				Shade(X, Y, Wa * Ia / Deep, Wb * Ib / Deep, Wd * Id / Deep);
			}
		}
	};

	// Which triangle shows in each point first (as the chip's depth pass), then its light.
	std::vector<int32_t> Shown(static_cast<size_t>(Wide) * High, -1);
	std::vector<float2> Shares(static_cast<size_t>(Wide) * High);
	const int Bands = 32;
	Every(Bands, [&](int Band)
	{
		const int From = High * Band / Bands, To = High * (Band + 1) / Bands;
		for (int R = 0; R < Rows; ++R)
		{
			for (int K = 0; K < Columns; ++K)
			{
				const int32_t I = R * (Columns + 1) + K;
				const int32_t Ids[2][3] = { { I, I + 1, I + Columns + 2 }, { I, I + Columns + 2, I + Columns + 1 } };
				for (int H = 0; H < 2; ++H)
				{
					const Point& A = Points[static_cast<size_t>(Ids[H][0])];
					const Point& B = Points[static_cast<size_t>(Ids[H][1])];
					const Point& D = Points[static_cast<size_t>(Ids[H][2])];
					Fill(A, B, D, From, To, [&](int X, int Y, float, float Wb, float Wd)
					{
						Shown[static_cast<size_t>(Y) * Wide + X] = I * 2 + H;
						Shares[static_cast<size_t>(Y) * Wide + X] = float2(Wb, Wd);
					});
				}
			}
		}
	});

	// The lamps (the engine's: a paint's light is its colour over pi times the lamp; the shine is GGX with Schlick's share).
	const float KeyIs = 7.0f * static_cast<float>(Clouds.Day.Sun * (bNight ? Night.Key : 1.0)), AboveIs = 0.72f * static_cast<float>(bNight ? Night.Fill * Clouds.Day.Above / (0.5 * (1.0 + Clouds.Day.Horizon)) : Clouds.Day.Above / Clouds.Day.Horizon);
	// ("whiter=1": the 6,500 K that sea battles have had since 25 December, a little warmed by the air, where these pictures
	// kept the 4,900 K of the first ones, as the engine whitens it)
	const bool bWhiter = Ask.Of("whiter", 0.0) > 0.0;
	const float3 Key = bNight ? float3(KeyIs * static_cast<float>(Night.KeyTint.R), KeyIs * static_cast<float>(Night.KeyTint.G), KeyIs * static_cast<float>(Night.KeyTint.B)) : float3(KeyIs * (bWhiter ? 1.0f : 1.06f), KeyIs * 0.97f, KeyIs * (bWhiter ? 0.92f : 0.80f));
	auto Lit = [&](const float3& Base, const float3& N, const float3& V, float Roughness, float Specular, float Soft, float Sunlit = 1.0f)
	{
		const float Nl = Sunlit * std::max(N.x * Sun.x + N.y * Sun.y + N.z * Sun.z, 0.0f), Nv = std::max(N.x * V.x + N.y * V.y + N.z * V.z, 0.02f);
		const float3 H = Chip::normalize(Sun + V);
		const float Nh = std::max(N.x * H.x + N.y * H.y + N.z * H.z, 0.0f), Vh = std::max(V.x * H.x + V.y * H.y + V.z * H.z, 0.0f);
		const float A = std::max(Roughness * Roughness, 0.002f), A2 = A * A, Dd = (Nh * Nh * (A2 - 1.0f) + 1.0f);
		const float Dist = A2 / (3.14159f * Dd * Dd), G = 0.5f / std::max(Nl * (Nv * (1 - A) + A) + Nv * (Nl * (1 - A) + A), 1e-4f);
		const float F0 = 0.08f * Specular, Fr = F0 + (std::min(50.0f * F0, 1.0f) - F0) * std::pow(1.0f - Vh, 5.0f); // (as the engine's F_Schlick has it)
		const float Spec = Dist * G * Fr * Nl * (Specular > 0.0f ? 1.0f : 0.0f) * Sunlit;
		// (the sky's own light on a paint: 0.72 of the sky lamp, half the sky at its high colour, half between)
		const float Up = 0.5f + 0.5f * N.z;
		const float3 Dome(AboveIs * Soft * (0.55f * Hi.x + 0.45f * Sky.x) * Up, AboveIs * Soft * (0.55f * Hi.y + 0.45f * Sky.y) * Up, AboveIs * Soft * (0.55f * Hi.z + 0.45f * Sky.z) * Up);
		const float K = Nl / 3.14159f * Sunlit;
		return float3(Base.x * (Key.x * K + Dome.x) + Spec * Key.x, Base.y * (Key.y * K + Dome.y) + Spec * Key.y, Base.z * (Key.z * K + Dome.z) + Spec * Key.z);
	};

	// (the engine's own haze over whatever stands in the picture, as the Mac's log tells it: from 15 km on, 4.32e-5 a metre at
	// the water, thinner by half every 1,700 m up)
	const double Thins = std::max(EyeUp, 1.0) / 1667.0 * std::log(2.0), Air = 4.32e-5 * (1.0 - std::exp(-Thins)) / Thins;
	auto Aired = [&](const float3& Seen, double Off)
	{
		const float K = static_cast<float>(std::exp(-Air * std::max(Off - 15000.0, 0.0)));
		return float3(Sky.x + (Seen.x - Sky.x) * K, Sky.y + (Seen.y - Sky.y) * K, Sky.z + (Seen.z - Sky.z) * K);
	};

	// The sky behind, and the film sky on it.
	Every(High, [&](int Y)
	{
		for (int X = 0; X < Wide; ++X)
		{
			const double Dx = (X + 0.5 - 0.5 * Wide) / Scale, Dy = (0.5 * High - Y - 0.5) / Scale;
			const double Zz = Fz + Dy * Uz, Len = std::sqrt(1.0 + Dx * Dx + Dy * Dy);
			const float El = static_cast<float>(std::asin(std::clamp(Zz / Len, -1.0, 1.0)));
			// (the still's sky: even for some eight degrees up, then falling to its high colour)
			const float K = std::exp(-std::max(El - 0.12f, 0.0f) * 5.0f);
			C.Light[static_cast<size_t>(Y) * Wide + X] = float3(Hi.x * 1.6f + (Sky.x - Hi.x * 1.6f) * K, Hi.y * 1.6f + (Sky.y - Hi.y * 1.6f) * K, Hi.z * 1.6f + (Sky.z - Hi.z * 1.6f) * K);
			if (Clouds.Wide > 0 && Zz > 0.0)
			{
				const double East = Fx + Dx * Rx + Dy * Ux, North = Fy + Dx * Ry + Dy * Uy;
				float3& Behind = C.Light[static_cast<size_t>(Y) * Wide + X];
				Behind = Clouds.Over(Behind, Sky, (By.SunFrom - std::atan2(North, East)) / (2.0 * FleetSwell::Pi), std::asin(Zz / Len) / Deg);
			}
		}
	});

	// The water's light.
	auto RestAt = [&](int32_t Tri, double Px, double Py)
	{
		const int32_t I = Tri / 2;
		const Point& A = Points[static_cast<size_t>(I)];
		const Point& B = Points[static_cast<size_t>((Tri & 1) ? I + Columns + 2 : I + 1)];
		const Point& D = Points[static_cast<size_t>((Tri & 1) ? I + Columns + 1 : I + Columns + 2)];
		const double Area = (static_cast<double>(B.X) - A.X) * (static_cast<double>(D.Y) - A.Y) - (static_cast<double>(D.X) - A.X) * (static_cast<double>(B.Y) - A.Y);
		double Wa = ((B.X - Px) * (D.Y - Py) - (D.X - Px) * (B.Y - Py)) / Area, Wb = ((D.X - Px) * (A.Y - Py) - (A.X - Px) * (D.Y - Py)) / Area, Wd = 1.0 - Wa - Wb;
		Wa /= A.W; Wb /= B.W; Wd /= D.W;
		const double S = 1.0 / (Wa + Wb + Wd);
		return float2(static_cast<float>((A.Rest.x * Wa + B.Rest.x * Wb + D.Rest.x * Wd) * S), static_cast<float>((A.Rest.y * Wa + B.Rest.y * Wb + D.Rest.y * Wd) * S));
	};
	// The stage's whitecaps (M_StageSea's sums, build_content.py's build_stage_sea, near the eye): their picture read twice, each
	// cap breaking in its turn. "caps=1" as the battle has them without the row "seafoam" (faded within 90 m), "caps=2" with it as
	// it was until 25 December, "caps=3" with it as it is (Battle/SeaCaps.h; capnear=, capspan=, capleft=, capeat=, capgives=, capcrisp= try others).
	const int Caps = bStage ? static_cast<int>(Ask.Of("caps", 3.0)) : 0;
	Chip::Picture CapsPicture;
	const double Blows = Told.Wind, Now = bMoment ? Told0.Marks.Now : T;
	auto Knots = [Blows](const double (&Is)[4])
	{
		constexpr double At[4] = { 4.4, 6.7, 9.4, 12.3 };
		for (int K = 1; K < 4; ++K)
		{
			if (Blows <= At[K]) { return Is[K - 1] + (Is[K] - Is[K - 1]) * std::max(Blows - At[K - 1], 0.0) / (At[K] - At[K - 1]); }
		}
		return Is[3];
	};
	const double CapScale = Knots({ 0.8, 1.2, 2.0, 3.0 }) / 1.9, TailLife = Knots({ 0.3, 1.0, 1.6, 2.0 }), CapShare = std::clamp(std::pow(Blows / 7.5, 3.41), 0.03, 4.0);
	if (Caps > 0)
	{
		const int CapsSide = Caps > 2 ? SeaCaps::Side : 512;
		LoadBytes(Caps > 2 ? SeaCaps::Make(CapsSide, 160.0) : SeaFace::MakeFoam(CapsSide, 160.0), CapsSide, true, CapsPicture);
	}
	const float CapNear = static_cast<float>(Ask.Of("capnear", Caps > 2 ? SeaCaps::Near : 400.0)), CapSpan = static_cast<float>(Ask.Of("capspan", Caps > 2 ? SeaCaps::Span : 1100.0)), CapLeft = static_cast<float>(Ask.Of("capleft", Caps > 2 ? SeaCaps::Left : 0.12)), CapEat = static_cast<float>(Ask.Of("capeat", Caps > 2 ? SeaCaps::Lace : 1.0)), CapGives = static_cast<float>(Ask.Of("capgives", Caps > 2 ? SeaCaps::Speck : 0.75)), CapCrisp = static_cast<float>(Ask.Of("capcrisp", Caps > 2 ? SeaCaps::Crisp : 0.0));
	auto CapsAt = [&](const float2& At, const float2& Gx, const float2& Gy, float Off)
	{
		Chip::SeaFoamFns Ink;
		auto Sat = [](float X) { return std::clamp(X, 0.0f, 1.0f); };
		const float Blend = Sat((Off - CapNear) / CapSpan), Close = 1.0f - Blend, Run = static_cast<float>(1.8 * std::sqrt(CapScale)), HeadFade = static_cast<float>(1.2 * std::pow(CapScale, 0.8));
		const float4 Slow = Lace.Grad(At * (1.0f / 640.0f), Gx * (1.0f / 640.0f), Gy * (1.0f / 640.0f));
		float Head = 0.0f, Tail = 0.0f;
		for (int K = 0; K < 2; ++K)
		{
			const double Long = (K ? 190.0 : 160.0) * CapScale, Way = Told.Toward + (K ? 5.0 * Deg : 0.0), Period = K ? 17.0 : 13.0, Slides = (K ? 1.0 : 0.8) * Blows / 7.5;
			const float Cx = static_cast<float>(std::cos(Way) / Long), Cy = static_cast<float>(std::sin(Way) / Long);
			auto Turned = [Cx, Cy](const float2& P) { return float2(P.x * Cx + P.y * Cy, P.y * Cx - P.x * Cy); };
			const float4 Is = CapsPicture.Grad(Turned(At) - float2(static_cast<float>(std::fmod(Now * Slides / Long, 1.0)), 0.0f), Turned(Gx), Turned(Gy));
			const double Turn = Now / Period + Is.y + 4.0 * Slow.w;
			const float Cycle = static_cast<float>((Turn - std::floor(Turn)) * Period), Age = Cycle - Is.z * Run * Close + (Is.w - 0.5f) * 0.3f * Close;
			const float Fresh = Sat(1.0f - (Age - 0.1f - Run * Blend) / HeadFade), Rising = Sat(Cycle * 2.5f), Rank = static_cast<float>(Is.y * 13.37 - std::floor(Is.y * 13.37));
			const float Breaks = Sat((static_cast<float>(CapShare) * 0.64f * (1.0f + (CapLeft - 1.0f) * Blend) - Rank) * 6.0f), FarCover = Sat((Is.x - 0.2f) * 1.25f) * Sat((Is.z / std::max(Is.x, 0.04f) - 0.75f) * 5.0f), Foam = (Is.x + (FarCover - Is.x) * Blend) * Sat(Age * 12.0f) * Breaks;
			const float Mottle = Sat(Is.w * 1.6f - 0.2f), Laced = 1.0f + (Mottle - 1.0f) * Sat(Age / 0.08f) * Close;
			const float Life = static_cast<float>((3.0 + 3.0 * (Is.y * 7.31 - std::floor(Is.y * 7.31))) * TailLife);
			Head = 1.0f - (1.0f - Head) * (1.0f - Foam * Fresh * Rising * Laced * (1.0f + (CapGives - 1.0f) * Blend));
			Tail = 1.0f - (1.0f - Tail) * (1.0f - Foam * Sat(1.0f - Age / Life) * Sat((Age - 0.1f) * 3.3f) * Mottle * 0.5f);
		}
		const float Keep = Caps >= 2 ? 1.0f : 0.3f + 0.7f * Sat((Off - 30.0f) / 60.0f);
		return Ink.Capped(At, Gx, Gy, Head * Keep, Tail * Keep, Caps >= 2 ? Close * CapEat : 0.0f, Close * CapCrisp, Lace);
	};
	const float Gleams = static_cast<float>(Ask.Of("gleams", 0.38));
	const StageSea::Set Made = StageSea::Given(Told.Wind, Told.Toward, float3(Sky.x * Gleams, Sky.y * Gleams, Sky.z * Gleams), std::asin(std::clamp(static_cast<double>(Sun.z), -1.0, 1.0)));
	Chip::Picture Ripples;
	if (bStage)
	{
		LoadBytes(StageSea::Ripples(), StageSea::Side, true, Ripples);
	}
	// (what the Mac's pictures of 24 December, off Samar, still want on those sums: a paint less blue, and the sky on the water at
	// under half of what the battle says it gives it; the oil has that same sky)
	const float Tint[3] = { static_cast<float>(Ask.Of("tintred", 1.5)), static_cast<float>(Ask.Of("tintgreen", 1.25)), static_cast<float>(Ask.Of("tintblue", 0.9)) };
	const float Echo = static_cast<float>(Ask.Of("echo", 0.22)), EchoFalls = static_cast<float>(Ask.Of("echofalls", 5.0));
	const float Tone[3] = { static_cast<float>(Ask.Of("tonered", 1.0)), static_cast<float>(Ask.Of("tonegreen", 1.35)), static_cast<float>(Ask.Of("toneblue", 1.35)) };
	std::atomic<long long> White{ 0 }, Count{ 0 };
	Every(High, [&](int Y)
	{
		double Whites = 0.0;
		long long Seen = 0;
		for (int X = 0; X < Wide; ++X)
		{
			const size_t K = static_cast<size_t>(Y) * Wide + X;
			if (Shown[K] < 0) { continue; }
			const int32_t Tri = Shown[K], I = Tri / 2;
			const Point& A = Points[static_cast<size_t>(I)];
			const Point& B = Points[static_cast<size_t>((Tri & 1) ? I + Columns + 2 : I + 1)];
			const Point& D = Points[static_cast<size_t>((Tri & 1) ? I + Columns + 1 : I + Columns + 2)];
			const float Wb = Shares[K].x, Wd = Shares[K].y, Wa = 1.0f - Wb - Wd;
			const float3 At = A.At * Wa + B.At * Wb + D.At * Wd;
			const float2 Rest = A.Rest * Wa + B.Rest * Wb + D.Rest * Wd;
			// (a picture point is drawn over its whole width: the readings' widths are the full picture's, not the finer raster's)
			const float2 Gx = (RestAt(Tri, X + 1.5, Y + 0.5) - Rest) * 1.0f, Gy = (RestAt(Tri, X + 0.5, Y + 1.5) - Rest) * 1.0f;
			float3 V(-At.x, -At.y, static_cast<float>(EyeUp) - At.z);
			const float Off = std::sqrt(V.x * V.x + V.y * V.y + V.z * V.z);
			V = V * (1.0f / Off);
			float3 Base, Glow, N;
			float3 Finish;
			float2 Said;
			Fns.Water(Rest, float2(At.x, At.y), At.z, Gx, Gy, V, Off, Num(FN::Turn0), Num(FN::Turn1), Num(FN::Per0), Num(FN::Per1), Num(FN::Foam), Num(FN::Slope), Num(FN::Wind), Num(FN::Sky), Num(FN::High), Num(FN::Deep), Num(FN::Haze),
				Num(FN::Sun), Num(FN::Win0), Num(FN::Win1), Num(FN::Lift), Num(FN::Kept), Num(FN::Lain), Num(FN::Fire0), Num(FN::Fire1), Num(FN::Fire2), Num(FN::Fire3), Num(FN::Fires), Num(FN::Deeps), Num(FN::Ship0), Num(FN::Ship1), Num(FN::Ship2), Num(FN::Ship3), Num(FN::Beams), Num(FN::Tops), Lean[0], Lean[1], Lean[2], Lean[3], Lace, Mark0, Mark1, Shape0, Shape1, Base, Glow, N, Finish, Said);
			float3 Seen2 = Lit(Base, N, V, Finish.x, Finish.y, Finish.z) + Glow;
			if (bStage) { Seen2 = float3(Seen2.x * Tone[0], Seen2.y * Tone[1], Seen2.z * Tone[2]); }
			if (bMade)
			{
				const StageSea::Seen Is = StageSea::Water(Made, float2(At.x + static_cast<float>(EyeX), At.y + static_cast<float>(EyeY)), Gx, Gy, V, Off, Now, Ripples);
				// (and the engine's own mirror of the sky's lamp, which the oil, unlit, has none of: the sky where each face throws the eye)
				const float Nv = std::clamp(Is.Up.x * V.x + Is.Up.y * V.y + Is.Up.z * V.z, 0.0f, 1.0f), F0 = 0.08f * Is.Specular;
				const float Gives = (F0 + (std::max(1.0f - Is.Rough, F0) - F0) * std::pow(1.0f - Nv, 5.0f)) * Echo, High2 = std::max(2.0f * Nv * Is.Up.z - V.z, 0.0f), K2 = std::exp(-High2 * EchoFalls);
				Seen2 = Lit(float3(Is.Paint.x * Tint[0], Is.Paint.y * Tint[1], Is.Paint.z * Tint[2]), Is.Up, V, Is.Rough, Is.Specular, 1.0f) + Is.Glow + float3(Hi.x + (Sky.x - Hi.x) * K2, Hi.y + (Sky.y - Hi.y) * K2, Hi.z + (Sky.z - Hi.z) * K2) * Gives;
			}
			if (Caps > 0)
			{
				const float2 Cap = CapsAt(float2(At.x + static_cast<float>(EyeX), At.y + static_cast<float>(EyeY)), Gx, Gy, Off);
				const float Faint = Cap.y * 0.4f, Froths = 1.0f - (1.0f - Cap.x) * (1.0f - 0.8f * Faint);
				const float3 Paint = float3(0.50f, 0.62f, 0.62f) * (Faint * (1.0f - Cap.x)) + float3(0.79f, 0.81f, 0.82f) * Cap.x;
				Seen2 = Seen2 * (1.0f - Froths) + Lit(Paint, float3(0.0f, 0.0f, 1.0f), V, 0.6f, 0.0f, 1.0f);
			}
			C.Light[K] = Aired(Seen2, Off);
			Whites += Said.x;
			++Seen;
		}
		White += static_cast<long long>(Whites * 1000.0);
		Count += Seen;
	});
	// "plates=1": the ships' clean paint on its plating, the row "shipplates".
	const float Plates = static_cast<float>(Ask.Of("plates", 0.0));
	// "sealight=1": the sea's light on her and the wet along her waterline, the row "shipsealight"; "seanow=" the second of it.
	const float SeaLit = static_cast<float>(Ask.Of("sealight", 0.0)), SeaNow = static_cast<float>(Ask.Of("seanow", 3.0));
	// The ship, over the water she stands before (each point's own light). "shadows=1": and the shadows of the ship asked for and
	// of her men on them both, the sun's own view of them on a square of 8,192 points (a point of it is 3 cm on the longest ship).
	constexpr int SunSide = 8192;
	struct SunsView
	{
		std::vector<float> Near;
		float3 A, B;
		float X0 = 0.0f, Y0 = 0.0f, Per = 1.0f;
		bool bOn = false;
	} Shade;
	auto Placed0 = [&](const Stood& One, std::vector<Point>& Of)
	{
		const double Cx = std::cos(One.Way), Cy = std::sin(One.Way);
		Of.resize(One.Of->Corners.size());
		for (size_t I = 0; I < Of.size(); ++I)
		{
			const Hull::Corner& C2 = One.Of->Corners[I];
			Of[I].At = float3(static_cast<float>(One.X - EyeX + C2.At.x * Cx + C2.At.y * Cy), static_cast<float>(One.Y - EyeY + C2.At.x * Cy - C2.At.y * Cx), C2.At.z + static_cast<float>(One.Z));
		}
	};
	if (bShip && Ask.Of("shadows", 0.0) > 0.0)
	{
		Shade.A = Chip::normalize(float3(-Sun.y, Sun.x, 0.0f));
		Shade.B = float3(Sun.y * Shade.A.z - Sun.z * Shade.A.y, Sun.z * Shade.A.x - Sun.x * Shade.A.z, Sun.x * Shade.A.y - Sun.y * Shade.A.x);
		auto Along = [](const float3& P, const float3& Q) { return P.x * Q.x + P.y * Q.y + P.z * Q.z; };
		std::vector<std::vector<Point>> All2(Afloat.Index.empty() ? 1 : 2);
		float Lo[2] = { 1e9f, 1e9f }, Hi2[2] = { -1e9f, -1e9f };
		for (size_t S = 0; S < All2.size(); ++S)
		{
			Placed0(Standing[S], All2[S]);
			for (Point& P : All2[S])
			{
				P.X = Along(P.At, Shade.A);
				P.Y = Along(P.At, Shade.B);
				P.W = Along(P.At, Sun);
				Lo[0] = std::min(Lo[0], P.X); Hi2[0] = std::max(Hi2[0], P.X);
				Lo[1] = std::min(Lo[1], P.Y); Hi2[1] = std::max(Hi2[1], P.Y);
			}
		}
		Shade.X0 = Lo[0];
		Shade.Y0 = Lo[1];
		Shade.Per = static_cast<float>(SunSide - 2) / std::max({ Hi2[0] - Lo[0], Hi2[1] - Lo[1], 1.0f });
		Shade.Near.assign(static_cast<size_t>(SunSide) * SunSide, -1e9f);
		Every(32, [&](int Band)
		{
			const int From = SunSide * Band / 32, To = SunSide * (Band + 1) / 32;
			for (size_t S = 0; S < All2.size(); ++S)
			{
				const std::vector<uint32_t>& Index = Standing[S].Of->Index;
				for (size_t K = 0; K + 2 < Index.size(); K += 3)
				{
					const Point &P = All2[S][Index[K]], &Q = All2[S][Index[K + 1]], &R = All2[S][Index[K + 2]];
					const float Px = (P.X - Lo[0]) * Shade.Per, Py = (P.Y - Lo[1]) * Shade.Per, Qx = (Q.X - Lo[0]) * Shade.Per, Qy = (Q.Y - Lo[1]) * Shade.Per, Ox = (R.X - Lo[0]) * Shade.Per, Oy = (R.Y - Lo[1]) * Shade.Per;
					const int Y0 = std::max(From, static_cast<int>(std::ceil(std::min({ Py, Qy, Oy }) - 0.5f))), Y1 = std::min(To - 1, static_cast<int>(std::floor(std::max({ Py, Qy, Oy }) - 0.5f)));
					const float Area = (Qx - Px) * (Oy - Py) - (Ox - Px) * (Qy - Py);
					if (Y0 > Y1 || std::fabs(Area) < 1e-9f) { continue; }
					const int X0 = std::max(0, static_cast<int>(std::ceil(std::min({ Px, Qx, Ox }) - 0.5f))), X1 = std::min(SunSide - 1, static_cast<int>(std::floor(std::max({ Px, Qx, Ox }) - 0.5f)));
					for (int Y = Y0; Y <= Y1; ++Y)
					{
						for (int X = X0; X <= X1; ++X)
						{
							const float Sx = static_cast<float>(X) + 0.5f, Sy = static_cast<float>(Y) + 0.5f;
							const float Wa = ((Qx - Sx) * (Oy - Sy) - (Ox - Sx) * (Qy - Sy)) / Area, Wb = ((Ox - Sx) * (Py - Sy) - (Px - Sx) * (Oy - Sy)) / Area, Wd = 1.0f - Wa - Wb;
							if (Wa < 0.0f || Wb < 0.0f || Wd < 0.0f) { continue; }
							float& Held = Shade.Near[static_cast<size_t>(Y) * SunSide + X];
							Held = std::max(Held, Wa * P.W + Wb * Q.W + Wd * R.W);
						}
					}
				}
			}
		});
		Shade.bOn = true;
	}
	auto Sunlit = [&](const float3& At, const float3& N)
	{
		if (!Shade.bOn) { return 1.0f; }
		// (a little off the plate it lies on, so that a plate does not shade itself: the further, the more it slants from the sun,
		// for there the points asked round it lie deeper than it does; without that such a wall shows stripes and rows of dashes)
		const float Face = N.x * Sun.x + N.y * Sun.y + N.z * Sun.z;
		const float3 P = At + N * (0.02f + 2.9f / Shade.Per * std::sqrt(std::max(0.0f, 1.0f - Face * Face)));
		const float X = (P.x * Shade.A.x + P.y * Shade.A.y + P.z * Shade.A.z - Shade.X0) * Shade.Per, Y = (P.x * Shade.B.x + P.y * Shade.B.y + P.z * Shade.B.z - Shade.Y0) * Shade.Per;
		const float Deep = P.x * Sun.x + P.y * Sun.y + P.z * Sun.z + 0.06f;
		float Lit2 = 0.0f;
		for (int J = -1; J <= 1; ++J)
		{
			for (int I = -1; I <= 1; ++I)
			{
				const int Xi = static_cast<int>(X) + I, Yi = static_cast<int>(Y) + J;
				Lit2 += Xi < 0 || Yi < 0 || Xi >= SunSide || Yi >= SunSide || Shade.Near[static_cast<size_t>(Yi) * SunSide + Xi] <= Deep ? 1.0f / 9.0f : 0.0f;
			}
		}
		return Lit2;
	};
	for (const Stood& One : Standing)
	{
		const bool bShaded = &One - Standing.data() < (Afloat.Index.empty() ? 1 : 2);
		const double Cx = std::cos(One.Way), Cy = std::sin(One.Way);
		const Hull& Built = *One.Of;
		std::vector<Point> Of(Built.Corners.size());
		for (size_t I = 0; I < Of.size(); ++I)
		{
			const Hull::Corner& C2 = Built.Corners[I];
			Of[I].At = float3(static_cast<float>(One.X - EyeX + C2.At.x * Cx + C2.At.y * Cy), static_cast<float>(One.Y - EyeY + C2.At.x * Cy - C2.At.y * Cx), C2.At.z + static_cast<float>(One.Z));
			Of[I].Facing = float3(static_cast<float>(C2.Facing.x * Cx + C2.Facing.y * Cy), static_cast<float>(C2.Facing.x * Cy - C2.Facing.y * Cx), C2.Facing.z);
			Of[I].Paint = C2.Paint;
			See(Of[I]);
		}
		const ShipPlateCore::Laid& Laid = ShipPlateCore::Of(Built.Name);
		const double Keys[3] = { SeaLit * Key.x, SeaLit * Key.y, SeaLit * Key.z };
		const ShipSeaCore::Four HerLight = ShipSeaCore::LightOf(Keys, Sun.z, Built.Name), HerGlow = ShipSeaCore::GlowOf(Keys, Sun.z, Built.Beam);
		const ShipPlateCore::Four HerPlates = ShipPlateCore::PlatesOf(Laid, Plates, Built.Long), HerStrakes = ShipPlateCore::StrakesOf(Laid);
		Every(Bands, [&](int Band)
		{
			const int From = High * Band / Bands, To = High * (Band + 1) / Bands;
			for (size_t K = 0; K + 2 < Built.Index.size(); K += 3)
			{
				const Point& A = Of[Built.Index[K]];
				const Point& B = Of[Built.Index[K + 1]];
				const Point& D = Of[Built.Index[K + 2]];
				Fill(A, B, D, From, To, [&](int X, int Y, float Wa, float Wb, float Wd)
				{
					const float3 At = A.At * Wa + B.At * Wb + D.At * Wd;
					float3 V(-At.x, -At.y, static_cast<float>(EyeUp) - At.z);
					V = Chip::normalize(V);
					float3 N = Chip::normalize(A.Facing * Wa + B.Facing * Wb + D.Facing * Wd);
					if (N.x * V.x + N.y * V.y + N.z * V.z < 0.0f) { N = N * -1.0f; }
					const float3 Clean = A.Paint * Wa + B.Paint * Wb + D.Paint * Wd;
					float Coat[3] = { Clean.x, Clean.y, Clean.z }, Finish[2] = { 0.6f, 0.4f };
					const Hull::Corner& First = Built.Corners[Built.Index[K]];
					const Hull::Corner& Second = Built.Corners[Built.Index[K + 1]];
					const Hull::Corner& Third = Built.Corners[Built.Index[K + 2]];
					const float SunOn = bShaded ? Sunlit(At, N) : 1.0f; // (by her side as it is built, before the plating leans it)
					if (Plates > 0.0f)
					{
						// (where the point beside it and the one under it lie on her, over a whole point of the picture)
						auto RestBy = [&](double Px, double Py)
						{
							const double Area = (static_cast<double>(B.X) - A.X) * (static_cast<double>(D.Y) - A.Y) - (static_cast<double>(D.X) - A.X) * (static_cast<double>(B.Y) - A.Y);
							double Qa = ((B.X - Px) * (D.Y - Py) - (D.X - Px) * (B.Y - Py)) / Area, Qb = ((D.X - Px) * (A.Y - Py) - (A.X - Px) * (D.Y - Py)) / Area, Qd = 1.0 - Qa - Qb;
							Qa /= A.W; Qb /= B.W; Qd /= D.W;
							const double Sum = Qa + Qb + Qd;
							return First.Rest * static_cast<float>(Qa / Sum) + Second.Rest * static_cast<float>(Qb / Sum) + Third.Rest * static_cast<float>(Qd / Sum);
						};
						const float3 Rest = First.Rest * Wa + Second.Rest * Wb + Third.Rest * Wd, Faces = Chip::normalize(First.RestFacing * Wa + Second.RestFacing * Wb + Third.RestFacing * Wd);
						const float3 Dx = RestBy(X + 0.5 + Super, Y + 0.5) - Rest, Dy = RestBy(X + 0.5, Y + 0.5 + Super) - Rest;
						const float Point3 = 0.1f * static_cast<float>(Super) * std::sqrt(At.x * At.x + At.y * At.y + (static_cast<float>(EyeUp) - At.z) * (static_cast<float>(EyeUp) - At.z)) / static_cast<float>(Scale);
						const float Foot[3] = { std::max(std::hypot(Dx.x, Dy.x), Point3), std::max(std::hypot(Dx.y, Dy.y), Point3), std::max(std::hypot(Dx.z, Dy.z), Point3) };
						const int Piece = (First.Group + 1) / 2;
						const Hull::Turret* House = Piece > 0 && static_cast<size_t>(Piece) <= Built.Turrets.size() ? &Built.Turrets[static_cast<size_t>(Piece) - 1] : nullptr;
						float Leans[3] = { 0.0f, 0.0f, 0.0f };
						ScarInk::Plate({ Rest.x - static_cast<float>(House ? House->Pivot[0] : 0.0), Rest.y - static_cast<float>(House ? House->Pivot[1] : 0.0), Rest.z }, { Faces.x, Faces.y, Faces.z }, Foot, Coat, Finish, Leans, First.Kind, Piece, HerPlates, HerStrakes);
						// (from her own frame into the picture's: a turret's first turned as it is trained)
						const float Turns = House && std::hypot(First.RestFacing.x, First.RestFacing.y) > 0.3f ? std::atan2(First.Facing.y, First.Facing.x) - std::atan2(First.RestFacing.y, First.RestFacing.x) : 0.0f;
						const float Lx = Leans[0] * std::cos(Turns) - Leans[1] * std::sin(Turns), Ly = Leans[0] * std::sin(Turns) + Leans[1] * std::cos(Turns);
						N = Chip::normalize(N + float3(static_cast<float>(Lx * Cx + Ly * Cy), static_cast<float>(Lx * Cy - Ly * Cx), Leans[2]));
					}
					float Gives[3] = { 0.0f, 0.0f, 0.0f };
					if (SeaLit > 0.0f)
					{
						const float3 Here = First.At * Wa + Second.At * Wb + Third.At * Wd;
						const float Far = std::sqrt(At.x * At.x + At.y * At.y + (static_cast<float>(EyeUp) - At.z) * (static_cast<float>(EyeUp) - At.z));
						ScarInk::Sea({ Here.x, Here.y, Here.z }, { static_cast<float>(N.x * Cx + N.y * Cy), static_cast<float>(N.x * Cy - N.y * Cx), N.z }, { static_cast<float>(Sun.x * Cx + Sun.y * Cy), static_cast<float>(Sun.x * Cy - Sun.y * Cx), Sun.z },
							Coat, Finish, Gives, First.Kind, Far / static_cast<float>(Scale), 0.5f * Built.Long, HerLight, HerGlow, SeaNow);
					}
					if (One.Scars && First.Group == 0)
					{
						const float3 Rest = First.Rest * Wa + Second.Rest * Wb + Third.Rest * Wd, Faces = First.RestFacing * Wa + Second.RestFacing * Wb + Third.RestFacing * Wd;
						const float Far = std::sqrt(At.x * At.x + At.y * At.y + (static_cast<float>(EyeUp) - At.z) * (static_cast<float>(EyeUp) - At.z));
						ScarInk::Lay({ Rest.x, Rest.y, Rest.z }, { Faces.x, Faces.y, Faces.z }, Coat, Finish, First.Kind, Far / static_cast<float>(Scale), 0, *One.Scars);
					}
					C.Light[static_cast<size_t>(Y) * Wide + X] = Lit(float3(Coat[0], Coat[1], Coat[2]), N, V, Finish[0], Finish[1], 1.0f, SunOn) + float3(Coat[0] * Gives[0], Coat[1] * Gives[1], Coat[2] * Gives[2]);
				});
			}
		});
	}
	// What lies on the stage's sea in sheets, triangle after triangle as each has them: Shade is told where the point lies, how that
	// runs across the picture, and which three of the sheet's points it is made of in which shares; it hands back its light and how
	// much of what is under it that hides.
	auto LaySheet = [&](const std::vector<Point>& Of, const std::vector<int32_t>& Order, const auto& Shade)
	{
		Every(High / 8, [&](int Band)
		{
			const int From = Band * 8, To = Band == High / 8 - 1 ? High : From + 8;
			for (size_t K = 0; K + 2 < Order.size(); K += 3)
			{
				const size_t Ia = static_cast<size_t>(Order[K]), Ib = static_cast<size_t>(Order[K + 1]), Id = static_cast<size_t>(Order[K + 2]);
				const Point &A = Of[Ia], &B = Of[Ib], &D = Of[Id];
				if (A.W < 0.05f || B.W < 0.05f || D.W < 0.05f) { continue; }
				const int Y0 = std::max(From, static_cast<int>(std::ceil(std::min({ A.Y, B.Y, D.Y }) - 0.5f))), Y1 = std::min(To - 1, static_cast<int>(std::floor(std::max({ A.Y, B.Y, D.Y }) - 0.5f)));
				if (Y0 > Y1) { continue; }
				const double Area = (static_cast<double>(B.X) - A.X) * (static_cast<double>(D.Y) - A.Y) - (static_cast<double>(D.X) - A.X) * (static_cast<double>(B.Y) - A.Y);
				if (std::fabs(Area) < 1e-7) { continue; }
				const int X0 = std::max(0, static_cast<int>(std::ceil(std::min({ A.X, B.X, D.X }) - 0.5f))), X1 = std::min(Wide - 1, static_cast<int>(std::floor(std::max({ A.X, B.X, D.X }) - 0.5f)));
				struct Share { double A, B, D, Deep; };
				auto Shares2 = [&](double Px, double Py)
				{
					const double Wa = ((B.X - Px) * (D.Y - Py) - (D.X - Px) * (B.Y - Py)) / Area, Wb = ((D.X - Px) * (A.Y - Py) - (A.X - Px) * (D.Y - Py)) / Area, Wd = 1.0 - Wa - Wb;
					return Share{ Wa, Wb, Wd, Wa / A.W + Wb / B.W + Wd / D.W };
				};
				auto Placed = [&](double Px, double Py)
				{
					const Share S = Shares2(Px, Py);
					const double Qa = S.A / A.W / S.Deep, Qb = S.B / B.W / S.Deep, Qd = S.D / D.W / S.Deep;
					return float2(static_cast<float>(A.At.x * Qa + B.At.x * Qb + D.At.x * Qd + EyeX), static_cast<float>(A.At.y * Qa + B.At.y * Qb + D.At.y * Qd + EyeY));
				};
				for (int Y = Y0; Y <= Y1; ++Y)
				{
					for (int X = X0; X <= X1; ++X)
					{
						const Share S = Shares2(X + 0.5, Y + 0.5);
						// (each point once: the edge two triangles share is the one's it lies to the left of or over)
						auto In = [](double W, const Point& P, const Point& Q, bool bTurn) { return W > 0.0 || (W == 0.0 && ((P.Y == Q.Y) ? (P.X > Q.X) != bTurn : (P.Y > Q.Y) != bTurn)); };
						const bool bTurn = Area < 0.0;
						if (!In(S.A, B, D, bTurn) || !In(S.B, D, A, bTurn) || !In(S.D, A, B, bTurn)) { continue; }
						const size_t At = static_cast<size_t>(Y) * Wide + X;
						if (S.Deep < C.Deep[At]) { continue; }
						const float Qa = static_cast<float>(S.A / A.W / S.Deep), Qb = static_cast<float>(S.B / B.W / S.Deep), Qd = 1.0f - Qa - Qb;
						const float2 Here = Placed(X + 0.5, Y + 0.5), Gx = Placed(X + 1.5, Y + 0.5) - Here, Gy = Placed(X + 0.5, Y + 1.5) - Here;
						float Hides = 0.0f;
						const float3 Shows = Shade(Here, Gx, Gy, Ia, Ib, Id, Qa, Qb, Qd, Hides);
						const float Off = std::sqrt((Here.x - static_cast<float>(EyeX)) * (Here.x - static_cast<float>(EyeX)) + (Here.y - static_cast<float>(EyeY)) * (Here.y - static_cast<float>(EyeY)));
						C.Light[At] = C.Light[At] * (1.0f - Hides) + Aired(Shows, Off) * Hides;
					}
				}
			}
		});
	};
	// The oil on it, under the foam (SeaOilInk.inl).
	if (bStage && !Sheet.Points.empty())
	{
		std::vector<Point> Of(Sheet.Points.size());
		for (size_t I = 0; I < Of.size(); ++I)
		{
			Of[I].At = float3(static_cast<float>(Sheet.Points[I].X - EyeX), static_cast<float>(Sheet.Points[I].Y - EyeY), static_cast<float>(SeaOil::Level));
			See(Of[I]);
		}
		Chip::SeaOilFns Ink;
		const float3 Winds(static_cast<float>(std::cos(Told.Toward)), static_cast<float>(std::sin(Told.Toward)), static_cast<float>(Told.Wind / 8.0));
		const float Shines = static_cast<float>(Ask.Of("glare", 1.0) * Unlit);
		LaySheet(Of, Sheet.Index, [&](const float2& Here, const float2& Gx, const float2& Gy, size_t Ia, size_t Ib, size_t Id, float Qa, float Qb, float Qd, float& Hides)
		{
			const SeaOil::Point &Sa = Sheet.Points[Ia], &Sb = Sheet.Points[Ib], &Sd = Sheet.Points[Id];
			auto Mean = [&](float SeaOil::Point::* What) { return Sa.*What * Qa + Sb.*What * Qb + Sd.*What * Qd; };
			const float3 ToEye = Chip::normalize(float3(static_cast<float>(EyeX) - Here.x, static_cast<float>(EyeY) - Here.y, static_cast<float>(EyeUp)));
			const float Off = std::sqrt((static_cast<float>(EyeX) - Here.x) * (static_cast<float>(EyeX) - Here.x) + (static_cast<float>(EyeY) - Here.y) * (static_cast<float>(EyeY) - Here.y) + static_cast<float>(EyeUp * EyeUp));
			return Ink.Lay(Here, Gx, Gy, float4(Mean(&SeaOil::Point::Thick), Mean(&SeaOil::Point::Thin), Mean(&SeaOil::Point::Old), 1.0f), ToEye, Sun, Winds, static_cast<float>(Now), Made.Sky, Made.High, float3(1.0f, 0.93f, 0.82f) * Shines,
				float4(Made.Tilts.x, Made.Tilts.y, Made.Tilts.z, StageSea::Keeps(Off)), Made.Waves[0], Made.Waves[1], Made.Waves[2], Made.Waves[3], Made.Waves[4], Made.Waves[5], Lace, Ripples, Hides);
		});
	}
	// The ships' foam on it (Battle/SeaFoam, SeaFoamInk.inl).
	if (bStage)
	{
		SeaFoam::Look Eye2;
		Eye2.EyeX = EyeX;
		Eye2.EyeY = EyeY;
		Eye2.EyeZ = EyeUp;
		Eye2.WayX = Fx;
		Eye2.WayY = Fy;
		Eye2.WayZ = Fz;
		Eye2.HalfWide = HalfWide;
		Eye2.SunX = Sun.x;
		Eye2.SunY = Sun.y;
		Eye2.SunZ = Sun.z;
		SeaFoam::Sheet Sheet;
		const auto Began = std::chrono::steady_clock::now();
		SeaFoam::Lay(Foamed, Eye2, Sheet);
		for (SeaFoam::Point& P : Sheet.Points)
		{
			// (in thick oil little of a wake's foam is left: as ASeaBattle::LayFoam has it)
			const float Left = Oiled.Any() ? static_cast<float>(1.0 - 0.9 * Oiled.ThickAt(P.X, P.Y)) : 1.0f;
			P.Fresh *= 0.4f + 0.6f * Left;
			P.Old *= Left;
			P.Water *= Left;
		}
		std::printf("foam: %zu points, %zu triangles, %.2f ms\n", Sheet.Points.size(), Sheet.Index.size() / 3, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count());
		std::vector<Point> Of(Sheet.Points.size());
		for (size_t I = 0; I < Of.size(); ++I)
		{
			Of[I].At = float3(static_cast<float>(Sheet.Points[I].X - EyeX), static_cast<float>(Sheet.Points[I].Y - EyeY), Sheet.Points[I].Z);
			See(Of[I]);
		}
		Chip::SeaFoamFns Ink;
		const float White2 = static_cast<float>(Ask.Of("froth", 0.85 * 1.15) * Unlit), Aside = static_cast<float>(Ask.Of("spread", 1.0));
		const float3 Froth = FoamWhite * White2, Mirrors(Sky.x, Sky.y, Sky.z), Own(Sky.x * 0.007f, Sky.y * 0.018f, Sky.z * 0.022f);
		LaySheet(Of, Sheet.Index, [&](const float2& Here, const float2& Gx, const float2& Gy, size_t Ia, size_t Ib, size_t Id, float Qa, float Qb, float Qd, float& Hides)
		{
			const SeaFoam::Point &Sa = Sheet.Points[Ia], &Sb = Sheet.Points[Ib], &Sd = Sheet.Points[Id];
			auto Mean = [&](float SeaFoam::Point::* What) { return Sa.*What * Qa + Sb.*What * Qb + Sd.*What * Qd; };
			// (the pattern's place: this one and what the point says it lies aside, and how that runs across the picture)
			const Point &A = Of[Ia], &B = Of[Ib], &D = Of[Id];
			const float Area = (B.X - A.X) * (D.Y - A.Y) - (D.X - A.X) * (B.Y - A.Y), Whole2 = Aside / Area;
			const float2 E = float2(Sb.AsideX - Sa.AsideX, Sb.AsideY - Sa.AsideY), F = float2(Sd.AsideX - Sa.AsideX, Sd.AsideY - Sa.AsideY);
			const float2 Lies = Here + float2(Mean(&SeaFoam::Point::AsideX), Mean(&SeaFoam::Point::AsideY)) * Aside;
			const float2 Lx = Gx + (E * (D.Y - A.Y) - F * (B.Y - A.Y)) * Whole2, Ly = Gy + (F * (B.X - A.X) - E * (D.X - A.X)) * Whole2;
			return Ink.Lay(Lies, Lx, Ly, float4(Mean(&SeaFoam::Point::Fresh), Mean(&SeaFoam::Point::Old), Mean(&SeaFoam::Point::Water), 1.0f), float2(Mean(&SeaFoam::Point::Sky), Mean(&SeaFoam::Point::Lit)), Froth, Mirrors, Own, Lace, Hides);
		});
	}
	// The water on her plating (Battle/HullWash, HullWashInk.inl).
	if (bShip && bRides && Sided.bGood && Ask.Of("plating", 1.0) > 0.0)
	{
		HullWash::Sheet Water;
		const double Right2 = Sun.x * std::sin(Head) - Sun.y * std::cos(Head), Ahead2 = Sun.x * std::cos(Head) + Sun.y * std::sin(Head);
		const auto Began = std::chrono::steady_clock::now();
		HullWash::Lay(Rides, Sided, { Ahead2, Right2, Sun.z }, Water);
		for (int Hand = 0; Hand < 2; ++Hand)
		{
			double Tall = 0.0, Sum = 0.0;
			for (int K = 0; K < HullSea::Places; ++K)
			{
				const HullSea::Side& S = Rides.Sides[Hand];
				Tall = std::max(Tall, static_cast<double>(S.White[K] * (S.Climb[K] - S.Lies[K])));
				Sum += S.White[K] * std::max(S.Climb[K] - S.Lies[K], 0.0f) / HullSea::Places;
			}
			std::printf("thrown up her %s side: %.2f m of white at the most, %.2f on the mean\n", Hand ? "starboard" : "port", Tall, Sum);
		}
		std::printf("plating: %.3f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count());
		if (Water.bAny)
		{
			std::vector<Point> Of(Water.Points.size());
			std::vector<float2> Flow(Of.size()), Plate(Of.size());
			for (size_t I = 0; I < Of.size(); ++I)
			{
				const HullWash::Point& P = Water.Points[I];
				const float3 In = Carried(float3(P.Ahead, P.Right, P.Up), true);
				Of[I].At = float3(static_cast<float>(ShipX - EyeX + In.x * std::cos(Head) + In.y * std::sin(Head)), static_cast<float>(ShipY - EyeY + In.x * std::sin(Head) - In.y * std::cos(Head)), In.z);
				See(Of[I]);
				Flow[I] = float2(P.Aft - Water.Ran, P.FlowV);
				Plate[I] = float2(P.Aft, P.HullV);
			}
			Chip::HullWashFns Ink;
			const float White2 = static_cast<float>(Ask.Of("froth", 0.85 * 1.15) * Unlit);
			const float3 Froth = FoamWhite * White2, Mirrors(Sky.x, Sky.y, Sky.z), Own(Sky.x * 0.007f, Sky.y * 0.018f, Sky.z * 0.022f);
			LaySheet(Of, HullWash::Order(), [&](const float2&, const float2&, const float2&, size_t Ia, size_t Ib, size_t Id, float Qa, float Qb, float Qd, float& Hides)
			{
				const HullWash::Point &Sa = Water.Points[Ia], &Sb = Water.Points[Ib], &Sd = Water.Points[Id];
				auto Mean = [&](float HullWash::Point::* What) { return Sa.*What * Qa + Sb.*What * Qb + Sd.*What * Qd; };
				// (how her plating's two ways run across the picture: over the whole triangle alike)
				const Point &A = Of[Ia], &B = Of[Ib], &D = Of[Id];
				const float Area = (B.X - A.X) * (D.Y - A.Y) - (D.X - A.X) * (B.Y - A.Y);
				auto Run = [&](const std::vector<float2>& V, float2& Gx, float2& Gy)
				{
					const float2 E = V[Ib] - V[Ia], F = V[Id] - V[Ia];
					Gx = (E * (D.Y - A.Y) - F * (B.Y - A.Y)) * (1.0f / Area);
					Gy = (F * (B.X - A.X) - E * (D.X - A.X)) * (1.0f / Area);
				};
				float2 Fx2, Fy2, Hx2, Hy2;
				Run(Flow, Fx2, Fy2);
				Run(Plate, Hx2, Hy2);
				return Ink.Lay(Flow[Ia] * Qa + Flow[Ib] * Qb + Flow[Id] * Qd, Fx2, Fy2, Plate[Ia] * Qa + Plate[Ib] * Qb + Plate[Id] * Qd, Hx2, Hy2,
					float4(Mean(&HullWash::Point::White), Mean(&HullWash::Point::Runs), Mean(&HullWash::Point::Film), 1.0f), float2(Mean(&HullWash::Point::Sky), Mean(&HullWash::Point::Lit)), Froth, Mirrors, Own, Lace, Hides);
			});
		}
	}
	// The fires, flames and smoke, as the game lays them: over whatever stands behind them, far to near.
	if ((!Fires.empty() || bGuns || bSides || Light > 0.0 || Ask.Of("aa", 0.0) > 0.0 || !Shells.empty() || !Flak.empty() || !Bursts.empty() || Whole >= 0.0) && Ask.Of("flames", 1.0) > 0.0)
	{
		using TheaterFx::Vec;
		TheaterFx::Battle::View Eye;
		Eye.Eye = Vec(EyeY, EyeX, EyeUp);
		Eye.Forward = Vec(Fy, Fx, Fz);
		Eye.Right = Vec(Ry, Rx, 0.0);
		Eye.Up = Vec(Uy, Ux, Uz);
		Eye.PixelsPerRadian = Scale / Super;
		Eye.HalfAcross = std::tan(HalfWide);
		Eye.HalfUp = std::tan(HalfHigh);
		Eye.Sun = Vec(Sun.y, Sun.x, Sun.z);
		// (under a film sky, what its clouds leave: ASeaBattle's HourShade)
		const float Clouded = static_cast<float>(Unlit);
		Eye.SmokeLight = TheaterFx::Rgb(Clouded, Clouded, Clouded);
		// (run in as a battle runs, so that every seat burns and the smoke stands at its height; "burnt": how long)
		const double Ends = Ask.Of("burnt", 60.0);
		if (Ask.Of("night", 0.0) > 0.0)
		{
			// (a day's picture put in the dark, for how the fire and its smoke stand against it: a stand-in, no night's sky)
			Eye.SunLight = Eye.SmokeLight = TheaterFx::Rgb(0.03f, 0.035f, 0.05f);
			for (float3& L : C.Light) { L = float3(L.x * 0.03f, L.y * 0.035f, L.z * 0.05f); }
		}
		// ("go": the burning decks are on ships under way, so many metres a second on the course "course", here at the end)
		const double Go = Ask.Of("go", 0.0), Slows = Ask.Of("slows", 0.0), Course = Ask.Of("course", Head / Deg) * Deg;
		auto Behind = [&](double Ago) { return Go * Ago + 0.5 * Slows * Ago * Ago; }; // (metres astern of here, so long ago)
		size_t Fell = 0, Struck2 = 0, Gone = 0;
		bool bLit = Whole < 0.0, bWoundSmokes = false;
		double WoundSteams = 0.0;
		int WoundPuffs = 0;
		auto Ride = [&](double Now)
		{
			if (bLit && Whole >= 0.0 && (Go > 0.0 || Slows > 0.0))
			{
				const double Left = Behind(Ends - Now), Fast = Go + Slows * (Ends - Now);
				const Vec Way(std::sin(Head), std::cos(Head), 0.0);
				Kit->Kit.ShipFireMove(Now, 900, Vec(ShipY, ShipX, Ask.Of("deckup", 9.0)) - Way * Left, Way * (0.5 * Her.Long), Way * Fast);
			}
			// (the holes smoke on, each where she has it now: FShipLooks::Smoke. A torpedo's over her deck's edge)
			for (size_t K = 0; K < Struck2; ++K)
			{
				const Vec Bow(std::sin(Head), std::cos(Head), 0.0), Abeam(std::cos(Head), -std::sin(Head), 0.0);
				if (Bursts[K].Row == "magazine")
				{
					// (torn in two: steam in puffs and black smoke from where her longer part goes into the sea, as ASeaBattle's
					// Breaks has them)
					const double Broke = Ends - Bursts[K].Age, Fore = Bursts[K].Along < 0.0 ? -1.0 : 1.0;
					double Off = 0.0, Over = 0.0;
					const bool bOut = ShipTorn::Mouth(ShipTorn::Lies(Now - Broke, false, (0.5 + ShipTorn::Place) * Her.Long, TornHigh), (0.5 + ShipTorn::Place) * Her.Long, 0.25 * Her.Beam, Off, Over);
					const Vec Gap = Vec(ShipY, ShipX, Over + 1.0) + Bow * (Fore * (ShipTorn::Place * Her.Long - Off) - Behind(Ends - Now)), Way = Bow * (Go + Slows * (Ends - Now)), Rises(0.0, 0.0, 1.0);
					Vec Beside = Abeam * ((WoundPuffs % 2 ? -0.5 : 0.5) * Her.Beam); // (out past her side, clear of the black)
					if (bOut && Now - Broke < 30.0 && Now >= Broke + WoundSteams)
					{
						const double Rolled = std::sin((5.0 + WoundPuffs) * 12.9898) * 43758.5453, Seconds = 3.0 + 2.0 * (Rolled - std::floor(Rolled));
						++WoundPuffs;
						Beside = Beside * -1.0;
						Kit->Kit.Steam(Now, 7800 + WoundPuffs % 8, Gap + Beside, Rises, Her.Beam * 0.45, Seconds, "vent");
						WoundSteams = Now - Broke + Seconds * 0.8;
					}
					Kit->Kit.SteamMove(Now, 7800 + WoundPuffs % 8, Gap + Beside, Rises, Way);
					if (!bWoundSmokes)
					{
						TheaterFx::Battle::HullMouth Is;
						Is.At = Gap;
						Is.Wide = 0.55 * Her.Beam;
						Is.High = 0.35 * Her.Beam;
						Is.Seconds = 1.4 * ShipTorn::Seconds;
						Is.Climbs = 1.8;
						bWoundSmokes = Kit->Kit.HullSmoke(Now, 7790, Is);
					}
					if (bOut) { Kit->Kit.HullSmokeMove(Now, 7790, Gap, Rises, Way); }
					else { Kit->Kit.HullSmokeOut(7790); }
				}
				for (size_t M = 0; M < Bursts[K].Smokes.size(); ++M)
				{
					const ShipOpenings::Opening& One = Bursts[K].Smokes[M];
					Kit->Kit.HullSmokeMove(Now, 7000 + 20 * static_cast<int>(K) + static_cast<int>(M), Vec(ShipY, ShipX, One.Z) + Bow * (-One.X - Behind(Ends - Now)) + Abeam * One.Y,
						Bow * -One.WayX + Abeam * One.WayY + Vec(0.0, 0.0, One.WayZ), Bow * (Go + Slows * (Ends - Now)));
				}
				Kit->Kit.WoundMove(Now, 700 + static_cast<int>(K), Vec(ShipY, ShipX, std::max(Bursts[K].Up, 5.0)) + Bow * (Bursts[K].Along - Behind(Ends - Now)) - Abeam * Bursts[K].Across, Bow * (Go + Slows * (Ends - Now)));
			}
			int Id = static_cast<int>(Ask.Of("lit", 1.0));
			for (const FleetSea::Fire& Burning : Fires)
			{
				if (Go > 0.0 && Burning.High > 14.0)
				{
					const double Left = Go * (Ends - Now);
					Kit->Kit.BurnMove(Now, Id, Vec(Burning.Y - Left * std::sin(Course), Burning.X - Left * std::cos(Course), Ask.Of("deckup", 9.0)), Vec(Go * std::sin(Course), Go * std::cos(Course), 0.0));
				}
				++Id;
			}
		};
		// (the rounds of her big guns, the turrets that bear from her bow aft, and of her second battery; metres in her own frame)
		struct Round { double Now = 0.0, Along = 0.0, Star = 0.0, High = 0.0, WayFore = 0.0, WayRight = 0.0, WayUp = 0.0; std::string Row; };
		std::vector<Round> Rounds;
		const double Every2 = bSides ? Ask.Of("every", 0.0) : 0.0, Since0 = bSides ? Ask.Of("sidesfrom", Ends - 20.0) : Ends - Since;
		for (double Fired = Ends - Since; bGuns && Fired >= Since0 - 1e-9; Fired -= Every2)
		{
			for (size_t Next = 0; Next < Her.Turrets.size(); ++Next)
			{
				Round One;
				One.Now = Fired + Ask.Of("ripple", 0.22) * static_cast<double>(Next);
				if (One.Now > Ends || (static_cast<int>(Next) == Lost && One.Now > Ends - LostFor)) { continue; }
				const double Lies = Aim - (bSides ? Ask.Of("swing", 0.0) * Deg * (Ends - One.Now) : 0.0);
				const Hull::Turret& T = Her.Turrets[Next];
				const double By = std::remainder(Lies - T.Rest * Deg, 2.0 * FleetSwell::Pi), Fore = std::cos(T.Rest * Deg);
				std::array<double, 3> Middle{};
				for (const std::array<double, 3>& M : T.Muzzles) { for (size_t K = 0; K < 3; ++K) { Middle[K] += M[K] / static_cast<double>(T.Muzzles.size()); } }
				const double Long = (Middle[0] - T.GunPivot[0]) * Fore, Up0 = Middle[2] - T.GunPivot[2], Reach = Long * std::cos(Lift) - Up0 * std::sin(Lift);
				const double X = (T.GunPivot[0] - T.Pivot[0]) + Reach * Fore, Y = Middle[1] - T.Pivot[1];
				One.Along = T.Pivot[0] + X * std::cos(By) - Y * std::sin(By);
				One.Star = T.Pivot[1] + X * std::sin(By) + Y * std::cos(By);
				One.High = T.GunPivot[2] + Long * std::sin(Lift) + Up0 * std::cos(Lift);
				One.WayFore = std::cos(Lift) * std::cos(Lies);
				One.WayRight = std::cos(Lift) * std::sin(Lies);
				One.WayUp = std::sin(Lift);
				One.Row = Ask.Guns;
				Rounds.push_back(One);
			}
			if (!(Every2 > 0.5)) { break; }
		}
		for (const LightFire::Side& One : Crews.Sides)
		{
			// (the rows of one barrel along her side, as ASeaBattle::PlaySideGuns has them)
			Rounds.push_back({ One.Now, One.Muzzle.Fore, One.Muzzle.Right, One.Muzzle.Up, One.Way.Fore, One.Way.Right, One.Way.Up, One.Mm >= 140.0 ? "naval_side_big" : "naval_side" });
		}
		std::sort(Rounds.begin(), Rounds.end(), [](const Round& A, const Round& B) { return A.Now < B.Now; });
		auto Fire = [&](const Round& One, double Now)
		{
			const double Along = One.Along - Speed * (Ends - Now); // (she has gone on since)
			Kit->Kit.Muzzle(Now, Vec(ShipY + Along * std::sin(Head) - One.Star * std::cos(Head), ShipX + Along * std::cos(Head) + One.Star * std::sin(Head), One.High),
				Vec(One.WayFore * std::sin(Head) - One.WayRight * std::cos(Head), One.WayFore * std::cos(Head) + One.WayRight * std::sin(Head), One.WayUp), One.Row.c_str(), "water");
		};
		size_t Sent = 0;
		bool bLost = false;
		// (under way: frames of a thirtieth, as the seat goes on in each)
		const double Runs = Go > 0.0 || Slows > 0.0 || bSides ? 1.0 / 30.0 : 0.1;
		for (double Now = 0.0; Now < Ends - (bSides ? 1.0e-6 : Since); Now += Runs)
		{
			for (; bSides && Sent < Rounds.size() && Rounds[Sent].Now < Now + Runs; ++Sent) { Fire(Rounds[Sent], Rounds[Sent].Now); }
			for (; Fell < Shells.size() && Ends - Shells[Fell].Age < Now + Runs; ++Fell)
			{
				const Struck& S = Shells[Fell];
				Kit->Kit.Shell(Ends - S.Age, Vec(S.North, S.East, 0.0), S.Row.c_str(), "water", false, S.Inboard < 0.0 ? Vec() : Vec(std::sin(S.Inboard * Deg), std::cos(S.Inboard * Deg), 0.0), Vec(), S.Dye.c_str());
			}
			for (; Gone < Flak.size() && Ends - Flak[Gone].Age < Now + Runs; ++Gone)
			{
				Kit->Kit.AirFlak(Ends - Flak[Gone].Age, Vec(Flak[Gone].North, Flak[Gone].East, Flak[Gone].Up));
			}
			for (; Struck2 < Bursts.size() && Ends - Bursts[Struck2].Age < Now + Runs; ++Struck2)
			{
				const Blow& B = Bursts[Struck2];
				const double Along = B.Along - Behind(B.Age); // (she has gone on since)
				const Vec Bow(std::sin(Head), std::cos(Head), 0.0), Abeam(std::cos(Head), -std::sin(Head), 0.0), Goes = Bow * (Go + Slows * B.Age), Middle = Vec(ShipY, ShipX, 0.0) - Bow * Behind(B.Age);
				const Vec Burst = Vec(ShipY, ShipX, B.Up) + Bow * Along - Abeam * B.Across;
				const bool bFish = B.Row == "torpedo";
				const bool bMagazine = B.Row == "magazine";
				if (!bFish && !bMagazine) { Kit->Kit.Shell(Ends - B.Age, Burst, B.Row.c_str(), "town", true, Vec(), Goes); }
				TheaterFx::Battle::Hulk Hers;
				Hers.Middle = Middle;
				Hers.Bow = Bow;
				Hers.HalfLong = 0.5 * Her.Long;
				Hers.HalfBeam = 0.5 * Her.Beam;
				Hers.Goes = Goes;
				// (as AAirStage::Blast: the kit's magazine, or where its recipe has none three half-ton bombs on her deck)
				if (bMagazine && !Kit->Kit.Magazine(Ends - B.Age, Burst, Hers))
				{
					for (int K = 0; K < 3; ++K) { Kit->Kit.Shell(Ends - B.Age, Burst + Vec(0.0, 0.0, 3.0 * K), "bomb500", "town", true, Vec(), Goes); }
				}
				Kit->Kit.ShipBits(Ends - B.Age, Burst, B.Row.c_str(), Hers, bFish ? Abeam * (B.Across > 0.0 ? -1.0 : 1.0) : Vec());
				const bool bMouths = !bMagazine && Kit->Kit.HasHullSmoke();
				if (!bMagazine && !(bMouths && B.bCave)) { Kit->Kit.Wound(Ends - B.Age, 700 + static_cast<int>(Struck2), Burst, B.Row.c_str()); }
				for (size_t M = 0; bMouths && M < B.Smokes.size(); ++M)
				{
					const ShipOpenings::Opening& One = B.Smokes[M];
					TheaterFx::Battle::HullMouth Is;
					Is.At = Middle + Bow * -One.X + Abeam * One.Y + Vec(0.0, 0.0, One.Z);
					Is.Way = Bow * -One.WayX + Abeam * One.WayY + Vec(0.0, 0.0, One.WayZ);
					Is.Wide = One.Wide;
					Is.High = One.High;
					Is.Share = One.Share;
					Is.After = One.After;
					Is.Seconds = Kit->Kit.WoundFor(B.Row.c_str()) * (0.55 + 0.45 * One.Share);
					Is.Over = One.Over;
					Is.Out = One.Out;
					Is.bFire = std::hypot(-One.X - B.Along, -One.Y - B.Across, One.Z - (bFish ? -ShipScarCore::TorpedoDeep : B.Up)) < 8.0;
					Kit->Kit.HullSmoke(Ends - B.Age, 7000 + 20 * static_cast<int>(Struck2) + static_cast<int>(M), Is);
				}
			}
			// (her turret that is lost: the shell on its roof and the smoke out of it, as FShipLooks::TurretOut has them)
			if (bGuns && Lost >= 0 && static_cast<size_t>(Lost) < Her.Turrets.size() && Ends - LostFor < Now + Runs)
			{
				const Hull::Turret& T = Her.Turrets[static_cast<size_t>(Lost)];
				const double Lies = Aim + LostTurn, Along = T.Pivot[0] + 2.0 * std::cos(Lies) - Behind(Ends - Now), Star = T.Pivot[1] + 2.0 * std::sin(Lies);
				const Vec Bow(std::sin(Head), std::cos(Head), 0.0), Abeam(std::cos(Head), -std::sin(Head), 0.0), Goes = Bow * (Go + Slows * (Ends - Now));
				TheaterFx::Battle::HullMouth Is;
				Is.At = Vec(ShipY, ShipX, T.GunPivot[2] + 2.2) + Bow * Along - Abeam * Star;
				Is.Way = Bow * (0.33 * std::cos(Lies)) - Abeam * (0.33 * std::sin(Lies)) + Vec(0.0, 0.0, 0.94);
				Is.Wide = 2.8;
				Is.High = 2.2;
				Is.After = 0.25;
				Is.Seconds = 150.0;
				Is.bFire = true;
				if (!bLost)
				{
					bLost = true;
					TheaterFx::Battle::Hulk Hers;
					Hers.Middle = Vec(ShipY, ShipX, 0.0) - Bow * Behind(Ends - Now);
					Hers.Bow = Bow;
					Hers.HalfLong = 0.5 * Her.Long;
					Hers.HalfBeam = 0.5 * Her.Beam;
					Hers.Goes = Goes;
					Kit->Kit.Shell(Now, Is.At, "how150", "town", true, Vec(), Goes);
					Kit->Kit.ShipBits(Now, Is.At, "how150", Hers, Vec());
					Kit->Kit.HullSmoke(Now, 7950, Is);
				}
				Kit->Kit.HullSmokeMove(Now, 7950, Is.At, Is.Way, Goes);
			}
			if (!bLit && Ends - Whole < Now + Runs)
			{
				bLit = true;
				Kit->Kit.ShipFire(Ends - Whole, 900, Vec(ShipY, ShipX, Ask.Of("deckup", 9.0)) - Vec(std::sin(Head), std::cos(Head), 0.0) * Behind(Whole), 0.6 * Her.Long, "wall", Vec(0.5 * Her.Long * std::sin(Head), 0.5 * Her.Long * std::cos(Head), 0.0), 0.42 * Her.Beam, 1.0e6, 0.0, Ask.Of("from", 9.0));
			}
			Ride(Now);
			Kit->Draw(Now, Eye);
		}
		if (bGuns && !bSides)
		{
			// (each frame of a sixtieth from the salvo on, as the game plays it)
			size_t Next = 0;
			for (double Now = Ends - Since; Now < Ends + 1e-9; Now += 1.0 / 60.0)
			{
				for (; Next < Rounds.size() && Rounds[Next].Now <= Now + 1e-9; ++Next) { Fire(Rounds[Next], Now); }
				Kit->Draw(Now, Eye);
			}
		}
		// Her light guns' fire (LightFire)
		for (const LightFire::Frame& One : Crews.Frames)
		{
			const double Left = Speed * (Ends - One.Now); // (she has gone on since)
			auto Placed = [&](const LightFire::Spot& At)
			{
				return Vec(ShipY + (At.Fore - Left) * std::sin(Head) - At.Right * std::cos(Head), ShipX + (At.Fore - Left) * std::cos(Head) + At.Right * std::sin(Head), At.Up);
			};
			for (const LightFire::Shot& Each : One.Shots)
			{
				if (!Each.bFires) { Kit->Kit.AirGunStop(Each.Key); continue; }
				Kit->Kit.AirGun(One.Now, Each.Key, Placed(Each.Muzzle), Placed(Each.Aim), Vec(Speed * std::sin(Head), Speed * std::cos(Head), 0.0), Each.b40 ? "aa40" : "aa25", Each.b40 ? 240.0 : 450.0, Each.b40 ? 881.0 : 830.0, Ask.Of("us", 0.0) > 0.0 ? "us" : "jp");
			}
			Kit->Draw(One.Now, Eye);
		}
		for (double Now = Ends - 3.0; Light > 0.0 && Now < Ends; Now += 1.0 / 30.0)
		{
			for (int Gun = 0; Gun < static_cast<int>(Light); ++Gun)
			{
				const double Left = Speed * (Ends - Now), Along = -40.0 + 11.0 * Gun, Off = 0.012 * Gun, Up = Ask.Of("rise", 14.0) * Deg;
				const Vec Way(std::cos(Up) * std::sin(Head - Aim + Off), std::cos(Up) * std::cos(Head - Aim + Off), std::sin(Up));
				Kit->Kit.AirGun(Now, 100 + Gun, Vec(ShipY + (Along - Left) * std::sin(Head), ShipX + (Along - Left) * std::cos(Head), 14.0), Way, Vec(Speed * std::sin(Head), Speed * std::cos(Head), 0.0), Gun % 2 ? "aa40" : "aa25", 0.0, 0.0, Ask.Of("us", 0.0) > 0.0 ? "us" : "jp");
			}
			Kit->Draw(Now, Eye);
		}
		Ride(Ends);
		const int Puffs = Kit->Draw(Ends, Eye);
		const int Each = Kit->Kit.PerPuff(), Ring = Kit->Kit.Ring();
		std::vector<Point> Laid2(static_cast<size_t>(Puffs) * static_cast<size_t>(Each));
		for (size_t I = 0; I < Laid2.size(); ++I)
		{
			const Vec& P = Kit->Kit.Points()[I];
			Laid2[I].At = float3(static_cast<float>(P.Y - EyeX), static_cast<float>(P.X - EyeY), static_cast<float>(P.Z));
			See(Laid2[I]);
		}
		const uint8_t* Rgba = Kit->Kit.Colours().data();
		const float* Told2 = Kit->Kit.Films().data();
		const float Touch = static_cast<float>(Ask.Of("touch", 0.14)); // (TouchShare; 0: cut hard, as until 25 December 2026)
		Every(High / 8, [&](int Band)
		{
			const int From = Band * 8, To = Band == High / 8 - 1 ? High : From + 8;
			for (int K = 0; K < Puffs; ++K)
			{
				const size_t First = static_cast<size_t>(K) * static_cast<size_t>(Each);
				float Top = 1e9f, Foot = -1e9f, Least = 1e9f;
				for (size_t I = First; I < First + static_cast<size_t>(Each); ++I) { Top = std::min(Top, Laid2[I].Y); Foot = std::max(Foot, Laid2[I].Y); Least = std::min(Least, Laid2[I].W); }
				if (Least < 0.05f || Foot < static_cast<float>(From) || Top > static_cast<float>(To)) { continue; }
				// (softened where it meets the ship or the sea, but where it lies on the water: SEA_TOUCH_HLSL)
				float Soft = 0.0f, Lies = 0.0f;
				if (Told2[static_cast<size_t>(K) * TheaterFx::Battle::FilmTold] > 0.5f && Touch > 0.0f)
				{
					const Point &A = Laid2[First + 1 + static_cast<size_t>(Ring)], &B = Laid2[First + 1 + static_cast<size_t>(Ring + Ring / 4)], &D = Laid2[First + 1 + static_cast<size_t>(Ring + Ring / 2)];
					const float3 E1 = B.At - A.At, E2 = D.At - A.At;
					double Ua, Va, Ub, Vb, Ud, Vd;
					Kit->Kit.FilmSpot(1 + Ring, Ua, Va); Kit->Kit.FilmSpot(1 + Ring + Ring / 4, Ub, Vb); Kit->Kit.FilmSpot(1 + Ring + Ring / 2, Ud, Vd);
					// (the step in the world over the step on the picture, going across the screen)
					const float X1 = B.X - A.X, Y1 = B.Y - A.Y, X2 = D.X - A.X, Y2 = D.Y - A.Y, Turn = X1 * Y2 - X2 * Y1;
					if (std::fabs(Turn) > 1e-6f)
					{
						const float G1 = Y2 / Turn, G2 = -Y1 / Turn; // (one point to the right is so much of each side)
						const float3 Step = E1 * G1 + E2 * G2;
						const float Su = static_cast<float>(Ub - Ua) * G1 + static_cast<float>(Ud - Ua) * G2, Sv = static_cast<float>(Vb - Va) * G1 + static_cast<float>(Vd - Va) * G2;
						Soft = std::clamp(Touch * std::hypot(Step.x, Step.y, Step.z) / std::max(std::hypot(Su, Sv), 1e-6f), 0.1f, 6.0f);
						const float3 Faces(E1.y * E2.z - E1.z * E2.y, E1.z * E2.x - E1.x * E2.z, E1.x * E2.y - E1.y * E2.x);
						const float Share = std::clamp((std::fabs(Faces.z) / std::max(std::hypot(Faces.x, Faces.y, Faces.z), 1e-6f) - 0.9f) / 0.07f, 0.0f, 1.0f);
						Lies = Share * Share * (3.0f - 2.0f * Share);
					}
				}
				auto Draw3 = [&](int Ia, int Ib, int Ic)
				{
					const Point &A = Laid2[First + static_cast<size_t>(Ia)], &B = Laid2[First + static_cast<size_t>(Ib)], &D = Laid2[First + static_cast<size_t>(Ic)];
					const float Area = (B.X - A.X) * (D.Y - A.Y) - (D.X - A.X) * (B.Y - A.Y);
					if (std::fabs(Area) < 1e-6f) { return; }
					double Uv[3][2];
					Kit->Kit.FilmSpot(Ia, Uv[0][0], Uv[0][1]); Kit->Kit.FilmSpot(Ib, Uv[1][0], Uv[1][1]); Kit->Kit.FilmSpot(Ic, Uv[2][0], Uv[2][1]);
					const uint8_t *Ca = &Rgba[(First + static_cast<size_t>(Ia)) * 4], *Cb = &Rgba[(First + static_cast<size_t>(Ib)) * 4], *Cd = &Rgba[(First + static_cast<size_t>(Ic)) * 4];
					const int X0 = std::max(0, static_cast<int>(std::ceil(std::min({ A.X, B.X, D.X }) - 0.5f))), X1 = std::min(Wide - 1, static_cast<int>(std::floor(std::max({ A.X, B.X, D.X }) - 0.5f)));
					const int Y0 = std::max(From, static_cast<int>(std::ceil(std::min({ A.Y, B.Y, D.Y }) - 0.5f))), Y1 = std::min(To - 1, static_cast<int>(std::floor(std::max({ A.Y, B.Y, D.Y }) - 0.5f)));
					for (int Y = Y0; Y <= Y1; ++Y)
					{
						for (int X = X0; X <= X1; ++X)
						{
							const float Px = static_cast<float>(X) + 0.5f, Py = static_cast<float>(Y) + 0.5f;
							const float Wa = ((B.X - Px) * (D.Y - Py) - (D.X - Px) * (B.Y - Py)) / Area, Wb = ((D.X - Px) * (A.Y - Py) - (A.X - Px) * (D.Y - Py)) / Area, Wd = 1.0f - Wa - Wb;
							// (each point once: the edge two triangles share is the first's)
							if (Wa < 0.0f || Wb < 0.0f || Wd <= 0.0f) { continue; }
							const size_t At = static_cast<size_t>(Y) * Wide + X;
							const float Nears = Wa / A.W + Wb / B.W + Wd / D.W;
							if (Nears < C.Deep[At]) { continue; }
							float Paint[4];
							for (int J = 0; J < 4; ++J) { Paint[J] = (Wa * static_cast<float>(Ca[J]) + Wb * static_cast<float>(Cb[J]) + Wd * static_cast<float>(Cd[J])) / 255.0f; }
							const float U = Wa * static_cast<float>(Uv[0][0]) + Wb * static_cast<float>(Uv[1][0]) + Wd * static_cast<float>(Uv[2][0]), V = Wa * static_cast<float>(Uv[0][1]) + Wb * static_cast<float>(Uv[1][1]) + Wd * static_cast<float>(Uv[2][1]);
							float4 Shows = Kit->Look(U, V, Paint, &Told2[static_cast<size_t>(K) * TheaterFx::Battle::FilmTold]);
							if (Soft > 0.0f && C.Deep[At] > 0.0f)
							{
								const float Seen = std::clamp((1.0f / C.Deep[At] - 1.0f / Nears) / Soft, 0.0f, 1.0f);
								Shows.w *= Seen + (1.0f - Seen) * Lies;
							}
							C.Light[At] = C.Light[At] * (1.0f - Shows.w) + float3(Shows.x, Shows.y, Shows.z) * Shows.w;
						}
					}
				};
				for (int I = 0; I < Ring; ++I)
				{
					const int Next = (I + 1) % Ring, In0 = 1 + I, In1 = 1 + Next, Out0 = 1 + Ring + I, Out1 = 1 + Ring + Next;
					Draw3(0, In1, In0);
					Draw3(In0, In1, Out1);
					Draw3(In0, Out1, Out0);
				}
			}
		});
		std::printf("fires: %zu, %d pieces of flame and smoke\n", Fires.size(), Puffs);
	}
	std::printf("white in the picture: %.4f of the water\n", Count > 0 ? 0.001 * static_cast<double>(White) / static_cast<double>(Count) : 0.0);

	// The picture, its points brought together under the film's curve (as the engine's own sharpening brings its frames).
	const int OutW = Wide / Super, OutH = High / Super;
	std::vector<uint8_t> Rgb(static_cast<size_t>(OutW) * OutH * 3);
	Every(OutH, [&](int Y)
	{
		for (int X = 0; X < OutW; ++X)
		{
			float3 Sum;
			float Weight = 0.0f;
			for (int B = 0; B < Super; ++B)
			{
				for (int A = 0; A < Super; ++A)
				{
					const float3& L = C.Light[static_cast<size_t>(Y * Super + B) * Wide + static_cast<size_t>(X * Super + A)];
					const float W = 1.0f / (1.0f + 0.3f * L.x + 0.6f * L.y + 0.1f * L.z);
					Sum = Sum + L * W;
					Weight += W;
				}
			}
			Film(Sum * (1.0f / Weight), &Rgb[(static_cast<size_t>(Y) * OutW + X) * 3]);
		}
	});
	std::ofstream File(Ask.Out, std::ios::binary);
	File << "P6\n" << OutW << " " << OutH << "\n255\n";
	File.write(reinterpret_cast<const char*>(Rgb.data()), static_cast<std::streamsize>(Rgb.size()));
	return 0;
}
