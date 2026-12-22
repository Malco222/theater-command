// Paints the ships' light anti-aircraft fire as it is seen from far (the Battle rules card's "Ships throw up a wall of
// anti-aircraft fire", flyShipFlak, AIR-SCENE.md item 105; Brian's Mac of 16 December 2026, Pearl Harbor from a dive
// bomber 2 to 3 km out: "small dull red dashes" on the water), so its look can be judged and tuned in the cloud.
//
// It plays a recorded air battle through the game's own flight core (Battle/AirShow, with the ships' gunnery,
// Battle/ShipGuns) seen from a fixed eye, hands every ship's stream to the game's own effects kit (TheaterFx::Battle::
// AirGun, the recipe and its overlays as the game lays them) and writes what the kit lays for that eye over a plain sea,
// as linear light, 32-bit floats: tracer_picture.py puts it through the game's road (the scene drawn at 1077 of the
// window's 2881 points, bloom, the upscale, the film curve of tools/battle-fx/game_curve.py). A SKETCH: plain sea and
// sky, ships as grey bars; no haze, clouds, splashes or aircraft models, and the upscaler is only roughly Unreal's.
//
//     (built as Tools/air_show/run.sh builds air_show_test, with Battle/LandJson.cpp)
//     TRACER_PIC_TIMES=415,430 air_tracer_picture <recording.json> <out folder> <battle-fx.json> [overlay.json ...]
//
// The environment: TRACER_PIC_EYE "x,y,z" and TRACER_PIC_AT "x,y,z" the eye and what it looks at, metres (unset: 2.4 km
// south of the first capital ship and 330 m up), or TRACER_PIC_SHIP a ship's id, the same place off her as she moves; TRACER_PIC_TIMES the shown seconds painted (unset: three moments with 20 streams firing); TRACER_PIC_NAME the files'
// first word; TRACER_PIC_FLAK=1 the heavy bursts too. It prints, over the whole battle and at each picture, how many
// tracers the far ships' guns fired, how many were given a spark, and the kit's pieces.
#define private public // (the test reads the kit's pieces, as Tools/fx_air_ten does)
#include "Effects/TheaterFxCore.h"
#undef private
#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"
#include "Battle/LandJson.h"
#include "Battle/ShipGuns.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Vec;

	class JsonRecipe : public TheaterFx::Recipe
	{
	public:
		std::map<std::string, double> Numbers;
		std::map<std::string, std::string> Words;
		void Walk(const LandJson::Json& J, const std::string& Path)
		{
			using T = LandJson::Json::Type;
			if (J.Kind == T::Object)
			{
				for (size_t I = 0; I < J.Keys.size(); ++I) Walk(J.Values[I], Path.empty() ? J.Keys[I] : Path + "." + J.Keys[I]);
			}
			else if (J.Kind == T::Array)
			{
				for (size_t I = 0; I < J.Items.size(); ++I) Walk(J.Items[I], Path + "." + std::to_string(I));
			}
			else if (J.Kind == T::Number || J.Kind == T::Bool) Numbers[Path] = J.Num();
			else if (J.Kind == T::String) Words[Path] = J.Text;
		}
		bool Find(const char* Path, double& Out) const override
		{
			const auto It = Numbers.find(Path);
			if (It == Numbers.end()) return false;
			Out = It->second;
			return true;
		}
		bool FindWord(const char* Path, std::string& Out) const override
		{
			const auto It = Words.find(Path);
			if (It == Words.end()) return false;
			Out = It->second;
			return true;
		}
	};

	double Flat(void*, double, double) { return 0.0; }

	constexpr double WindowW = 2881.0;  // (the window's points across, which the scene tells the kit)
	constexpr int DrawnW = 1077, DrawnH = 668, Over = 3; // (the scene as drawn on his Mac; painted Over times as fine)

	struct Picture
	{
		int W = DrawnW * Over, H = DrawnH * Over;
		std::vector<float> C;
		Picture() : C(static_cast<size_t>(W) * static_cast<size_t>(H) * 3) {}
		void Backdrop(double Horizon)
		{
			// (a sunlit grey-green sea and a pale sky, about what the Mac's Pearl Harbor shows)
			for (int Y = 0; Y < H; ++Y)
				for (int X = 0; X < W; ++X)
				{
					float* P = &C[(static_cast<size_t>(Y) * static_cast<size_t>(W) + static_cast<size_t>(X)) * 3];
					const double T = std::clamp((Y - Horizon) / (0.55 * H), 0.0, 1.0);
					if (Y < Horizon) { P[0] = 0.62f; P[1] = 0.68f; P[2] = 0.74f; }
					else { P[0] = static_cast<float>(0.30 - 0.20 * T); P[1] = static_cast<float>(0.36 - 0.18 * T); P[2] = static_cast<float>(0.36 - 0.14 * T); }
				}
		}
		void Tri(const double* P0, const double* P1, const double* P2, const double* C0, const double* C1, const double* C2)
		{
			const int MinX = static_cast<int>(std::max(0.0, std::floor(std::min({ P0[0], P1[0], P2[0] }))));
			const int MaxX = static_cast<int>(std::min(W - 1.0, std::ceil(std::max({ P0[0], P1[0], P2[0] }))));
			const int MinY = static_cast<int>(std::max(0.0, std::floor(std::min({ P0[1], P1[1], P2[1] }))));
			const int MaxY = static_cast<int>(std::min(H - 1.0, std::ceil(std::max({ P0[1], P1[1], P2[1] }))));
			const double Area = (P1[0] - P0[0]) * (P2[1] - P0[1]) - (P2[0] - P0[0]) * (P1[1] - P0[1]);
			if (std::fabs(Area) < 1e-9) return;
			for (int Y = MinY; Y <= MaxY; ++Y)
				for (int X = MinX; X <= MaxX; ++X)
				{
					const double Px = X + 0.5, Py = Y + 0.5;
					const double A = ((P1[0] - Px) * (P2[1] - Py) - (P2[0] - Px) * (P1[1] - Py)) / Area;
					const double Bw = ((P2[0] - Px) * (P0[1] - Py) - (P0[0] - Px) * (P2[1] - Py)) / Area;
					const double Cw = 1.0 - A - Bw;
					if (A < 0.0 || Bw < 0.0 || Cw < 0.0) continue;
					const double Al = A * C0[3] + Bw * C1[3] + Cw * C2[3];
					float* P = &C[(static_cast<size_t>(Y) * static_cast<size_t>(W) + static_cast<size_t>(X)) * 3];
					for (int K = 0; K < 3; ++K) P[K] = static_cast<float>((A * C0[K] + Bw * C1[K] + Cw * C2[K]) * Al + P[K] * (1.0 - Al));
				}
		}
		bool Save(const std::string& Path) const
		{
			FILE* F = std::fopen(Path.c_str(), "wb");
			if (!F) return false;
			const int Head[2] = { W, H };
			std::fwrite(Head, sizeof(int), 2, F);
			std::fwrite(C.data(), sizeof(float), C.size(), F);
			std::fclose(F);
			return true;
		}
	};

	TheaterFx::Battle::View EyeAt(const Vec& From, const Vec& To)
	{
		TheaterFx::Battle::View Eye;
		Eye.Eye = From;
		Eye.Forward = (To - From).Unit(Vec(0.0, 1.0, 0.0));
		Eye.Right = Eye.Forward.Cross(Vec(0.0, 0.0, 1.0)).Unit(Vec(1.0, 0.0, 0.0));
		Eye.Up = Eye.Right.Cross(Eye.Forward).Unit(Vec(0.0, 0.0, 1.0));
		Eye.HalfAcross = std::tan(27.5 * 3.14159265358979 / 180.0);
		Eye.PixelsPerRadian = WindowW / (2.0 * Eye.HalfAcross); // (as the game tells the kit: in the window's points)
		Eye.HalfUp = Eye.HalfAcross * DrawnH / DrawnW;
		Eye.Sun = Vec(-0.4, -0.5, 0.75).Unit(Vec(0.0, 0.0, 1.0));
		return Eye;
	}

	bool OnScreen(const TheaterFx::Battle::View& Eye, const Picture& P, const Vec& At, double* S)
	{
		const Vec D = At - Eye.Eye;
		const double Z = D.Dot(Eye.Forward), Ppr = P.W / (2.0 * Eye.HalfAcross);
		if (Z < 0.5) return false;
		S[0] = P.W * 0.5 + Ppr * D.Dot(Eye.Right) / Z;
		S[1] = P.H * 0.5 - Ppr * D.Dot(Eye.Up) / Z;
		return true;
	}

	void Paint(const TheaterFx::Battle& Fx, int Puffs, const TheaterFx::Battle::View& Eye, Picture& P)
	{
		const int Per = Fx.PerPuff(), Ring = Fx.Ring();
		const double Gain = Fx.PictureGain();
		std::vector<double> S(static_cast<size_t>(Per) * 2), C(static_cast<size_t>(Per) * 4);
		for (int Each = 0; Each < Puffs; ++Each)
		{
			bool bOk = true;
			for (int K = 0; K < Per && bOk; ++K)
			{
				const size_t I = static_cast<size_t>(Each * Per + K);
				bOk = OnScreen(Eye, P, Fx.Points()[I], &S[static_cast<size_t>(K) * 2]);
				for (size_t Q = 0; Q < 4; ++Q) C[static_cast<size_t>(K) * 4 + Q] = Fx.Colours()[I * 4 + Q] / 255.0 * (Q < 3 ? Gain : 1.0);
			}
			if (!bOk) continue;
			auto At = [&](int I) { return &S[static_cast<size_t>(I) * 2]; };
			auto Co = [&](int I) { return &C[static_cast<size_t>(I) * 4]; };
			for (int K = 0; K < Ring; ++K)
			{
				const int Nx = (K + 1) % Ring;
				const int In0 = 1 + K, In1 = 1 + Nx, Out0 = 1 + Ring + K, Out1 = 1 + Ring + Nx;
				P.Tri(At(0), At(In0), At(In1), Co(0), Co(In0), Co(In1));
				P.Tri(At(In0), At(In1), At(Out1), Co(In0), Co(In1), Co(Out1));
				P.Tri(At(In0), At(Out1), At(Out0), Co(In0), Co(Out1), Co(Out0));
			}
		}
	}

	std::string Env(const char* Name, const char* Usual)
	{
		const char* V = std::getenv(Name);
		return V && *V ? V : Usual;
	}

	bool PlaceOf(const std::string& Words, Vec& Into)
	{
		return std::sscanf(Words.c_str(), "%lf,%lf,%lf", &Into.X, &Into.Y, &Into.Z) == 3;
	}

	const char* KitNation(const std::string& N)
	{
		return N == "USA" ? "us" : N == "UK" ? "gb" : N == "JAP" ? "jp" : N == "GER" ? "de" : N == "ITA" ? "it" : N == "SOV" ? "su" : "";
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::fprintf(stderr, "usage: air_tracer_picture <recording.json> <out folder> <battle-fx.json> [overlay.json ...]\n");
		return 2;
	}
	std::ifstream In(Argv[1], std::ios::binary);
	std::stringstream Buffer;
	Buffer << In.rdbuf();
	AirFeed::Recording Rec;
	std::string Error;
	if (!AirFeed::ReadRecording(Buffer.str(), Rec, Error) || Rec.Views.size() < 2)
	{
		std::fprintf(stderr, "%s: %s\n", Argv[1], Error.c_str());
		return 2;
	}
	JsonRecipe Recipe;
	for (int A = 3; A < Argc; ++A)
	{
		std::string Text, Why;
		LandJson::Json Root;
		if (!LandJson::ReadFile(Argv[A], Text) || !LandJson::Parse(Text, Root, Why))
		{
			std::fprintf(stderr, "cannot read %s: %s\n", Argv[A], Why.c_str());
			return 2;
		}
		Recipe.Walk(Root, "");
	}
	std::vector<double> Times;
	{
		std::stringstream List(Env("TRACER_PIC_TIMES", ""));
		std::string One;
		while (std::getline(List, One, ',')) if (!One.empty()) Times.push_back(std::atof(One.c_str()));
	}
	const bool bAuto = Times.empty();
	const std::string Word = Env("TRACER_PIC_NAME", "tracers");
	const bool bFlak = Env("TRACER_PIC_FLAK", "0") == "1";

	AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
	Show.SetFlakHits(true);
	Show.SetFallLooks(true);
	Show.SetShipFlak(true);
	AirFeed::Apply(Rec.Board, Show);

	TheaterFx::Battle Fx;
	Fx.Setup(&Recipe, &Flat, nullptr, 7u);
	Fx.SetWind(Vec(4.0, 1.5, 0.0));
	Fx.SetDrawBeyond(Fx.AirBeyond());

	size_t Taken = 0;
	std::map<int, AirShow::Ship> Ships;
	auto TakeNext = [&]()
	{
		const AirFeed::Frame& F = Rec.Views[Taken++];
		Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
		for (const AirShow::Ship& Sh : F.Ships) Ships[Sh.Id] = Sh;
	};
	TakeNext();
	if (Taken < Rec.Views.size()) TakeNext();
	Vec At(Rec.Board.TargetX, Rec.Board.TargetY, 0.0);
	for (const auto& [Id, Sh] : Ships)
	{
		if (Sh.Side != 0 && (Sh.Class == "bb" || Sh.Class == "cv")) { At = Vec(Sh.At.X, Sh.At.Y, 0.0); break; }
	}
	PlaceOf(Env("TRACER_PIC_AT", ""), At);
	Vec From = At + Vec(0.0, -2400.0, 330.0);
	PlaceOf(Env("TRACER_PIC_EYE", ""), From);
	TheaterFx::Battle::View Eye = EyeAt(From, At);
	const int With = std::atoi(Env("TRACER_PIC_SHIP", "-1").c_str());
	std::printf("%s: the eye at %.0f, %.0f, %.0f looking at %.0f, %.0f; %d ships\n", Word.c_str(), From.X, From.Y, From.Z, At.X, At.Y, static_cast<int>(Ships.size()));

	double T = Rec.Views.front().Head.T;
	const double EndT = Rec.Views.back().Head.T;
	size_t NextTime = 0, MostBits = 0, MostSparks = 0;
	int MostLaid = 0, MostStreams = 0, Status = 0;
	long Tracers = 0, Sparks = 0, Frames = 0, StreamFrames = 0;
	double SumBits = 0.0, SumStreams = 0.0;
	std::map<int, int> CountWas;
	while (T < EndT - 1e-9)
	{
		T = std::min(EndT, T + 1.0 / 30.0);
		while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
		if (const auto Kept = Ships.find(With); Kept != Ships.end())
		{
			At = Vec(Kept->second.At.X, Kept->second.At.Y, 0.0);
			From = At + Vec(0.0, -2400.0, 330.0);
			Eye = EyeAt(From, At);
		}
		Show.Eye = AirShow::Vec(From.X, From.Y, From.Z);
		Show.Advance(T);
		const double Now = Show.Shown();
		int Streams = 0;
		for (const AirShow::Fx& E : Show.Effects)
		{
			const Vec Where(E.At.X, E.At.Y, E.At.Z);
			if (E.Kind == AirShow::FxKind::Flak && bFlak) Fx.AirFlak(Now, Where, E.What.c_str());
			if (E.Kind == AirShow::FxKind::GunStop) Fx.AirGunStop(E.Key);
			if (E.Kind != AirShow::FxKind::Gun) continue;
			std::string Nation;
			const bool bShip = ShipGuns::IsStream(E.Key);
			if (bShip) for (const auto& [Id, Sh] : Ships) if (ShipGuns::OwnerOf(Id) == E.Key / 64) Nation = KitNation(Sh.Nation);
			const size_t Was = Fx.Bits.size();
			const int Fired = CountWas.count(E.Key) ? CountWas[E.Key] : -1;
			Fx.AirGun(Now, E.Key, Where, Vec(E.Aim.X, E.Aim.Y, E.Aim.Z), Vec(E.Vel.X, E.Vel.Y, E.Vel.Z), E.What.c_str(), E.Rate, E.Mv, Nation.c_str());
			if (!bShip || (Where - From).Length() <= 1500.0) continue;
			++Streams;
			const int OneIn = Fx.AirRowOf(E.What).OneIn;
			for (const TheaterFx::Battle::Firing& G : Fx.Firings)
			{
				if (G.Gun != E.Key) continue;
				if (Fired >= 0) for (int C = Fired; C < G.Count; ++C) Tracers += C % OneIn == 0 ? 1 : 0;
				CountWas[E.Key] = G.Count;
			}
			for (size_t I = Was; I < Fx.Bits.size(); ++I) Sparks += Fx.Bits[I].Form == TheaterFx::Bit::Shape::Streak && Fx.Bits[I].Glow == 2 ? 1 : 0;
		}
		Show.Effects.clear();
		const int Puffs = Fx.Draw(Now, Eye);
		if (Streams > 0)
		{
			++StreamFrames;
			SumStreams += Streams;
			SumBits += static_cast<double>(Fx.Bits.size());
		}
		MostStreams = std::max(MostStreams, Streams);
		MostBits = std::max(MostBits, Fx.Bits.size());
		MostSparks = std::max(MostSparks, Fx.FarSparkEnds.size());
		MostLaid = std::max(MostLaid, Puffs);
		++Frames;
		if (bAuto && Streams >= 20 && Times.size() < 3 && (Times.empty() || Now > Times.back() + 15.0)) Times.push_back(Now + 2.0);
		if (NextTime >= Times.size() || Now < Times[NextTime] - 1e-9) continue;
		++NextTime;
		Picture P;
		P.Backdrop(P.H * 0.5 + P.W / (2.0 * Eye.HalfAcross) * Eye.Forward.Z / std::max(1e-6, std::hypot(Eye.Forward.X, Eye.Forward.Y)));
		int Seen = 0;
		for (const auto& [Id, Sh] : Ships)
		{
			const Vec Fore(std::sin(Sh.Face), std::cos(Sh.Face), 0.0), Up(0.0, 0.0, 1.0);
			const Vec Mid(Sh.At.X, Sh.At.Y, 0.0);
			for (int Part = 0; Part < 2; ++Part)
			{
				// (a hull, and a house a third as long on it: a mark for scale)
				const double Half = (Part == 0 ? 0.5 : 0.17) * Sh.Long, Lo = Part == 0 ? 0.0 : 0.045 * Sh.Long, Hi = Part == 0 ? 0.045 * Sh.Long : 0.11 * Sh.Long;
				double A[2], B[2], C[2], D[2];
				if (!OnScreen(Eye, P, Mid - Fore * Half + Up * Lo, A) || !OnScreen(Eye, P, Mid + Fore * Half + Up * Lo, B) || !OnScreen(Eye, P, Mid + Fore * Half + Up * Hi, C) || !OnScreen(Eye, P, Mid - Fore * Half + Up * Hi, D)) continue;
				const double Grey[4] = { 0.20, 0.20, 0.20, 1.0 };
				P.Tri(A, B, C, Grey, Grey, Grey);
				P.Tri(A, C, D, Grey, Grey, Grey);
				Seen += Part == 0 && A[0] > 0.0 && A[0] < P.W ? 1 : 0;
			}
		}
		Paint(Fx, Puffs, Eye, P);
		char Name[512];
		std::snprintf(Name, sizeof Name, "%s/%s_%05.1fs.f32", Argv[2], Word.c_str(), Times[NextTime - 1]);
		if (!P.Save(Name)) Status = 1;
		std::printf("%s %6.1f s: %d ships in view, %d far ships' streams firing, %d puffs laid, %d pieces held\n", Word.c_str(), Now, Seen, Streams, Puffs, static_cast<int>(Fx.Bits.size()));
	}
	std::printf("%s: the far ships' guns fired %ld tracers, %ld given a spark (%.0f %%); while they fired %.0f streams on average (most %d), %.0f pieces held on average; most: %d sparks alight, %d pieces held, %d puffs a frame\n", Word.c_str(), Tracers, Sparks,
		100.0 * static_cast<double>(Sparks) / static_cast<double>(std::max(1L, Tracers)), SumStreams / static_cast<double>(std::max(1L, StreamFrames)), MostStreams, SumBits / static_cast<double>(std::max(1L, StreamFrames)),
		static_cast<int>(MostSparks), static_cast<int>(MostBits), MostLaid);
	return Status;
}
