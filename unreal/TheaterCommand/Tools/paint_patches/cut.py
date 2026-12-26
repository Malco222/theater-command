#!/usr/bin/env python3
"""Cuts the painting of ground that changes hands out of the campaign map's own source, for proof.cpp to build and run without
the engine: cut.py <TheaterCommand folder> <out folder> <the stand-in headers> [break=<name>]. The headers are copied into the
out folder with the few things added that this code asks for beyond the painter's. A piece that is not found, or found twice, is a
fault. With break= one line is spoiled on purpose, to see that the proof sees it (BREAKS; "cut.py breaks" names them)."""
import os
import shutil
import sys


# name: (file, the line as it stands, the line spoiled)
BREAKS = {
    "no margin": ("PaintPatches.h", "return FMath::Max(Margin, 4.0 * Cell);", "return 0.0;"),
    "margin without the shallows": ("PaintPatches.h", "return FMath::Max(Margin, 4.0 * Cell);", "return Margin;"),
    "a patch lost in joining": ("PaintPatches.h", "Boxes[A] = Both;", ""),
    "one province left out": ("PaintPatches.h", "Each.Add(Bounds);", "if (Each.Num() != 1) Each.Add(Bounds);"),
    "the world is flat": ("PaintPatches.h", "const int32 Turns = WorldWidth > 0.0 ? 1 : 0;", "const int32 Turns = 0;"),
    "only the first box measured": ("CampaignTerrain.cpp", "for (const FIntRect& Box : Boxes)\n\t{\n\t\tconst int32 I0", "for (const FIntRect& Box : TArray<FIntRect>({ Boxes[0] }))\n\t{\n\t\tconst int32 I0"),
    "only the first box painted": ("CampaignGround.cpp", "for (const FIntRect& Box : Boxes)\n\t{\n\t\tfor (int32 J = Box.Min.Y", "for (const FIntRect& Box : TArray<FIntRect>({ Boxes[0] }))\n\t{\n\t\tfor (int32 J = Box.Min.Y"),
    "a smaller copy a point short": ("CampaignTextures.cpp", "Smaller.Add(FIntRect(A0, B0, A1, B1));", "Smaller.Add(FIntRect(A0, B0, FMath::Max(A0, A1 - 1), B1));"),
    "a square's sum kept that was painted": ("CampaignTextures.cpp", "Stale[J * Squares->Wide + I] = true;", ""),
    "the squares at the picture's edge cut short": ("CampaignTextures.cpp", "Squares->High = FMath::DivideAndRoundUp(High, Side);", "Squares->High = FMath::Max(1, High / Side);"),
    "a level left out": ("CampaignTextures.cpp", "for (int32 Level = 1; Level < Texture->GetPlatformData()->Mips.Num(); ++Level)", "for (int32 Level = 2; Level < Texture->GetPlatformData()->Mips.Num(); ++Level)"),
    "sieges that jump forgotten": ("CampaignMapActor.cpp", "\t\tAddSiegesMoved(SiegesWere, Sieged);\n", ""),
    "sieges at rest before the last forgotten": ("CampaignMapActor.cpp", "\t\t\tBoxes = PaintBoxes(SiegesOwed, 2.0);\n", ""),
    "sieges cut short by new ground forgotten": ("CampaignMapActor.cpp", "\t\tSieged.Add(SiegesOwed);\n", ""),
    "sieges lifted forgotten": ("CampaignMapActor.cpp", "\tAddThoseNotIn(Were, Paint.Sieges);", "\t"),
    "the ink's boxes not sent at its end": ("CampaignMapActor.cpp", "SendPaint(TintPicture, Paint.Tint, InkBoxes);", ""),
    "the shelf forgets": ("CampaignMapActor.cpp", "Sheet.HoldersChanged.Add(Each);", ""),
    "provinces at the map's edge forgotten": ("CampaignMapActor.cpp", "if (Each.Min.X < Reach || Each.Min.Y < Reach || Each.Max.X > Data.Width - Reach || Each.Max.Y > Data.Height - Reach)", "if (Each.Min.X < 0.0 || Each.Min.Y < 0.0 || Each.Max.X > Data.Width || Each.Max.Y > Data.Height)"),
    "the season's stripes not sent": ("CampaignMapActor.cpp", "\t\t\t\tSendPaint(OccupiedPicture, Paint.Occupied, Boxes);\n\t\t\t\tif (CVar", "\t\t\t\tif (CVar"),
}
if sys.argv[1:] == ["breaks"]:
    print("\n".join(BREAKS))
    sys.exit()
game, out, shim = sys.argv[1] + "/Source/TheaterCommand/", sys.argv[2], sys.argv[3]
broken = next((word[6:] for word in sys.argv[4:] if word.startswith("break=")), "")
if broken and broken not in BREAKS:
    sys.exit(f"cut.py: no such break: {broken}")


def read(name):
    text = open(game + "Campaign/" + name).read()
    if broken and BREAKS[broken][0] == name:
        _, was, now = BREAKS[broken]
        if text.count(was) != 1:
            sys.exit(f"cut.py: {text.count(was)} times, not once: {was}")
        text = text.replace(was, now)
    return text


header, source, front, front_header = read("CampaignMapActor.h"), read("CampaignMapActor.cpp"), read("FrontLine.cpp"), read("FrontLine.h")
view = read("CampaignView.h")


def between(text, start, end):
    if text.count(start) != 1:
        sys.exit(f"cut.py: {text.count(start)} times, not once: {start}")
    a = text.index(start)
    return text[a:text.index(end, a + len(start)) + len(end)]


def function(head, text=source):
    return between(text, head, "\n}\n")


def write(name, *parts):
    open(f"{out}/{name}", "w").write("\n".join(parts) + "\n")


os.makedirs(out + "/Campaign", exist_ok=True)
# the files built whole, as they stand (or spoiled)
for whole in ("PaintPatches.h", "CampaignTextures.h", "CampaignTextures.cpp", "CampaignTerrain.cpp", "CampaignGround.cpp"):
    write("Campaign/" + whole, read(whole).rstrip("\n"))
# (the proof keeps copies of a terrain, which the game never does)
write("Campaign/CampaignTerrain.h", read("CampaignTerrain.h").replace("const FCampaignTerrain&) = delete;", "const FCampaignTerrain&) = default;"))
write("paint_view.inc", between(view, "\tstruct FSiegePaint\n", "\n\t};\n"))
write("paint_members.inc", between(header, "\tstruct FSiegeShown\n", "\n\t};\n"), between(header, "\tstruct FInkRun\n", "\n\t};\n"),
      between(header, "\tTArray<FIntRect> InkBoxes;", "\n"), between(header, "\tPaintPatches::FGround SiegesOwed;", "\n"))
write("paint_ink.inc", "namespace TheaterFront\n{", between(front_header, "\tstruct FInkPhase\n", "\n\t};\n"),
      between(front, "\t\tfloat FrontSmoothStep(", "\n\t\t}\n"), between(front, "\tFInkPhase InkPhase(double Second, double Length)\n", "\n\t}\n"), "}")
season = between(source, "\t\tbool bSnowMoved = false;\n", "\n\t}\n\t// (tc.Speed.MonthSpread: the masks carry the snow")
season = season[:season.rindex("\n\t}\n")]
caught = between(source, "\t\t\t\tbCaughtUp = true;\n", "RepaintBeyond(Changed, &Sheet);\n")
write("paint_switch.inc", between(source, "\tTAutoConsoleVariable<int32> CVarPaintPatches(", ";\n"), between(source, "\tvoid SendPaint(UTexture2D* Picture", "\n\t}\n"))
write("paint_functions.inc",
      function("float ACampaignMapActor::SnowLying("),
      function("void ACampaignMapActor::LaySieges()"),
      function("TArray<FIntRect> ACampaignMapActor::PaintBoxes("),
      function("void ACampaignMapActor::AddSiegesMoved("),
      function("void ACampaignMapActor::RepaintBeyond("),
      function("void ACampaignMapActor::SetHolders("),
      function("void ACampaignMapActor::StepInk("),
      function("void ACampaignMapActor::EndInk()"),
      function("void ACampaignMapActor::UpdateOwnershipPaint()"),
      "void ACampaignMapActor::SeasonPaint(float Hard)\n{\n" + season + "\n}",
      "void ACampaignMapActor::OffTheShelf(FFineSheet& Sheet)\n{\n\tbool bCaughtUp = false;\n" + caught + "\t(void)bCaughtUp;\n}")

MORE = {
    "	bool operator==(const TArray& O) const { return D == O.D; }\n": """	void RemoveAtSwap(int32 I) { if (I != Num() - 1) D[I] = std::move(D.back()); D.pop_back(); }
	template <class P> bool ContainsByPredicate(P Is) const { return std::any_of(D.begin(), D.end(), Is); }
""",
    "	bool Contains(const K& Key) const { return At.count(Key) > 0; }\n": """	void Remove(const K& Key) { auto I = At.find(Key); if (I == At.end()) return; D.erase(D.begin() + I->second); At.clear(); for (size_t N = 0; N < D.size(); ++N) At[D[N].Key] = N; }
	struct FAt { TMap* Of; size_t N; explicit operator bool() const { return N < Of->D.size(); } void operator++() { ++N; } const K& Key() const { return Of->D[N].Key; } V& Value() const { return Of->D[N].Value; } void RemoveCurrent() { Of->Remove(K(Of->D[N].Key)); --N; } };
	FAt CreateIterator() { return { this, 0 }; }
""",
    "struct FMath\n{\n": """	static float FInterpConstantTo(float Now, float To, float Seconds, float Speed) { const float Way = To - Now; if (Way * Way < 1e-8f) return To; const float Step = Speed * Seconds; return Now + Clamp<float>(Way, -Step, Step); }
	static int32 DivideAndRoundUp(int32 A, int32 B) { return (A + B - 1) / B; }
""",
    "FVector2D GetSize() const { return Max - Min; } FVector2D GetCenter() const { return (Min + Max) * 0.5; } ": "FVector2D GetExtent() const { return (Max - Min) * 0.5; } ",
    "struct FIntPoint { int32 X, Y;": " int32 operator[](int32 K) const { return K ? Y : X; } ",
    "#define UE_DOUBLE_PI 3.14159265358979323846\n": "#define UE_DOUBLE_TWO_PI 6.283185307179586476925286766559\n#define ECVF_Default 0\n",
    "enum class EParallelForFlags { None, BackgroundPriority": ", Unbalanced",
}
shutil.copytree(shim, out + "/shim", dirs_exist_ok=True)
core = open(out + "/shim/CoreMinimal.h").read()
for at, more in MORE.items():
    if core.count(at) != 1:
        sys.exit(f"cut.py: the stand-in has {core.count(at)} times, not once: {at}")
    core = core.replace(at, at + more)
core = core.replace("#define UE_LOG(Cat, Level, Fmt, ...) do { std::fprintf(stderr, Fmt \"\\n\", ##__VA_ARGS__); } while (0)", "#define UE_LOG(Cat, Level, Fmt, ...) do { if (GTold) std::fprintf(stderr, Fmt \"\\n\", ##__VA_ARGS__); } while (0)\ninline bool GTold = false;")
core += """
inline EParallelForFlags operator|(EParallelForFlags A, EParallelForFlags) { return A; }
"""
open(out + "/shim/CoreMinimal.h", "w").write(core)
variable = open(out + "/shim/HAL/IConsoleManager.h").read()
open(out + "/shim/HAL/IConsoleManager.h", "w").write(variable.replace("const TCHAR*) : V(D)", "const TCHAR*, int = 0) : V(D)"))
open(out + "/shim/Campaign/TheaterSpeed.h", "w").write("""#pragma once
#include "CoreMinimal.h"
#include <chrono>
// what the painter asks of the speed switches, as they come; and a clock for each part that has a name in the speed log
namespace TheaterSpeed
{
	inline bool RegionGrid() { return true; }
	inline bool HoldersLock() { return true; }
	inline bool MonthSpread() { return true; }
	inline EParallelForFlags ModelLoop() { return EParallelForFlags::None; }
	struct FHoldersRead { FHoldersRead(...) {} void Release() const {} };
	struct FHoldersChange { explicit FHoldersChange(bool) {} void Release() const {} };
	inline std::map<std::string, double> Spent;
	struct FScope { const char* Name; std::chrono::steady_clock::time_point Began = std::chrono::steady_clock::now(); ~FScope() { Spent[Name] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count(); } };
}
#define THEATER_SPEED_SCOPE(Name) const TheaterSpeed::FScope Scope_##Name{ #Name }
""")
os.makedirs(out + "/shim/UObject", exist_ok=True)
open(out + "/shim/UObject/ObjectKey.h", "w").write("""#pragma once
struct FObjectKey { const void* Of = nullptr; FObjectKey() {} explicit FObjectKey(const void* P) : Of(P) {} const void* ResolveObjectPtr() const { return Of; } bool operator<(const FObjectKey& O) const { return Of < O.Of; } bool operator==(const FObjectKey& O) const { return Of == O.Of; } };
""")
open(out + "/shim/Engine/Texture2D.h", "w").write("""#pragma once
#include "CoreMinimal.h"
// a picture as the chip has it: its levels, written by the game's own two ways (all of them anew, or a box of one)
#define LOCK_READ_WRITE 0
enum { PF_B8G8R8A8, TF_Nearest, TF_Default, TF_Trilinear, TEXTUREGROUP_World, TA_Wrap, TA_Clamp, TC_Default, TC_VectorDisplacementmap };
typedef size_t SIZE_T;
struct FBulk { std::vector<uint8> Bytes; void Lock(int) {} void* Realloc(int64 N) { Bytes.resize(N); return Bytes.data(); } void Unlock() {} };
struct FTexture2DMipMap { int32 SizeX, SizeY; FBulk BulkData; FTexture2DMipMap(int32 X, int32 Y, int32) : SizeX(X), SizeY(Y) {} };
struct FMips { std::vector<std::unique_ptr<FTexture2DMipMap>> D; int32 Num() const { return (int32)D.size(); } bool IsValidIndex(int32 I) const { return I >= 0 && I < Num(); } void Add(FTexture2DMipMap* One) { D.emplace_back(One); } FTexture2DMipMap& operator[](int32 I) { return *D[I]; } };
struct FTexturePlatformData { FMips Mips; };
struct FUpdateTextureRegion2D { uint32 DestX, DestY; int32 SrcX, SrcY; uint32 Width, Height; FUpdateTextureRegion2D(uint32 A, uint32 B, int32 C, int32 D, uint32 E, uint32 F) : DestX(A), DestY(B), SrcX(C), SrcY(D), Width(E), Height(F) {} };
struct UTexture2D
{
	int32 X = 0, Y = 0, Filter = 0, LODGroup = 0, AddressX = 0, AddressY = 0, CompressionSettings = 0;
	bool SRGB = false, NeverStream = false;
	FTexturePlatformData Platform;
	int64 PixelsSent = 0; int32 Sendings = 0;
	static UTexture2D* CreateTransient(int32 W, int32 H, int, const FName&) { UTexture2D* One = new UTexture2D; One->X = W; One->Y = H; return One; }
	int32 GetSizeX() const { return X; } int32 GetSizeY() const { return Y; }
	FTexturePlatformData* GetPlatformData() { return &Platform; }
	void* GetResource() { return this; }
	void UpdateResource() { ++Sendings; for (auto& Mip : Platform.Mips.D) PixelsSent += (int64)Mip->SizeX * Mip->SizeY; }
	void UpdateTextureRegions(int32 Level, uint32 Count, const FUpdateTextureRegion2D* Regions, uint32 Pitch, uint32 Bpp, uint8* Data, std::function<void(uint8*, const FUpdateTextureRegion2D*)> Done)
	{
		FTexture2DMipMap& Mip = Platform.Mips[Level];
		for (uint32 K = 0; K < Count; ++K)
		{
			const FUpdateTextureRegion2D& R = Regions[K];
			if (R.DestX + R.Width > (uint32)Mip.SizeX || R.DestY + R.Height > (uint32)Mip.SizeY) { std::fprintf(stderr, "a box beyond the picture\\n"); std::abort(); }
			for (uint32 Row = 0; Row < R.Height; ++Row) memcpy(Mip.BulkData.Bytes.data() + ((R.DestY + Row) * (size_t)Mip.SizeX + R.DestX) * Bpp, Data + (R.SrcY + Row) * (size_t)Pitch + R.SrcX * Bpp, R.Width * Bpp);
			PixelsSent += (int64)R.Width * R.Height; ++Sendings;
		}
		Done(Data, Regions);
	}
};
""")
