// tc.Speed.QuickField 8 in the cloud: a battle's models of tanks, guns and lorries read and painted over the cores
// (LandKit::Battle::Load with SetRun) against the same read one after another, everything of every model to the bit; the
// time either way; and with a file spoiled or gone, the same fault told.
//
//   kit_test <Content folder> [plain] <recording> [<recording> ...]
//                              (each as a battle on file and as a live one's header; plain: no file spoiled)
#include "Battle/LandArmourSkin.h"
#include "Battle/LandKit.h"
#include "Battle/Fates.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
	bool ReadFile(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary | std::ios::ate);
		if (!In) return false;
		Out.resize(static_cast<size_t>(In.tellg()));
		In.seekg(0);
		In.read(Out.data(), static_cast<std::streamsize>(Out.size()));
		return static_cast<bool>(In);
	}

	// Everything of a model laid out as bytes, a field after another in LandKit.h's own order.
	struct Bytes
	{
		std::string Out;
		void Raw(const void* At, size_t Size) { Out.append(static_cast<const char*>(At), Size); }
		void Put(double V) { Raw(&V, sizeof V); }
		void Put(float V) { Raw(&V, sizeof V); }
		void Put(int V) { Raw(&V, sizeof V); }
		void Put(uint8_t V) { Raw(&V, sizeof V); }
		void Put(uint32_t V) { Raw(&V, sizeof V); }
		void Put(bool V) { Put(static_cast<uint8_t>(V)); }
		void Put(const std::string& V) { Put(static_cast<uint32_t>(V.size())); Out += V; }
		void Put(const LandKit::V3& V) { Put(static_cast<double>(V.X)); Put(static_cast<double>(V.Y)); Put(static_cast<double>(V.Z)); }
		template <typename T> void Put(const std::vector<T>& All) { Put(static_cast<uint32_t>(All.size())); for (const T& One : All) Put(One); }
		template <typename T> void Put(const std::map<std::string, T>& All) { Put(static_cast<uint32_t>(All.size())); for (const auto& One : All) { Put(One.first); Put(One.second); } }
		void Put(const LandKit::Part& P)
		{
			Put(P.Name); Put(P.Parent); Put(P.Pivot); Put(static_cast<int>(P.Kind)); Put(P.Axis); Put(P.bLimits); Put(P.Lo); Put(P.Hi); Put(P.SlideWay); Put(P.SlideLo);
			Put(P.SlideHi); Put(P.Body); Put(P.Side); Put(P.bLink); Put(P.bShown); Put(P.Radius);
		}
		void Put(const LandKit::Socket& S) { Put(S.Name); Put(S.Part); Put(S.At); Put(S.Facing); }
		void Put(const LandKit::ClipTrack& T) { Put(T.Part); Put(T.RotT); Put(T.Rot); Put(T.MoveT); Put(T.Move); Put(T.TurnT); Put(T.Turn); Put(T.SlideT); Put(T.Slide); }
		void Put(const LandKit::ClipEvent& E) { Put(E.T); Put(E.Fx); Put(E.Socket); Put(E.Cue); Put(E.bCueLoops); }
		void Put(const LandKit::Clip& C) { Put(C.Name); Put(C.About); Put(C.Long); Put(C.bLoop); Put(C.Stride); Put(C.Tracks); Put(C.Events); }
		void Put(const LandKit::Mark& M) { Put(M.Tag); Put(M.At); Put(M.Facing); Put(M.Radius); Put(M.Part); Put(M.Dust); }
		void Put(const LandKit::Mesh& M)
		{
			Put(M.Points); Put(M.Normals); Put(M.Colours); Put(M.Soot); Put(M.Paints); Put(M.Burnt); Put(M.Triangles); Put(M.Spots); Put(M.Smoke); Put(M.LinkFirst); Put(M.LinkCount);
		}
		void Put(const LandKit::Body& B) { Put(B.Name); Put(B.Part); Put(B.Parent); Put(B.Pivot); Put(B.Near); Put(B.Far); Put(B.bTrack); Put(B.Side); Put(B.SameAs); Put(B.Runs); }
		void Put(const LandKit::Dress& D)
		{
			Put(D.Nation); Put(D.Year); Put(D.Month); Put(D.Terrain); Put(D.Captured); Put(D.Force); Put(D.Coat); Put(D.Choose); Put(D.bMarks);
			for (const double V : D.FieldDust) Put(V);
			Put(D.bBurntCoat); Put(D.bOwnMachine);
		}
		void Put(const LandKit::Model& M)
		{
			Put(M.Name); Put(M.Title); Put(M.Kind); Put(M.Nation); Put(M.Coat); Put(M.Long); Put(M.Wide); Put(M.High); Put(M.Dressed); Put(M.Parts); Put(M.Bodies); Put(M.Sockets);
			Put(M.Marks); Put(M.Painted); Put(M.Clips); for (const uint8_t V : M.BurntColour) Put(V);
			Put(M.PaintNames); Put(M.bBurntCoat); Put(M.bSkin); Put(M.File);
			for (const int V : { M.Turret, M.Gun, M.Barrel, M.Traverse, M.Hull, M.Breech, M.CommanderHatch, M.TrackBody[0], M.TrackBody[1] }) Put(V);
			for (const double V : { M.TurretDps, M.TraverseDps, M.SteerLimit, M.TrailClosed, M.TrackStride[0], M.TrackStride[1], M.TrackHalf }) Put(V);
			Put(M.Hatches); Put(M.Steer); Put(M.Trails); Put(M.Wheels);
			for (const LandKit::V3& V : M.Foot) Put(V);
			Put(M.HullLo); Put(M.HullHi); Put(M.TurretLo); Put(M.TurretHi);
			Put(M.Links(-1)); Put(M.Links(1));
			// (what is not shown of her comes out in her links as they run)
			std::vector<float> Run;
			for (const int Side : { 0, 1 })
			{
				if (M.TrackBody[Side] < 0) continue;
				Run.assign(M.Bodies[static_cast<size_t>(M.TrackBody[Side])].Near.Points.size(), 0.f);
				if (Run.empty()) continue;
				M.PoseLinks(Side == 0 ? -1 : 1, 0.37, Run.data());
				Put(Run);
			}
		}
	};

	/** What a man of four hands does with a job of pieces: the engine's workers, some of them late. */
	void Hands(int Count, const std::function<void(int)>& Job)
	{
		std::atomic<int> Next{ 0 };
		std::vector<std::thread> All;
		for (int H = 0; H < 4; ++H)
		{
			All.emplace_back([&] { for (int K = Next++; K < Count; K = Next++) Job(K); });
		}
		for (std::thread& One : All) One.join();
	}

	/** A recording turned into a live battle's header: it says so, nobody has been seen yet, and its first block is drawn
	 * with some vehicles of its own beside ("mls"), one of them in no file. */
	std::string HeaderOf(const std::string& Text)
	{
		std::string Out = "{\"live\":true," + Text.substr(1);
		const size_t Men = Out.find("\"men\":[");
		size_t End = Men + 7;
		int Deep = 0;
		for (bool bQuoted = false; End < Out.size(); ++End)
		{
			const char C = Out[End];
			if (C == '"' && Out[End - 1] != '\\') bQuoted = !bQuoted;
			else if (!bQuoted && C == '[') ++Deep;
			else if (!bQuoted && C == ']' && --Deep == 0) break;
		}
		Out.replace(Men, End + 1 - Men, "\"men\":[]");
		const std::string First = "\"blocks\":[{";
		return Out.replace(Out.find(First), First.size(), First + "\"mls\":[\"Jeep|mg=off\",\"M3Halftrack\",\"Truck\",\"M7\",\"Panther\",\"HaGo\",\"SU76\",\"NoSuchTank\",\"Matilda\",\"Hanomag\"],");
	}

	struct Made
	{
		bool bRead = false;
		std::string Error, All; // (every model, and what is told of them)
		std::vector<std::string> Names;
		size_t Vehicles = 0;
		double Ms = 0.0;
	};

	Made Make(const std::string& Content, const std::string& Text, bool bHands, const std::string& Spoiled, const std::string& Gone)
	{
		LandKit::Battle B;
		// (as MakeArmour has it with the ship list's rows on)
		B.bMarks = true;
		B.bCapturedLook = true;
		B.SmoothTanks = 0.4;
		B.FieldDust[0] = 0.2; B.FieldDust[1] = 0.15; B.FieldDust[2] = 0.1;
		LandArmour::Field Soil;
		B.Skins = [&Content](const std::string& File, std::string& Out) { return ReadFile(Content + "/Models/Battle/Skin/" + File + ".skin", Out) && !Out.empty(); };
		B.Skinned = [&Soil](LandKit::Model& Look) { LandArmour::DirtFar(Look, Soil); };
		if (bHands) B.SetRun(Hands);
		const LandKit::Battle::ReadFn Read = [&](const std::string& File, std::string& Out)
		{
			if (File == Gone + ".json" || !ReadFile(Content + "/Models/Battle/" + File, Out) || Out.empty()) return false;
			if (File == Spoiled + ".json") Out.resize(Out.size() / 2);
			return true;
		};
		const LandKit::GroundFn Ground = [](double X, double Y, double& Z, LandKit::V3& Up) { Z = 0.01 * X + 0.02 * Y; Up = LandKit::V3(0.0, 0.0, 1.0); };
		Made Out;
		const auto From = std::chrono::steady_clock::now();
		Out.bRead = B.Load(Text, Read, Ground, nullptr, 7, Out.Error);
		Out.Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
		Bytes All;
		for (const auto& One : B.Models())
		{
			Out.Names.push_back(One.first);
			All.Put(One.first);
			All.Put(One.second);
		}
		if (Out.bRead) All.Put(B.StandIns()); // (a battle that fell over tells none)
		Out.Vehicles = B.Vehicles().size();
		for (const LandKit::Vehicle& V : B.Vehicles())
		{
			All.Put(V.Side); All.Put(V.Nation); All.Put(V.FateKey); All.Put(V.bBrewUp); All.Put(V.Look().Name);
		}
		Out.All = std::move(All.Out);
		return Out;
	}
}

int main(int Count, char** Words)
{
	if (Count < 3)
	{
		std::fprintf(stderr, "kit_test <Content folder> <recording> [...]\n");
		return 2;
	}
	const std::string Content = Words[1];
	const bool bPlain = std::strcmp(Words[2], "plain") == 0;
	bool bSame = true;
	int Faults = 0;
	for (int A = bPlain ? 3 : 2; A < Count; ++A)
	{
		std::string Text;
		if (!ReadFile(Content + "/Data/LandBattles/" + Words[A] + ".json", Text) || Text.empty() || Text[0] != '{')
		{
			std::fprintf(stderr, "cannot read %s\n", Words[A]);
			return 2;
		}
		for (const bool bLive : { false, true })
		{
			const std::string Said = bLive ? HeaderOf(Text) : Text;
			const Made Before = Make(Content, Said, false, "", ""), Quick = Make(Content, Said, true, "", "");
			const bool bOwn = Before.bRead && Quick.bRead && Before.All == Quick.All && Before.Error == Quick.Error && !Before.Names.empty();
			bSame = bSame && bOwn;
			std::string Names;
			for (const std::string& One : Before.Names) Names += " " + One;
			std::printf("%-20s %-7s %2d models, %3d vehicles, %4.0f MB, %s; %4.0f ms one after another, %4.0f over four:%s\n", Words[A], bLive ? "live" : "on file", static_cast<int>(Before.Names.size()),
				static_cast<int>(Before.Vehicles), Before.All.size() / 1e6, bOwn ? "all the same" : ("NOT THE SAME " + Before.Error + " / " + Quick.Error).c_str(), Before.Ms, Quick.Ms, Names.c_str());
			// (each of her files cut in half in turn: the same words, and the same models left)
			for (const std::string& One : bPlain ? std::vector<std::string>() : Before.Names)
			{
				const std::string File = One.substr(0, One.find('|'));
				const Made Cut = Make(Content, Said, false, File, ""), QuickCut = Make(Content, Said, true, File, "");
				// (one with no file of her own is drawn as another, and is none the worse)
				const bool bTold = Cut.bRead == QuickCut.bRead && Cut.bRead == Cut.Error.empty() && Cut.Error == QuickCut.Error && Cut.All == QuickCut.All;
				const Made None = Make(Content, Said, false, "", File), QuickNone = Make(Content, Said, true, "", File);
				const bool bStood = None.bRead == QuickNone.bRead && None.Error == QuickNone.Error && None.All == QuickNone.All;
				if (!bTold || !bStood)
				{
					std::printf("    %s spoiled: \"%s\" against \"%s\"; gone: \"%s\" against \"%s\"\n", File.c_str(), Cut.Error.c_str(), QuickCut.Error.c_str(), None.Error.c_str(), QuickNone.Error.c_str());
				}
				bSame = bSame && bTold && bStood;
				Faults += (Cut.bRead ? 0 : 1) + (None.All != Before.All ? 1 : 0);
			}
		}
	}
	std::printf("%s (%d of their files spoiled or gone, and told alike)\n", bSame ? "the same models, read over the cores or not" : "NOT THE SAME MODELS", Faults);
	return bSame ? 0 : 1;
}
