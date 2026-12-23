#include "Battle/AirSheen.h"

#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace AirSheen
{
	namespace
	{
		/** A key that would make paint depend on the date, or carry marks: refused anywhere in the sheen file (pass 2's rule). */
		bool SheenKeyRefused(const std::string& Key)
		{
			std::string Low = Key;
			for (char& C : Low)
			{
				C = static_cast<char>(C >= 'A' && C <= 'Z' ? C - 'A' + 'a' : C);
			}
			return Low == "from" || Low.find("month") != std::string::npos || Low.find("year") != std::string::npos
				|| Low.find("scheme") != std::string::npos || Low.find("mark") != std::string::npos;
		}

		bool SheenKeysClean(const LandJson::Json& Node, std::string& Why)
		{
			if (Node.IsObject())
			{
				for (size_t K = 0; K < Node.Keys.size(); ++K)
				{
					if (SheenKeyRefused(Node.Keys[K]))
					{
						Why = "the key \"" + Node.Keys[K] + "\" (paint never by date, and no marks)";
						return false;
					}
					if (!SheenKeysClean(Node.Values[K], Why))
					{
						return false;
					}
				}
			}
			else if (Node.IsArray())
			{
				for (const LandJson::Json& Item : Node.Items)
				{
					if ((Item.IsObject() || Item.IsArray()) && !SheenKeysClean(Item, Why))
					{
						return false;
					}
				}
			}
			return true;
		}

		bool SheenHex(const std::string& Text, size_t Digits, uint64_t& Out)
		{
			if (Text.size() != Digits)
			{
				return false;
			}
			uint64_t V = 0;
			for (const char C : Text)
			{
				const int D = C >= '0' && C <= '9' ? C - '0' : C >= 'a' && C <= 'f' ? C - 'a' + 10 : C >= 'A' && C <= 'F' ? C - 'A' + 10 : -1;
				if (D < 0)
				{
					return false;
				}
				V = (V << 4) | static_cast<uint64_t>(D);
			}
			Out = V;
			return true;
		}

		bool SheenSha(const std::string& Sha)
		{
			uint64_t Part = 0;
			if (Sha.size() != 64)
			{
				return false;
			}
			for (size_t At = 0; At < 64; At += 16)
			{
				if (!SheenHex(Sha.substr(At, 16), 16, Part))
				{
					return false;
				}
			}
			return true;
		}

		/** A whole number 0 to 100, checked before any cast. */
		bool SheenPercent(const LandJson::Json& N, int& Out)
		{
			if (!N.IsNumber() || !(N.Value >= 0.0) || !(N.Value <= 100.0) || N.Value != std::floor(N.Value))
			{
				return false;
			}
			Out = static_cast<int>(N.Value);
			return true;
		}

		bool SheenPercents(const LandJson::Json& List, size_t Count, std::vector<uint8_t>& Out)
		{
			if (!List.IsArray() || List.Items.size() != Count)
			{
				return false;
			}
			Out.resize(Count);
			for (size_t K = 0; K < Count; ++K)
			{
				int V = 0;
				if (!SheenPercent(List.Items[K], V))
				{
					return false;
				}
				Out[K] = static_cast<uint8_t>(V);
			}
			return true;
		}

		bool SheenLevel(const LandJson::Json& Node, size_t Count, Level& Out, std::string& Why, const char* Name)
		{
			if (!Node.IsObject())
			{
				Why = std::string("no ") + Name + " mesh";
				return false;
			}
			if (!SheenPercents(Node["gloss"], Count, Out.Gloss) || !SheenPercents(Node["metal"], Count, Out.Metal))
			{
				Why = std::string(Name) + ": gloss and metal must each be one whole number 0 to 100 a point (" + std::to_string(Count) + " points)";
				return false;
			}
			return true;
		}

		double SheenSat(double V)
		{
			return std::min(std::max(V, 0.0), 1.0);
		}

		/** The material's Lerp: A + (B - A) x T (A at T = 0 and wherever A = B, exactly). */
		double SheenLerp(double A, double B, double T)
		{
			return A + (B - A) * T;
		}

		double SheenDot(const Vec3& A, const Vec3& B)
		{
			return A.X * B.X + A.Y * B.Y + A.Z * B.Z;
		}
	}

	double GuardOf(const Vec3& N, const Vec3& E, const Vec3& S, const Tune& T)
	{
		// (the nodes' order: the sun's mirror about N, then how near the eye is to it; how far the eye looks along her)
		const double NS = SheenDot(N, S);
		const Vec3 Mirror{ N.X * (NS * 2.0) + S.X * -1.0, N.Y * (NS * 2.0) + S.Y * -1.0, N.Z * (NS * 2.0) + S.Z * -1.0 };
		const double Toward = SheenDot(E, Mirror);
		const double NE = SheenDot(N, E);
		const double Low = SheenSat((S.Z * -1.0 + T.LowSun) * 4.1667);
		const double Glare = SheenSat((Toward + -0.9) * 10.0) * T.Glare;
		const double Graze = (1.0 - SheenSat((NE + -0.15) * 4.0)) * T.Graze;
		const double Guard = SheenSat(std::max(Glare, Graze) * Low);
		return std::isfinite(Guard) ? Guard : 0.0;
	}

	Carried Carry(int Gloss, int Metal, double Light)
	{
		const double Below = std::min(std::max(Untouched - Gloss / 100.0, 0.0), Untouched);
		const double Shade = std::isfinite(Light) ? std::min(std::max(Light, 0.0), 1.0) : 1.0;
		Carried C;
		// (her glass (gloss under 12) keeps its whole depth, so that it glints in a shaded nook too: the shade would
		// otherwise carry it under the material's glass test, SheenGlassBelow, and floor it to her paint's satin)
		C.U = static_cast<float>(Below * (Gloss < 12 ? 1.0 : std::sqrt(Shade)));
		C.V = static_cast<float>(std::min(std::max(Metal / 100.0, 0.0), 1.0));
		return C;
	}

	Finish Law(double U, double V, double InkRough, double InkSpec, const Tune& T, double Guard, double Chipped)
	{
		const double On = SheenSat(U * T.Edge);
		const double Own = U * -1.0 + Untouched;
		const double Mixed = SheenLerp(InkRough, Own, On * T.Gain);
		const double Glass = SheenSat(((U + -0.9) + T.GlassBelow) * 20.0);
		const double Floor = (T.Floor * On) * (1.0 - Glass);
		double Rough = std::max(Mixed, Floor);
		double Spec = SheenLerp(InkSpec, T.Spec, On);
		const double Fitting = SheenSat((V + T.MetalFrom * -1.0) * 20.0);
		double Metal = (SheenSat(V * T.Metal) * Fitting) * On;
		Rough = SheenLerp(Rough, InkRough, Guard);
		Spec = SheenLerp(Spec, InkSpec, Guard);
		Metal = SheenLerp(Metal, 0.0, Guard);
		// (then the worn paint's chips, as M_MapSurface's (the row flyPlaneWorn sets "Wear"): with none, lerp(Rough, 0.34,
		// 0) = Rough and max(Metal, 0) = Metal)
		Finish F;
		F.Rough = SheenLerp(Rough, 0.34, Chipped);
		F.Spec = Spec;
		F.Metal = std::max(Metal, Chipped * 0.85);
		return F;
	}

	bool ParseTune(const std::string& Words, Tune& T, std::string& Why)
	{
		struct Slot
		{
			double* Into;
			double Least, Most;
			const char* Name;
		};
		const Slot Slots[] = {
			{ &T.Gain, 0.0, 1.5, "gain" }, { &T.Floor, 0.0, 0.9, "floor" }, { &T.Spec, 0.0, 0.5, "spec" }, { &T.Metal, 0.0, 1.5, "metal" },
			{ &T.Glare, 0.0, 1.0, "glare" }, { &T.Graze, 0.0, 1.0, "graze" }, { &T.MetalFrom, 0.0, 1.0, "metalfrom" },
		};
		constexpr size_t SlotCount = sizeof(Slots) / sizeof(Slots[0]);
		Why.clear();
		size_t Index = 0, Start = 0;
		while (Start <= Words.size())
		{
			size_t End = Words.find(',', Start);
			if (End == std::string::npos)
			{
				End = Words.size();
			}
			std::string Word = Words.substr(Start, End - Start);
			const size_t First = Word.find_first_not_of(" \t");
			const size_t Last = Word.find_last_not_of(" \t");
			Word = First == std::string::npos ? std::string() : Word.substr(First, Last - First + 1);
			if (!Word.empty())
			{
				if (Index >= SlotCount)
				{
					Why += (Why.empty() ? "" : "; ") + std::string("more than seven numbers: the rest ignored");
					break;
				}
				char* Stop = nullptr;
				const double V = std::strtod(Word.c_str(), &Stop);
				const Slot& S = Slots[Index];
				if (Stop == Word.c_str() || *Stop != '\0' || !std::isfinite(V))
				{
					Why += (Why.empty() ? "" : "; ") + std::string(S.Name) + " \"" + Word + "\" is not a number: kept";
				}
				else
				{
					const double Kept = std::min(std::max(V, S.Least), S.Most);
					if (Kept != V)
					{
						Why += (Why.empty() ? "" : "; ") + std::string(S.Name) + " " + Word + " clamped to " + std::to_string(Kept);
					}
					*S.Into = Kept;
				}
			}
			++Index;
			if (End == Words.size())
			{
				break;
			}
			Start = End + 1;
		}
		return Why.empty();
	}

	bool Read(const std::string& Text, size_t NearCount, size_t FarCount, Sheen& Out, std::string& Why)
	{
		LandJson::Json Root;
		if (!LandJson::Parse(Text, Root, Why))
		{
			return false;
		}
		if (!Root.IsObject())
		{
			Why = "not an object";
			return false;
		}
		if (!SheenKeysClean(Root, Why))
		{
			return false;
		}
		Sheen S;
		S.Of = Root["sheen_of"].Str("");
		if (S.Of != "B17Fine")
		{
			Why = "sheen_of is not B17Fine";
			return false;
		}
		S.BaseSha256 = Root["base_sha256"].Str("");
		S.SourceSha256 = Root["source_sha256"].Str("");
		if (!SheenSha(S.BaseSha256) || !SheenSha(S.SourceSha256))
		{
			Why = "no base_sha256 or source_sha256";
			return false;
		}
		if (!SheenHex(Root["base_fnv64"].Str(""), 16, S.BaseFnv64))
		{
			Why = "no base_fnv64";
			return false;
		}
		const LandJson::Json& Coat = Root["coat"];
		if (!Coat.IsArray() || Coat.Items.size() != 2 || !SheenPercent(Coat.Items[0], S.CoatGloss) || !SheenPercent(Coat.Items[1], S.CoatMetal))
		{
			Why = "no coat [gloss, metal], each 0 to 100";
			return false;
		}
		const LandJson::Json& Fittings = Root["metal_paints"];
		if (!Fittings.IsArray() || Fittings.Items.empty())
		{
			Why = "no metal_paints (the paints that may carry metal)";
			return false;
		}
		for (const LandJson::Json& Name : Fittings.Items)
		{
			S.MetalPaints.push_back(Name.Str(""));
		}
		if (!SheenLevel(Root["near"], NearCount, S.Near, Why, "near") || !SheenLevel(Root["far"], FarCount, S.Far, Why, "far"))
		{
			return false;
		}
		Out = std::move(S);
		return true;
	}

	Tune BareTune()
	{
		Tune T;
		T.Floor = 0.25;
		T.Glare = 0.0;
		return T;
	}

	bool ReadOwn(const std::string& Text, OwnFinish& Out, std::string& Why)
	{
		LandJson::Json Root;
		if (!LandJson::Parse(Text, Root, Why))
		{
			return false;
		}
		if (!Root.IsObject())
		{
			Why = "not an object";
			return false;
		}
		OwnFinish F;
		F.Look = BareTune();
		const char* Names[2] = { "near", "far" };
		for (int L = 0; L < 2; ++L)
		{
			const LandJson::Json& Node = Root[Names[L]];
			const LandJson::Json& Paints = Node["paints"];
			if (!Node.IsObject() || !Paints.IsArray() || Paints.Items.empty())
			{
				Why = std::string("no ") + Names[L] + " paints";
				return false;
			}
			const size_t Count = Paints.Items.size();
			if (!SheenLevel(Node, Count, L == 0 ? F.Near : F.Far, Why, Names[L]))
			{
				return false;
			}
			const LandJson::Json& Shade = Node["shade"];
			if (!Shade.IsArray() || Shade.Items.size() != Count)
			{
				Why = std::string(Names[L]) + ": shade must be one number 0 to 1 a point (" + std::to_string(Count) + " points)";
				return false;
			}
			std::vector<float>& Into = L == 0 ? F.NearShade : F.FarShade;
			Into.resize(Count);
			for (size_t K = 0; K < Count; ++K)
			{
				const LandJson::Json& N = Shade.Items[K];
				if (!N.IsNumber() || !(N.Value >= 0.0) || !(N.Value <= 1.0))
				{
					Why = std::string(Names[L]) + ": shade must be one number 0 to 1 a point";
					return false;
				}
				Into[K] = static_cast<float>(N.Value);
			}
		}
		Out = std::move(F);
		return true;
	}

	bool ReadShade(const std::string& Text, size_t NearCount, size_t FarCount, std::vector<float>& Near, std::vector<float>& Far, std::string& Why)
	{
		const char* Names[2] = { "\"near\":{", "\"far\":{" };
		const size_t Counts[2] = { NearCount, FarCount };
		std::vector<float>* Into[2] = { &Near, &Far };
		for (int L = 0; L < 2; ++L)
		{
			const size_t Shape = Text.find(Names[L]);
			// (a shape holds only lists of numbers: its first closing brace is its own, and its shade lies before it)
			const size_t ShapeEnd = Shape == std::string::npos ? std::string::npos : Text.find('}', Shape);
			const size_t At = Shape == std::string::npos ? std::string::npos : Text.find("\"shade\":[", Shape);
			if (At == std::string::npos || ShapeEnd == std::string::npos || At > ShapeEnd)
			{
				Why = std::string("no shade in the ") + (L == 0 ? "near" : "far") + " shape";
				return false;
			}
			std::vector<float>& Out = *Into[L];
			Out.clear();
			Out.reserve(Counts[L]);
			const char* P = Text.c_str() + At + 9;
			const char* const End = Text.c_str() + ShapeEnd;
			while (P < End && *P != ']')
			{
				char* Stop = nullptr;
				const double V = std::strtod(P, &Stop);
				if (Stop == P || !(V >= 0.0) || !(V <= 1.0))
				{
					Why = std::string((L == 0 ? "near" : "far")) + ": a shade that is not a number 0 to 1";
					return false;
				}
				Out.push_back(static_cast<float>(V));
				P = Stop;
				if (P < End && *P == ',')
				{
					++P;
				}
			}
			if (Out.size() != Counts[L])
			{
				Why = std::string((L == 0 ? "near" : "far")) + ": " + std::to_string(Out.size()) + " shades for " + std::to_string(Counts[L]) + " points";
				return false;
			}
		}
		return true;
	}

	int BareFromMonth(const std::string& ModelText)
	{
		LandJson::Json Root;
		std::string Why;
		if (!LandJson::Parse(ModelText, Root, Why) || !Root.IsObject())
		{
			return -1;
		}
		const LandJson::Json& Schemes = Root["schemes"];
		if (!Schemes.IsArray())
		{
			return -1;
		}
		for (const LandJson::Json& Scheme : Schemes.Items)
		{
			const std::string Name = Scheme["name"].Str("");
			const std::string From = Scheme["from"].Str("");
			if (Name.rfind("natural metal", 0) == 0 && From.size() == 7 && From[4] == '-')
			{
				const int Year = std::atoi(From.substr(0, 4).c_str());
				const int Month = std::atoi(From.substr(5, 2).c_str());
				if (Year > 1900 && Month >= 1 && Month <= 12)
				{
					return Year * 12 + Month - 1;
				}
			}
		}
		return -1;
	}

	bool ParseFill(const std::string& Words, FillTune& T, std::string& Why)
	{
		// (read as ParseTune reads its seven: each optional, each clamped to the fill's own range)
		Why.clear();
		const double Least[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 }, Most[5] = { 3.0, 1.0, 3.0, 1.0, 2.0 };
		const char* Names[5] = { "strength", "sky", "below", "sunhold", "mirror" };
		double* Into[5] = { &T.Strength, &T.Sky, &T.Below, &T.SunHold, &T.Mirror };
		size_t Index = 0, Start = 0;
		while (Start <= Words.size() && Index < 6)
		{
			size_t End = Words.find(',', Start);
			if (End == std::string::npos)
			{
				End = Words.size();
			}
			std::string Word = Words.substr(Start, End - Start);
			const size_t First = Word.find_first_not_of(" \t");
			const size_t Last = Word.find_last_not_of(" \t");
			Word = First == std::string::npos ? std::string() : Word.substr(First, Last - First + 1);
			if (!Word.empty())
			{
				if (Index >= 5)
				{
					Why += (Why.empty() ? "" : "; ") + std::string("more than five numbers: the rest ignored");
					break;
				}
				char* Stop = nullptr;
				const double V = std::strtod(Word.c_str(), &Stop);
				if (Stop == Word.c_str() || *Stop != '\0' || !std::isfinite(V))
				{
					Why += (Why.empty() ? "" : "; ") + std::string(Names[Index]) + " \"" + Word + "\" is not a number: kept";
				}
				else
				{
					const double Kept = std::min(std::max(V, Least[Index]), Most[Index]);
					if (Kept != V)
					{
						Why += (Why.empty() ? "" : "; ") + std::string(Names[Index]) + " " + Word + " clamped to " + std::to_string(Kept);
					}
					*Into[Index] = Kept;
				}
			}
			++Index;
			if (End == Words.size())
			{
				break;
			}
			Start = End + 1;
		}
		return Why.empty();
	}

	void FillOf(double Key, double Day, double Under, double Bounce, bool bNight, bool bOverLand, const FillTune& T, Rgb& Sky, Rgb& Below)
	{
		Sky = Rgb();
		Below = Rgb();
		if (bNight || !(Key > 0.0) || !std::isfinite(Key))
		{
			return;
		}
		const double Pi = 3.14159265358979323846;
		const double Strength = std::min(std::max(T.Strength, 0.0), 3.0);
		const double DayKept = std::isfinite(Day) ? std::min(std::max(Day, 0.0), 2.0) : 1.0;
		const double Thrown = std::isfinite(Bounce) ? std::min(std::max(Bounce, 0.0), 4.0) : 0.0;
		const double UnderKept = std::isfinite(Under) ? std::min(std::max(Under, 0.0), 16.0) : 0.0;
		// (a clear sky at bomber height: blue-white; the light it gives a face turned up, a tenth of the sun's)
		const Rgb SkyTone{ 0.70, 0.82, 1.0 };
		const double SkyBy = std::min(std::max(T.Sky, 0.0), 1.0) * DayKept * Key / Pi * Strength;
		Sky = Rgb{ SkyTone.R * SkyBy, SkyTone.G * SkyBy, SkyTone.B * SkyBy };
		// (below: the UnderLight's own light and tones, the sea's blue-grey or the land's grey-green to a sunlit deck's
		// near white, as a radiance: a face turned straight down gets from it what it got from the UnderLight)
		const double Cloud = std::min(std::max((Thrown - 0.06) / 0.71, 0.0), 1.0);
		const Rgb Low = bOverLand ? Rgb{ 0.80, 0.84, 0.74 } : Rgb{ 0.62, 0.80, 1.0 };
		const Rgb Deck{ 0.95, 0.97, 1.0 };
		const double BelowBy = std::min(std::max(T.Below, 0.0), 3.0) * UnderKept / Pi * Strength;
		Below = Rgb{ (Low.R + (Deck.R - Low.R) * Cloud) * BelowBy, (Low.G + (Deck.G - Low.G) * Cloud) * BelowBy, (Low.B + (Deck.B - Low.B) * Cloud) * BelowBy };
	}

	double UnderOf(double Bounce, bool bNight)
	{
		if (bNight || !std::isfinite(Bounce))
		{
			return 0.0;
		}
		return 0.23 + 0.62 * std::max(0.0, Bounce - 0.06);
	}

	Rgb FillLaw(const Rgb& Albedo, const Vec3& N, const Vec3& E, const Vec3& S, double Hold, const Rgb& Sky, const Rgb& Below, double Metal, double MirrorShare,
		double Edition)
	{
		// (the nodes' order: the face's half of the world, the sun's share held back, no colour of its own where metal;
		// then the mirror: the eye reflected about the facing, the half it meets, in the metal's own colour)
		const double FaceHalf = N.Z * 0.5 + 0.5;
		const Rgb Round{ SheenLerp(Below.R, Sky.R, FaceHalf), SheenLerp(Below.G, Sky.G, FaceHalf), SheenLerp(Below.B, Sky.B, FaceHalf) };
		const double Held = 1.0 - SheenSat(SheenDot(N, S) * 2.0) * Hold;
		const double NoMetal = 1.0 - Metal;
		const double NE = SheenDot(N, E);
		const Vec3 Mirrored{ N.X * (NE * 2.0) - E.X, N.Y * (NE * 2.0) - E.Y, N.Z * (NE * 2.0) - E.Z };
		const double MirrorHalf = SheenSat(Mirrored.Z * 0.5 + 0.5);
		const Rgb Seen{ SheenLerp(Below.R, Sky.R, MirrorHalf), SheenLerp(Below.G, Sky.G, MirrorHalf), SheenLerp(Below.B, Sky.B, MirrorHalf) };
		Rgb Out;
		Out.R = (Albedo.R * Round.R * Held * NoMetal + Albedo.R * Seen.R * Metal * MirrorShare) * Edition;
		Out.G = (Albedo.G * Round.G * Held * NoMetal + Albedo.G * Seen.G * Metal * MirrorShare) * Edition;
		Out.B = (Albedo.B * Round.B * Held * NoMetal + Albedo.B * Seen.B * Metal * MirrorShare) * Edition;
		return Out;
	}
}
