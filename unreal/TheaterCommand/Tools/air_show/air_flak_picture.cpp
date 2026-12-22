// Paints the ships' anti-aircraft fire as a rider sees it (the Battle rules card's "Ships throw up a wall of
// anti-aircraft fire", flyShipFlak; Brian, 15 December 2026: "when the torpedo or dive bombers are going after a ship
// have tons of anti aircraft gun flak like real like"), so the wall's look can be judged in the cloud before a Mac
// build. The Mac's pictures of 16 December showed about ten bursts in a view: this tool is how the next pass was tuned.
//
// It plays a recorded air battle through the game's own flight core (Battle/AirShow, with the ships' gunnery,
// Battle/ShipGuns) with the eye where a player's is while he follows a group (behind and above its leader, looking
// the way it flies), or on the deck of the ship that group is going for, looking up at it. Every Flak effect the core
// asks for is burst by the game's own effects kit (TheaterFx::Battle::AirFlak, the recipe and its overlays as the
// game lays them), and what the kit lays for that eye is painted by a plain software painter (as
// Tools/land_look/smoke_screen_picture.cpp paints the smoke screen): each puff its middle and two rings, filled as the
// game's mesh fills them, far to near, over a plain sky and sea. Aircraft are plain dark crosses of their own span and
// ships plain bars of their own length: marks for scale, not models. No tracers, splashes, clouds or light: only the
// bursts' smoke and flashes, where they are and how they hang.
//
//     g++ -std=c++20 -O2 -I Source/TheaterCommand Tools/air_show/air_flak_picture.cpp Source/TheaterCommand/Battle/AirShow.cpp
//         ... (the air show's sources, as Tools/air_show/run.sh builds air_show_test) Source/TheaterCommand/Battle/LandJson.cpp
//         -o /tmp/air_flak_picture
//     AIR_SHOW_SHIP_FLAK=1 /tmp/air_flak_picture Content/Data/AirBattles/midway-fleet.json <out folder>
//         Content/Effects/battle-fx.json Content/Effects/battle-fx-air-flak.json Content/Effects/battle-fx-air-shipflak.json
//
// The environment: FLAK_PIC_GROUP the group ridden (its id in the recording; unset, the raiders' biggest bomber
// group), FLAK_PIC_VIEW "chase" (unset) or "deck", FLAK_PIC_TIMES the shown seconds painted, comma separated (unset,
// every 10 s the wall is up), FLAK_PIC_NAME a word for the files' names. PPM pictures; it prints, at each, the bursts
// alive in the kit, the puffs laid for the eye, and how many bursts stand within 500 m, 1 km and 2 km of the eye.
#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"
#include "Battle/LandJson.h"
#include "Effects/TheaterFxCore.h"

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
			else if (J.Kind == T::Number || J.Kind == T::Bool)
			{
				Numbers[Path] = J.Num();
			}
			else if (J.Kind == T::String)
			{
				Words[Path] = J.Text;
			}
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

	double Srgb01(double V)
	{
		V = std::clamp(V, 0.0, 1.0);
		return V <= 0.0031308 ? 12.92 * V : 1.055 * std::pow(V, 1.0 / 2.4) - 0.055;
	}

	struct Picture
	{
		int W = 1280, H = 720;
		std::vector<double> R, G, B;
		Picture() : R(static_cast<size_t>(W * H)), G(static_cast<size_t>(W * H)), B(static_cast<size_t>(W * H)) {}
		// (a clear sky, paler low, over a deep blue sea, paler far: linear light)
		void Backdrop(double Horizon)
		{
			for (int Y = 0; Y < H; ++Y)
				for (int X = 0; X < W; ++X)
				{
					const size_t I = static_cast<size_t>(Y * W + X);
					if (Y < Horizon)
					{
						const double T = std::clamp(1.0 - (Horizon - Y) / std::max(1.0, 0.9 * H), 0.0, 1.0);
						R[I] = 0.16 + 0.46 * T * T; G[I] = 0.33 + 0.40 * T * T; B[I] = 0.66 + 0.16 * T * T;
					}
					else
					{
						const double T = std::clamp(1.0 - (Y - Horizon) / std::max(1.0, 0.6 * H), 0.0, 1.0);
						R[I] = 0.012 + 0.10 * T * T * T; G[I] = 0.045 + 0.14 * T * T * T; B[I] = 0.085 + 0.17 * T * T * T;
					}
				}
		}
		void Tri(const double* P0, const double* P1, const double* P2, const double* C0, const double* C1, const double* C2)
		{
			const double MinX = std::max(0.0, std::floor(std::min({ P0[0], P1[0], P2[0] })));
			const double MaxX = std::min(W - 1.0, std::ceil(std::max({ P0[0], P1[0], P2[0] })));
			const double MinY = std::max(0.0, std::floor(std::min({ P0[1], P1[1], P2[1] })));
			const double MaxY = std::min(H - 1.0, std::ceil(std::max({ P0[1], P1[1], P2[1] })));
			const double Area = (P1[0] - P0[0]) * (P2[1] - P0[1]) - (P2[0] - P0[0]) * (P1[1] - P0[1]);
			if (std::fabs(Area) < 1e-9) return;
			for (int Y = static_cast<int>(MinY); Y <= static_cast<int>(MaxY); ++Y)
				for (int X = static_cast<int>(MinX); X <= static_cast<int>(MaxX); ++X)
				{
					const double Px = X + 0.5, Py = Y + 0.5;
					const double A = ((P1[0] - Px) * (P2[1] - Py) - (P2[0] - Px) * (P1[1] - Py)) / Area;
					const double Bw = ((P2[0] - Px) * (P0[1] - Py) - (P0[0] - Px) * (P2[1] - Py)) / Area;
					const double Cw = 1.0 - A - Bw;
					if (A < 0.0 || Bw < 0.0 || Cw < 0.0) continue;
					double C[4];
					for (int K = 0; K < 4; ++K) C[K] = A * C0[K] + Bw * C1[K] + Cw * C2[K];
					const size_t I = static_cast<size_t>(Y * W + X);
					R[I] = C[0] * C[3] + R[I] * (1.0 - C[3]);
					G[I] = C[1] * C[3] + G[I] * (1.0 - C[3]);
					B[I] = C[2] * C[3] + B[I] * (1.0 - C[3]);
				}
		}
		// (a plain line Wide pixels across: a mark for scale)
		void Line(double X0, double Y0, double X1, double Y1, double Wide, double Cr, double Cg, double Cb, double A)
		{
			const double Dx = X1 - X0, Dy = Y1 - Y0;
			const double L = std::hypot(Dx, Dy);
			const double Half = std::max(0.5, 0.5 * Wide);
			const double Nx = L > 1e-6 ? -Dy / L * Half : Half, Ny = L > 1e-6 ? Dx / L * Half : 0.0;
			const double Ex = L > 1e-6 ? Dx / L * Half : 0.0, Ey = L > 1e-6 ? Dy / L * Half : Half;
			const double P0[2] = { X0 - Ex + Nx, Y0 - Ey + Ny }, P1[2] = { X0 - Ex - Nx, Y0 - Ey - Ny };
			const double P2[2] = { X1 + Ex - Nx, Y1 + Ey - Ny }, P3[2] = { X1 + Ex + Nx, Y1 + Ey + Ny };
			const double C[4] = { Cr, Cg, Cb, A };
			Tri(P0, P1, P2, C, C, C);
			Tri(P0, P2, P3, C, C, C);
		}
		bool Save(const std::string& Path) const
		{
			FILE* F = std::fopen(Path.c_str(), "wb");
			if (!F) return false;
			std::fprintf(F, "P6\n%d %d\n255\n", W, H);
			for (size_t I = 0; I < R.size(); ++I)
			{
				const unsigned char Px[3] = { static_cast<unsigned char>(std::lround(Srgb01(R[I]) * 255.0)),
					static_cast<unsigned char>(std::lround(Srgb01(G[I]) * 255.0)), static_cast<unsigned char>(std::lround(Srgb01(B[I]) * 255.0)) };
				std::fwrite(Px, 1, 3, F);
			}
			std::fclose(F);
			return true;
		}
	};

	// (an eye at From looking at To, HalfDeg half its view across)
	TheaterFx::Battle::View EyeAt(const Vec& From, const Vec& To, double HalfDeg, const Picture& P)
	{
		TheaterFx::Battle::View Eye;
		Eye.Eye = From;
		Eye.Forward = (To - From).Unit(Vec(0.0, 1.0, 0.0));
		Eye.Right = Eye.Forward.Cross(Vec(0.0, 0.0, 1.0)).Unit(Vec(1.0, 0.0, 0.0));
		Eye.Up = Eye.Right.Cross(Eye.Forward).Unit(Vec(0.0, 0.0, 1.0));
		const double HalfView = HalfDeg * 3.14159265358979 / 180.0;
		Eye.PixelsPerRadian = P.W / (2.0 * std::tan(HalfView));
		Eye.HalfAcross = std::tan(HalfView);
		Eye.HalfUp = Eye.HalfAcross * P.H / P.W;
		Eye.Sun = Vec(-0.4, -0.5, 0.75).Unit(Vec(0.0, 0.0, 1.0));
		return Eye;
	}

	bool OnScreen(const TheaterFx::Battle::View& Eye, const Picture& P, const Vec& W, double* S)
	{
		const Vec D = W - Eye.Eye;
		const double Z = D.Dot(Eye.Forward);
		if (Z < 0.5) return false;
		S[0] = P.W * 0.5 + Eye.PixelsPerRadian * D.Dot(Eye.Right) / Z;
		S[1] = P.H * 0.5 - Eye.PixelsPerRadian * D.Dot(Eye.Up) / Z;
		return true;
	}

	// (the puffs the kit laid for Eye, painted far to near over what P holds)
	void Paint(const TheaterFx::Battle& Fx, int Puffs, const TheaterFx::Battle::View& Eye, Picture& P)
	{
		const std::vector<Vec>& Pts = Fx.Points();
		const std::vector<uint8_t>& Rgba = Fx.Colours();
		const int Per = Fx.PerPuff(), Ring = Fx.Ring();
		const double Gain = Fx.PictureGain();
		for (int Each = 0; Each < Puffs; ++Each)
		{
			const int First = Each * Per;
			std::vector<double> S(static_cast<size_t>(Per) * 2), C(static_cast<size_t>(Per) * 4);
			bool bOk = true;
			for (int K = 0; K < Per && bOk; ++K)
			{
				const Vec& W = Pts[static_cast<size_t>(First + K)];
				bOk = OnScreen(Eye, P, W, &S[static_cast<size_t>(K) * 2]);
				for (int Q = 0; Q < 4; ++Q)
				{
					const double V = Rgba[static_cast<size_t>(First + K) * 4 + static_cast<size_t>(Q)] / 255.0;
					C[static_cast<size_t>(K) * 4 + static_cast<size_t>(Q)] = Q < 3 ? V * Gain : V;
				}
			}
			if (!bOk) continue;
			for (int K = 0; K < Ring; ++K)
			{
				const int Nx = (K + 1) % Ring;
				const int In0 = 1 + K, In1 = 1 + Nx, Out0 = 1 + Ring + K, Out1 = 1 + Ring + Nx;
				auto At = [&](int I) { return &S[static_cast<size_t>(I) * 2]; };
				auto Co = [&](int I) { return &C[static_cast<size_t>(I) * 4]; };
				P.Tri(At(0), At(In0), At(In1), Co(0), Co(In0), Co(In1));
				P.Tri(At(In0), At(In1), At(Out1), Co(In0), Co(In1), Co(Out1));
				P.Tri(At(In0), At(Out1), At(Out0), Co(In0), Co(Out1), Co(Out0));
			}
		}
	}

	Vec WayOf(double HeadingDeg, double PitchDeg)
	{
		const double H = HeadingDeg * 3.14159265358979 / 180.0, G = PitchDeg * 3.14159265358979 / 180.0;
		return Vec(std::sin(H) * std::cos(G), std::cos(H) * std::cos(G), std::sin(G));
	}

	// (a mark for scale: a world line as a screen line, its width a world width at its middle, at least a pixel)
	void Mark(const TheaterFx::Battle::View& Eye, Picture& P, const Vec& A, const Vec& B, double WideM, double Cr, double Cg, double Cb)
	{
		double S0[2], S1[2];
		if (!OnScreen(Eye, P, A, S0) || !OnScreen(Eye, P, B, S1)) return;
		const double Far = std::max(1.0, ((A + B) * 0.5 - Eye.Eye).Dot(Eye.Forward));
		P.Line(S0[0], S0[1], S1[0], S1[1], std::max(1.2, WideM * Eye.PixelsPerRadian / Far), Cr, Cg, Cb, 1.0);
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::fprintf(stderr, "usage: air_flak_picture <recording.json> <out-folder> <battle-fx.json> [overlay.json ...]\n");
		return 2;
	}
	std::ifstream In(Argv[1], std::ios::binary);
	if (!In)
	{
		std::fprintf(stderr, "cannot read %s\n", Argv[1]);
		return 2;
	}
	std::stringstream Buffer;
	Buffer << In.rdbuf();
	AirFeed::Recording Rec;
	std::string Error;
	if (!AirFeed::ReadRecording(Buffer.str(), Rec, Error) || Rec.Views.size() < 2)
	{
		std::fprintf(stderr, "%s: %s\n", Argv[1], Error.c_str());
		return 2;
	}
	const std::string Out = Argv[2];
	// (the recipe, and each overlay laid over it in turn, a number of the overlay's taking the place of the file's)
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
	auto Env = [](const char* Name, const char* Usual) { const char* V = std::getenv(Name); return std::string(V && *V ? V : Usual); };
	const bool bDeck = Env("FLAK_PIC_VIEW", "chase") == "deck";
	const std::string Word = Env("FLAK_PIC_NAME", bDeck ? "deck" : "chase");
	std::vector<double> Times;
	{
		std::stringstream List(Env("FLAK_PIC_TIMES", ""));
		std::string One;
		while (std::getline(List, One, ',')) if (!One.empty()) Times.push_back(std::atof(One.c_str()));
	}

	AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
	Show.SetFlakHits(true);
	Show.SetFallLooks(true);
	if (Env("AIR_SHOW_SHIP_FLAK", "0") == "1") Show.SetShipFlak(true);
	// (the wall's bounds, as the game's -TheaterAirShipFlakMost= sets them: rounds,bursts,streams,splashes)
	{
		std::stringstream List(Env("FLAK_PIC_MOST", ""));
		std::string One;
		double Asked[4] = { 0.0, 0.0, 0.0, 0.0 };
		for (int K = 0; K < 4 && std::getline(List, One, ','); ++K) Asked[K] = std::atof(One.c_str());
		Show.SetShipWallMost(Asked[0], static_cast<int>(Asked[1]), static_cast<int>(Asked[2]), static_cast<int>(Asked[3]));
	}
	AirFeed::Apply(Rec.Board, Show);
	Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);

	// (the group ridden: asked for, or the raiders' bomber group with the most aircraft in the first view)
	int Ride = std::atoi(Env("FLAK_PIC_GROUP", "-1").c_str());
	if (Ride < 0)
	{
		int Most = 0;
		for (const AirShow::Group& G : Rec.Views.front().Groups)
			if (!G.bFighter && G.Side == 0 && G.Figures > Most) { Most = G.Figures; Ride = G.Id; }
	}

	TheaterFx::Battle Fx;
	Fx.Setup(&Recipe, &Flat, nullptr, 7u);
	Fx.SetWind(Vec(4.0, 1.5, 0.0));
	Fx.SetDrawBeyond(Fx.AirBeyond()); // (as the game's air battle draws: air.draw_beyond_m)
	const Picture Size;

	const double Dt = 1.0 / 60.0;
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
	double T = Rec.Views.front().Head.T;
	const double EndT = Rec.Views.back().Head.T;
	TheaterFx::Battle::View Eye = EyeAt(Vec(Show.Eye.X, Show.Eye.Y, Show.Eye.Z), Vec(Rec.Board.TargetX, Rec.Board.TargetY, 0.0), 27.5, Size);
	Vec Lead(Show.Eye.X, Show.Eye.Y, Show.Eye.Z), Way(0.0, 1.0, 0.0);
	std::vector<std::pair<double, Vec>> Bursts; // (when and where each burst of the ships' or the ground's guns was laid)
	size_t NextTime = 0;
	double NextAuto = -1.0;
	long WallWas = 0;
	long BurstsBy = 0, AheadOf = 0, WellAhead = 0, WellAstern = 0;
	double AlongSum = 0.0, NearSum = 0.0;
	int Status = 0, Made = 0;
	while (T < EndT - 1e-9)
	{
		T = std::min(EndT, T + Dt);
		while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
		// (the eye, as the game sets it before the core's frame: behind and above the group's leader, looking the way it
		// flies; or on the deck of the ship nearest ahead of it, looking up at it)
		bool bLead = false;
		Vec Middle;
		int Flying = 0;
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.Group != Ride || !P.bShown || P.bFalling || P.bOnGround) continue;
			if (!bLead)
			{
				bLead = true;
				Lead = Vec(P.At.X, P.At.Y, P.At.Z);
				Way = WayOf(P.Heading, P.Pitch);
			}
			Middle = Middle + Vec(P.At.X, P.At.Y, P.At.Z);
			++Flying;
		}
		if (Flying > 0) Middle = Middle * (1.0 / Flying);
		if (bLead && !bDeck)
		{
			const Vec Level = Vec(Way.X, Way.Y, 0.0).Unit(Vec(0.0, 1.0, 0.0));
			Eye = EyeAt(Lead - Level * 150.0 - Way * 30.0 + Vec(0.0, 0.0, 45.0), Lead + Way * 500.0, 27.5, Size);
		}
		else if (bLead)
		{
			double Best = 1e18;
			Vec Deck = Vec(Rec.Board.TargetX, Rec.Board.TargetY, 25.0);
			for (const auto& [Id, Sh] : Ships)
			{
				if (Sh.bSunk || Sh.Side == 0) continue;
				const Vec At(Sh.At.X, Sh.At.Y, 0.0);
				const double D = (At - Vec(Middle.X, Middle.Y, 0.0)).Length();
				if (D < Best) { Best = D; Deck = At + Vec(0.0, 0.0, 25.0); }
			}
			Eye = EyeAt(Deck, Middle, 27.5, Size);
		}
		Show.Eye = AirShow::Vec(Eye.Eye.X, Eye.Eye.Y, Eye.Eye.Z);
		Show.Advance(T);
		const double Now = Show.Shown();
		for (const AirShow::Fx& E : Show.Effects)
		{
			if (E.Kind != AirShow::FxKind::Flak) continue;
			const Vec At(E.At.X, E.At.Y, E.At.Z);
			Fx.AirFlak(Now, At, E.What.c_str());
			Bursts.emplace_back(Now, At);
			{
				// (where each burst stands by the aircraft nearest it as it goes off: ahead of her along her way, or astern)
				double Best = 1e18, Along = 0.0;
				for (const AirShow::PlaneOut& Pl : Show.Planes())
				{
					if (!Pl.bShown || Pl.bOnGround) continue;
					const Vec Off = At - Vec(Pl.At.X, Pl.At.Y, Pl.At.Z);
					if (Off.Length() < Best) { Best = Off.Length(); Along = Off.Dot(WayOf(Pl.Heading, Pl.Pitch)); }
				}
				if (Best < 3000.0)
				{
					++BurstsBy;
					AlongSum += Along;
					NearSum += Best;
					AheadOf += Along > 0.0 ? 1 : 0;
					if (Along > 150.0) ++WellAhead;
					if (Along < -150.0) ++WellAstern;
				}
			}
		}
		Show.Effects.clear(); // (the caller plays what has happened and clears it, as the game does)
		const int Puffs = Fx.Draw(Now, Eye);
		// (when to paint: the times asked for, or every 10 s the wall is up)
		bool bPaint = false;
		if (!Times.empty())
		{
			if (NextTime < Times.size() && Now >= Times[NextTime] - 1e-9) { bPaint = true; ++NextTime; }
		}
		else
		{
			const long WallNow = Show.ShipTally().WallFrames;
			const bool bUp = WallNow > WallWas || (!Show.ShipFlak() && Show.ShipTally().Rounds > 0);
			WallWas = WallNow;
			if (bUp && (NextAuto < 0.0 || Now >= NextAuto)) { bPaint = true; NextAuto = Now + 10.0; }
		}
		if (!bPaint) continue;
		Picture P;
		const double Horizon = P.H * 0.5 + Eye.PixelsPerRadian * Eye.Forward.Z / std::max(1e-6, std::hypot(Eye.Forward.X, Eye.Forward.Y));
		P.Backdrop(Horizon);
		for (const auto& [Id, Sh] : Ships)
		{
			if (Sh.bSunk) continue;
			const Vec At(Sh.At.X, Sh.At.Y, 4.0);
			const Vec Fore(std::sin(Sh.Face), std::cos(Sh.Face), 0.0);
			Mark(Eye, P, At - Fore * (0.5 * Sh.Long), At + Fore * (0.5 * Sh.Long), Sh.Beam, 0.42, 0.44, 0.46);
		}
		Paint(Fx, Puffs, Eye, P);
		for (const AirShow::PlaneOut& Pl : Show.Planes())
		{
			if (!Pl.bShown || Pl.bOnGround) continue;
			const Vec At(Pl.At.X, Pl.At.Y, Pl.At.Z);
			const Vec Nose = WayOf(Pl.Heading, Pl.Pitch);
			const Vec Wing = Nose.Cross(Vec(0.0, 0.0, 1.0)).Unit(Vec(1.0, 0.0, 0.0));
			const double Shade = Pl.Side == 0 ? 0.03 : 0.10;
			Mark(Eye, P, At - Nose * (0.42 * Pl.Span), At + Nose * (0.34 * Pl.Span), 1.3, Shade, Shade, Shade * 1.1);
			Mark(Eye, P, At - Wing * (0.5 * Pl.Span), At + Wing * (0.5 * Pl.Span), 1.6, Shade, Shade, Shade * 1.1);
		}
		int Alive = 0, In500 = 0, In1000 = 0, In2000 = 0, Young = 0, Seen = 0, SeenYoung = 0, SeenNear = 0;
		for (const auto& [When, At] : Bursts)
		{
			if (Now - When > 25.0) continue;
			++Alive;
			Young += Now - When <= 9.0 ? 1 : 0;
			const double D = (At - Eye.Eye).Length();
			In500 += D < 500.0 ? 1 : 0;
			In1000 += D < 1000.0 ? 1 : 0;
			In2000 += D < 2000.0 ? 1 : 0;
			// (in the picture: ahead of the eye and inside the frame)
			const Vec Off = At - Eye.Eye;
			const double Deep = Off.Dot(Eye.Forward);
			if (Deep < 5.0) continue;
			const double Px = Eye.PixelsPerRadian * Off.Dot(Eye.Right) / Deep, Py = Eye.PixelsPerRadian * Off.Dot(Eye.Up) / Deep;
			if (std::fabs(Px) > 0.5 * P.W || std::fabs(Py) > 0.5 * P.H) continue;
			++Seen;
			SeenYoung += Now - When <= 9.0 ? 1 : 0;
			SeenNear += D < 1500.0 ? 1 : 0;
		}
		std::printf("  in the picture: %d bursts of the last 25 s (%d of the last 9 s, %d within 1.5 km)\n", Seen, SeenYoung, SeenNear);
		{
			// (where the bursts of the last 9 s stand about the leader: ahead of him along his way or astern; and which
			// groups the bursts are about: those within 400 m of one of its aircraft)
			int AheadNear = 0, AsternNear = 0;
			double NearestShip = 1e18;
			for (const auto& [Id, Sh] : Ships) if (!Sh.bSunk && Sh.Side != 0) NearestShip = std::min(NearestShip, (Vec(Sh.At.X, Sh.At.Y, 0.0) - Vec(Lead.X, Lead.Y, 0.0)).Length());
			std::map<int, int> About;
			for (const auto& [When, At] : Bursts)
			{
				if (Now - When > 9.0) continue;
				const Vec Off = At - Lead;
				if (Off.Length() < 1500.0) (Off.Dot(Way) >= 0.0 ? AheadNear : AsternNear)++;
				std::map<int, bool> Done;
				for (const AirShow::PlaneOut& Pl : Show.Planes())
				{
					if (!Pl.bShown || Pl.bOnGround || Done[Pl.Group]) continue;
					if ((Vec(Pl.At.X, Pl.At.Y, Pl.At.Z) - At).Length() < 400.0) { Done[Pl.Group] = true; About[Pl.Group]++; }
				}
			}
			std::printf("  about the leader (1.5 km, last 9 s): %d ahead of him, %d astern; nearest ship %.0f m off; bursts by group:", AheadNear, AsternNear, NearestShip);
			for (const auto& [G, N] : About) std::printf(" g%d:%d", G, N);
			std::printf("\n");
		}
		char Name[512];
		std::snprintf(Name, sizeof Name, "%s/flak_%s_%02d_%05.1fs.ppm", Out.c_str(), Word.c_str(), Made, Now);
		if (!P.Save(Name)) Status = 1;
		std::printf("%s %6.1f s: group %d, %2d flying, leader %5.0f m up; bursts in the last 25 s %3d (%3d in the last 9 s); within 500 m of the eye %2d, 1 km %3d, 2 km %3d; %4d puffs laid for the eye, %4d asked of room %d\n",
			Word.c_str(), Now, Ride, Flying, Lead.Z, Alive, Young, In500, In1000, In2000, Puffs, Fx.PuffsAsked(), Fx.Room());
		++Made;
	}
	const ShipGuns::Tally& W_ = Show.ShipTally();
	std::printf("%s: %d pictures; ships' heavy rounds %d, bursts %d", Word.c_str(), Made, W_.Rounds, W_.Bursts);
	if (W_.WallFrames > 0)
		std::printf("; the wall: up %ld frames; %ld heavy rounds fired, %ld shown, %ld without room; at most %d shown in a second, %d bursts hanging",
			W_.WallFrames, W_.WallDue, W_.WallShown, W_.WallCut, W_.WallMostSecond, W_.WallMostAlive);
	std::printf("\n");
	if (BurstsBy > 0)
		std::printf("%s: of %ld bursts, by the aircraft nearest each as it went off: %ld ahead of her (%ld more than 150 m), %ld more than 150 m astern; on average %.0f m along her way, %.0f m from her\n",
			Word.c_str(), BurstsBy, AheadOf, WellAhead, WellAstern, AlongSum / BurstsBy, NearSum / BurstsBy);
	return Status;
}
