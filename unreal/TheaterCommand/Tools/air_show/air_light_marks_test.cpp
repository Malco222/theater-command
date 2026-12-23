// The light shapes of aircraft that carry their marks (Battle/AirLight's Speck; AIR-SCENE.md item 108).
//
// air_light_test takes down each model file's far part, which carries no marks. The game's far shapes do: the miniatures
// lay a nation's mark as thin slabs one on another and a painted number as two-sided ribbons, after the model's own
// points (Campaign/CampaignMiniatures.cpp: Slab, WingMarking's GER-BALKEN branch, PaintedNumerals, Marking). Neither
// gives up a triangle to the taking down, and on Brian's Mac (16 December 2026) the log read "Fw190:GER's light shape
// left unmade (908 triangles kept of 848 asked)": every Fw 190 past 1.5 km kept her far shape, four times the triangles.
//
// That file needs the engine, so the marks are laid here by the same sums, copied by hand (Slab, Balken, Numerals, Lay
// below), at the places Content/Models/Fw190.json gives. The copy is held to the Mac's own log: with the number 5 on her
// side the far shape is 3,392 triangles and 848 are asked, as logged. (The Mac kept 908 where this copy keeps 935: the
// game also lays a flat mark onto the curve of the skin, which is not copied. The fault is the same one.)
//
// Usage: air_light_marks_test <Content/Models/Fw190.json>
#include "Battle/AirLight.h"
#include "Battle/AirScrew.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
	struct V { double X, Y, Z; };
	V operator+(V a, V b) { return { a.X + b.X, a.Y + b.Y, a.Z + b.Z }; }
	V operator-(V a, V b) { return { a.X - b.X, a.Y - b.Y, a.Z - b.Z }; }
	V operator*(V a, double s) { return { a.X * s, a.Y * s, a.Z * s }; }
	double Dot(V a, V b) { return a.X * b.X + a.Y * b.Y + a.Z * b.Z; }
	V Cross(V a, V b) { return { a.Y * b.Z - a.Z * b.Y, a.Z * b.X - a.X * b.Z, a.X * b.Y - a.Y * b.X }; }
	V Norm(V a) { const double L = std::sqrt(Dot(a, a)); return L > 0 ? a * (1.0 / L) : a; }
	std::vector<double> PartNumbers(const std::string& Text, const char* Part, const char* Key)
	{
		std::vector<double> Out;
		size_t At = Text.find(std::string("\"") + Part + "\": {");
		if (At == std::string::npos) At = Text.find(std::string("\"") + Part + "\":{");
		const size_t Found = At == std::string::npos ? std::string::npos : Text.find(Key, At);
		const size_t Open = Found == std::string::npos ? std::string::npos : Text.find('[', Found);
		const size_t Close = Open == std::string::npos ? std::string::npos : Text.find(']', Open);
		if (Close == std::string::npos) return Out;
		const char* P = Text.c_str() + Open + 1; const char* End = Text.c_str() + Close;
		while (P < End) { char* Next = nullptr; const double D = std::strtod(P, &Next); if (Next == P) { ++P; continue; } Out.push_back(D); P = Next; }
		return Out;
	}
	struct Flat { std::vector<V> P; std::vector<uint32_t> Tone; std::vector<int> T; };
	void Slab(Flat& F, double Radius, const std::vector<std::pair<double, double>>& Outline, double Foot, double Top, uint32_t Tone)
	{
		const int Count = static_cast<int>(Outline.size());
		double MX = 0, MY = 0;
		for (auto& O : Outline) { MX += O.first / Count; MY += O.second / Count; }
		for (int Layer = 0; Layer < 2; ++Layer)
		{
			const double H = (Layer ? Top : Foot) * Radius;
			const int Centre = static_cast<int>(F.P.size());
			F.P.push_back({ MX * Radius, MY * Radius, H }); F.Tone.push_back(Tone);
			for (auto& O : Outline) { F.P.push_back({ O.first * Radius, O.second * Radius, H }); F.Tone.push_back(Tone); }
			for (int K = 0; K < Count; ++K)
			{
				const int A = Centre + 1 + K, B = Centre + 1 + (K + 1) % Count;
				if (Layer) F.T.insert(F.T.end(), { Centre, A, B }); else F.T.insert(F.T.end(), { Centre, B, A });
			}
		}
		for (int K = 0; K < Count; ++K)
		{
			auto A = Outline[K], B = Outline[(K + 1) % Count];
			const int First = static_cast<int>(F.P.size());
			F.P.push_back({ A.first * Radius, A.second * Radius, Foot * Radius });
			F.P.push_back({ B.first * Radius, B.second * Radius, Foot * Radius });
			F.P.push_back({ B.first * Radius, B.second * Radius, Top * Radius });
			F.P.push_back({ A.first * Radius, A.second * Radius, Top * Radius });
			for (int J = 0; J < 4; ++J) F.Tone.push_back(Tone);
			F.T.insert(F.T.end(), { First, First + 1, First + 2, First, First + 2, First + 3 });
		}
	}
	void Balken(Flat& F, double Radius)
	{
		int Layer = 0; const double Hair = 0.012;
		auto Bar = [&](double X0, double Y0, double X1, double Y1, uint32_t Tone) { Slab(F, Radius, { { X0, Y0 }, { X1, Y0 }, { X1, Y1 }, { X0, Y1 } }, Layer * Hair, (Layer + 1) * Hair, Tone); };
		auto Cross = [&](double Arm, double Half, uint32_t Tone) { Bar(-Arm, -Half, Arm, Half, Tone); Bar(-Half, -Arm, Half, Arm, Tone); ++Layer; };
		Cross(1.0, 0.5625, 0x141414ffu); Cross(1.0, 0.5, 0xF2F0E8ffu); Cross(1.0, 0.25, 0x141414ffu);
	}
	void Numerals(Flat& F, double High, int Number)
	{
		const std::string Text = std::to_string(std::abs(Number));
		const double Wide = 0.6, Gap = 0.2, Thick = 0.075, All = Text.size() * Wide + (Text.size() - 1) * Gap;
		auto Ribbon = [&](const std::vector<std::pair<double, double>>& Path, double X)
		{
			auto At = [&](double PX, double PY) { return V{ -(PY - 0.5) * High, (X + PX - All * 0.5) * High, High * 0.02 }; };
			std::vector<V> L, R;
			const int N = static_cast<int>(Path.size());
			for (int K = 0; K < N; ++K)
			{
				auto A = Path[std::min(K + 1, N - 1)], B = Path[std::max(K - 1, 0)];
				double AX = A.first - B.first, AY = A.second - B.second; const double Len = std::sqrt(AX * AX + AY * AY); if (Len > 0) { AX /= Len; AY /= Len; }
				L.push_back(At(Path[K].first - AY * Thick, Path[K].second + AX * Thick));
				R.push_back(At(Path[K].first + AY * Thick, Path[K].second - AX * Thick));
			}
			for (int K = 0; K + 1 < N; ++K)
			{
				const int First = static_cast<int>(F.P.size());
				F.P.insert(F.P.end(), { L[K], R[K], R[K + 1], L[K + 1] });
				for (int J = 0; J < 4; ++J) F.Tone.push_back(0x101010ffu);
				// (double-sided, as PaintedNumerals appends each triangle both ways round)
				F.T.insert(F.T.end(), { First, First + 1, First + 2, First, First + 2, First + 1, First, First + 2, First + 3, First, First + 3, First + 2 });
			}
		};
		auto Arc = [](std::vector<std::pair<double, double>>& Path, double CX, double CY, double RX, double RY, double From, double To)
		{
			const int Steps = std::max(4, static_cast<int>(std::ceil(std::fabs(To - From) / 18.0)));
			for (int K = 0; K <= Steps; ++K) { const double A = (From + (To - From) * K / Steps) * 3.14159265358979 / 180.0; Path.push_back({ CX + std::cos(A) * RX, CY + std::sin(A) * RY }); }
		};
		for (size_t K = 0; K < Text.size(); ++K)
		{
			const double X = K * (Wide + Gap);
			std::vector<std::pair<double, double>> One, Two;
			switch (Text[K] - '0')
			{
			case 0: Arc(One, 0.3, 0.5, 0.24, 0.43, 0, 360); break;
			case 1: One = { { 0.14, 0.76 }, { 0.34, 0.93 }, { 0.34, 0.07 } }; break;
			case 2: Arc(One, 0.3, 0.7, 0.23, 0.23, 165, -45); One.push_back({ 0.07, 0.07 }); One.push_back({ 0.55, 0.07 }); break;
			case 3: Arc(One, 0.28, 0.72, 0.22, 0.21, 150, -90); Arc(Two, 0.28, 0.29, 0.25, 0.22, 90, -150); break;
			case 4: One = { { 0.43, 0.07 }, { 0.43, 0.93 }, { 0.05, 0.34 }, { 0.57, 0.34 } }; break;
			case 5: One = { { 0.52, 0.93 }, { 0.14, 0.93 }, { 0.1, 0.56 } }; Arc(One, 0.28, 0.33, 0.26, 0.26, 120, -150); break;
			case 6: Arc(One, 0.6, 0.31, 0.54, 0.64, 100, 180); Arc(Two, 0.3, 0.31, 0.24, 0.24, 180, -180); break;
			case 7: One = { { 0.06, 0.93 }, { 0.55, 0.93 }, { 0.24, 0.07 } }; break;
			case 8: Arc(One, 0.3, 0.72, 0.2, 0.21, 0, 360); Arc(Two, 0.3, 0.29, 0.24, 0.22, 0, 360); break;
			default: Arc(One, 0.3, 0.69, 0.24, 0.24, 0, 360); Arc(Two, 0.0, 0.69, 0.54, 0.64, 0, -80); break;
			}
			Ribbon(One, X);
			if (Two.size() > 1) Ribbon(Two, X);
		}
	}
	void Lay(AirLight::Shape& S, const Flat& F, V Where, V Facing)
	{
		const V Out = Norm(Facing);
		const V Sky = std::fabs(Out.Z) > 0.8 ? V{ -1, 0, 0 } : V{ 0, 0, 1 };
		const V Top = Norm(Sky - Out * Dot(Sky, Out));
		const V Side = Cross(Top, Out);
		const int First = static_cast<int>(S.Points.size() / 3);
		for (size_t K = 0; K < F.P.size(); ++K)
		{
			const V At = Where + Top * -F.P[K].X + Side * F.P[K].Y + Out * F.P[K].Z;
			S.Points.insert(S.Points.end(), { At.X, At.Y, At.Z });
			S.Tones.push_back(F.Tone[K]);
		}
		for (const int T : F.T) S.Triangles.push_back(First + T);
	}

	int Passed = 0, Failed = 0;
	void Check(bool bOk, const char* What, const std::string& Detail)
	{
		std::printf("  %s %s: %s\n", bOk ? "ok  " : "FAIL", What, Detail.c_str());
		++(bOk ? Passed : Failed);
	}

	std::string Said(const char* Format, ...) __attribute__((format(printf, 1, 2)));
	std::string Said(const char* Format, ...)
	{
		char Buffer[512];
		va_list Args;
		va_start(Args, Format);
		std::vsnprintf(Buffer, sizeof(Buffer), Format, Args);
		va_end(Args);
		return Buffer;
	}

	/** The far part's points that its triangles use: what is drawn. */
	std::vector<double> DrawnOf(const AirLight::Shape& S)
	{
		std::vector<bool> Used(S.Points.size() / 3, false);
		for (const int K : S.Triangles) Used[static_cast<size_t>(K)] = true;
		std::vector<double> Out;
		for (size_t K = 0; K < Used.size(); ++K)
			if (Used[K]) Out.insert(Out.end(), { S.Points[K * 3], S.Points[K * 3 + 1], S.Points[K * 3 + 2] });
		return Out;
	}

	/** The Fw 190's far shape as the game holds it: the file's far part without its airscrews, then her six crosses and
	 * the number on each side. */
	AirLight::Shape Marked(const AirLight::Shape& Body, int Number)
	{
		AirLight::Shape Far = Body;
		// (Fw190.json's "marks": the cross on each side of the fuselage, four on the wings, the number on each side)
		struct Mark { V At; double R; V F; };
		const Mark Marks[] = { { { -2.2, 0.311, 0.098 }, 0.256, { -0.086, 0.996, 0.0 } }, { { -2.2, -0.311, 0.098 }, 0.256, { -0.086, -0.996, 0.0 } },
			{ { 0.159, 3.649, -0.104 }, 0.475, { -0.088, -0.073, 0.993 } }, { { 0.149, 3.951, -0.255 }, 0.475, { -0.058, 0.114, -0.992 } },
			{ { 0.159, -3.649, -0.104 }, 0.475, { -0.088, 0.073, 0.993 } }, { { 0.149, -3.951, -0.255 }, 0.475, { -0.058, -0.114, -0.992 } } };
		for (const Mark& One : Marks)
		{
			Flat F;
			Balken(F, One.R);
			Lay(Far, F, One.At, One.F);
		}
		for (const double Hand : { 1.0, -1.0 })
		{
			Flat F;
			Numerals(F, 0.3, Number);
			Lay(Far, F, { -1.35, Hand * 0.384, 0.071 }, { 0.0, Hand, 0.0 });
		}
		return Far;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::printf("usage: air_light_marks_test <Content/Models/Fw190.json>\n");
		return 2;
	}
	std::ifstream In(Argv[1]);
	std::stringstream Buf;
	Buf << In.rdbuf();
	const std::string Text = Buf.str();
	AirLight::Shape Body;
	Body.Points = PartNumbers(Text, "far", "\"points\"");
	for (const double D : PartNumbers(Text, "far", "\"triangles\"")) Body.Triangles.push_back(static_cast<int>(D));
	for (const double D : PartNumbers(Text, "far", "\"paints\"")) Body.Tones.push_back(static_cast<uint32_t>(D));
	if (Body.Points.empty() || Body.Tones.size() * 3 != Body.Points.size())
	{
		std::printf("%s: no far part read  FAIL\n", Argv[1]);
		return 1;
	}
	{
		// (as the air battle's far shapes are with the row flyPropSpin on: without the airscrews' blades and blur disc)
		std::vector<AirScrew::Vec3> Points;
		for (size_t K = 0; K + 2 < Body.Points.size(); K += 3) Points.push_back({ Body.Points[K], Body.Points[K + 1], Body.Points[K + 2] });
		const AirScrew::Stripped Cut = AirScrew::StripScrews(Points, AirScrew::FarPaints(Text), AirScrew::PaintKinds(Text), Body.Triangles);
		std::vector<int> Kept;
		for (size_t T = 0; T < Cut.Drop.size(); ++T)
			if (!Cut.Drop[T]) Kept.insert(Kept.end(), { Body.Triangles[T * 3], Body.Triangles[T * 3 + 1], Body.Triangles[T * 3 + 2] });
		Body.Triangles = Kept;
	}
	// (a pixel at LightFromM through the battle's own lens, as air_light_test has it)
	const double Pixel = 2.0 * AirLight::LightFromM * std::tan(27.5 * 3.14159265358979323846 / 180.0) / 1077.0;
	std::printf("The Fw 190 with her marks, taken down for her copies past %.0f m (a pixel there %.2f m)\n", AirLight::LightFromM, Pixel);
	Check(std::fabs(AirLight::SpeckM - Pixel) < 0.01, "a speck is a piece under a pixel there", Said("SpeckM %.2f m, a pixel %.3f m", AirLight::SpeckM, Pixel));

	// The fault, as Brian's Mac logged it.
	const AirLight::Shape Five = Marked(Body, 5);
	const int FiveCount = static_cast<int>(Five.Triangles.size() / 3), FiveMost = AirLight::LightMost(FiveCount);
	Check(FiveCount == 3392 && FiveMost == 848, "numbered 5 she is the far shape the Mac logged",
		Said("%d triangles (her own %zu, the rest her crosses and numbers), %d asked (the Mac's log: 848 asked)", FiveCount, Body.Triangles.size() / 3, FiveMost));
	const AirLight::Made Stuck = AirLight::Lighten(Five, FiveMost);
	Check(Stuck.Kept > FiveMost, "taken down whole she will not come down (the fault)", Said("%d kept of %d asked: no light shape was made", Stuck.Kept, FiveMost));
	const AirLight::Made Mended = AirLight::Lighten(Five, FiveMost, 50.0, AirLight::SpeckM);
	Check(Mended.Kept > 0 && Mended.Kept <= FiveMost && Mended.Specks > 0 && Mended.SpeckTriangles >= FiveCount - static_cast<int>(Body.Triangles.size() / 3),
		"without her specks she comes down", Said("%d kept of %d asked; %d pieces under %.2f m left out (%d triangles: every mark's, and her own smallest)", Mended.Kept, FiveMost,
			Mended.Specks, AirLight::SpeckM, Mended.SpeckTriangles));
	{
		const AirLight::Apart Out = AirLight::Distance(Mended.Points, Five.Points, Five.Triangles);
		const AirLight::Apart Back = AirLight::Distance(DrawnOf(Five), Mended.Points, Mended.Triangles);
		Check(Out.Most <= 0.5 * Pixel && Back.Most <= 0.5 * Pixel && Out.Mean <= 0.1 * Pixel && Back.Mean <= 0.1 * Pixel, "and lies within half a pixel of her far shape, marks and all",
			Said("light from far %.3f m most, %.4f mean; far from light %.3f m most, %.4f mean = %.2f px most (0.50), %.2f px mean (0.10)", Out.Most, Out.Mean, Back.Most, Back.Mean,
				std::max(Out.Most, Back.Most) / Pixel, std::max(Out.Mean, Back.Mean) / Pixel));
	}

	// Every number she may wear: a light shape is made, and one that came down whole before is what it was.
	int Whole = 0, Again = 0, Unmade = 0, Changed = 0, Far2 = 0;
	double Worst = 0.0;
	for (int Number = 1; Number <= 30; ++Number)
	{
		const AirLight::Shape Far = Marked(Body, Number);
		const int Most = AirLight::LightMost(static_cast<int>(Far.Triangles.size() / 3));
		const AirLight::Made Before = AirLight::Lighten(Far, Most);
		const AirLight::Made Now = AirLight::Lighten(Far, Most, 50.0, AirLight::SpeckM);
		if (Now.Kept == 0 || Now.Kept > Most)
		{
			++Unmade;
			continue;
		}
		if (Before.Kept <= Most)
		{
			++Whole;
			Changed += Now.Specks != 0 || Now.Points != Before.Points || Now.Triangles != Before.Triangles || Now.Tones != Before.Tones || Now.Normals != Before.Normals ? 1 : 0;
			continue;
		}
		++Again;
		const AirLight::Apart Out = AirLight::Distance(Now.Points, Far.Points, Far.Triangles);
		const AirLight::Apart Back = AirLight::Distance(DrawnOf(Far), Now.Points, Now.Triangles);
		Worst = std::max({ Worst, Out.Most, Back.Most });
		Far2 += Out.Most > 0.5 * Pixel || Back.Most > 0.5 * Pixel ? 1 : 0;
	}
	Check(Unmade == 0, "numbered 1 to 30 she is given a light shape every time", Said("%d came down whole, %d without their specks, %d left unmade", Whole, Again, Unmade));
	Check(Again > 0 && Far2 == 0, "each taken down without its specks lies within half a pixel of its far shape", Said("the worst %.3f m = %.2f px (0.50); %d over", Worst, Worst / Pixel, Far2));
	Check(Whole > 0 && Changed == 0, "one that came down whole is, to the bit, what it was", Said("%d of %d differ with the speck asked for", Changed, Whole));
	{
		// (and her file's far part alone, as air_light_test takes it down)
		const int Most = AirLight::LightMost(static_cast<int>(Body.Triangles.size() / 3));
		const AirLight::Made Before = AirLight::Lighten(Body, Most), Now = AirLight::Lighten(Body, Most, 50.0, AirLight::SpeckM);
		Check(Before.Kept <= Most && Now.Specks == 0 && Now.Points == Before.Points && Now.Triangles == Before.Triangles && Now.Tones == Before.Tones,
			"her file's far part alone is what it was", Said("%d kept of %d asked, no speck left out", Now.Kept, Most));
	}
	std::printf("%d passed, %d failed\n", Passed, Failed);
	return Failed == 0 ? 0 : 1;
}
