// The aircraft's own finish and the sky's light on them (release 2 pass 3, 15 December 2026; AIR-SCENE.md items 101 and
// 102; Battle/AirSheen). The Battle rules card's "B-17 paint sheen" (flyB17Sheen), "Silver Mustang" (flyMustangMetal)
// and "Light from the sky and the cloud below on aircraft" (flySkyFill). Pass 2's sheen and silver Mustang (p2/ce's
// air_b17_sheen_test and air_mustang_metal_test) ported to today's paint: the worn paint (flyPlaneWorn) and the corner
// shade baked into every aircraft file (flyPlaneShade) in place of pass 2's worn overlay. Usage:
//   air_metal_test <Content> <Source/TheaterCommand> <Tools/build_content.py>
//   M1 the B-17's sheen file reads with her counts and is her file's (B17Fine.json without its baked shade, byte for
//      byte: the FNV-1a 64 the sheen file was made for); each fault refused;
//   M2 the law: nothing carried is the ink exactly, whatever the tune, the guard and the worn chips' share as
//      M_MapSurface lays them; the guard whole gives the ink's; the glare guard at a low sun's mirror alone;
//   M3 her own points: her paint no smoother than the floor (her glass alone), never rougher than today, no metal where
//      her file's is 0.5 or under, the untouched points today's; her corners' shade (her file's own, as the row
//      flyPlaneShade lays it on her colour) only makes the sheen shallower, never her colour darker here;
//   M4 metal on her true fittings alone (the art director, 27 November 2026 00:16Z): no point of a paint outside the
//      sheen file's metal_paints carries metal;
//   M5 the launch words' numbers (-TheaterAirB17SheenInk, -TheaterAirMustangMetalInk, -TheaterAirSkyFill);
//   M6 the silver Mustang: her file read as the game reads it, paint by paint against the art director's rulings; her
//      rivets and seams on her black paint black; from when she flies bare (her own dated scheme, April 1944);
//   M7 the fill: the light of two half-worlds on a face (FillLaw) and their radiance from the day (FillOf): a belly lit
//      as the UnderLight lit it, a side now half of sky and below, a sunlit side held back, bare metal mirroring, night
//      nothing; the measured case of Brian's Mac pictures;
//   M8 M_AirPaint's nodes (build_content.py's "if air:" block): its parameters, defaults and constants;
//   M9 the Unreal side, read from its source: the rows on the card and shipped ON, each read once, nothing read, keyed
//      or inked with its row off, the UnderLight dark only with the fill.
#include "Battle/AirLooks.h"
#include "Battle/AirSheen.h"
#include "Battle/AirUnitColours.h"
#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Got = "")
	{
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Got.empty() ? "" : ": ", Got.c_str());
		if (!bOk) ++Bad;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Buf;
		Buf << In.rdbuf();
		Out = Buf.str();
		return true;
	}

	int Count(const std::string& Text, const std::string& What)
	{
		int N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + 1)) ++N;
		return N;
	}

	std::string Swapped(const std::string& Text, const std::string& From, const std::string& To)
	{
		const size_t At = Text.find(From);
		if (At == std::string::npos) return std::string();
		return Text.substr(0, At) + To + Text.substr(At + From.size());
	}

	std::string Num(double V)
	{
		char B[32];
		std::snprintf(B, sizeof B, "%.4f", V);
		return B;
	}

	uint64_t Fnv64(const std::string& Bytes)
	{
		uint64_t H = 0xcbf29ce484222325ull;
		for (const unsigned char C : Bytes)
		{
			H ^= C;
			H *= 0x100000001b3ull;
		}
		return H;
	}

	/** The text with every `,"shade":[...]` list taken out: a model file as it was before Tools/plane_shade.py. */
	std::string Unshaded(const std::string& Text)
	{
		std::string Out;
		Out.reserve(Text.size());
		const std::string Key = ",\"shade\":[";
		size_t From = 0;
		for (size_t At = Text.find(Key); At != std::string::npos; At = Text.find(Key, From))
		{
			const size_t Close = Text.find(']', At);
			if (Close == std::string::npos) break;
			Out.append(Text, From, At - From);
			From = Close + 1;
		}
		Out.append(Text, From, std::string::npos);
		return Out;
	}

	/** A body of the source, from its signature to the first line that is "}" alone. */
	std::string Body(const std::string& Src, const std::string& Signature)
	{
		const size_t At = Src.find(Signature);
		if (At == std::string::npos) return std::string();
		const size_t End = Src.find("\n}\n", At);
		return End == std::string::npos ? std::string() : Src.substr(At, End - At);
	}

	struct Lcg
	{
		uint64_t State = 0x2545F4914F6CDD1Dull;
		double Next()
		{
			State = State * 6364136223846793005ull + 1442695040888963407ull;
			return static_cast<double>(State >> 11) / 9007199254740992.0;
		}
	};

	bool Same(const AirSheen::Finish& A, double Rough, double Spec, double Metal)
	{
		return A.Rough == Rough && A.Spec == Spec && A.Metal == Metal;
	}

	bool Near(const AirSheen::Finish& A, double Rough, double Spec, double Metal)
	{
		return std::fabs(A.Rough - Rough) <= 1e-12 && std::fabs(A.Spec - Spec) <= 1e-12 && std::fabs(A.Metal - Metal) <= 1e-12;
	}

	AirSheen::Vec3 Way(double Up, double Round)
	{
		const double D = 3.14159265358979323846 / 180.0;
		return { std::cos(Up * D) * std::cos(Round * D), std::cos(Up * D) * std::sin(Round * D), std::sin(Up * D) };
	}

	double ToLinear(int Byte)
	{
		const double V = Byte / 255.0;
		return V <= 0.04045 ? V / 12.92 : std::pow((V + 0.055) / 1.055, 2.4);
	}

	int ToByte(double Linear)
	{
		const double V = std::min(std::max(Linear, 0.0), 1.0);
		const double S = V <= 0.0031308 ? V * 12.92 : std::pow(V, 1.0 / 2.4) * 1.055 - 0.055;
		return static_cast<int>(std::lround(S * 255.0));
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::fprintf(stderr, "usage: air_metal_test <Content> <Source/TheaterCommand> <Tools/build_content.py>\n");
		return 2;
	}
	const std::string Content = Argv[1], Src = Argv[2];
	std::string BaseText, SheenText, BareText, DatedText, Script;
	if (!ReadText(Content + "/Models/B17Fine.json", BaseText) || !ReadText(Content + "/Data/AirSkin/B17Fine-sheen.json", SheenText)
		|| !ReadText(Content + "/Models/MustangBare.json", BareText) || !ReadText(Content + "/Models/Mustang.json", DatedText) || !ReadText(Argv[3], Script))
	{
		std::fprintf(stderr, "cannot read the files\n");
		return 2;
	}
	AirUnitColours::Model Base;
	std::string Why;
	if (!AirUnitColours::ReadModel(BaseText, "B17Fine", Base, Why))
	{
		std::fprintf(stderr, "B17Fine.json does not read: %s\n", Why.c_str());
		return 2;
	}
	const size_t NearN = Base.Near.Count(), FarN = Base.Far.Count();

	std::printf("M1 the B-17's sheen file reads, and is her file's\n");
	Check(NearN == 148192 && FarN == 15534, "her counts (the game's B17SheenRead asks these: M9 holds its source to them)", std::to_string(NearN) + " / " + std::to_string(FarN));
	AirSheen::Sheen Sh;
	const bool bRead = AirSheen::Read(SheenText, NearN, FarN, Sh, Why);
	Check(bRead, "the sheen file reads", Why);
	if (!bRead) return 1;
	Check(Sh.Of == "B17Fine" && Sh.Near.Count() == NearN && Sh.Far.Count() == FarN, "laid on B17Fine, one a point");
	Check(Sh.BaseFnv64 == Fnv64(Unshaded(BaseText)) && Sh.BaseFnv64 != Fnv64(BaseText),
		"made for her file as it is but for its baked shade lists (B17Fine.json without them is byte for byte the base, FNV-1a 64)", Sh.BaseSha256.substr(0, 16));
	Check(Sh.CoatGloss == 39 && Sh.CoatMetal == 0, "her coat's finish 39/0 (no metal: her coat no fitting)", std::to_string(Sh.CoatGloss) + "/" + std::to_string(Sh.CoatMetal));
	Check(Count(SheenText, "mark") == 0 && Count(SheenText, "month") == 0 && Count(SheenText, "year") == 0, "no marks, months or years in it");
	{
		struct Fault
		{
			const char* What;
			std::string Text;
			size_t NearCount, FarCount;
		};
		const std::vector<Fault> Faults = {
			{ "not JSON", SheenText.substr(0, SheenText.size() / 2), NearN, FarN },
			{ "near one point short", SheenText, NearN + 1, FarN },
			{ "far one point more", SheenText, NearN, FarN - 1 },
			{ "a gloss of 101", Swapped(SheenText, "\"gloss\":[", "\"gloss\":[101,"), NearN + 1, FarN },
			{ "a fractional metal", Swapped(SheenText, "\"metal\":[", "\"metal\":[3.5,"), NearN + 1, FarN },
			{ "a month key", Swapped(SheenText, "\"sheen_of\"", "\"month\":4,\"sheen_of\""), NearN, FarN },
			{ "another model's", Swapped(SheenText, "\"sheen_of\":\"B17Fine\"", "\"sheen_of\":\"B17\""), NearN, FarN },
			{ "no far", Swapped(SheenText, "\"far\":{", "\"away\":{"), NearN, FarN },
		};
		for (const Fault& F : Faults)
		{
			AirSheen::Sheen No;
			std::string W;
			Check(!F.Text.empty() && !AirSheen::Read(F.Text, F.NearCount, F.FarCount, No, W), std::string("refused: ") + F.What, W);
		}
	}
	std::vector<float> NearShade, FarShade;
	const bool bShade = AirSheen::ReadShade(BaseText, NearN, FarN, NearShade, FarShade, Why);
	bool bShadeSame = bShade && Base.Near.Shade.size() == NearN && Base.Far.Shade.size() == FarN;
	for (size_t K = 0; bShadeSame && K < NearN; ++K) bShadeSame = std::fabs(NearShade[K] - Base.Near.Shade[K]) < 1e-6;
	for (size_t K = 0; bShadeSame && K < FarN; ++K) bShadeSame = std::fabs(FarShade[K] - Base.Far.Shade[K]) < 1e-6;
	Check(bShadeSame, "her baked shade read without parsing her file (ReadShade) is the file's own, point for point", Why);
	{
		std::vector<float> A, B;
		std::string W;
		Check(!AirSheen::ReadShade(BaseText, NearN + 1, FarN, A, B, W) && !AirSheen::ReadShade(Unshaded(BaseText), NearN, FarN, A, B, W),
			"ReadShade refuses another count, and a file with no shade", W);
	}

	std::printf("M2 the law: nothing carried is the ink exactly\n");
	{
		std::vector<AirSheen::Tune> Tunes(1);
		Lcg R;
		for (int K = 0; K < 50; ++K)
		{
			AirSheen::Tune T;
			T.Gain = 1.5 * R.Next();
			T.Floor = 0.9 * R.Next();
			T.Spec = 0.5 * R.Next();
			T.Metal = 1.5 * R.Next();
			T.Glare = R.Next();
			T.Graze = R.Next();
			T.MetalFrom = R.Next();
			Tunes.push_back(T);
		}
		bool bZero = true, bWhole = true, bChips = true;
		const double Roughs[] = { 0.9, 0.78, 0.6, 0.45, 0.3, 0.0 };
		const double Specs[] = { 0.15, 0.5 };
		const double Guards[] = { 0.0, 0.3, 1.0 };
		for (const AirSheen::Tune& T : Tunes)
		{
			for (const double Ir : Roughs)
			{
				for (const double Is : Specs)
				{
					for (const double G : Guards)
					{
						bZero = bZero && Same(AirSheen::Law(0.0, 0.0, Ir, Is, T, G), Ir, Is, 0.0);
						for (const double C : { 0.25, 1.0 })
						{
							// (M_MapSurface's own worn chips: roughness toward 0.34, metal 0.85 of the chip)
							bChips = bChips && Near(AirSheen::Law(0.0, 0.0, Ir, Is, T, G, C), Ir + (0.34 - Ir) * C, Is, 0.85 * C);
						}
					}
					for (int U = 0; U <= 18; ++U)
					{
						for (int V = 0; V <= 10; ++V)
						{
							bWhole = bWhole && Near(AirSheen::Law(U * 0.05, V * 0.1, Ir, Is, T, 1.0), Ir, Is, 0.0);
						}
					}
				}
			}
		}
		Check(bZero, "Law(0, 0) == (ink roughness, ink specular, 0) exactly: 6 inks x 2 speculars x 3 guards x 51 tunes");
		Check(bChips, "with the worn paint's chips: M_MapSurface's own numbers (rough toward 0.34, metal 0.85 of the chip)");
		Check(bWhole, "the guard whole: the ink's numbers wherever U and V (within 1e-12)");
		const AirSheen::Tune Default;
		const AirSheen::Vec3 Up{ 0.0, 0.0, 1.0 };
		Check(AirSheen::GuardOf(Up, Way(10.0, 180.0), Way(10.0, 0.0), Default) >= 1.0 - 1e-9, "glare guard whole at a 10 degree sun's exact mirror");
		bool bHigh = true;
		for (const double Up30 : { 30.5, 35.0, 45.0, 70.0 })
		{
			bHigh = bHigh && AirSheen::GuardOf(Up, Way(Up30, 180.0), Way(Up30, 0.0), Default) == 0.0;
		}
		Check(bHigh, "no guard with the sun over 30 degrees, even at its mirror");
		AirSheen::Tune Grazed;
		Grazed.Graze = 1.0;
		Check(AirSheen::GuardOf(Up, Way(5.0, 0.0), Way(10.0, 0.0), Default) == 0.0 && AirSheen::GuardOf(Up, Way(5.0, 0.0), Way(10.0, 0.0), Grazed) == 1.0,
			"a 5 degree grazing look: no guard by default, whole with the grazing guard asked");
		const double Nothing = AirSheen::GuardOf(Up, Way(10.0, 180.0), AirSheen::Vec3{}, Default);
		Check(std::isfinite(Nothing) && Nothing == 0.0, "no sun set (0,0,0): no guard, never NaN");
		Check(AirSheen::BareTune().Glare == 0.0 && AirSheen::GuardOf(Up, Way(10.0, 180.0), Way(10.0, 0.0), AirSheen::BareTune()) == 0.0,
			"bare metal has no glare guard (the art director, 27 Nov 04:58Z)");
	}

	std::printf("M3 her own points: the default tune, PlaneInk 0.9/0.15, no guard, her corners' shade at strength 1\n");
	{
		const AirSheen::Tune T;
		for (const bool bFar : { false, true })
		{
			const AirSheen::Level& L = Sh.LevelOf(bFar);
			const std::vector<float>& Shade = bFar ? FarShade : NearShade;
			int Floored = 0, Glass = 0, GlassDull = 0, Smooth = 0, Rough = 0, Spec = 0, Under = 0, Untouched = 0, Kept = 0, Deeper = 0, Nook = 0;
			for (size_t K = 0; K < L.Count(); ++K)
			{
				const double Light = AirLooks::ShadeKept(Shade[K], 1.0);
				const AirSheen::Carried C = AirSheen::Carry(L.Gloss[K], L.Metal[K], Light);
				const AirSheen::Carried Open = AirSheen::Carry(L.Gloss[K], L.Metal[K], 1.0);
				const AirSheen::Finish F = AirSheen::Law(C.U, C.V, 0.9, 0.15, T, 0.0);
				const bool bGlass = L.Gloss[K] < 12;
				Glass += bGlass ? 1 : 0;
				GlassDull += bGlass && !(F.Rough < 0.2) ? 1 : 0;
				Floored += !bGlass && F.Rough == T.Floor ? 1 : 0;
				Smooth += !bGlass && F.Rough < T.Floor - 1e-12 ? 1 : 0;
				Rough += F.Rough > 0.9 + 1e-12 ? 1 : 0;
				Spec += F.Spec < 0.15 - 1e-12 || F.Spec > 0.25 + 1e-12 ? 1 : 0;
				Under += L.Metal[K] <= 50 && F.Metal != 0.0 ? 1 : 0;
				// (her corner's shade never makes her sheen deeper than in the open, and makes it shallower where it is dark)
				Deeper += C.U > Open.U + 1e-7f ? 1 : 0;
				Nook += !bGlass && Light < 0.7 && Open.U > 0.05f && C.U < Open.U - 1e-4f ? 1 : 0;
				if (L.Gloss[K] == 90)
				{
					++Untouched;
					Kept += Same(F, 0.9, 0.15, 0.0) ? 0 : 1;
				}
			}
			const std::string Name = bFar ? "far" : "near";
			Check(Smooth == 0, Name + ": no paint smoother than the floor 0.45 (glass alone)", std::to_string(Smooth));
			Check(Rough == 0, Name + ": none rougher than today's 0.9");
			Check(Glass > 0 && GlassDull == 0, Name + ": every glass point glints (under 0.2 rough)", std::to_string(GlassDull) + " of " + std::to_string(Glass));
			Check(Spec == 0, Name + ": specular 0.15 to 0.25");
			Check(Under == 0, Name + ": no metal where her file's is 0.5 or under", std::to_string(Under));
			Check(Untouched > 0 && Kept == 0, Name + ": the untouched points (gloss 90) exactly today's", std::to_string(Untouched));
			Check(Deeper == 0 && Nook > 0, Name + ": her corners' shade only makes her sheen shallower", std::to_string(Nook) + " points in nooks shallower");
			std::printf("    %s: %d points at the floor, %d glass, %d untouched\n", Name.c_str(), Floored, Glass, Untouched);
		}
		const AirSheen::Carried Coat = AirSheen::Carry(Sh.CoatGloss, Sh.CoatMetal, 1.0);
		const AirSheen::Finish F = AirSheen::Law(Coat.U, Coat.V, 0.9, 0.15, T, 0.0);
		Check(std::fabs(F.Rough - 0.45) < 1e-6 && F.Metal == 0.0 && std::fabs(F.Spec - 0.25) < 1e-12, "her marks in her coat's finish (39/0): 0.45 rough, 0.25 specular, no metal", Num(F.Rough));
		const AirSheen::Carried Dark = AirSheen::Carry(39, 0, 0.0), Glassy = AirSheen::Carry(7, 0, 0.0);
		Check(Dark.U == 0.0f && Glassy.U > 0.8f, "a corner that keeps no light carries no sheen; her glass glints wherever it is", Num(Glassy.U));
	}

	std::printf("M4 metal on her true fittings alone (the art director's ruling)\n");
	{
		LandJson::Json Doc;
		std::string W;
		const bool bDoc = LandJson::Parse(SheenText, Doc, W);
		std::vector<std::string> Kept;
		for (size_t K = 0; bDoc && K < Doc["metal_paints"].Count(); ++K) Kept.push_back(Doc["metal_paints"].At(K).Str(""));
		const std::vector<std::string> Eight = { "steel", "blade", "line", "engine", "exhaust", "gunmetal", "hub", "head" };
		Check(bDoc && Kept == Eight && Sh.MetalPaints == Eight, "metal_paints: steel, blade, line, engine, exhaust, gunmetal, hub, head", W);
		for (const bool bFar : { false, true })
		{
			const AirSheen::Level& L = Sh.LevelOf(bFar);
			const AirUnitColours::Mesh& Me = bFar ? Base.Far : Base.Near;
			int Off = 0, Total = 0;
			std::map<std::string, int> Whole, OffBy;
			for (size_t K = 0; K < L.Count(); ++K)
			{
				const int Paint = Me.Paints[K];
				const std::string Name = Paint >= 0 && static_cast<size_t>(Paint) < Base.PaintNames.size() ? Base.PaintNames[static_cast<size_t>(Paint)] : std::string("?");
				const bool bFitting = std::find(Kept.begin(), Kept.end(), Name) != Kept.end();
				if (!bFitting && L.Metal[K] > 50)
				{
					++Off;
					++OffBy[Name];
				}
				if (L.Metal[K] >= 55)
				{
					++Whole[Name];
					++Total;
				}
			}
			std::string Got, OffGot;
			for (const auto& KV : Whole) Got += KV.first + " " + std::to_string(KV.second) + ", ";
			for (const auto& KV : OffBy) OffGot += KV.first + " " + std::to_string(KV.second) + ", ";
			Check(Off == 0, std::string(bFar ? "far" : "near") + ": no point of a paint outside the eight draws metal (over the start 0.5)", OffGot + std::to_string(Off));
			std::printf("    %s: metal 0.55 or more at %d points: %s\n", bFar ? "far" : "near", Total, Got.c_str());
		}
	}

	std::printf("M5 the launch words' numbers\n");
	{
		AirSheen::Tune T;
		std::string W;
		Check(AirSheen::ParseTune("0.5,0.6,0.2,0.8", T, W) && T.Gain == 0.5 && T.Floor == 0.6 && T.Spec == 0.2 && T.Metal == 0.8 && T.Glare == 1.0 && T.MetalFrom == 0.5,
			"-TheaterAirB17SheenInk: four given, the rest kept");
		T = AirSheen::Tune();
		Check(!AirSheen::ParseTune("2,2,2,2,2,2,2", T, W) && T.Gain == 1.5 && T.Floor == 0.9 && T.Spec == 0.5 && T.Metal == 1.5 && T.Glare == 1.0 && T.Graze == 1.0 && T.MetalFrom == 1.0,
			"every number clamped, said", W);
		T = AirSheen::Tune();
		Check(!AirSheen::ParseTune("nan,x", T, W) && T.Gain == 1.0 && T.Floor == 0.45, "never NaN, a word not a number kept", W);
		AirSheen::Tune B = AirSheen::BareTune();
		Check(AirSheen::ParseTune(",0.32", B, W) && B.Floor == 0.32 && B.Glare == 0.0, "-TheaterAirMustangMetalInk=,0.32: the art director's fall-back floor over her own");
		AirSheen::FillTune Fl;
		Check(Fl.Strength == 1.0 && Fl.Sky == 0.10 && Fl.Below == 1.0 && Fl.SunHold == 0.5 && Fl.Mirror == 1.0, "the fill's defaults: strength 1, sky 0.10, below 1, sunhold 0.5, mirror 1");
		Check(AirSheen::ParseFill("1.4,,0.8", Fl, W) && Fl.Strength == 1.4 && Fl.Sky == 0.10 && Fl.Below == 0.8 && Fl.SunHold == 0.5, "-TheaterAirSkyFill=1.4,,0.8: strength and below, the rest kept");
		Fl = AirSheen::FillTune();
		Check(!AirSheen::ParseFill("9,9,9,9,9", Fl, W) && Fl.Strength == 3.0 && Fl.Sky == 1.0 && Fl.Below == 3.0 && Fl.SunHold == 1.0 && Fl.Mirror == 2.0, "each clamped, said", W);
		Fl = AirSheen::FillTune();
		Check(!AirSheen::ParseFill("inf,,,,,1", Fl, W) && Fl.Strength == 1.0, "never infinite; a sixth number said", W);
	}

	std::printf("M6 the silver Mustang: Content/Models/MustangBare.json\n");
	{
		AirSheen::OwnFinish F;
		const bool bOwn = AirSheen::ReadOwn(BareText, F, Why);
		AirUnitColours::Model Bare;
		std::string BareWhy;
		const bool bModel = AirUnitColours::ReadModel(BareText, "MustangBare", Bare, BareWhy);
		Check(bOwn && bModel && F.Near.Count() == 40649 && F.Far.Count() == 4756 && F.NearShade.size() == 40649 && F.FarShade.size() == 4756 && Bare.Near.Count() == 40649,
			"read: near 40,649 and far 4,756 points, gloss, metal and shade each one a point", Why + BareWhy);
		if (bOwn && bModel)
		{
			double ShadeSum = 0.0, Least = 1.0;
			for (const float S : F.NearShade)
			{
				ShadeSum += S;
				Least = std::min(Least, static_cast<double>(S));
			}
			Check(ShadeSum / static_cast<double>(F.NearShade.size()) > 0.8 && Least >= 0.2, "her shade Tools/plane_shade.py's corner shade (mean over 0.8, the darkest corner kept over 0.2), not issue-13's contact shade",
				Num(ShadeSum / static_cast<double>(F.NearShade.size())) + ", darkest " + Num(Least));
			std::map<std::string, std::set<int>> Glosses, Metals;
			for (size_t K = 0; K < F.Near.Count(); ++K)
			{
				const int P = Bare.Near.Paints[K];
				const std::string Name = P >= 0 && static_cast<size_t>(P) < Bare.PaintNames.size() ? Bare.PaintNames[static_cast<size_t>(P)] : "?";
				Glosses[Name].insert(F.Near.Gloss[K]);
				Metals[Name].insert(F.Near.Metal[K]);
			}
			auto All = [&](const char* Paint, int Lo, int Hi, int Metal)
			{
				if (Glosses[Paint].empty()) return false;
				for (const int G : Glosses[Paint]) if (G < Lo || G > Hi) return false;
				return Metals[Paint].size() == 1 && *Metals[Paint].begin() == Metal;
			};
			Check(All("upper", 25, 35, 100) && All("under", 25, 35, 100) && All("frame", 25, 32, 100), "bare skin (upper, under, canopy frame): metal 100, gloss 25 to 35 (the art director's pick)");
			Check(All("nose", 50, 100, 0) && All("boss", 50, 100, 0) && All("glare", 50, 100, 0) && All("band", 50, 100, 0) && All("band_under", 50, 100, 0),
				"her black paint (nose, spinner, anti-glare panel, bands): metal 0, gloss 50 or more (paint stays paint)");
			Check(All("glass", 7, 7, 0), "her glass: gloss 7, no metal");
			Check(F.MarkGloss == 50 && F.MarkMetal == 0, "her marks (star and bar, number), laid after her file's points: satin, no metal");
			const int Upper = Bare.Paint("upper");
			Check(Upper >= 0 && Bare.Colours[static_cast<size_t>(Upper)] == AirUnitColours::Rgb{ 0xE0, 0xE3, 0xE5 }, "her skin E0E3E5 (the art director's pick)");
			// (her rivets, seams and lines on her black paint: metal 0 in issue-13's file, pale studs on black; Tools/mustang_bare.py
			// gave each the paint of the black it lies on. So no plate paint is left unpolished, and her black paints are black)
			int PlateOnBlack = 0, Blackest = 0, BlackPoints = 0;
			for (size_t K = 0; K < F.Near.Count(); ++K)
			{
				const int P = Bare.Near.Paints[K];
				if (P < 0 || static_cast<size_t>(P) >= Bare.Colours.size()) continue;
				const std::string& Name = Bare.PaintNames[static_cast<size_t>(P)];
				const bool bPlate = Name == "line" || Name == "rivet" || Name == "rivet_under" || Name == "seam" || Name == "seam_under";
				const bool bBlack = Name == "nose" || Name == "boss" || Name == "glare" || Name == "band" || Name == "band_under";
				PlateOnBlack += bPlate && F.Near.Metal[K] == 0 ? 1 : 0;
				if (bBlack)
				{
					const AirUnitColours::Rgb& C = Bare.Colours[static_cast<size_t>(P)];
					++BlackPoints;
					Blackest = std::max({ Blackest, static_cast<int>(C.R), static_cast<int>(C.G), static_cast<int>(C.B) });
				}
			}
			Check(PlateOnBlack == 0 && BlackPoints > 0 && Blackest <= 0x1C, "no rivet, seam or line left unpolished (issue-13's 1,819 on her black now her black's own paint): no pale studs on black",
				std::to_string(PlateOnBlack) + " left; " + std::to_string(BlackPoints) + " black points, lightest " + std::to_string(Blackest));
			const AirSheen::Tune BT = AirSheen::BareTune();
			const AirSheen::Carried Skin = AirSheen::Carry(28, 100, 1.0);
			const AirSheen::Finish Polished = AirSheen::Law(Skin.U, Skin.V, 0.9, 0.15, BT, 0.0);
			Check(std::fabs(Polished.Rough - 0.28) < 1e-6 && Polished.Metal == 1.0 && BT.Floor == 0.25, "her open skin polished aluminium: 0.28 rough over her own floor 0.25, metal 1", Num(Polished.Rough));
			const AirSheen::Carried Black = AirSheen::Carry(60, 0, 1.0);
			const AirSheen::Finish Satin = AirSheen::Law(Black.U, Black.V, 0.9, 0.15, BT, 0.0);
			Check(Satin.Metal == 0.0 && Satin.Rough > 0.25 && Satin.Rough < 0.9, "her black paint satin, no metal", Num(Satin.Rough));
		}
		Check(BareText.find("\"schemes\"") == std::string::npos, "her file carries no paint by date");
		Check(AirSheen::BareFromMonth(DatedText) == 1944 * 12 + 3, "she flies bare from her dated file's natural metal scheme, April 1944 (with one look, every month)",
			std::to_string(AirSheen::BareFromMonth(DatedText)));
		Check(AirSheen::BareFromMonth(BareText) == -1 && AirSheen::BareFromMonth("{}") == -1, "none where no scheme names natural metal");
	}

	std::printf("M7 the fill: the sky above and the deck, sea or ground below\n");
	{
		const double Pi = 3.14159265358979323846;
		const AirSheen::FillTune T;
		AirSheen::Rgb Sky, Below;
		// (Bremen's deck: the view down 0.77 bright, a clear sky over it)
		const double Under = AirSheen::UnderOf(0.77, false);
		AirSheen::FillOf(7.0, 1.0, Under, 0.77, false, false, T, Sky, Below);
		const AirSheen::Rgb Olive{ ToLinear(0x4F), ToLinear(0x52), ToLinear(0x36) };
		const AirSheen::Vec3 Sun = Way(35.0, 0.0), Eye = Way(10.0, 200.0);
		// (a belly: what the UnderLight gave it, a light of Under in the deck's near white straight up: albedo x E / pi)
		const AirSheen::Rgb Belly = AirSheen::FillLaw(Olive, { 0, 0, -1 }, Eye, Sun, T.SunHold, Sky, Below, 0.0, T.Mirror);
		const double Lamp = Under / Pi;
		Check(std::fabs(Belly.G - Olive.G * 0.97 * Lamp) < 1e-9 && std::fabs(Belly.R - Olive.R * 0.95 * Lamp) < 1e-9,
			"a belly over the deck gets from the fill what it got from the UnderLight (the art director's 80 to 110 of a1acb552)", Num(Belly.G / Olive.G));
		Check(std::fabs(AirSheen::UnderOf(0.06, false) - 0.23) < 1e-12 && std::fabs(Under - (0.23 + 0.62 * 0.71)) < 1e-12 && AirSheen::UnderOf(0.77, true) == 0.0,
			"UnderOf the UnderLight's own sum (0.23 over the dark sea, 0.67 over a whole deck, none by night)");
		// (the shaded side, square to the sun's way across: half the sky's and half the deck's light, none held)
		const AirSheen::Rgb Side = AirSheen::FillLaw(Olive, Way(0.0, 180.0), Eye, Sun, T.SunHold, Sky, Below, 0.0, T.Mirror);
		Check(std::fabs(Side.G - Olive.G * 0.5 * (Sky.G + Below.G)) < 1e-12 && Side.G > 0.0, "a shaded side: half of the sky above and half of the deck below");
		const AirSheen::Rgb Lit = AirSheen::FillLaw(Olive, Sun, Eye, Sun, T.SunHold, Sky, Below, 0.0, T.Mirror);
		const AirSheen::Rgb LitFree = AirSheen::FillLaw(Olive, Sun, Eye, Sun, 0.0, Sky, Below, 0.0, T.Mirror);
		Check(std::fabs(Lit.G - LitFree.G * 0.5) < 1e-12, "a face square to the sun keeps half its fill (SunHold 0.5): the sunlit side as passed, near enough");
		// (the measured case: Brian's picture 2, the B-17s' shaded sides (25,26,24) over the deck, her sunlit fin (131,121,90))
		const double SunG = 7.0 / Pi;                              // a face square to the key: 7 / pi of its colour
		const double ShadeShare = 0.5 * (Sky.G + Below.G) / SunG;  // the fill on a shaded side, as a share of the sun's
		const double Exposed = ToLinear(121) / (Olive.G * SunG);    // the picture's exposure, from the sunlit fin
		const int Before = 26, After = ToByte(ToLinear(Before) + Olive.G * 0.5 * (Sky.G + Below.G) * Exposed);
		Check(ShadeShare > 0.08 && ShadeShare < 0.25 && After >= 45 && After <= 75,
			"the shaded side's light 0.08 to 0.25 of the sun's (a sunlit sky and bright deck: AIR-SCENE item 102's sources); picture 2's shaded side 26 of 255 to 45 to 75",
			Num(ShadeShare) + " of the sun's: " + std::to_string(Before) + " to " + std::to_string(After));
		// (bare metal: no colour of its own from the fill, the sky and the deck mirrored in its own colour)
		const AirSheen::Rgb Alu{ ToLinear(0xE0), ToLinear(0xE3), ToLinear(0xE5) };
		const AirSheen::Vec3 Top{ 0, 0, 1 };
		// (seen from straight over her back the eye's way mirrors straight up, into the sky; from under her belly, down)
		const AirSheen::Rgb Mirrored = AirSheen::FillLaw(Alu, Top, Top, Sun, T.SunHold, Sky, Below, 1.0, 1.0);
		const AirSheen::Rgb Down = AirSheen::FillLaw(Alu, { 0, 0, -1 }, { 0, 0, -1 }, Sun, T.SunHold, Sky, Below, 1.0, 1.0);
		const AirSheen::Rgb Slant = AirSheen::FillLaw(Alu, Top, Way(30.0, 180.0), Sun, T.SunHold, Sky, Below, 1.0, 1.0);
		Check(std::fabs(Mirrored.B - Alu.B * Sky.B) < 1e-12 && std::fabs(Down.G - Alu.G * Below.G) < 1e-12
				&& std::fabs(Slant.G - Alu.G * (Below.G + (Sky.G - Below.G) * 0.75)) < 1e-12,
			"her bare metal mirrors the sky on her back and the deck on her belly, by where the eye's way mirrors (2 (N.E) N - E)");
		Check(AirSheen::FillLaw(Alu, Top, Way(30.0, 180.0), Sun, T.SunHold, Sky, Below, 1.0, 0.0).G == 0.0, "FillMirror 0: no mirror");
		AirSheen::Rgb NightSky, NightBelow;
		AirSheen::FillOf(7.0, 1.0, Under, 0.77, true, false, T, NightSky, NightBelow);
		Check(NightSky.G == 0.0 && NightBelow.G == 0.0, "by night nothing");
		AirSheen::FillTune Off;
		Off.Strength = 0.0;
		AirSheen::Rgb OffSky, OffBelow;
		AirSheen::FillOf(7.0, 1.0, Under, 0.77, false, false, Off, OffSky, OffBelow);
		Check(OffSky.G == 0.0 && OffBelow.G == 0.0 && AirSheen::FillLaw(Olive, Top, Eye, Sun, 0.5, OffSky, OffBelow, 0.0, 1.0).G == 0.0, "strength 0: nothing, as the material's defaults are");
		AirSheen::Rgb SeaSky, SeaBelow, LandSky, LandBelow;
		AirSheen::FillOf(7.0, 0.6, AirSheen::UnderOf(0.06, false), 0.06, false, false, T, SeaSky, SeaBelow);
		AirSheen::FillOf(7.0, 0.6, AirSheen::UnderOf(0.06, false), 0.06, false, true, T, LandSky, LandBelow);
		Check(SeaBelow.B > SeaBelow.R && LandBelow.G > LandBelow.B && SeaSky.G < Sky.G && SeaBelow.G < Below.G, "under the cloud: a greyer sky, the dark sea blue-grey, the land grey-green, both darker than the deck");
		std::printf("    over Bremen's deck: sky (%.3f,%.3f,%.3f), below (%.3f,%.3f,%.3f); over the sea under cloud: sky %.3f, below %.3f\n", Sky.R, Sky.G, Sky.B, Below.R, Below.G, Below.B, SeaSky.G,
			SeaBelow.G);
	}

	std::printf("M8 M_AirPaint's nodes (Tools/build_content.py, its \"if air:\" block)\n");
	{
		const size_t From = Script.find("\n    if air:\n        # M_AirPaint");
		const size_t To = From == std::string::npos ? std::string::npos : Script.find("\n    finish(m)\n", From);
		const std::string Block = From == std::string::npos || To == std::string::npos ? std::string() : Script.substr(From, To - From);
		Check(!Block.empty(), "the block found");
		struct Param
		{
			std::string Name;
			double Default;
		};
		std::vector<Param> Params;
		for (size_t At = Block.find("scalar(m, \""); At != std::string::npos; At = Block.find("scalar(m, \"", At + 1))
		{
			const size_t NameAt = At + 11, NameEnd = Block.find('"', NameAt);
			if (NameEnd == std::string::npos) break;
			const size_t ValueAt = Block.find(", ", NameEnd) + 2;
			Params.push_back({ Block.substr(NameAt, NameEnd - NameAt), std::strtod(Block.c_str() + ValueAt, nullptr) });
		}
		const AirSheen::Tune T;
		const std::vector<Param> Wanted = { { "Roughness", 0.9 }, { "Specular", 0.25 }, { "SheenEdge", T.Edge }, { "SheenGain", T.Gain }, { "SheenGlassBelow", T.GlassBelow },
			{ "SheenFloor", T.Floor }, { "SheenSpec", T.Spec }, { "SheenMetalFrom", T.MetalFrom }, { "SheenMetal", T.Metal }, { "SheenLowSun", T.LowSun }, { "SheenGlare", T.Glare },
			{ "SheenGraze", T.Graze }, { "FillMirror", 1.0 }, { "FillEdition", AirSheen::FillEdition } };
		bool bAll = Params.size() == Wanted.size();
		std::string Got;
		for (const Param& W : Wanted)
		{
			int Found = 0;
			for (const Param& P : Params)
			{
				if (P.Name == W.Name)
				{
					++Found;
					bAll = bAll && std::fabs(P.Default - W.Default) < 1e-12;
				}
			}
			bAll = bAll && Found == 1;
			if (Found != 1) Got += W.Name + " ";
		}
		Check(bAll, "its scalar parameters, each once, with AirSheen's defaults (the sentinels SheenEdge 20 and FillEdition 1)", Got + std::to_string(Params.size()) + " found");
		Check(Count(Block, "vector(m, \"SheenSun\", (0.0, 0.0, 0.0, 0.0),") == 1 && Count(Block, "vector(m, \"FillSky\", (0.0, 0.0, 0.0, 0.0),") == 1
				&& Count(Block, "vector(m, \"FillBelow\", (0.0, 0.0, 0.0, 0.0),") == 1 && Count(Block, "vector(m, \"FillSun\", (0.0, 0.0, 0.0, 0.0),") == 1,
			"SheenSun, FillSky, FillBelow and FillSun nothing until C++ sets them: no guard, no fill");
		Check(Count(Block, "to_property(") == 4 && Count(Block, "MP_ROUGHNESS") == 1 && Count(Block, "MP_SPECULAR") == 1 && Count(Block, "MP_METALLIC") == 1
				&& Count(Block, "MP_EMISSIVE_COLOR") == 1 && Count(Block, "to_property(sky_fill if field else plus(m, given, sky_fill, ") == 1,
			"roughness, specular, metal and emissive each connected once; the emissive the sky's fill, on the battles' own form with no figure's fill to add");
		Check(Count(Script, "    if not air and wears:\n        to_property(times(m, chipped, 0.85, 750, -700), \"\", unreal.MaterialProperty.MP_METALLIC)\n") == 1
				&& Count(Script, "    if not air and not field:\n        # (M_AirPaint wires its emissive below: this, and the sky's and the cloud's light on the aircraft)\n        to_property(given, \"\", unreal.MaterialProperty.MP_EMISSIVE_COLOR)\n") == 1
				&& Count(Script, "    if not air:\n        # (M_AirPaint wires its own roughness and specular below; the ground's roughness above is left unwired there)\n") == 1,
			"M_MapSurface's own metal, emissive, roughness and specular kept as they were, under if not air");
		// (the builder's own line names "air", off by default; what other materials add after it, as the campaign map's
		// "shroud" did on 23 December, is theirs, so the line is read as far as "air" and no further)
		Check(Count(Script, "alpha_rough=False, air=False") == 1 && Count(Script, "def build_map_surface(name=\"M_MapSurface\", ") == 1
				&& Count(Script, "build_map_surface(\"M_AirPaint\", air=True, field=True, grained=False)") == 1
				&& Count(Script, "(\"M_AirPaint\", build_air_paint_or_tell)") == 1 && Count(Script, "M_AirPaint was not built") == 1,
			"M_AirPaint built when missing or asked (TC_REBUILD=M_AirPaint), told when it fails");
	}

	std::printf("M9 the Unreal side, from its source\n");
	{
		std::string Battle, BattleH, Rules, StateH, Ship, Earned;
		Check(ReadText(Src + "/Battle/AirBattle.cpp", Battle) && ReadText(Src + "/Battle/AirBattle.h", BattleH) && ReadText(Src + "/Battle/LandLive.cpp", Rules)
				&& ReadText(Src + "/Battle/AirBattleState.h", StateH) && ReadText(Src + "/Release2Ship.cpp", Ship) && ReadText(Src + "/Battle/AirBattleUnitColours.inl", Earned),
			"the air battle's source read");
		Check(Count(Rules, "{ TEXT(\"flyB17Sheen\"), TEXT(\"B-17 paint sheen\"), ") == 1 && Count(Rules, "TEXT(\"TheaterAirNoB17Sheen\"), false, TEXT(\"TheaterAirB17Sheen\") }") == 1
				&& Count(Rules, "{ TEXT(\"flyMustangMetal\"), TEXT(\"Silver Mustang\"), ") == 1 && Count(Rules, "TEXT(\"TheaterAirNoMustangMetal\"), false, TEXT(\"TheaterAirMustangMetal\") }") == 1
				&& Count(Rules, "{ TEXT(\"flySkyFill\"), TEXT(\"Light from the sky and the cloud below on aircraft\"), ") == 1
				&& Count(Rules, "TEXT(\"TheaterAirNoSkyFill\"), false, TEXT(\"TheaterAirSkyFill\") }") == 1,
			"the three rows on the Battle rules card, each with its launch words");
		Check(Count(Ship, "{ TEXT(\"flyB17Sheen\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyB17Sheen\"), true, ") == 1
				&& Count(Ship, "{ TEXT(\"flyMustangMetal\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyMustangMetal\"), true, ") == 1
				&& Count(Ship, "{ TEXT(\"flySkyFill\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flySkyFill\"), true, ") == 1,
			"each shipped ON (Release2Ship)");
		Check(Count(StateH, "int B17SheenOn = -1;") == 1 && Count(StateH, "int MustangMetalOn = -1;") == 1 && Count(StateH, "int SkyFillOn = -1;") == 1, "the state's three begin unread");
		bool bOrder = true;
		int Starts = 0;
		for (size_t At = Battle.find("\tB17FineRead();"); At != std::string::npos; At = Battle.find("\tB17FineRead();", At + 1))
		{
			++Starts;
			const size_t Sheen = Battle.find("\tB17SheenRead();", At), Bare = Battle.find("\tMustangMetalRead();", At);
			bOrder = bOrder && Sheen != std::string::npos && Sheen - At < 200 && Bare != std::string::npos && Bare - At < 300;
		}
		Check(Starts == 2 && bOrder && Count(Battle, "\tB17SheenRead();") == 2 && Count(Battle, "\tMustangMetalRead();") == 2, "both read at both battle starts, right after the Finer B-17's row");
		for (const char* Sig : { "void AAirBattle::B17SheenRead()", "void AAirBattle::MustangMetalRead()" })
		{
			const std::string Read = Body(Battle, Sig);
			const bool bB17 = std::string(Sig).find("B17") != std::string::npos;
			const size_t Unset = Read.find(bB17 ? "SheenNow = nullptr;" : "BareNow = nullptr;");
			const size_t Rule = Read.find(bB17 ? "if (!FLandLive::RuleNow(TEXT(\"flyB17Sheen\")))" : "if (!FLandLive::RuleNow(TEXT(\"flyMustangMetal\")))");
			const size_t File = Read.find("FFileHelper::LoadFileToArray("), Said = Read.find("UE_LOG"), On = Read.find(bB17 ? "State->B17SheenOn = 1;" : "State->MustangMetalOn = 1;");
			Check(!Read.empty() && Unset < Rule && Rule != std::string::npos && Rule < File && File != std::string::npos && Rule < Said && On != std::string::npos && File < On,
				std::string(Sig + 17) + ": unset first, then its row asked before any file is read or any line said");
		}
		Check(Body(Battle, "void AAirBattle::B17SheenRead()").find("if (State->B17FineOn != 1)") != std::string::npos, "the sheen only on the Finer B-17 (her file's finish)");
		// (the sheen file is read against her file's own point counts, written out in the source: a file with a point more
		// and the source left behind would leave her matt in the game with every check here passing)
		Check(Body(Battle, "void AAirBattle::B17SheenRead()").find("constexpr size_t NearPoints = " + std::to_string(NearN) + ", FarPoints = " + std::to_string(FarN) + ";") != std::string::npos,
			"B17SheenRead asks her file's own counts", std::to_string(NearN) + " / " + std::to_string(FarN));
		Check(Count(Battle, "FLandLive::RuleNow(TEXT(\"flySkyFill\"))") == 1 && Count(Battle, "S.SkyFillOn = FLandLive::RuleNow(TEXT(\"flySkyFill\")) ? 1 : 0;") == 1, "the fill's row read once, in AirRowsRead");
		// (the material: loaded only with a row on, its sentinels read before anything is set, never set)
		const size_t Gate = Battle.find("if (PlaneInk && ((S.B17SheenOn == 1 && SheenNow) || (S.MustangMetalOn == 1 && BareNow) || S.SkyFillOn == 1))");
		const size_t Load = Battle.find("TEXT(\"/Game/Campaign/Materials/M_AirPaint.M_AirPaint\")");
		const size_t Sentinel = Battle.find("K2_GetScalarParameterValue(TEXT(\"SheenEdge\"))"), Edition = Battle.find("K2_GetScalarParameterValue(TEXT(\"FillEdition\"))");
		const size_t FirstSet = Battle.find("AirMade->SetScalarParameterValue(");
		Check(Count(Battle, "M_AirPaint.M_AirPaint") == 1 && Gate != std::string::npos && Gate < Load && Load - Gate < 300 && Sentinel < FirstSet && Edition < FirstSet
				&& Count(Battle, "SetScalarParameterValue(TEXT(\"SheenEdge\")") == 0 && Count(Battle, "SetScalarParameterValue(TEXT(\"FillEdition\")") == 0,
			"M_AirPaint loaded only with a row on, its two sentinels read before anything is set and never set");
		Check(Count(Battle, "S.B17SheenOn = 0;\n\t\t\tS.MustangMetalOn = 0;\n\t\t\tS.SkyFillOn = 0;") == 1, "a missing or stale M_AirPaint turns all three off (every aircraft as before)");
		const std::string Ink = Body(Battle, "UMaterialInterface* AAirBattle::InkFor(const FString& Shape, bool bCopies) const");
		Check(Ink.find("if (SheenInk && Shape.Contains(TEXT(\"|sheen\")))") != std::string::npos && Ink.find("if (BareInk && Shape.StartsWith(TEXT(\"MustangBare:\")))") != std::string::npos
				&& Ink.find("return bCopies ? PlaneInk.Get() : SkinInk();") != std::string::npos,
			"InkFor: SkinInk or PlaneInk, as before, for every shape not made with her own finish (or with its row off)");
		Check(Count(Battle, "\tif (bSheen)\n\t{\n\t\tShapeKey += TEXT(\"|sheen\");\n\t}") == 1 && Count(Battle, "+= TEXT(\"|sheen\")") == 1
				&& Count(Battle, "const bool bSheen = State && State->B17SheenOn == 1 && SheenNow && ") == 1
				&& Count(Battle, "const bool bBare = State && State->MustangMetalOn == 1 && BareNow && ") == 1
				&& Count(Battle, "return State && State->MustangMetalOn == 1 && BareNow && ") == 1 && Count(Battle, "const bool bBare = BareStands();") == 2
				&& Count(Battle, "return bPlanesFine ? AirParts::Wide(AirShow::FinePlaneFileOf(AirParts::Narrow(Name), true)) : Name;") == 1 && Count(Battle, "bBare && Filed == TEXT(\"Mustang\") ? FString(TEXT(\"MustangBare\")) : Filed;") == 1,
			"'|sheen' added to her key only with her row on; the bare Mustang's name only with hers");
		int Onto = 0, Guarded = 0;
		for (size_t At = Battle.find("AirParts::SheenOnto("); At != std::string::npos; At = Battle.find("AirParts::SheenOnto(", At + 1))
		{
			++Onto;
			const size_t If = Battle.rfind("if (bSheen)", At), Else = Battle.rfind("else if (bBare)", At);
			Guarded += (If != std::string::npos && At - If < 40) || (Else != std::string::npos && At - Else < 40) ? 1 : 0;
		}
		Check(Onto == 4 && Guarded == 4, "her finish laid on her near and far shapes, each behind its row", std::to_string(Onto) + " / " + std::to_string(Guarded));
		Check(Count(Battle, "return Carried.Num() == Points && Points > 0 ? Carried : None;") == 1 && Count(Battle, "Shape.Sheen.Num() == Count ? FVector2f(") == 1
				&& Count(Battle, "TArray<FVector2D>(), First->Colors") == 0 && Count(Earned, "First->Sheen.Num() == First->Points.Num() ? First->Sheen : TArray<FVector2D>()") == 1,
			"no sheen, no texture coordinate on her own mesh and zero on the copies, as before");
		Check(Count(Battle, "(::UnitTable::OneLook() || (BareFromMonth >= 0 && ::UnitTable::Month() >= BareFromMonth))") == 1
				&& Count(Battle, "const FString Name = bBare && Filed == TEXT(\"Mustang\") ? FString(TEXT(\"MustangBare\")) : Filed;") == 1
				&& Count(Battle, "(bBare ? TEXT(\"|bare\") : TEXT(\"\"))") == 1,
			"a Mustang drawn bare with her row on from her natural metal month (every month with one look), kept apart by '|bare'");
		const std::string Light = Body(Battle, "void AAirBattle::LightTheBattle()");
		Check(Light.find("const bool bLampInFill = State.IsValid() && State->SkyFillOn == 1 && bPlaneInksAir;") != std::string::npos
				&& Light.find("const float Want = bNight || bLampInFill ? 0.0f : UnderScale * static_cast<float>(0.23 + 0.62 * FMath::Max(0.0, WeatherBounce - 0.06));") != std::string::npos
				&& Light.find("SkyFillSet(UnderScale);") != std::string::npos,
			"the UnderLight dark only with the fill on (its light the fill's lower half: AirSheen::UnderOf is its own sum), the fill set as the day's light moves");
		const std::string Fill = Body(Battle, "void AAirBattle::SkyFillSet(double UnderScale)");
		Check(Fill.find("if (!State.IsValid() || State->SkyFillOn != 1 || !bPlaneInksAir)") != std::string::npos
				&& Fill.find("AirSheen::FillOf(7.0, WeatherSky, UnderScale * AirSheen::UnderOf(WeatherBounce, bNight), WeatherBounce, bNight, bOverLand, FillNow, Above, Under);") != std::string::npos
				&& Fill.find("if (SkyNow.Equals(FillSkyWas, 0.002f) && BelowNow.Equals(FillBelowWas, 0.002f))") != std::string::npos,
			"the fill nothing with its row off, from the key's day strength and the day's light where the eye is, set only when it moves");
		Check(Count(Battle, "if (bFillInks)\n\t\t\t{") == 1 && Count(Battle, "bPlaneInksAir = true;") == 1 && Count(Battle, "bPlaneInksAir = false;") == 1,
			"the plain inks on M_AirPaint only with the fill on");
		Check(Count(Battle, "\tHideTheTable();\n\tLayDeckShade();\n") == 1 && Battle.find("\tSheenSunSet();", Battle.find("\tHideTheTable();\n\tLayDeckShade();\n")) - Battle.find("\tHideTheTable();\n\tLayDeckShade();\n") < 400,
			"the glare guard's and the fill's sun set after HideTheTable, where the key light is aimed");
		Check(Count(Battle, "CopiesFor(CopiesKey, Lit->bShadow, Still, bLight ? PlaneInk.Get() : InkFor(Lit->Shape, true))") == 1
				&& Count(Battle, "StillOf(this, *From, bLight ? PlaneInk.Get() : InkFor(Shape, true),") == 1 && Count(Battle, "InkFor(Made->Shape, false)") == 5 // (the fourth the row flyGlass's lining, the fifth flyGunsTurn's guns)
				&& Count(Battle, "InkFor(ShapeKey, false)") == 1 && Count(Battle, "if (SheenInk)\n\t{\n\t\tQuad(TEXT(\"AirWarmSheen\")") == 1,
			"every section and copy of her shapes on InkFor; her inks warmed under the black");
	}
	std::printf("air_metal_test: %s (%d failed)\n", Bad ? "FAILED" : "ok", Bad);
	return Bad ? 1 : 0;
}
