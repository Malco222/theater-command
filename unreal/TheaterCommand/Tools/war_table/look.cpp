// Lays the war table's screens without Unreal and writes the list of draws as JSON for draw.cjs, or checks it.
// look <view.json> <advances.txt> <wide> <high> [marks] [pointer "x,y"] : the draws on standard output, the faults on the error output.
// SAYING="CALL THE MEETING" in the environment: the act of the place that carries these words, on the error output.
// marks: one "x,y,fx,fy" a plan in the table's units, parted by ";" ("-" for a place that cannot be told).
#include "Campaign/WarTableLook.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

using namespace WarTableLook;

namespace
{
	std::map<int, double> Advance[5];
	double Tall[5] = { 1.33, 1.33, 1.33, 1.13, 1.13 };

	void ReadAdvances(const char* Path)
	{
		std::ifstream In(Path);
		int Face = 0, Code = 0;
		double Wide = 0;
		while (In >> Face >> Code >> Wide) { Advance[Face][Code] = Wide; }
	}
	FPt Measure(std::string_view Text, const FFace& Face)
	{
		const std::map<int, double>& Of = Advance[static_cast<int>(Face.Face)];
		double Wide = 0;
		for (size_t At = 0; At < Text.size();)
		{
			const unsigned char Ch = static_cast<unsigned char>(Text[At]);
			const int More = Ch < 0x80 ? 0 : Ch < 0xE0 ? 1 : Ch < 0xF0 ? 2 : 3;
			int Code = More == 0 ? Ch : Ch & (0x3F >> More);
			for (int K = 1; K <= More; ++K) { Code = (Code << 6) | (static_cast<unsigned char>(Text[At + static_cast<size_t>(K)]) & 0x3F); }
			At += static_cast<size_t>(More) + 1;
			const auto Found = Of.find(Code);
			if (Found == Of.end()) { std::cerr << "no letter " << Code << " in face " << static_cast<int>(Face.Face) << ": " << Text << "\n"; }
			Wide += (Found == Of.end() ? 0.6 : Found->second) * Face.Size + Face.Spacing * Face.Size / 1000.0;
		}
		return FPt{ Wide, Tall[static_cast<int>(Face.Face)] * Face.Size };
	}
	std::string Quoted(const std::string& Text)
	{
		std::string Out = "\"";
		for (const char Ch : Text) { if (Ch == '"' || Ch == '\\') { Out += '\\'; } if (Ch == '\n') { Out += "\\n"; continue; } Out += Ch; }
		return Out + "\"";
	}
	void Points(const char* Name, const std::vector<FPt>& List)
	{
		if (List.empty()) { return; }
		std::printf(",\"%s\":[", Name);
		for (size_t K = 0; K < List.size(); ++K) { std::printf("%s%.2f,%.2f", K ? "," : "", List[K].X, List[K].Y); }
		std::printf("]");
	}
	/** Writes a list in the order of its layers, as the engine paints it. */
	void Write(const char* Name, const std::vector<FDraw>& Draws)
	{
		std::vector<int> Layers;
		LayersOf(Draws, Layers);
		std::vector<size_t> Order(Draws.size());
		for (size_t K = 0; K < Order.size(); ++K) { Order[K] = K; }
		std::stable_sort(Order.begin(), Order.end(), [&Layers](size_t A, size_t B) { return Layers[A] < Layers[B]; });
		std::printf("\"%s\":[", Name);
		for (size_t K = 0; K < Draws.size(); ++K)
		{
			const FDraw& D = Draws[Order[K]];
			std::printf("%s{\"k\":%d,\"x\":%.2f,\"y\":%.2f,\"w\":%.2f,\"h\":%.2f,\"f\":[%u,%.4f],\"e\":[%u,%.4f],\"ew\":%.2f,\"r\":%.2f,\"d\":%.1f,\"across\":%s,\"turn\":%.2f,\"mx\":%.1f,\"my\":%.1f",
				K ? ",\n" : "", static_cast<int>(D.Kind), D.At.X, D.At.Y, D.At.W, D.At.H, D.Fill.Rgb, D.Fill.A, D.Edge.Rgb, D.Edge.A, D.EdgeW, D.Radius, D.Dash, D.bAcross ? "true" : "false", D.Turn, D.Mid.X, D.Mid.Y);
			if (D.Kind == EDraw::Text) { std::printf(",\"t\":%s,\"face\":%d,\"size\":%.2f,\"gap\":%d", Quoted(D.Text).c_str(), static_cast<int>(D.Font.Face), D.Font.Size, D.Font.Spacing); }
			if (D.Kind == EDraw::Flag) { std::printf(",\"key\":%s", Quoted(D.Key).c_str()); }
			Points("tris", D.Tris);
			if (D.Points.size() > 1 && D.EdgeW > 0)
			{
				// (the line's own triangles, as the engine fills them: the picture smooths their edges itself)
				std::vector<FVert> Mesh;
				MeshLine(D.Points, D.EdgeW, D.Dash, 0, Mesh);
				std::vector<FPt> Line;
				for (const FVert& V : Mesh) { Line.push_back(V.At); }
				Points("line", Line);
			}
			std::printf("}");
		}
		std::printf("]");
	}
	/** Words off the screen, over one another, or past the panel they stand in. Returns how many faults. */
	int Check(const FPicture& Picture, double W, double H)
	{
		int Faults = 0;
		auto Say = [&Faults](const char* What, const FDraw& D) { ++Faults; std::cerr << What << ": \"" << D.Text << "\" at " << D.At.X << "," << D.At.Y << " to " << D.At.Right() << "," << D.At.Bottom() << "\n"; };
		std::vector<const FDraw*> Words;
		for (const FDraw& D : Picture.Draws) { if (D.Kind == EDraw::Text) { Words.push_back(&D); } }
		for (size_t K = 0; K < Words.size(); ++K)
		{
			const FDraw& D = *Words[K];
			if (D.At.X < 0 || D.At.Y < 0 || D.At.Right() > W || D.At.Bottom() > H) { Say("off the screen", D); }
			for (const FRect& Panel : Picture.Solid)
			{
				if (Panel.Has(FPt{ D.At.X + 1, D.At.Y + D.At.H / 2 }) && (D.At.Right() > Panel.Right() - 6 || D.At.Bottom() > Panel.Bottom() + 2)) { Say("past its panel", D); }
			}
			// (the smallest framed box that it begins in, and a drawing laid over its letters)
			const FDraw* In = nullptr;
			for (const FDraw& E : Picture.Draws)
			{
				if (E.Kind == EDraw::Box && E.EdgeW > 0 && E.Edge.A > 0.5 && E.At.Has(FPt{ D.At.X + 1, D.At.Y + D.At.H / 2 }) && (!In || E.At.W * E.At.H < In->At.W * In->At.H)) { In = &E; }
				if (&E > &D && E.Kind == EDraw::Box && E.Fill.A > 0.5 && E.At.X < D.At.Right() - 1 && E.At.Right() > D.At.X + 1 && E.At.Y < D.At.Bottom() - 6 && E.At.Bottom() > D.At.Y + 6) { Say("under a box", D); }
				if (E.Kind == EDraw::Shape || E.Kind == EDraw::Line)
				{
					for (const FPt& P : E.Kind == EDraw::Shape ? E.Tris : E.Points)
					{
						if (P.X > D.At.X && P.X < D.At.Right() && P.Y > D.At.Y + 6 && P.Y < D.At.Bottom() - 6) { Say("under a drawing", D); break; }
					}
				}
			}
			if (In && (D.At.Right() > In->At.Right() - 3 || D.At.Bottom() > In->At.Bottom() + 1)) { Say("past its box", D); }
			for (size_t L = 0; L < K; ++L)
			{
				const FDraw& E = *Words[L];
				const double Over = std::min(D.At.Right(), E.At.Right()) - std::max(D.At.X, E.At.X), Down = std::min(D.At.Bottom(), E.At.Bottom()) - std::max(D.At.Y, E.At.Y);
				if (Over > 2 && Down > 0.35 * std::min(D.At.H, E.At.H)) { Say(("over \"" + E.Text + "\"").c_str(), D); }
			}
		}
		for (const FHit& Hit : Picture.Hits) { if (Hit.At.X < 0 || Hit.At.Y < 0 || Hit.At.Right() > W + 0.5 || Hit.At.Bottom() > H + 0.5) { ++Faults; std::cerr << "a button off the screen: " << Hit.Act << "\n"; } }
		return Faults;
	}
}

int main(int Count, char** Args)
{
	if (Count < 5) { std::cerr << "look <view.json> <advances.txt> <wide> <high> [marks] [pointer]\n"; return 2; }
	std::ifstream In(Args[1]);
	std::stringstream All;
	All << In.rdbuf();
	ReadAdvances(Args[2]);
	FView View;
	std::string Error;
	if (!ReadView(All.str(), View, &Error)) { std::cerr << Args[1] << ": " << Error << "\n"; return 2; }
	double W = 0, H = 0, Per = 0;
	UnitsOf(std::atof(Args[3]), std::atof(Args[4]), W, H, Per);
	FPicture Picture;
	const int Rolled = std::getenv("ROLLED") ? std::atoi(std::getenv("ROLLED")) : 0;
	LayPanels(View, W, H, Rolled, Measure, Picture);
	std::vector<FDraw> Marks, Over;
	if (Count > 5 && Args[5][0])
	{
		std::vector<FMark> List;
		std::stringstream Each(Args[5]);
		std::string One;
		while (std::getline(Each, One, ';'))
		{
			FMark M;
			if (std::sscanf(One.c_str(), "%lf,%lf,%lf,%lf", &M.At.X, &M.At.Y, &M.From.X, &M.From.Y) == 4) { M.bAt = M.bFrom = true; }
			else if (std::sscanf(One.c_str(), "%lf,%lf", &M.At.X, &M.At.Y) == 2) { M.bAt = true; }
			List.push_back(M);
		}
		LayMarks(View, List, Picture, Measure, Marks, Picture.Hits);
	}
	if (Count > 6)
	{
		FPt P;
		if (std::sscanf(Args[6], "%lf,%lf", &P.X, &P.Y) == 2)
		{
			for (size_t K = Picture.Hits.size(); K-- > 0;) { if (Picture.Hits[K].At.Has(P)) { LayTip(Picture.Hits[K].Tip, P, W, H, Measure, Over); break; } }
		}
	}
	if (const char* Words = std::getenv("SAYING"))
	{
		// (what a step file's "press" with these words would do on this screen)
		const FHit* Hit = HitSaying(Picture, Words);
		std::cerr << Words << ": " << (Hit ? Hit->Act + (Hit->bOk ? "" : " (dim)") : std::string("nothing")) << "\n";
	}
	LayNote(std::getenv("NOTE") ? std::getenv("NOTE") : "", W, H, Measure, Over);
	std::printf("{\"w\":%.2f,\"h\":%.2f,\"per\":%.4f,", W, H, Per);
	Write("under", Picture.Under); std::printf(",");
	Write("marks", Marks); std::printf(",");
	Write("draws", Picture.Draws); std::printf(",");
	Write("over", Over);
	std::printf("}\n");
	const int Faults = Check(Picture, W, H);
	std::vector<int> Layers;
	const int Deep = LayersOf(Picture.Draws, Layers);
	std::cerr << Args[1] << ": " << Picture.Draws.size() << " draws on " << Deep << " layers, " << Picture.Hits.size() << " places to press, " << Faults << " faults\n";
	return Faults > 0 ? 1 : 0;
}
