#pragma once

// The film maker's fight: a recording loaded as the game loads it (LandBattle.cpp's Open, MakeMen, MakeArmour, PlayWorld)
// and played on step by step: the men, the vehicles, the support teams' guns, the rounds, the shell holes, the tracks'
// marks, the wrecks' fires, all into the effects kit; and what of it is drawn in a frame, handed to Units.
//
// Included by land_film.cpp after film_units.h.

#include "Battle/LandHands.h"
#include "Battle/Fates.h"
#include "Battle/LandBurn.h"
#include "Battle/LandDay.h"
#include "Battle/LandGrassFire.h"
#include "Battle/LandPall.h"
#include "Battle/LandPlay.h"
#include "Battle/LandSight.h"
#include "Effects/TheaterFxCore.h"

namespace LandFilm
{
	/** The effects kit's recipe out of flattened text (tools/battle-fx/preview/flatten.py). */
	class FlatRecipe : public TheaterFx::Recipe
	{
	public:
		std::unordered_map<std::string, double> Numbers;
		std::unordered_map<std::string, std::string> Words;
		size_t Read(const std::string& Text)
		{
			std::istringstream In(Text);
			std::string Line;
			size_t N = 0;
			while (std::getline(In, Line))
			{
				const size_t Tab = Line.find('\t');
				if (Tab == std::string::npos) continue;
				const std::string Path = Line.substr(0, Tab), Is = Line.substr(Tab + 1);
				if (!Is.empty() && Is[0] == '=') Words[Path] = Is.substr(1);
				else Numbers[Path] = std::atof(Is.c_str());
				++N;
			}
			return N;
		}
		bool Find(const char* Path, double& Out) const override
		{
			const auto F = Numbers.find(Path);
			if (F == Numbers.end()) return false;
			Out = F->second;
			return true;
		}
		bool FindWord(const char* Path, std::string& Out) const override
		{
			const auto F = Words.find(Path);
			if (F == Words.end()) return false;
			Out = F->second;
			return true;
		}
	};

	inline std::string Low(std::string S)
	{
		for (char& C : S) C = static_cast<char>(std::tolower(static_cast<unsigned char>(C)));
		return S;
	}
	inline int MonthIn(const std::string& Date)
	{
		static const char* const Of[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
		for (int K = 0; K < 12; ++K)
			if (Date.find(Of[K]) != std::string::npos) return K + 1;
		return 7;
	}
	inline int YearIn(const std::string& Date)
	{
		for (size_t K = 0; K + 4 <= Date.size(); ++K)
			if (Date.compare(K, 2, "19") == 0 && std::isdigit(static_cast<unsigned char>(Date[K + 2])) && std::isdigit(static_cast<unsigned char>(Date[K + 3]))) return std::atoi(Date.substr(K, 4).c_str());
		return 1944;
	}

	class Fight
	{
	public:
		static constexpr double Life = 2.0; // (life's seconds in one of the battle's)

		std::string Content, Tools, Repo, Name, Text;
		LandFeed::Recording Rec;
		LandField::Field F;
		std::unique_ptr<LandField::Ground> G;
		LandFieldPicture::Sky Sky;
		Light Lamp;
		std::unique_ptr<LandMen::Crowd> Men;
		LandKit::Battle Kit;
		Fates::Table FateTable;
		FlatRecipe Book;
		TheaterFx::Battle Core;
		LandPlay::World World;
		LandPlay::Replay Replay;
		LandCrater::Ruts Ruts;
		LandBurn::Director Burns;
		Torn* Holes = nullptr;
		Mud Dirt;
		double Now = -1.0; // the battle's clock
		std::vector<std::array<double, 3>> NewHoles; // (torn since the last frame: where, how far)
		double Wind[2] = { 2.6, 1.2 };
		size_t Shells = 0, Shot = 0;
		LandGrassFire::Fires Fires; // (the corn and grass that burn: the row "fieldfires")
		bool bFieldFires = false;
		double KeptAt = -1.0;
		std::vector<uint8_t> LitBy;
		int Told = 0;
		LandPall::Pall Pall; // (what the fight's smoke leaves lying over the field: the row "battlesmoke"; its hooks draw it)

		struct TeamGun
		{
			int Track = -1, Kind = -1, Mates = 0;
			bool bServed = false;
			LandTeamGun::Gun Gun;
		};
		std::vector<TeamGun> Teams;
		std::vector<LandTeamGun::Kind> TeamKinds;
		std::vector<std::unique_ptr<LandKit::Model>> TeamModels;
		std::map<std::string, int> TeamKindOf;
		std::vector<int> TeamOf, VehicleOf, ManOf;
		/** The guns whose crews' hands do the work (the game's row "crewhands", LandBattle.cpp's WorkCrews). */
		struct CrewGun
		{
			int Vehicle = -1;
			LandHands::ServedGun Served;
		};
		std::vector<CrewGun> CrewGuns;
		std::vector<float> ShellAt, ShellN;
		std::vector<uint8_t> ShellRgb;
		std::vector<uint32_t> ShellTri;

		static double GroundAt(void* Me, double X, double Y)
		{
			const LandField::Ground& Gr = *static_cast<Fight*>(Me)->G;
			double Z = Gr.HeightAt(X, Y);
			bool bIn = false;
			if (const LandTrench::Works* W = Gr.Trenches()) W->StandsAt(X, Y, Z, bIn);
			return Z;
		}

		bool Load(const std::string& RecPath, std::string& Why)
		{
			auto T0 = Clock::now();
			Text = ReadFile(RecPath);
			if (Text.empty() || !LandFeed::ReadRecording(Text, Rec, Why))
			{
				Why = "cannot read " + RecPath + ": " + Why;
				return false;
			}
			Name = std::filesystem::path(RecPath).stem().string();
			// ---- the field
			F = LandSight::FieldOf(Rec);
			// (a live battle's field is laid before anybody has moved: read from the whole battle it had no house, hedge or tree on
			// any way a vehicle or a section went later, and a city's blocks were bare squares. run.sh names the battle's header)
			if (const char* Header = std::getenv("LAND_FILM_FIELD"); Header && *Header)
			{
				LandFeed::Recording First;
				const std::string Head = ReadFile(Header);
				if (Head.empty() || !LandFeed::ReadRecording(Head, First, Why)) { std::printf("no field in %s: %s\n", Header, Why.c_str()); return false; }
				F = LandSight::FieldOf(First);
			}
			if (const char* V = std::getenv("LAND_FIELD_TRIAL")) F.Trial = V;
			// (LAND_FILM_NO_WAYS=1: the field knows no ways its men took, as a live fight's doesn't: a town keeps every house)
			if (std::getenv("LAND_FILM_NO_WAYS")) F.Ways.clear();
			if (F.Steppe.bOn)
				for (const char* One : { "Khata", "BurntChimney", "TelegraphPole", "WattleFence", "WellSweep", "Haystack", "Birch" })
					if (std::string Is = ReadFile(Content + "/Models/East/" + One + ".json"); !Is.empty()) F.Steppe.Kit[One] = std::move(Is);
			{
				std::string Folder;
				std::vector<std::string> Names;
				for (int Part = 0; LandScape::KitWanted(F, Folder, Names, Part); ++Part) // (a region's things may lie in several folders)
					for (const std::string& One : Names)
						for (const std::string& Dir : { Content + "/Models/" + Folder, "/mnt/project-files/battle-models/" + Low(Folder) + "/models" })
							if (std::string Is = ReadFile(Dir + "/" + One + ".json"); !Is.empty())
							{
								F.Kit[One] = std::move(Is);
								break;
							}
			}
			G = std::make_unique<LandField::Ground>(F);
			std::printf("field: %.0f x %.0f m, look %s, %.1f s\n", F.Width(), F.Depth(), G->LookWord(), Since(T0));
			SetLight();
			// ---- the holes and the tracks' marks
			Holes = const_cast<Torn*>(TornOf(*G)); // (the painter's own, made empty: LAND_FIELD_HOLES="")
			if (!Holes)
			{
				Why = "LAND_FIELD_HOLES is not set (run.sh sets it to nothing)";
				return false;
			}
			// (begun again, none torn yet: soil thrown over burnt ground is black at its thin edge)
			Holes->Holes.Begin([G0 = G.get()](double X, double Y) { return G0->HeightAt(X, Y); }, 1, [this](double X, double Y) { return Fires.Inked(X, Y, G->ColourAt(X, Y)); });
			if (const LandTrench::Works* Dug = G->Trenches()) Holes->Holes.Trench = [Dug](double X, double Y, double& Z, bool& bIn) { return Dug->StandsAt(X, Y, Z, bIn); };
			Holes->Holes.bVariety = true; // (the row "craters", on in the game)
			Holes->Holes.Bank = [G0 = G.get()](double X, double Y) { return G0->BankRise(X, Y); };
			if (const char* V = std::getenv("LAND_FIELD_TRIAL")) Holes->Holes.bLoose = ("," + std::string(V) + ",").find(",loosesoil,") != std::string::npos;
			const LandField::Ground* Gp = G.get();
			Ruts.Drawn = [Gp](double X, double Y) { return Gp->DrawnZ(X, Y); };
			Ruts.Begin([Gp](double X, double Y) { return Gp->HeightAt(X, Y); }, [this](double X, double Y) { return Fires.Inked(X, Y, G->ShownAt(X, Y)); }, LandCrater::Ruts::KindOn(*G));
			Ruts.Snow = G->SnowLying();
			Ruts.bPrints = true;
			Ruts.DugAt = [this](double X, double Y) { return Holes->Holes.InCut(X, Y); };
			Ruts.Lit = [Gp](double X, double Y, double& NX, double& NY, double& NZ) { Gp->DrawnUp(X, Y, NX, NY, NZ); };
			SetDirt();
			T0 = Clock::now();
			if (!LoadKit(Why) || !LoadMen(Why)) return false;
			std::printf("men %d, vehicles %zu, %.1f s\n", Men->Count(), Kit.Vehicles().size(), Since(T0));
			// ---- who each track is
			VehicleOf.assign(Rec.Tracks.size(), -1);
			ManOf.assign(Rec.Tracks.size(), -1);
			for (size_t K = 0; K < Kit.Vehicles().size(); ++K)
			{
				const LandKit::TrackWords& W = Kit.Vehicles()[K].Words();
				if (const int T = Rec.TrackIndexOf(W.Block, W.K, W.J); T >= 0) VehicleOf[static_cast<size_t>(T)] = static_cast<int>(K);
			}
			for (size_t T = 0; T < Rec.Tracks.size(); ++T)
				if (VehicleOf[T] < 0) ManOf[T] = Men->Find(Rec.Tracks[T].Block, Rec.Tracks[T].K, Rec.Tracks[T].J);
			MakeTeams();
			MakeGunCrews();
			MakeWorld();
			if (!Replay.Begin(Rec, World))
			{
				Why = "the replay did not begin";
				return false;
			}
			return LoadCore(Why);
		}

		/** The fight on to T, in one step. V: the frame's lens (the kit thins what is far from it). */
		void Step(double T, const View& V, int WideOut)
		{
			const double From = Now < 0.0 ? 0.0 : Now, Dt = std::max(0.0, T - From);
			Now = T;
			Kit.Update(T);
			Men->SetEye(V.Eye.X, V.Eye.Y, V.Eye.Z, 1.0);
			Men->Update(T);
			StepTeams(Dt * Life);
			WorkCrews(Dt * Life);
			Fx.clear();
			Noise.clear();
			Lost.clear();
			Replay.Step(From, T, Fx, Noise, Lost);
			Play();
			for (const LandKit::Vehicle& Vh : Kit.Vehicles())
			{
				// (as Battle/LandBattleWar.cpp has it: what burns smokes, not every tank that is lost)
				if (Vh.BurnFrom >= 0.0 && T >= Vh.BurnFrom && (T - Vh.BurnFrom) * Life < 240.0) Pall.Add(Vh.Root.At.X, Vh.Root.At.Y, 0.05 * Dt * Life, 1.0);
			}
			Pall.Step(Dt * Life);
			Dig();
			BurnFields(Dt * Life);
			ArmourEvents();
			Dust();
			for (const LandKit::Vehicle& Vh : Kit.Vehicles())
			{
				if (Vh.bDead || Vh.Fade < 0.5)
				{
					Ruts.Lift(Vh.Index);
					continue;
				}
				const double Width = LandCrater::Ruts::TrackWidthOf(Vh.Look().Name, Vh.Look().Kind);
				if (!Vh.bMoving && Width < LandCrater::Ruts::TrackLeast) continue;
				Ruts.EyeX = V.Eye.X;
				Ruts.EyeY = V.Eye.Y;
				Ruts.Drive(Vh.Index, Vh.TreadLeft.X, Vh.TreadLeft.Y, Vh.TreadRight.X, Vh.TreadRight.Y, Width, LandCrater::Ruts::PrintOf(Vh.Look().Name, Vh.Look().Kind), Vh.TreadBehind);
			}
			Puffs = Core.Draw(T * Life, LensOf(V, WideOut));
		}
		int Puffs = 0;

		static TheaterFx::Vec Fv(const V3& P) { return { P.X, P.Y, P.Z }; }
		TheaterFx::Battle::View LensOf(const View& V, int WideOut) const
		{
			TheaterFx::Battle::View L;
			L.Eye = Fv(V.Eye);
			L.Right = Fv(V.Right);
			L.Up = Fv(V.Up);
			L.Forward = Fv(V.Fwd);
			// (the kit's least and most widths are pixels of the player's own picture, about 1,760 across on his Mac: a
			// smaller film's tracer and far flash must be as fine a part of the picture as they are there)
			L.PixelsPerRadian = std::max(WideOut, 1760) / (2.0 * V.Tan);
			L.HalfAcross = V.Tan;
			L.HalfUp = V.Tan * V.H / V.W;
			L.Sun = Fv(Lamp.Sun);
			// (as FBattleEffects::Ahead does)
			L.SmokeLight = Core.DayLight();
			const float SunUp = static_cast<float>(Core.DayOf(L.SmokeLight) * Core.DaySun());
			L.SunLight = TheaterFx::Rgb(SunUp, SunUp, SunUp);
			return L;
		}

		/** The clutter round the eye, laid as the game lays its squares, without what a hole or a track flattened. */
		const std::vector<LandField::Placed>& ClutterRound(const V3& Eye)
		{
			const double Side = LandCarpet::Squares::Side, Half = G->BaseOf(LandField::Base::Wheat).bGrass ? LandGrass::LaidTo : LandCarpet::Squares::EyeHalf;
			const double X0 = std::floor((Eye.X - Half) / Side) * Side, X1 = (std::floor((Eye.X + Half) / Side) + 1.0) * Side;
			const double Y0 = std::floor((Eye.Y - Half) / Side) * Side, Y1 = (std::floor((Eye.Y + Half) / Side) + 1.0) * Side;
			const uint64_t Edits = Holes->Holes.Edits();
			const int64_t Laid = Ruts.LaidInAll() / 40; // (the tracks' ends move on every frame: looked at again every so many pieces)
			if (X0 == ClX0 && Y0 == ClY0 && X1 == ClX1 && Y1 == ClY1 && Edits == ClEdits && Laid == ClLaid) return Clutter;
			if (X0 != ClX0 || Y0 != ClY0 || X1 != ClX1 || Y1 != ClY1)
			{
				Every.clear();
				G->Clutter(X0, Y0, X1, Y1, Every);
			}
			ClX0 = X0;
			ClY0 = Y0;
			ClX1 = X1;
			ClY1 = Y1;
			ClEdits = Edits;
			ClLaid = Laid;
			Clutter.clear();
			for (const LandField::Placed& P : Every)
				if (!Holes->Holes.Bare(P.X, P.Y) && !Ruts.Flat(P.X, P.Y) && !Fires.Bare(P.X, P.Y)) Clutter.push_back(P);
			return Clutter;
		}

		/** What of the fight stands in this frame's picture or throws a shadow into it. */
		void Give(Units& Into, const View& V, double Fine)
		{
			GiveMen(Into, V, Fine);
			GiveVehicles(Into, V, Fine);
			GiveTeams(Into, V);
			GiveRounds(Into, V);
		}

		void SetLight()
		{
			LandFieldPicture::Sky Sk;
			Sk.Hour = Rec.Weather.Hour;
			Sk.Cover = Rec.Weather.Cover;
			Sk.bDeck = Rec.Weather.Kind == "deck";
			Sk.Base = Rec.Weather.Base;
			Sk.Lat = Rec.Weather.Lat;
			Sk.Lon = Rec.Weather.Lon;
			Sk.Day = 15 + static_cast<int>((F.Month - 1) * 30.44);
			const LandScape::Air Air = LandScape::AirOf(LandScape::LookOf(G->AirWord()), G->SnowLying(), F.Lat, F.Lon, F.Month, F.Trial);
			const double Bocage[3] = { 0.62, 0.66, 0.70 };
			for (int C = 0; C < 3; ++C) HazeInk[C] = Bocage[C];
			if (Air.bSet)
			{
				for (int C = 0; C < 3; ++C)
				{
					Sk.HazeTint[C] = Air.HazeInk[C] / Bocage[C];
					HazeInk[C] = Air.HazeInk[C];
				}
				Sk.HazeThick = Air.HazeDensity / 0.0069;
				if (Air.Cover >= 0.0) Sk.Cover = Air.Cover;
			}
			Sk.HazeThick *= G->HazeShare();
			Sky = Sk;
			for (int K = 0; K < 256; ++K) LinearOf[K] = static_cast<float>(Linear(K));
			Lamp = Morning(Sk);
			GameDay(Lamp, *G, F, Sk);
			SetGroundLight();
			const double MidX = 0.5 * F.Width(), MidY = 0.5 * F.Depth(), MidZ = G->At(MidX, MidY).Z;
			Lamp.Floor = MidZ;
			const double Climb = (Lamp.Base - MidZ) / std::max(Lamp.Sun.Z, 0.15);
			const double UX = MidX + Lamp.Sun.X * Climb, UY = MidY + Lamp.Sun.Y * Climb;
			Lamp.AnchorU = 0.5 - (UY / 4000.0 - std::floor(UY / 4000.0));
			Lamp.AnchorV = 0.5 - (UX / 4000.0 - std::floor(UX / 4000.0));
			bSteppeDrawn = F.Steppe.bOn;
			RiverOf().Load(G->MapRiver(), G->SnowLying());
			if (GroundSurface().bOn)
			{
				UnpaintedTiles().clear();
				GroundSurface().LayRows(G->MapFields());
			}
		}
		double HazeInk[3] = { 0.62, 0.66, 0.70 };

	private:
		std::vector<LandPlay::Effect> Fx;
		std::vector<LandPlay::Noise> Noise;
		std::vector<LandPlay::Loss> Lost;
		std::vector<LandField::Placed> Every, Clutter;
		double ClX0 = 1e9, ClY0 = 1e9, ClX1 = 1e9, ClY1 = 1e9;
		uint64_t ClEdits = ~0ull;
		int64_t ClLaid = -1;
		std::vector<int> ManLevel;

		/** The field's paint added up over a grid as linear light, water not counted (WholeLook::GroundMean). @return how many places. */
		double PaintSum(double (&Sum)[3]) const
		{
			double N = 0.0;
			for (int Y = 0; Y < 48; ++Y)
				for (int X = 0; X < 72; ++X)
				{
					const double Px = (X + 0.5) / 72.0 * F.Width(), Py = (Y + 0.5) / 48.0 * F.Depth();
					if (G->At(Px, Py).What == LandField::Drawn::Water) continue;
					const LandField::Rgb8 C = G->ShownAt(Px, Py);
					Sum[0] += LinearOf[C.R];
					Sum[1] += LinearOf[C.G];
					Sum[2] += LinearOf[C.B];
					N += 1.0;
				}
			return N;
		}

		/** The light the ground throws back up into the shade, as the game lays it under its sky light (LandBattle.cpp, "the
		 * sky's lower half"): snow's always, every other ground's own with the word "bounce" (the row of that name,
		 * WholeLook::BounceLight). Without either the small share stays that GameDay gives, as the game's sky picture has a
		 * dark ground of its own. LAND_FILM_GROUNDLIGHT=1: another share of the game's colour than the one the Mac's pictures
		 * give (a hull's shaded side 62 of 255 beside open snow at 159). Where no snow lies the maker's shade is still
		 * too dark: field gray at 9 of 255 beside grass at 85, on the Mac at 24 to 32. */
		void SetGroundLight()
		{
			double Share = 0.5;
			if (const char* Asked = std::getenv("LAND_FILM_GROUNDLIGHT")) Share = std::atof(Asked);
			const double Snowed = std::clamp(G->SnowLying(), 0.0, 1.0);
			double Under[3] = {};
			if (Snowed >= 0.25)
			{
				const int Bare[3] = { 118, 116, 72 }, Snowy[3] = { 214, 220, 232 };
				for (int C = 0; C < 3; ++C) Under[C] = 0.3 * LinearOf[Bare[C]] + (2.0 * LinearOf[Snowy[C]] - 0.3 * LinearOf[Bare[C]]) * Snowed;
			}
			else if (F.Tried("bounce"))
			{
				const double N = PaintSum(Under);
				if (N <= 0.0) return;
				for (double& One : Under) One /= N;
				const auto Value = [](const double (&Of)[3]) { return 0.2126 * Of[0] + 0.7152 * Of[1] + 0.0722 * Of[2]; };
				const double Was = Value(Under);
				const double Pic[3] = { std::pow(Under[0], 1.0 / 2.2), std::pow(Under[1], 1.0 / 2.2), std::pow(Under[2], 1.0 / 2.2) };
				if (Pic[1] > 1e-4)
				{
					// (its hue held inside the art director's box, its value kept: WholeLook's Boxed)
					Under[0] = std::pow(Pic[1] * std::clamp(Pic[0] / Pic[1], 0.90, 1.15), 2.2);
					Under[2] = std::pow(Pic[1] * std::clamp(Pic[2] / Pic[1], 0.80, 1.05), 2.2);
					const double Now = Value(Under);
					for (double& One : Under) One *= Was / std::max(1e-9, Now);
				}
				double Times = std::clamp(Lamp.Sun.Z / std::sin(15.0 * Pi / 180.0), 0.0, 1.0);
				if (LandScape::LookOf(G->LookWord()) == LandScape::Look::Jungle) Times *= 0.5;
				Times *= std::min(1.0, 0.17 / std::max(1e-9, Was * Times)); // (tc.Look.BounceMost)
				for (double& One : Under) One *= Times;
			}
			else return;
			const double Was = Lamp.Bounce[1];
			for (int C = 0; C < 3; ++C) Lamp.Bounce[C] = Share * Lamp.SkyLamp * Under[C];
			std::fprintf(stderr, "  the ground throws back %.3f, %.3f, %.3f (%s; %.2f times the sky picture's own dark ground)\n", Lamp.Bounce[0], Lamp.Bounce[1], Lamp.Bounce[2], Snowed >= 0.25 ? "snow" : "bounce", Lamp.Bounce[1] / std::max(1e-9, Was));
		}

		void SetDirt()
		{
			// (the field's mean paint as dirt: WholeLook::GroundMean and FieldDust)
			double Sum[3] = {};
			const double N = PaintSum(Sum);
			const double Lying = std::clamp(G->SnowLying(), 0.0, 1.0);
			const std::string Word = Low(Rec.WeatherWord);
			const bool bSnow = Word == "snow" && Lying > 0.0;
			const double Wet = Word == "rain" ? 1.0 : Word == "mud" ? 0.7 : bSnow ? 0.15 : Word == "snow" ? 0.5 : 0.0;
			Dirt.Rain = static_cast<float>(Wet);
			Dirt.Snow = bSnow ? static_cast<float>(std::clamp(Lying, 0.5, 1.0)) : 0.0f;
			Dirt.Armour.Wet = Wet;
			Dirt.Armour.Snow = std::max(static_cast<double>(Dirt.Snow), 0.35 * Lying);
			Dirt.Armour.bDesert = LandScape::LookOf(G->AirWord()) == LandScape::Look::Desert;
			if (F.Tried("whitewash")) Dirt.Armour.White = LandArmour::WhiteOf(Lying);
			if (N > 0.0 && Lying < 0.25)
			{
				for (double& S : Sum) S /= N;
				const double Value = std::max({ Sum[0], Sum[1], Sum[2], 1e-6 });
				double Is[3] = { std::clamp(Sum[0] / std::max(1e-6, Sum[1]), 1.0, 1.25), 1.0, std::clamp(Sum[2] / std::max(1e-6, Sum[1]), 0.70, 0.90) };
				const double By = Value / std::max({ Is[0], Is[1], Is[2] });
				for (int C = 0; C < 3; ++C)
				{
					Dirt.Soil[C] = static_cast<float>(Is[C] * By);
					Dirt.Armour.Soil[C] = Is[C] * By;
				}
			}
			else if (Lying >= 0.25)
			{
				const double Of[3] = { 0.36, 0.31, 0.24 };
				for (int C = 0; C < 3; ++C) Dirt.Soil[C] = static_cast<float>(Linear(static_cast<int>(Of[C] * 255.0)));
			}
			std::printf("dirt %.3f %.3f %.3f, rain %.2f, snow %.2f\n", static_cast<double>(Dirt.Soil[0]), static_cast<double>(Dirt.Soil[1]), static_cast<double>(Dirt.Soil[2]), Wet, Lying);
		}

		// ---- the vehicles

		static std::string StemOf(const std::string& File) { return std::filesystem::path(File).stem().string(); }

		bool LoadKit(std::string& Why)
		{
			std::string Said;
			const std::string Table = ReadFile(Content + "/Data/Battle/fates.json");
			const bool bTable = !Table.empty() && FateTable.Load(Table, Said);
			if (!bTable) std::fprintf(stderr, "land film: fates.json: %s\n", Said.c_str());
			Kit.Life = Life;
			Kit.SmoothTanks = 0.4;
			Kit.BrewWaitLeast = 5.5;
			Kit.BrewWaitMost = 10.0;
			Kit.bMarks = true;
			if (const char* V = std::getenv("LAND_FIELD_TRIAL"))
			{
				const std::string Words = "," + std::string(V) + ",";
				const auto Has = [&Words](const char* Word) { return Words.find("," + std::string(Word) + ",") != std::string::npos; };
				Kit.bOpenHatches = Has("openhatches");
				Kit.bBurntCoat = Has("burntcoat");
				Kit.bAnyYear = Has("anyyear");
				Kit.bAllMarks = Has("allmarks");
				Kit.bRealMarks = Has("realmarks");
			}
			Kit.ColourKept = Lamp.Colour;
			if (!LandKit::ReadFireOdds(ReadFile(Content + "/Data/Battle/performance-land.json"), Kit.Fires, Said)) std::fprintf(stderr, "land film: performance-land.json: %s\n", Said.c_str());
			Kit.Skins = [this](const std::string& File, std::string& Out) {
				Out = ReadFile(Content + "/Models/Battle/Skin/" + StemOf(File) + ".skin");
				return !Out.empty();
			};
			Kit.Skinned = [this](LandKit::Model& Look) { LandArmour::DirtFar(Look, Dirt.Armour); };
			Kit.SetRun([](int Count, const std::function<void(int)>& Job) { Hands().For(Count, Job); });
			const auto Read = [this](const std::string& File, std::string& Out) {
				Out = ReadFile(Content + "/Models/Battle/" + File);
				if (Out.empty()) Out = ReadFile(Content + "/Models/Battle/" + File + ".json");
				return !Out.empty();
			};
			const LandField::Ground* Gp = G.get();
			const auto Under = [Gp](double X, double Y, double& Z, LandKit::V3& N) {
				const LandField::Surface S = Gp->At(X, Y);
				Z = S.Z;
				N = { S.NX, S.NY, S.NZ };
			};
			if (!Kit.Load(Text, Read, Under, bTable ? &FateTable : nullptr, Rec.Seed ? Rec.Seed : 1, Said))
			{
				Why = "the vehicles: " + Said;
				return false;
			}
			for (const std::string& S : Kit.StandIns()) std::printf("  %s\n", S.c_str());
			return true;
		}

		struct Dressing
		{
			std::vector<LandArmour::Points> Parts;           // each body's own points for the worn skin
			std::unique_ptr<LandGear::Rack> Rack;
			const Pic* Sheet = nullptr;
		};
		struct Hers
		{
			LandArmour::Own Used;
			std::vector<LandGear::Load> Gear;
			std::vector<LandArmour::Points> GearPt;
			std::vector<std::vector<float>> Links; // (each track's points as they run now)
			int Level = -1;
			bool bMade = false;
		};
		std::map<const LandKit::Model*, Dressing> Dressed;
		std::vector<Hers> Her;

		static const LandKit::Mesh& NearOf(const LandKit::Model& M, size_t B)
		{
			const LandKit::Body& Bd = M.Bodies[B];
			return Bd.Near.Triangles.empty() && Bd.SameAs >= 0 ? M.Bodies[static_cast<size_t>(Bd.SameAs)].Near : Bd.Near;
		}

		/** A place in the field as three columns and where it is. */
		struct Stand
		{
			float C[3][3], T[3];
		};
		static Stand StandOf(const LandKit::Place& P)
		{
			Stand S;
			for (int A = 0; A < 3; ++A)
			{
				const LandKit::V3 W = P.Way({ A == 0 ? 1.0 : 0.0, A == 1 ? 1.0 : 0.0, A == 2 ? 1.0 : 0.0 });
				S.C[A][0] = static_cast<float>(W.X);
				S.C[A][1] = static_cast<float>(W.Y);
				S.C[A][2] = static_cast<float>(W.Z);
			}
			S.T[0] = static_cast<float>(P.At.X);
			S.T[1] = static_cast<float>(P.At.Y);
			S.T[2] = static_cast<float>(P.At.Z);
			return S;
		}
		static Stand StandOf(const LandMen::Xform& X)
		{
			Stand S;
			for (int A = 0; A < 3; ++A)
				for (int R = 0; R < 3; ++R) S.C[A][R] = X.R[R * 3 + A];
			for (int R = 0; R < 3; ++R) S.T[R] = X.T[R];
			return S;
		}
		static void Turned(const Stand& S, const float* From, size_t N, std::vector<float>& Out, bool bPoint, const float* Off = nullptr)
		{
			Out.resize(N * 3);
			for (size_t K = 0; K < N; ++K)
			{
				const float X = From[K * 3] + (Off ? Off[0] : 0.0f), Y = From[K * 3 + 1] + (Off ? Off[1] : 0.0f), Z = From[K * 3 + 2] + (Off ? Off[2] : 0.0f);
				for (size_t R = 0; R < 3; ++R) Out[K * 3 + R] = S.C[0][R] * X + S.C[1][R] * Y + S.C[2][R] * Z + (bPoint ? S.T[R] : 0.0f);
			}
		}
		/** A mesh's own colours as light, burnt by the share of its soot (told in Extra). */
		static void Painted(const LandKit::Mesh& M, const uint8_t* Whole, double Soot, Thing& T, bool bBurntToo)
		{
			const size_t N = M.Count();
			T.C.resize(N * 3);
			if (bBurntToo) T.Extra.resize(N);
			for (size_t K = 0; K < N; ++K)
			{
				const float S = static_cast<float>(std::clamp(static_cast<double>(M.Soot[K]) * Soot, 0.0, 1.0));
				const uint8_t* B = M.BurntOf(K, Whole);
				for (size_t C = 0; C < 3; ++C) T.C[K * 3 + C] = Lit22((static_cast<float>(M.Colours[K * 4 + C]) * (1.0f - S) + static_cast<float>(B[C]) * S) * (1.0f / 255.0f));
				if (bBurntToo) T.Extra[K] = S;
			}
		}

		/** Whether it is in the picture, and whether its shadow is. */
		void Judge(Thing& T, const View& V, const V3& Mid, double R, double High, double ShadesTo) const
		{
			T.Mid = Mid;
			T.R = R;
			const double Away = std::sqrt(Dot(Mid - V.Eye, Mid - V.Eye));
			T.bSeen = V.Sees(Mid, R);
			T.bShades = false;
			if (Away > ShadesTo) return;
			const double Long = std::min(120.0, High / std::max(0.06, Lamp.Sun.Z));
			const int Steps = 1 + static_cast<int>(Long / std::max(1.0, R));
			for (int K = 0; K <= Steps && !T.bShades; ++K) T.bShades = V.Sees(Mid - Lamp.Sun * (Long * K / Steps), R + 0.5);
		}

		void GiveVehicles(Units& Into, const View& V, double Fine)
		{
			const std::vector<LandKit::Vehicle>& All = Kit.Vehicles();
			if (Her.size() < All.size()) Her.resize(All.size());
			for (size_t K = 0; K < All.size(); ++K)
			{
				const LandKit::Vehicle& Vh = All[K];
				if (Vh.Fade < 0.5) continue;
				const LandKit::Model& Mo = Vh.Look();
				Thing Probe;
				const V3 Mid{ Vh.Root.At.X, Vh.Root.At.Y, Vh.Root.At.Z + 0.5 * Mo.High };
				Judge(Probe, V, Mid, 0.5 * std::hypot(Mo.Long, Mo.Wide, Mo.High) + 2.0, Mo.High + 1.0, 1800.0);
				if (!Probe.bSeen && !Probe.bShades) continue;
				Hers& H = Her[K];
				const double Away = std::max(1.0, std::sqrt(Dot(Mid - V.Eye, Mid - V.Eye)));
				const double Spots = Mo.Long / (Away * V.Tan * 2.0) * V.W;
				const bool bNear = Spots * Fine > (H.Level == 0 ? 100.0 : 115.0);
				H.Level = bNear ? 0 : 1;
				Dressing& D = Dressed[&Mo];
				if (bNear && D.Parts.empty())
				{
					D.Parts.resize(Mo.Bodies.size());
					D.Sheet = Mo.bSkin ? &PngOf(Content + "/Models/Battle/Skin/T_Armour_" + StemOf(Mo.File) + ".png") : nullptr;
					if (D.Sheet && !D.Sheet->Ok()) D.Sheet = nullptr;
					if (D.Sheet)
					{
						for (size_t B = 0; B < Mo.Bodies.size(); ++B) LandArmour::PointsOf(Mo, Mo.Bodies[B], NearOf(Mo, B), D.Parts[B]);
						D.Rack = std::make_unique<LandGear::Rack>(Mo);
					}
				}
				if (bNear && !H.bMade)
				{
					H.bMade = true;
					const uint32_t Seed = static_cast<uint32_t>(Rec.Seed) * 2654435761u ^ (static_cast<uint32_t>(K) + 1u) * 0x9E3779B1u;
					H.Used = LandArmour::OwnOf(Seed, Mo.Kind, Dirt.Armour);
					if (D.Rack)
					{
						D.Rack->Pack(Seed, Mo.Dressed.Nation, H.Gear);
						H.GearPt.resize(H.Gear.size());
						for (size_t L = 0; L < H.Gear.size(); ++L) LandArmour::PointsOf(Mo.Bodies[static_cast<size_t>(H.Gear[L].Body)], H.Gear[L].Mesh, H.Gear[L].Stuff, H.GearPt[L]);
					}
				}
				const std::vector<LandKit::Place>& At = Vh.Bodies();
				for (size_t B = 0; B < Mo.Bodies.size() && B < At.size(); ++B)
				{
					const LandKit::Body& Bd = Mo.Bodies[B];
					if (LandKit::ShownWhileManned(Mo, Bd)) continue;
					const LandKit::Mesh& M = bNear ? NearOf(Mo, B) : Bd.Far;
					if (M.Triangles.empty()) continue;
					Thing& T = Into.Add();
					T.Mid = Probe.Mid;
					T.R = Probe.R;
					T.bSeen = Probe.bSeen;
					T.bShades = Probe.bShades;
					T.Tri = M.Triangles.data();
					T.Tris = M.Triangles.size() / 3;
					const bool bWorn = bNear && D.Sheet;
					T.Is = bWorn ? Thing::Armour : Thing::Plain;
					T.Rough = bNear ? 0.6f : 0.86f;
					T.Shine = bNear ? 0.35f : 0.3f;
					if (bWorn)
					{
						T.Pt = &D.Parts[B];
						T.Used = &H.Used;
						T.Sheet = D.Sheet;
					}
					const LandKit::Mesh* Mp = &M;
					const LandKit::Vehicle* Vp = &Vh;
					const Stand S = StandOf(At[B]);
					const bool bRuns = bNear && Bd.bTrack && !Bd.Near.Triangles.empty();
					const int Side = Bd.Side;
					T.Make = [Mp, Vp, S, bRuns, Side, bWorn](Thing& Me) {
						const size_t N = Mp->Count();
						if (bRuns)
						{
							thread_local std::vector<float> Links;
							Links.resize(N * 3);
							Vp->PoseLinks(Side, Links.data());
							Turned(S, Links.data(), N, Me.At, true);
						}
						else Turned(S, Mp->Points.data(), N, Me.At, true);
						Turned(S, Mp->Normals.data(), N, Me.N, false);
						Painted(*Mp, Vp->Look().BurntColour, Vp->Soot, Me, bWorn);
					};
				}
				if (!bNear || !D.Sheet) continue;
				for (size_t L = 0; L < H.Gear.size(); ++L)
				{
					const LandGear::Load& Ld = H.Gear[L];
					if (Ld.Mesh.Triangles.empty() || static_cast<size_t>(Ld.Body) >= At.size()) continue;
					Thing& T = Into.Add();
					T.Mid = Probe.Mid;
					T.R = Probe.R;
					T.bSeen = Probe.bSeen;
					T.bShades = Probe.bShades;
					T.Tri = Ld.Mesh.Triangles.data();
					T.Tris = Ld.Mesh.Triangles.size() / 3;
					T.Is = Thing::Armour;
					T.Pt = &H.GearPt[L];
					T.Used = &H.Used;
					T.Sheet = D.Sheet;
					const LandKit::Mesh* Mp = &Ld.Mesh;
					const LandKit::Vehicle* Vp = &Vh;
					const Stand S = StandOf(At[static_cast<size_t>(Ld.Body)]);
					T.Make = [Mp, Vp, S](Thing& Me) {
						const size_t N = Mp->Points.size() / 3;
						Turned(S, Mp->Points.data(), N, Me.At, true);
						Turned(S, Mp->Normals.data(), N, Me.N, false);
						Me.C.resize(N * 3);
						Me.Extra.assign(N, static_cast<float>(std::clamp(Vp->Soot, 0.0, 1.0)));
						const uint8_t* B = Vp->Look().BurntColour;
						const float So = static_cast<float>(std::clamp(Vp->Soot, 0.0, 1.0));
						for (size_t K = 0; K < N; ++K)
							for (size_t C = 0; C < 3; ++C) Me.C[K * 3 + C] = Lit22((static_cast<float>(Mp->Colours[K * 4 + C]) * (1.0f - So) + static_cast<float>(B[C]) * So) * (1.0f / 255.0f));
					};
				}
			}
		}

		// ---- the men

		bool LoadMen(std::string& Why)
		{
			Men = std::make_unique<LandMen::Crowd>();
			Men->SetLife(Life);
			Men->SetRunStyles(true);
			std::string Said;
			if (!Men->ReadArmies(ReadFile(Content + "/Data/LandBattles/armies.json"), Said)) std::fprintf(stderr, "land film: armies.json: %s\n", Said.c_str());
			if (Lamp.Colour > 0.0) Men->SetSkinColour(LandKit::CoatMixedFor / Lamp.Colour);
			const std::string Folder = Content + "/Models/Soldiers/";
			std::set<std::string> Armies;
			for (const LandFeed::SideInfo& Side : Rec.Sides)
			{
				for (const std::string& One : { Side.Nat, Side.StandIn, Side.Army })
					if (!One.empty()) Armies.insert(One);
				for (const std::string& Own : { Side.Nat, Side.Army })
				{
					if (Own.empty() || Has(Folder + "soldier_" + Own + ".json")) continue;
					if (const std::string Row = Men->StandInOf(Own); !Row.empty()) Armies.insert(Row);
					Armies.insert("POL");
				}
			}
			const int Month = MonthIn(Rec.Date);
			const bool bWinter = Rec.Weather.Lat < 0.0 ? Month >= 5 && Month <= 9 : Month <= 3 || Month >= 11;
			const bool bDesert = Rec.Weather.Lat < 36.0 && Rec.Weather.Lon > -18.0 && Rec.Weather.Lon < 40.0;
			for (const std::string& Army : std::set<std::string>(Armies))
			{
				if (bDesert) Armies.insert(Army + "_desert");
				if (bWinter) Armies.insert(Has(Folder + "soldier_" + Army + "_winter.json") ? Army + "_winter" : Army + "_snow");
			}
			for (const std::string& Army : std::set<std::string>(Armies))
				for (const char* Tail : { "_bar", "_nco", "_smg", "_bazooka", "_loader", "_radio", "_tanker", "_panzer" }) Armies.insert(Army + Tail);
			std::vector<std::string> Names(Armies.begin(), Armies.end());
			std::vector<std::shared_ptr<LandMen::Soldier>> Read(Names.size());
			std::vector<std::unique_ptr<LandMen::Soldier>> Twins(Names.size());
			Hands().For(static_cast<int>(Names.size()), [&](int K) {
				const std::string File = "soldier_" + Names[static_cast<size_t>(K)];
				const std::string Is = ReadFile(Folder + File + ".json");
				if (Is.empty()) return;
				auto One = std::make_shared<LandMen::Soldier>();
				std::string Bad;
				if (!One->Load(Is, Bad, false))
				{
					std::fprintf(stderr, "land film: %s: %s\n", File.c_str(), Bad.c_str());
					return;
				}
				LandMen::CrouchLow(*One);
				LandMen::StandTo(*One);
				const std::string Cloth = ReadFile(Folder + "Cloth/" + File + ".json");
				if (!Cloth.empty())
				{
					if (!One->Dress(Cloth, Bad)) std::fprintf(stderr, "land film: Cloth/%s: %s\n", File.c_str(), Bad.c_str());
					else if (One->Bones.size() > static_cast<size_t>(LandClothPack::MostBones)) One->Dressed.reset();
				}
				Read[static_cast<size_t>(K)] = One;
				const std::string Gore = ReadFile(Folder + File + "_gore.json");
				if (Gore.empty()) return;
				auto Twin = std::make_unique<LandMen::Soldier>();
				if (!Twin->Load(Gore, Bad, false)) return;
				if (One->Dressed)
					if (const std::string TornText = ReadFile(Folder + "Cloth/" + File + "_gore.json"); !TornText.empty() && !Twin->DressTorn(*One, TornText, Bad)) std::fprintf(stderr, "land film: Cloth/%s_gore: %s\n", File.c_str(), Bad.c_str());
				Twins[static_cast<size_t>(K)] = std::move(Twin);
			});
			int Files = 0, WithCloth = 0;
			for (size_t K = 0; K < Names.size(); ++K)
			{
				if (!Read[K]) continue;
				Men->AddSoldier(Names[K], Read[K]);
				++Files;
				WithCloth += Read[K]->Dressed ? 1 : 0;
			}
			for (size_t K = 0; K < Names.size(); ++K)
				if (Twins[K] && !Men->AddGore(Names[K], *Twins[K], Said)) std::fprintf(stderr, "land film: soldier_%s_gore: %s\n", Names[K].c_str(), Said.c_str());
			Men->SetGore(true);
			Men->SetLeaveWalk(true);
			if (const char* V = std::getenv("LAND_FIELD_TRIAL")) Men->SetUpForShots(("," + std::string(V) + ",").find(",launchers,") != std::string::npos);
			Men->SetCloth(true);
			std::printf("soldier files %d, dressed %d\n", Files, WithCloth);
			if (!Men->Build(Text, [this](double X, double Y) {
					const LandField::Surface S = G->At(X, Y);
					LandMen::Ground O;
					double Z = S.Z - G->WadeDepth(X, Y), Top = 0.0;
					if (Holes && Holes->Holes.TopAt(X, Y, Top) && (Top > Z || Holes->Holes.InCut(X, Y))) Z = Top;
					O.Height = static_cast<float>(Z);
					O.Normal = { static_cast<float>(S.NX), static_cast<float>(S.NY), static_cast<float>(S.NZ) };
					return O;
				}, Said))
			{
				Why = "the men: " + Said;
				return false;
			}
			Men->SetThrift(false);
			Men->SetRun([](int Count, const std::function<void(int)>& Job) { Hands().For(Count, Job); });
			return true;
		}

		struct Inks
		{
			std::vector<float> Rgb; // (three a point, 0 to 1 as painted)
		};
		std::map<std::pair<int, const LandMen::ClothLevel*>, Inks> InkOf;
		const float* InksOf(int Set, const LandMen::ClothLevel& L)
		{
			Inks& I = InkOf[{ Set, &L }];
			if (I.Rgb.empty() && L.Points > 0)
			{
				I.Rgb.resize(static_cast<size_t>(L.Points) * 3);
				std::map<int, uint32_t> Known;
				for (size_t K = 0; K < static_cast<size_t>(L.Points); ++K)
				{
					const int Paint = L.Paint[K];
					const auto Put = Known.find(Paint);
					const uint32_t Rgb = Put != Known.end() ? Put->second : (Known[Paint] = Men->ClothPaint(Set, Paint));
					for (size_t C = 0; C < 3; ++C)
						I.Rgb[K * 3 + C] = std::clamp(static_cast<float>(Rgb >> (16 - 8 * C) & 255u) * (L.Tint.empty() ? 1.0f : L.Tint[K * 3 + C]), 0.0f, 255.0f) / 255.0f;
				}
			}
			return I.Rgb.data();
		}
		struct Hat
		{
			std::vector<float> At, Facing;
			LandMen::Look Look;
			bool bIs = false;
		};
		std::map<std::tuple<int, int, int>, std::unique_ptr<Hat>> Hats;
		const Hat& HatOf(int Set, int Finish, LandMen::Lod L)
		{
			std::unique_ptr<Hat>& H = Hats[{ Set, Finish, static_cast<int>(L) }];
			if (!H)
			{
				H = std::make_unique<Hat>();
				H->bIs = Men->HatMesh(Set, Finish, L, H->At, H->Facing, H->Look) && H->Look.Points > 0 && H->At.size() == static_cast<size_t>(H->Look.Points) * 3;
			}
			return *H;
		}
		struct Undressed
		{
			std::vector<float> At, N, C;
			const uint32_t* Tri = nullptr;
			size_t Tris = 0;
		};
		std::map<std::pair<std::string, int>, std::pair<const Pic*, const Pic*>> ClothPics;

		/** A dressed level's points on his bones as they stand in the field. */
		static void Bend(const LandMen::ClothLevel& L, const LandMen::Xform* On, const float* Ink, const LandMen::Crowd::ClothMan& Who, bool bFar, const Mud& Ground, Thing& T)
		{
			const size_t N = static_cast<size_t>(L.Points);
			T.At.resize(N * 3);
			T.N.resize(N * 3);
			T.C.resize(N * 3);
			if (bFar) T.Extra.resize(N);
			LandClothChipCpp::FLandCloth Cloth;
			Cloth.Pad = 0.0f;
			for (size_t K = 0; K < N; ++K)
			{
				const LandMen::Xform& A = On[L.Part[K]];
				const LandMen::Xform& B = On[L.Part2[K]];
				const float W = bFar || L.W2.empty() ? 0.0f : L.W2[K];
				const float X = L.At[K * 3], Y = L.At[K * 3 + 1], Z = L.At[K * 3 + 2], NX = L.Facing[K * 3], NY = L.Facing[K * 3 + 1], NZ = L.Facing[K * 3 + 2];
				for (size_t R = 0; R < 3; ++R)
				{
					const float R0 = A.R[R * 3] + (B.R[R * 3] - A.R[R * 3]) * W, R1 = A.R[R * 3 + 1] + (B.R[R * 3 + 1] - A.R[R * 3 + 1]) * W, R2 = A.R[R * 3 + 2] + (B.R[R * 3 + 2] - A.R[R * 3 + 2]) * W;
					T.At[K * 3 + R] = R0 * X + R1 * Y + R2 * Z + A.T[R] + (B.T[R] - A.T[R]) * W;
					T.N[K * 3 + R] = R0 * NX + R1 * NY + R2 * NZ;
				}
				const float* Tone = L.Kind[K] == 1 ? Who.Tone : L.Kind[K] == 2 ? Who.Skin : nullptr;
				for (size_t C = 0; C < 3; ++C) T.C[K * 3 + C] = Lit22(Ink[K * 3 + C] * (Tone ? Tone[C] : 1.0f));
				if (bFar)
				{
					const float* Mu = L.Mul.empty() ? nullptr : &L.Mul[K * 4];
					const float Up = T.N[K * 3 + 2] / std::max(1e-6f, std::sqrt(T.N[K * 3] * T.N[K * 3] + T.N[K * 3 + 1] * T.N[K * 3 + 1] + T.N[K * 3 + 2] * T.N[K * 3 + 2]));
					const LandClothChipCpp::float4 Is = Cloth.Worked({ T.C[K * 3], T.C[K * 3 + 1], T.C[K * 3 + 2] }, Mu ? LandClothChipCpp::float4(Mu[0], Mu[1], Mu[2], Mu[3]) : LandClothChipCpp::float4(0.5f, 0.0f, 0.0f, 0.9f), Who.Bleach,
						std::clamp(Who.Dirt, 0.0f, 1.0f), { Ground.Soil[0], Ground.Soil[1], Ground.Soil[2] }, Ground.Rain, Ground.Snow, 1.0f, Up);
					T.C[K * 3] = Is.x;
					T.C[K * 3 + 1] = Is.y;
					T.C[K * 3 + 2] = Is.z;
					T.Extra[K] = Is.w;
				}
			}
			T.Own.clear();
			for (size_t K = 0; K + 2 < L.Triangles.size(); K += 3)
			{
				const uint8_t Bit = L.Kit[L.Triangles[K]];
				if (Bit != LandMen::Cloth::EveryKit && !(Who.Kit >> Bit & 1u)) continue;
				T.Own.insert(T.Own.end(), { L.Triangles[K], L.Triangles[K + 1], L.Triangles[K + 2] });
			}
			T.Tri = T.Own.data();
			T.Tris = T.Own.size() / 3;
		}

		void GiveMen(Units& Into, const View& V, double Fine)
		{
			const int N = Men->Count();
			if (ManLevel.size() < static_cast<size_t>(N)) ManLevel.resize(static_cast<size_t>(N), -1);
			for (int M = 0; M < N; ++M)
			{
				if (!Men->Visible(M) || Men->Fade(M) < 0.5f) continue;
				const LandMen::Xform& W = Men->WorldFrame(M);
				Thing Probe;
				const V3 Mid{ W.T[0], W.T[1], W.T[2] + 0.85 };
				const double Away = std::max(0.5, std::sqrt(Dot(Mid - V.Eye, Mid - V.Eye)));
				Judge(Probe, V, Mid, 1.6, 1.9, 700.0);
				if (!Probe.bSeen && !Probe.bShades) continue;
				const double Spots = 1.8 / (Away * V.Tan * 2.0) * V.W * Fine;
				int& Level = ManLevel[static_cast<size_t>(M)];
				Level = LandClothPack::LevelOf(Probe.bSeen ? Spots : std::min(Spots, 140.0), Level);
				const auto Same = [&](Thing& T) {
					T.Mid = Probe.Mid;
					T.R = Probe.R;
					T.bSeen = Probe.bSeen;
					T.bShades = Probe.bShades;
					T.bSmall = true;
				};
				const int Set = Men->Dressed(M) ? Men->ClothSet(M) : -1;
				const LandMen::Soldier* File = Set >= 0 ? Men->ClothSetFile(Set) : nullptr;
				const LandMen::Xform* Model = Men->ModelOf(M);
				if (!File || !File->Dressed || !Model)
				{
					GivePlainMan(Into, M, Level, Same);
					continue;
				}
				const LandMen::Cloth& Cl = *File->Dressed;
				const LandMen::Crowd::ClothMan* Who = &Men->ClothOf(M);
				const bool bFar = Level == 3;
				const int Bones = static_cast<int>(File->Bones.size());
				const Mud* Ground = &Into.Ground;
				const auto Dressed_ = [&](const LandMen::Cloth& Of, int OfSet, const LandMen::ClothLevel& L) {
					Thing& T = Into.Add();
					Same(T);
					T.Is = bFar ? Thing::ClothFar : Thing::ClothNear;
					if (!bFar)
					{
						const auto [Relief, Wear] = PicsOf(Of.Picture[Level]);
						if (!Relief || L.Uv.empty()) T.Is = Thing::Plain;
						T.Relief = Relief;
						T.Wear = Wear;
						T.Uv = L.Uv.data();
						T.Bleach = Who->Bleach;
						T.Dirt = Who->Dirt;
					}
					const float* Ink = InksOf(OfSet, L);
					const LandMen::ClothLevel* Lp = &L;
					const LandMen::Xform* Wp = &W;
					T.Make = [=](Thing& Me) {
						LandMen::Xform On[LandMen::MaxBones];
						for (int B = 0; B < Bones && B < LandMen::MaxBones; ++B) On[B] = LandMen::Compose(*Wp, Model[B]);
						Bend(*Lp, On, Ink, *Who, bFar, *Ground, Me);
					};
				};
				Dressed_(Cl, Set, Cl.Body[Level]);
				const int HeadSet = Men->ClothHeadSet(Set);
				const LandMen::Soldier* HeadFile = Men->ClothSetFile(HeadSet);
				if (HeadFile && HeadFile->Dressed && !HeadFile->Dressed->Heads[Level].empty())
				{
					const std::vector<LandMen::ClothLevel>& Faces = HeadFile->Dressed->Heads[Level];
					Dressed_(*HeadFile->Dressed, HeadSet, Faces[static_cast<size_t>(std::clamp(Who->Face, 0, static_cast<int>(Faces.size()) - 1))]);
				}
				if (Who->Finish >= 0 && Cl.Head >= 0 && Cl.Head < Bones)
				{
					const Hat& H = HatOf(HeadSet, Who->Finish, Level < 2 ? LandMen::Near : Level < 3 ? LandMen::Mid : LandMen::Far);
					if (!H.bIs) continue;
					Thing& T = Into.Add();
					Same(T);
					T.Rough = 0.62f;
					T.Shine = 0.3f;
					T.Tri = H.Look.Triangles.data();
					T.Tris = H.Look.Triangles.size() / 3;
					const Hat* Hp = &H;
					const LandMen::Xform* Wp = &W;
					const int Head = Cl.Head;
					T.Make = [=](Thing& Me) {
						// (a helmet is stiff: his head's turn, his build as one size, its middle where his head carries it)
						LandMen::Xform X = Model[Head];
						const float One = (Who->Size[0] + Who->Size[1] + Who->Size[2]) / 3.0f;
						const size_t Np = static_cast<size_t>(Hp->Look.Points);
						float Mid3[3] = {};
						for (size_t K = 0; K < Np; ++K)
							for (size_t C = 0; C < 3; ++C) Mid3[C] += Hp->At[K * 3 + C] / static_cast<float>(Np);
						float Carried[3];
						for (int R = 0; R < 3; ++R) Carried[R] = X.R[R * 3] * Mid3[0] + X.R[R * 3 + 1] * Mid3[1] + X.R[R * 3 + 2] * Mid3[2] + X.T[R];
						for (int R = 0; R < 3; ++R)
							for (int C = 0; C < 3; ++C) X.R[R * 3 + C] *= One / std::max(0.1f, Who->Size[C]);
						for (int R = 0; R < 3; ++R) X.T[R] = Carried[R] - (X.R[R * 3] * Mid3[0] + X.R[R * 3 + 1] * Mid3[1] + X.R[R * 3 + 2] * Mid3[2]);
						const Stand S = StandOf(LandMen::Compose(*Wp, X));
						Turned(S, Hp->At.data(), Np, Me.At, true);
						Turned(S, Hp->Facing.data(), Np, Me.N, false);
						Me.C.resize(Np * 3);
						for (size_t K = 0; K < Np * 3; ++K) Me.C[K] = Lit22(static_cast<float>(K < Hp->Look.Rgb.size() ? Hp->Look.Rgb[K] : 85) / 255.0f);
					};
				}
			}
		}

		const std::pair<const Pic*, const Pic*>& PicsOf(const std::string& Of)
		{
			auto& P = ClothPics[{ Of, 0 }];
			if (!P.first && !Of.empty())
			{
				P.first = &PngOf(Content + "/Models/Soldiers/Cloth/" + Of + "_N.png");
				P.second = &PngOf(Content + "/Models/Soldiers/Cloth/" + Of + "_M.png");
				if (!P.first->Ok() || !P.second->Ok()) P = { nullptr, nullptr };
			}
			return P;
		}

		template <class Fn>
		void GivePlainMan(Units& Into, int M, int Level, const Fn& Same)
		{
			const LandMen::Lod L = Level < 2 ? LandMen::Near : Level < 3 ? LandMen::Mid : LandMen::Far;
			const LandMen::Look& Lk = Men->LookOf(M, L);
			Thing& T = Into.Add();
			Same(T);
			T.Rough = 0.85f;
			T.Shine = 0.25f;
			T.Tri = Lk.Triangles.data();
			T.Tris = Lk.Triangles.size() / 3;
			const size_t Np = static_cast<size_t>(Lk.Points);
			T.At.resize(Np * 3);
			T.N.resize(Np * 3);
			Men->Skin(M, L, T.At.data(), T.N.data()); // (it may read the crowd's own scratch: done here, by one hand)
			const LandMen::Look* Lp = &Lk;
			T.Make = [Lp, Np](Thing& Me) {
				Me.C.resize(Np * 3);
				for (size_t K = 0; K < Np * 3; ++K) Me.C[K] = Lit22(static_cast<float>(Lp->Rgb[K]) / 255.0f);
			};
		}

		// ---- the support teams' guns

		void MakeTeams()
		{
			TeamOf.assign(Rec.Tracks.size(), -1);
			const int Year = YearIn(Rec.Date), Month = MonthIn(Rec.Date);
			for (size_t K = 0; K < Rec.Tracks.size(); ++K)
			{
				const LandFeed::Track& Tr = Rec.Tracks[K];
				if (Tr.J != 0 || (Tr.Role != "hmg" && Tr.Role != "mortar")) continue;
				const LandFeed::Block* B = Rec.BlockOf(Tr.Block);
				if (!B) continue;
				const std::string File = LandTeamGun::FileFor(B->Army, Tr.Role, Year, Month);
				if (File.empty()) continue;
				if (!TeamKindOf.count(File))
				{
					TeamKindOf[File] = -1;
					auto M = std::make_unique<LandKit::Model>();
					LandKit::Dress D;
					D.Nation = B->Army;
					D.Year = Year;
					D.Month = Month;
					std::string Bad;
					LandTeamGun::Kind Kd;
					if (M->Load(ReadFile(Content + "/Models/Battle/" + File + (File.find(".json") == std::string::npos ? ".json" : "")), D, Bad) && Kd.Read(*M, Bad))
					{
						Kd.File = File;
						TeamKindOf[File] = static_cast<int>(TeamKinds.size());
						TeamKinds.push_back(Kd);
						TeamModels.push_back(std::move(M));
					}
					else std::fprintf(stderr, "land film: the team gun %s: %s\n", File.c_str(), Bad.c_str());
				}
				const int Kd = TeamKindOf[File];
				if (Kd < 0) continue;
				TeamGun T;
				T.Track = static_cast<int>(K);
				T.Kind = Kd;
				T.Gun.bByRounds = true;
				const double Ph = static_cast<double>(K) * 0.6180339887;
				T.Gun.Phase = Ph - std::floor(Ph);
				TeamOf[K] = static_cast<int>(Teams.size());
				Teams.push_back(T);
			}
			std::printf("support teams' guns %zu of %zu kinds\n", Teams.size(), TeamKinds.size());
		}

		void MakeGunCrews()
		{
			if (!F.Tried("crewhands")) return;
			Men->SetHands(LandHands::Put);
			LandHands::ShellMesh(1.0f, 1.0f, ShellAt, ShellN, ShellRgb, ShellTri);
			for (size_t K = 0; K < Kit.Vehicles().size(); ++K)
				if (Kit.Vehicles()[K].Words().Role == "gun")
				{
					CrewGuns.emplace_back();
					CrewGuns.back().Vehicle = static_cast<int>(K);
				}
			std::printf("guns whose crews work them %zu\n", CrewGuns.size());
		}

		/** Their crews at work. The men take a frame to do what they are told: a still asks them once more. */
		void WorkCrews(double LifeDt)
		{
			if (CrewGuns.empty()) return;
			LandHands::Moment M;
			M.T = Now;
			M.Life = Life;
			M.LifeDt = LifeDt;
			const LandHands::HeightFn Height = [this](double X, double Y) { return GroundAt(this, X, Y); };
			for (CrewGun& C : CrewGuns)
			{
				int Track = -1;
				for (size_t T = 0; T < VehicleOf.size(); ++T)
					if (VehicleOf[T] == C.Vehicle) Track = static_cast<int>(T);
				if (!C.Served.Step(Kit.Vehicles()[static_cast<size_t>(C.Vehicle)], Track, Rec, *Men, M, Height)) C.Served.Seen.clear();
			}
			Men->Update(Now);
		}

		void GiveRounds(Units& Into, const View& V)
		{
			for (const CrewGun& C : CrewGuns)
			{
				if (C.Served.Seen.empty() || Kit.Vehicles()[static_cast<size_t>(C.Vehicle)].Fade < 0.5) continue;
				for (const LandHands::RoundNow& R : C.Served.Crew.Rounds())
				{
					Thing Probe;
					Judge(Probe, V, { R.At.X, R.At.Y, R.At.Z }, 0.5, 0.4, 160.0);
					if (!Probe.bSeen && !Probe.bShades) continue;
					Thing& Th = Into.Add();
					Th.Mid = Probe.Mid;
					Th.R = Probe.R;
					Th.bSeen = Probe.bSeen;
					Th.bShades = Probe.bShades;
					Th.bSmall = true;
					Th.Rough = 0.35f;
					Th.Shine = 0.5f;
					Th.Tri = ShellTri.data();
					Th.Tris = ShellTri.size() / 3;
					const Stand S = StandOf(LandHands::RoundFrame(R));
					const float Long = C.Served.Plan.Long, Thick = C.Served.Plan.Thick;
					Th.Make = [this, S, Long, Thick](Thing& Me) {
						std::vector<float> At = ShellAt;
						for (size_t K = 0; K + 2 < At.size(); K += 3)
						{
							At[K] *= Long;
							At[K + 1] *= Thick;
							At[K + 2] *= Thick;
						}
						Turned(S, At.data(), At.size() / 3, Me.At, true);
						Turned(S, ShellN.data(), ShellN.size() / 3, Me.N, false);
						Me.C.resize(ShellRgb.size());
						for (size_t K = 0; K < ShellRgb.size(); ++K) Me.C[K] = Lit22(static_cast<float>(ShellRgb[K]) * (1.0f / 255.0f));
					};
				}
			}
		}

		void StepTeams(double LifeDt)
		{
			const std::function<double(double, double)> Height = [this](double X, double Y) { return GroundAt(this, X, Y); };
			for (TeamGun& T : Teams)
			{
				const LandFeed::Track& Tr = Rec.Tracks[static_cast<size_t>(T.Track)];
				const LandTeamGun::Kind& Kd = TeamKinds[static_cast<size_t>(T.Kind)];
				const int Man = ManOf[static_cast<size_t>(T.Track)];
				LandTeamGun::Crew C;
				const LandFeed::Spot Spot = LandFeed::SpotAt(Tr, Now);
				const LandFeed::Change* Ch = LandFeed::ChangeAt(Tr, Now);
				C.X = Spot.X;
				C.Y = Spot.Y;
				C.Facing = Spot.F;
				C.Way = Spot.Way;
				C.Pose = Ch ? Ch->Pose : std::string("idle");
				C.bAim = Ch && Ch->bAim;
				C.AimX = Ch ? Ch->AimX : 0.0;
				C.AimY = Ch ? Ch->AimY : 0.0;
				C.bDown = (Tr.Fell >= 0.0 && Now >= Tr.Fell) || (Tr.Wounded >= 0.0 && Now >= Tr.Wounded);
				C.bShown = false;
				if (Man >= 0)
				{
					if (!T.bServed)
					{
						Men->Serve(Man, Kd.bKneels ? 2 : 1);
						T.bServed = true;
					}
					for (int Mate = Men->Find(Tr.Block, Tr.K, T.Mates + 1); Mate >= 0; Mate = Men->Find(Tr.Block, Tr.K, T.Mates + 1))
					{
						Men->Serve(Mate, Kd.bKneels ? 2 : 1);
						++T.Mates;
					}
					C.bDown = C.bDown || Men->IsFalling(Man) || Men->Frozen(Man);
					C.bShown = Men->Visible(Man) && Men->Fade(Man) >= 0.5f;
					const LandMen::Xform& Fr = Men->WorldFrame(Man);
					C.Frame = &Fr;
					if (!C.bDown)
					{
						const LandMen::Vec3 Ahead = Fr.Turn({ 1.f, 0.f, 0.f });
						C.X = Fr.T[0];
						C.Y = Fr.T[1];
						if (std::hypot(static_cast<double>(Ahead.X), static_cast<double>(Ahead.Y)) > 0.5) C.Facing = std::atan2(static_cast<double>(Ahead.X), static_cast<double>(Ahead.Y));
					}
				}
				T.Gun.Step(Kd, C, Now, LifeDt, Height);
			}
		}

		void GiveTeams(Units& Into, const View& V)
		{
			for (const TeamGun& T : Teams)
			{
				const LandTeamGun::Kind& Kd = TeamKinds[static_cast<size_t>(T.Kind)];
				const LandKit::Model& Mo = *TeamModels[static_cast<size_t>(T.Kind)];
				const std::vector<int>* Parts[3] = { &Kd.Mount, &Kd.Turned, &Kd.Swung };
				const bool bShow[3] = { T.Gun.MountShown(), T.Gun.TurnedShown(), T.Gun.SwungShown() };
				for (int P = 0; P < 3; ++P)
				{
					if (!bShow[P]) continue;
					const LandMen::Xform X = P == 0 ? T.Gun.MountFrame() : P == 1 ? T.Gun.TurnedFrame(Kd) : T.Gun.SwungFrame(Kd);
					Thing Probe;
					Judge(Probe, V, { X.T[0], X.T[1], X.T[2] + 0.5 }, 1.6, 1.4, 500.0);
					if (!Probe.bSeen && !Probe.bShades) continue;
					for (const int B : *Parts[P])
					{
						const LandKit::Body& Bd = Mo.Bodies[static_cast<size_t>(B)];
						const LandKit::Mesh& M = NearOf(Mo, static_cast<size_t>(B));
						if (M.Triangles.empty()) continue;
						Thing& Th = Into.Add();
						Th.Mid = Probe.Mid;
						Th.R = Probe.R;
						Th.bSeen = Probe.bSeen;
						Th.bShades = Probe.bShades;
						Th.bSmall = true;
						Th.Rough = 0.5f;
						Th.Shine = 0.4f;
						Th.Tri = M.Triangles.data();
						Th.Tris = M.Triangles.size() / 3;
						const LandKit::Mesh* Mp = &M;
						const Stand S = StandOf(X);
						const std::array<float, 3> Off{ static_cast<float>(Bd.Pivot.X), static_cast<float>(Bd.Pivot.Y), static_cast<float>(Bd.Pivot.Z) };
						const uint8_t* Burnt = Mo.BurntColour;
						Th.Make = [Mp, S, Off, Burnt](Thing& Me) {
							Turned(S, Mp->Points.data(), Mp->Count(), Me.At, true, Off.data());
							Turned(S, Mp->Normals.data(), Mp->Count(), Me.N, false);
							Painted(*Mp, Burnt, 0.0, Me, false);
						};
					}
				}
			}
		}

		// ---- the fire

		const LandKit::Vehicle* VehicleAt(int Track) const
		{
			if (Track < 0 || static_cast<size_t>(Track) >= VehicleOf.size() || VehicleOf[static_cast<size_t>(Track)] < 0) return nullptr;
			return &Kit.Vehicles()[static_cast<size_t>(VehicleOf[static_cast<size_t>(Track)])];
		}
		TeamGun* TeamAt(int Track)
		{
			if (Track < 0 || static_cast<size_t>(Track) >= TeamOf.size() || TeamOf[static_cast<size_t>(Track)] < 0) return nullptr;
			return &Teams[static_cast<size_t>(TeamOf[static_cast<size_t>(Track)])];
		}

		void MakeWorld()
		{
			World.Height = [this](double X, double Y) { return GroundAt(this, X, Y); };
			World.GroundWord = [this](double X, double Y) { return std::string(G->At(X, Y).Fx); };
			if (const char* V = std::getenv("LAND_FIELD_TRIAL")) World.bSolidShots = ("," + std::string(V) + ",").find(",landtracers,") != std::string::npos;
			if (const char* V = std::getenv("LAND_FIELD_TRIAL")) bScreenFilm = ("," + std::string(V) + ",").find(",screenfilm,") != std::string::npos;
			if (const char* V = std::getenv("LAND_FIELD_TRIAL")) bFilmDust = ("," + std::string(V) + ",").find(",filmdust,") != std::string::npos;
			if (const char* V = std::getenv("LAND_FIELD_TRIAL")) bTankSmoke = ("," + std::string(V) + ",").find(",tanksmoke,") != std::string::npos;
			if (const char* V = std::getenv("LAND_FIELD_TRIAL")) World.bLaunchers = ("," + std::string(V) + ",").find(",launchers,") != std::string::npos;
			if (const char* V = std::getenv("LAND_FIELD_TRIAL")) bGunFilm = ("," + std::string(V) + ",").find(",gunfilm,") != std::string::npos;
			if (const char* V = std::getenv("LAND_FIELD_TRIAL")) bHotScraps = ("," + std::string(V) + ",").find(",hotscraps,") != std::string::npos;
			World.Muzzle = [this](int Track, double T, const std::string& Socket, LandPlay::Vec& OutAt, LandPlay::Vec& OutWay) {
				if (const LandKit::Vehicle* V = VehicleAt(Track))
				{
					LandKit::V3 At, Facing;
					bool bFound = false;
					if (Socket == "roof_mg")
					{
						bFound = V->SocketAt("roof_mg", T, At, Facing);
						if (!bFound && V->SocketAt("commander", T, At, Facing))
						{
							At = LandKit::V3{ At.X + Facing.X * 0.3, At.Y + Facing.Y * 0.3, At.Z + 0.6 };
							bFound = true;
						}
					}
					else if (!Socket.empty()) bFound = V->SocketAt(Socket, T, At, Facing);
					if (!bFound && !Socket.empty() && Socket != "mg") bFound = V->SocketAt("mg", T, At, Facing);
					if (!bFound && !Socket.empty()) bFound = V->SocketAt("coax", T, At, Facing);
					if (!bFound && !Socket.empty()) bFound = V->SocketAt("turret_mg", T, At, Facing);
					if (!bFound) bFound = V->SocketAt("muzzle", T, At, Facing);
					if (!bFound) return false;
					OutAt = { At.X, At.Y, At.Z };
					OutWay = { Facing.X, Facing.Y, Facing.Z };
					return true;
				}
				if (TeamGun* S = TeamAt(Track))
				{
					const LandTeamGun::Kind& Kd = TeamKinds[static_cast<size_t>(S->Kind)];
					LandMen::Vec3 At, Way;
					if (S->Gun.MuzzleAt(Kd, At, Way))
					{
						int Rounds = 0;
						double Rate = 0.0;
						if (LandTeamGun::BurstOf(Kd.File, Rounds, Rate) && Rate > 0.0) S->Gun.Fired(T, Rounds / Rate / Life, Rate * Life);
						else S->Gun.Fired(T, 0.3 / Life, 1.0);
						OutAt = { At.X, At.Y, At.Z };
						OutWay = { Way.X, Way.Y, Way.Z };
						return true;
					}
				}
				if (Track >= 0 && static_cast<size_t>(Track) < ManOf.size() && ManOf[static_cast<size_t>(Track)] >= 0)
				{
					LandMen::Vec3 At, Dir;
					if (Men->Muzzle(ManOf[static_cast<size_t>(Track)], At, Dir))
					{
						OutAt = { At.X, At.Y, At.Z };
						OutWay = { Dir.X, Dir.Y, Dir.Z };
						return true;
					}
				}
				return false;
			};
			World.HoldsTube = [this](int Track) { return Track >= 0 && static_cast<size_t>(Track) < ManOf.size() && Men->HoldsTube(ManOf[static_cast<size_t>(Track)]); };
			World.Skin = [this](int Track, int Round, double, const std::string&, double, double, LandPlay::Vec& OutAt, LandPlay::Vec& OutN) {
				const LandKit::Vehicle* V = VehicleAt(Track);
				LandKit::V3 At, N;
				if (!V || !V->StruckNow(Round, At, N)) return false;
				OutAt = { At.X, At.Y, At.Z };
				OutN = { N.X, N.Y, N.Z };
				return true;
			};
			World.RoofGun = [this](int Track) {
				const LandKit::Vehicle* V = VehicleAt(Track);
				return V ? V->Look().RoofGun() : true;
			};
			World.TeamGunFile = [this](int Track) {
				const TeamGun* S = TeamAt(Track);
				return S ? TeamKinds[static_cast<size_t>(S->Kind)].File : std::string();
			};
			World.GunLook = [this](int Track, const std::string& Weapon, const std::string& Army, const std::string& Role, int& Rounds, double& PerSecond) -> std::string {
				const LandKit::Vehicle* V = VehicleAt(Track);
				if (Weapon == "tank" || Weapon == "at" || Weapon == "gun")
				{
					if (V)
						for (const char* Braked : { "Tiger", "Panther", "Panzer IV", "StuG", "ZiS-3", "SU-76", "Sexton", "Firefly" })
							if (V->Look().Name.find(Braked) != std::string::npos) return "brake";
					return "";
				}
				if (Weapon == "mg")
				{
					if (const TeamGun* S = TeamAt(Track); S && S->Gun.Is == LandTeamGun::Gun::State::SetUp)
					{
						int R = 0;
						double P = 0.0;
						if (LandTeamGun::BurstOf(TeamKinds[static_cast<size_t>(S->Kind)].File, R, P))
						{
							Rounds = R;
							PerSecond = P;
						}
					}
					if (Role == "tank" || V) return "tank";
					if (Role == "hmg") return Army == "GER" ? "star" : "open";
					if (Army == "GER") return "star";
					return Army == "ITA" || Army == "FRA" ? "open" : "cone";
				}
				if (Weapon == "rifle")
				{
					if (Track >= 0 && static_cast<size_t>(Track) < ManOf.size() && ManOf[static_cast<size_t>(Track)] >= 0)
					{
						const std::string& File = Men->Info(ManOf[static_cast<size_t>(Track)]).FileArmy;
						if (File.ends_with("_smg") || File.ends_with("_nco"))
						{
							Rounds = Army == "SOV" ? 5 : 4;
							PerSecond = Army == "SOV" ? 15.0 : Army == "USA" ? 11.0 : 9.0;
							return "smg";
						}
					}
					return "rifle";
				}
				return "";
			};
		}

		bool bGunFilm = false; // (on trial "gunfilm")
		bool bHotScraps = false; // (on trial "hotscraps")
		bool bTankSmoke = false; // (on trial "tanksmoke")
		bool bScreenFilm = false; // (on trial "screenfilm")
		bool bFilmDust = false; // (on trial "filmdust")

		bool LoadCore(std::string& Why)
		{
			for (const char* One : { "battle-fx.json", "battle-fx-film.json", "battle-fx-guns.json", "battle-fx-land-tracers.json", "battle-fx-land-guns.json", "battle-fx-land-scraps.json", "battle-fx-land-launchers.json", "battle-fx-land-column.json", "battle-fx-land-screen.json", "battle-fx-land-dust.json" })
			{
				if (std::string(One) == "battle-fx-land-screen.json" && !bScreenFilm) continue; // (release 2, a smoke round's screen as a film shows it)
				if (std::string(One) == "battle-fx-land-dust.json" && !bFilmDust) continue; // (release 2, the vehicles' dust in billows)
				if (std::string(One) == "battle-fx-land-column.json" && !bTankSmoke) continue; // (release 2, a burning tank's column as it goes)
				if (std::string(One) == "battle-fx-land-launchers.json" && !World.bLaunchers) continue; // (release 2, soldiers' own anti-tank weapons)
				if (std::string(One) == "battle-fx-land-scraps.json" && !bHotScraps) continue; // (release 2, sparks, flying earth and a hit vehicle's first smoke)
				if (std::string(One) == "battle-fx-land-guns.json" && !bGunFilm) continue; // (release 2, a big gun's shot as a film shows it)
				if (std::string(One) == "battle-fx-land-tracers.json" && !World.bSolidShots) continue; // (release 2, thin sparks and tank shots on their way)
				const std::string Flat = OutDir() + "/raw/" + One + ".flat";
				const std::string Cmd = "python3 -I '" + Repo + "/tools/battle-fx/preview/flatten.py' '" + Content + "/Effects/" + One + "' > '" + Flat + "'";
				if (std::system(Cmd.c_str()) != 0 || Book.Read(ReadFile(Flat)) == 0)
				{
					Why = std::string("the effects' recipe ") + One;
					return false;
				}
			}
			Core.Setup(&Book, &Fight::GroundAt, this, 3u);
			Core.SetSrgbBytes(true);
			Core.SetSoil([](void* Context, double X, double Y, double& Red, double& Green, double& Blue)
				{
					LandField::Rgb8 C;
					if (!static_cast<const Fight*>(Context)->G->SoilAt(X, Y, C)) return false;
					Red = C.R;
					Green = C.G;
					Blue = C.B;
					return true;
				}, this);
			Core.SetTracersOver(true);
			Core.SetLensFade(1.0, 5.0, 0.3);
			Core.SetScars(false);
			if (Rec.Weather.bWind)
			{
				Wind[0] = Rec.Weather.WindX;
				Wind[1] = Rec.Weather.WindY;
			}
			Core.SetWind({ Wind[0], Wind[1], 0.0 });
			Pall.Begin(Wind[0], Wind[1], 17u);
			if (const char* Trial = std::getenv("LAND_FIELD_TRIAL")) bFieldFires = ("," + std::string(Trial) + ",").find(",fieldfires,") != std::string::npos;
			if (bFieldFires)
			{
				LandGrassFire::Settings S;
				S.Wide = F.Width();
				S.Deep = F.Depth();
				S.WindX = Wind[0];
				S.WindY = Wind[1];
				S.Seed = Rec.Seed; // (the game's own dice: they say which shell sets a field alight)
				S.Grows = LandGrassFire::GrowsOn(*G, Low(Rec.WeatherWord) == "rain");
				S.Ground = [G0 = G.get()](double X, double Y) { return G0->DrawnZ(X, Y); };
				S.Top = [this](double X, double Y) {
					double Z = 0.0;
					return !Holes->Holes.InCut(X, Y) && Holes->Holes.TopAt(X, Y, Z) ? std::max(Z, G->DrawnZ(X, Y)) : G->DrawnZ(X, Y);
				};
				S.Shown = [G0 = G.get()](double X, double Y) { return G0->ShownAt(X, Y); };
				S.Dug = [this](double X, double Y) { return Holes->Holes.InCut(X, Y); };
				Fires.Begin(S);
			}
			Core.SetLandGrade(true);
			Core.SetFromAbove(true);
			Core.SetSoftContact(0.1);
			Core.SetWholeHaze(true); // (smoke and dust whole from the general's height)
			Core.SetFilmFires(true, false);
			Core.SetFilmBursts(true);
			Core.SetFilmShots(bGunFilm);
			if (const char* V = std::getenv("LAND_FIELD_TRIAL"); V && ("," + std::string(V) + ",").find(",daysmoke,") != std::string::npos)
			{
				const LandDay::Drift& Day = Lamp.Smoke;
				Core.SetDayLight(TheaterFx::Rgb(static_cast<float>(Day.Light[0]), static_cast<float>(Day.Light[1]), static_cast<float>(Day.Light[2])), Day.Sun,
					TheaterFx::Rgb(static_cast<float>(Day.OnWhite[0]), static_cast<float>(Day.OnWhite[1]), static_cast<float>(Day.OnWhite[2])));
				std::printf("  smoke in the day's own light (daysmoke): %.2f %.2f %.2f, %.2f of the sun's own, a white screen's times %.2f %.2f %.2f\n", Day.Light[0], Day.Light[1], Day.Light[2], Day.Sun, Day.OnWhite[0], Day.OnWhite[1], Day.OnWhite[2]);
			}
			// (old smoke pales into the air behind it: the horizon's haze as the screen shows it, the evening's under a low sun)
			const LandDay::Air Evening = LandDay::AirOf(HazeInk, Lamp.Sun.Z, 0.0);
			const auto Screen = [](double L) { return 255.0 * (L <= 0.0031308 ? 12.92 * L : 1.055 * std::pow(L, 1.0 / 2.4) - 0.055); };
			Core.SetSky(Screen(Evening.Ink[0]), Screen(Evening.Ink[1]), Screen(Evening.Ink[2]));
			return true;
		}

		void Play()
		{
			using TheaterFx::Vec;
			const double At_ = Now * Life;
			const auto V = [](const LandPlay::Vec& P) { return Vec(P.X, P.Y, P.Z); };
			for (const LandPlay::Effect& E : Fx)
			{
				if (E.Kind == LandPlay::FxKind::Shell || E.Kind == LandPlay::FxKind::Size) Pall.Add(E.At.X, E.At.Y, LandPall::Pall::MuchOf(E.CalibreMm > 0.0 ? E.CalibreMm : 75.0), 0.0);
				else if (E.Kind == LandPlay::FxKind::Muzzle && E.CalibreMm >= 37.0) Pall.Add(E.At.X, E.At.Y, 0.25 * LandPall::Pall::MuchOf(E.CalibreMm), 0.0);
				const std::string Is = Low(E.Name), Under = E.Ground.empty() ? std::string("earth") : Low(E.Ground);
				switch (E.Kind)
				{
				case LandPlay::FxKind::Muzzle: Core.Muzzle(At_, V(E.At), V(E.Way).Unit(), Is.c_str(), Under.c_str(), E.GunMm); break;
				case LandPlay::FxKind::Shots:
					Core.Shots(At_, E.Gun, V(E.At), V(E.To), Is.c_str(), E.Rounds, E.PerSecond, Under.c_str(), Low(E.Army).c_str());
					++Shot;
					break;
				case LandPlay::FxKind::Shell:
					Core.Shell(At_, V(E.At), Core.SizeOfCalibre(Is.c_str()).c_str(), Under.c_str(), E.bArmour);
					++Shells;
					break;
				case LandPlay::FxKind::Size:
					Core.Shell(At_, V(E.At), Is.c_str(), Under.c_str(), E.bArmour);
					++Shells;
					break;
				case LandPlay::FxKind::Skip: Core.Skip(At_, V(E.At), V(E.Way).Unit(), Under.c_str(), Low(E.Army).c_str()); break;
				case LandPlay::FxKind::Solid: Core.SolidShot(At_, V(E.At), V(E.To), E.Hang * Life, Low(E.Army).c_str()); break;
				case LandPlay::FxKind::Glance: Core.Glance(At_, V(E.At), V(E.Way).Unit(), V(E.Normal).Unit(), E.CalibreMm, Under.c_str()); break;
				case LandPlay::FxKind::Plate: Core.Shell(At_, V(E.At), Is.empty() ? "gun75" : Is.c_str(), Under.c_str(), true); break;
				case LandPlay::FxKind::Screen:
				{
					const double Cal = E.CalibreMm;
					Core.Screen(At_, V(E.At), Cal < 70.0 ? 18.0 : Cal < 85.0 ? 24.0 : 30.0, E.Hang > 0.0 ? E.Hang * Life : Cal < 70.0 ? 60.0 : Cal < 85.0 ? 90.0 : 150.0, Is.empty() ? "canister" : Is.c_str(), -1);
					break;
				}
				}
			}
		}

		/** The fields that burn, as Battle/LandBattleWar.cpp has it. */
		void BurnFields(double LifeDt)
		{
			if (!bFieldFires) return;
			LitBy.resize(Kit.Vehicles().size(), 0);
			for (size_t K = 0; K < Kit.Vehicles().size(); ++K)
			{
				const LandKit::Vehicle& Vh = Kit.Vehicles()[K];
				if (LitBy[K] || Vh.BurnFrom < 0.0 || Now < Vh.BurnFrom + LandGrassFire::Fires::WreckAfter(static_cast<int>(K))) continue;
				LitBy[K] = Fires.FromWreck(Vh.Root.At.X, Vh.Root.At.Y, Vh.Look().Long) || Now > Vh.BurnFrom + LandGrassFire::Fires::WreckTries;
			}
			for (const LandPlay::Effect& E : Fx)
				if ((E.Kind == LandPlay::FxKind::Shell || E.Kind == LandPlay::FxKind::Size) && !E.bArmour) Fires.FromShell(E.At.X, E.At.Y, E.CalibreMm, false);
				else if (E.Kind == LandPlay::FxKind::Screen) Fires.FromShell(E.At.X, E.At.Y, 81.0, true);
			if (Now >= KeptAt + 0.125)
			{
				KeptAt = Now;
				std::vector<LandGrassFire::Spot> At;
				for (int M = 0; M < Men->Count(); ++M)
					if (Men->Visible(M))
					{
						const LandMen::Xform& W = Men->WorldFrame(M);
						At.push_back({ static_cast<double>(W.T[0]), static_cast<double>(W.T[1]) });
					}
				Fires.Keep(At);
			}
			Fires.Step(LifeDt);
			for (static const bool bSay = std::getenv("LAND_WAR_SAY") != nullptr; bSay && Told < Fires.Lit(); ++Told) std::printf("a fire is lit at %.1f: %.0f %.0f\n", Now, Fires.LitAt(Told).X, Fires.LitAt(Told).Y);
			Fires.TakeBared();
			Fires.TakeChanged(1000, 100000);
			for (const LandGrassFire::Fires::Foot& F : Smoking(Fires)) Pall.Add(F.X, F.Y, 0.02 * F.Strong * LifeDt, 0.25);
		}
		static std::vector<LandGrassFire::Fires::Foot> Smoking(const LandGrassFire::Fires& Of)
		{
			std::vector<LandGrassFire::Fires::Foot> Out;
			Of.Smokes(Out);
			return Out;
		}

		void Dig()
		{
			bool bDug = false;
			for (const LandPlay::Effect& E : Fx)
			{
				if ((E.Kind != LandPlay::FxKind::Shell && E.Kind != LandPlay::FxKind::Size) || E.bArmour) continue;
				const LandField::Surface Under = G->At(E.At.X, E.At.Y);
				if (Under.What == LandField::Drawn::Floor || Under.What == LandField::Drawn::Wall || Under.What == LandField::Drawn::Water) continue;
				if (!Holes->Holes.Add(E.At.X, E.At.Y, E.Name, E.CalibreMm, std::string(Under.Fx), E.Way.X, E.Way.Y)) continue;
				const double Out = Holes->Holes.All().back().Out;
				Men->Unsettle(E.At.X, E.At.Y, Out);
				NewHoles.push_back({ E.At.X, E.At.Y, Out });
				Fires.Struck(E.At.X, E.At.Y, Out);
				bDug = true;
			}
			if (!bDug) return;
			for (const std::vector<double>& Cut : Holes->Holes.TakeCuts())
			{
				Holes->Dug.Cut(Cut);
				Ruts.Cut(Cut);
			}
			Holes->Holes.TakeChanged();
			Holes->Dug.TakeChanged();
			Holes->Dug.TakeSplit();
			// (the painter keeps a tile's bare colours by where its mesh lies: those of the holes and the cut tiles lie elsewhere now)
			const LandField::Tile* First = G->Tiles().data();
			const LandField::Tile* Last = First + G->Tiles().size();
			std::erase_if(UnpaintedTiles(), [First, Last](const auto& Each) {
				const void* P = Each.first;
				return P < static_cast<const void*>(First) || P >= static_cast<const void*>(Last);
			});
		}

		void Dust()
		{
			const std::vector<LandKit::Vehicle>& All = Kit.Vehicles();
			for (size_t K = 0; K < All.size(); ++K)
			{
				const LandKit::Vehicle& V = All[K];
				if (!V.bMoving || V.bDead || V.Fade < 0.5) continue;
				const TheaterFx::Vec Way(V.Velocity.X / Life, V.Velocity.Y / Life, V.Velocity.Z / Life);
				const std::string Under = Low(G->At(V.Root.At.X, V.Root.At.Y).Fx);
				const bool bTracked = V.Look().Kind == "tank";
				Core.VehicleDust(Now * Life, static_cast<int>(K) * 2, { V.DustLeft.X, V.DustLeft.Y, V.DustLeft.Z }, Way, Under.c_str(), bTracked);
				Core.VehicleDust(Now * Life, static_cast<int>(K) * 2 + 1, { V.DustRight.X, V.DustRight.Y, V.DustRight.Z }, Way, Under.c_str(), bTracked);
			}
		}

		LandBurn::Director::Her& PlanOf(size_t I)
		{
			LandBurn::Director::Her& L = Burns.Of(I);
			if (L.bMade) return L;
			const LandKit::Vehicle& V = Kit.Vehicles()[I];
			LandKit::V3 Spot, Way;
			LandBurn::Wreck Wr;
			Wr.Fate = V.FateKey;
			Wr.bBrewUp = V.bBrewUp;
			Wr.bRing = V.SocketNow("ring", Spot, Way);
			Wr.bHatch = V.SocketNow("fire.2", Spot, Way);
			Wr.bDriver = V.SocketNow("fire.3", Spot, Way);
			Wr.Class = LandBurn::ClassOf(V.Look().Kind, V.Look().Name, V.Look().Long);
			Wr.Seed = (static_cast<uint64_t>(V.Index) + 1ull) * 0x9E3779B97F4A7C15ull ^ static_cast<uint64_t>(std::llround(std::max(0.0, V.Died) * 1000.0));
			Wr.Left = (std::max(V.BurnUntil, Rec.End) + 8.0 - V.Died) * Life;
			L.Story = LandBurn::Make(Wr);
			L.bMade = true;
			std::printf("  T %.1f: %s knocked out at %.0f, %.0f: %s\n", V.Died, V.Look().Name.c_str(), V.Root.At.X, V.Root.At.Y, L.Story.Story.c_str());
			return L;
		}

		void ArmourEvents()
		{
			using TheaterFx::Vec;
			const double At_ = Now * Life;
			const std::vector<LandKit::Vehicle>& Vs = Kit.Vehicles();
			for (const LandKit::Event& E : Kit.Events)
			{
				std::string Is = E.Fx;
				const auto Holds = [&Is](const char* W) { return Is.find(W) != std::string::npos; };
				const Vec At(E.At.X, E.At.Y, E.At.Z);
				Vec Up(E.Facing.X, E.Facing.Y, E.Facing.Z);
				Up = Up.Length() > 0.01 ? Up.Unit() : Vec(0, 0, 1);
				if (Is == "hit" || Is == "hatch_open" || Is.starts_with("hit_")) continue;
				bool bNone = Is.empty();
				for (const char* W : { "muzzle", "spark", "rattle", "case", "dust", "exhaust", "engine", "brake", "bail", "breech", "trail", "hook", "board", "turret_lands" }) bNone = bNone || Holds(W);
				if (bNone) continue;
				const bool bHers = E.Vehicle >= 0 && static_cast<size_t>(E.Vehicle) < Vs.size();
				if (bHers && (Is == "magazine_blast" || (Is == "fire_start" && Vs[static_cast<size_t>(E.Vehicle)].Look().Kind == "carrier")) && PlanOf(static_cast<size_t>(E.Vehicle)).Story.bBurns)
				{
					const LandKit::Vehicle& V = Vs[static_cast<size_t>(E.Vehicle)];
					LandKit::V3 Deck, Way;
					Core.FuelBall(At_, V.SocketNow("engine", Deck, Way) ? Vec(Deck.X, Deck.Y, Deck.Z) : At, V.Look().Kind == "carrier" ? 6.0 : 8.0, Vec(V.Velocity.X / Life, V.Velocity.Y / Life, V.Velocity.Z / Life));
				}
				if (Holds("flame_jet"))
				{
					Core.CookOff(At_, At, Up, 0.8, 1, 0.2, 0.5, -1.0, E.Key);
					continue;
				}
				if (bHers && !Holds("magazine") && !Holds("brew") && !Holds("cook") && (Holds("fire") || Holds("burn") || Holds("smoke")))
				{
					if (Is == "smoke_burst") Core.Steam(At_, E.Key + 100000, At, Vec(0, 0, 1), 0.7, 5.0, "smoke");
					continue;
				}
				if (Holds("brew") || Holds("cook") || Holds("magazine")) Core.CookOff(At_, At, Up, 1.0, 8, 5.0, 2.5, -1.0, E.Key);
				else if (Holds("knocked") || Holds("knock_out") || Holds("hatch_blown")) Core.CookOff(At_, At, Up, 0.8, 3, 2.5, 0.0, -1.0, E.Key);
			}
			Kit.Events.clear();
			for (size_t I = 0; I < Vs.size(); ++I)
			{
				const LandKit::Vehicle& V = Vs[I];
				if (V.Died < 0.0 || Now < V.Died) continue;
				LandBurn::Director::Her& L = PlanOf(I);
				const double Gone = (Now - V.Died) * Life;
				while (L.Next < L.Story.Calls.size() && L.Story.Calls[L.Next].At <= Gone)
				{
					const LandBurn::Call& C = L.Story.Calls[L.Next++];
					LandKit::V3 Spot, Way;
					Vec At(V.Root.At.X, V.Root.At.Y, V.Root.At.Z + 0.8), Up(0, 0, 1);
					if (V.SocketNow(C.Socket, Spot, Way) || V.SocketNow("engine", Spot, Way))
					{
						At = Vec(Spot.X, Spot.Y, Spot.Z);
						const Vec W(Way.X, Way.Y, Way.Z);
						if (W.Length() > 0.01) Up = W.Unit();
					}
					const int Id = LandBurn::Director::IdOf(I, C.Slot);
					switch (C.What)
					{
					case LandBurn::Do::Fire: Core.Burn(At_, At, C.Across, C.Seconds, Id); break;
					case LandBurn::Do::Vent: Core.Vent(At_, At, C.Across, C.Seconds, Id); break;
					case LandBurn::Do::Cook: Core.CookOff(At_, At, Up, C.Across, C.Pops, C.Over, C.Jet, -1.0, Id); break;
					case LandBurn::Do::Wisp: Core.Steam(At_, Id, At, Up, C.Across, C.Seconds, C.Kind.c_str()); break;
					}
				}
			}
		}
	};
}
