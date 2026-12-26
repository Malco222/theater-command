// The guns round a target on land, their bursts, and the bomb run filmed with the lead's box behind her (AIR-SCENE.md items
// 169 and 170, 24 December 2026; Brian: "Make this the new go forward standard on all graphicw"). On the MacBook Air the
// half minute of the bomb run over Bremen was one B-17 alone on an empty sky, and a burst near the eye a soft grey blur.
//
// It plays recorded raids through the code the game runs, as AAirBattle::Tick plays them (the clock at x1 with the slower
// pace), once as they were and once with Show::SetFlakField and BombEye::SetCrowd, and lays the bursts in the effects kit
// the air battle draws them with. It holds:
//   A. the batteries alone (Battle/AirFlakField.h): salvos of four, each of an aimed battery's nearer the box, the barrage
//      ahead of it, the fire thicker the nearer the target and dying away behind;
//   B. a raid: every flight, hit and effect as without it; no burst in an aircraft, at the eye or in the ground; no more
//      hanging than its bound; none over a fleet, and none without the ships' cheap far bursts;
//   C. the run's picture: the lead whole and never hidden, more of her box in it than before, from her lit side, no bomber through the eye,
//      no jump; without SetCrowd the eye as it was;
//   D. a burst of the filmed smoke: black within half a second, swelling, thinning, gone within a minute; and without a
//      filmed fire, or without its recipe, every puff to the byte as before; a whole raid's in a third of the kit's room.
//
// Usage: air_flak_field_test <Content/Effects> <recording.json> ...
//        air_flak_field_test --source <Source/TheaterCommand>: the scene's side, read from its source.
// Exit 1 on a failure.

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirFlakField.h"
#include "Battle/AirGround.h"
#include "Battle/AirLand.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"
#include "Battle/LandJson.h"
#include "Effects/TheaterFxCore.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using Vec = AirShow::Vec;
	using FxVec = TheaterFx::Vec;
	constexpr double Pi = 3.14159265358979323846;

	int Failures = 0;

	void Check(bool bOk, const std::string& What, const std::string& Found)
	{
		std::printf("  %s: %s (%s)\n", bOk ? "pass" : "FAIL", What.c_str(), Found.c_str());
		Failures += bOk ? 0 : 1;
	}

	template <typename... T>
	std::string Said(const char* Form, T... V)
	{
		char B[400];
		std::snprintf(B, sizeof B, Form, V...);
		return B;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream S;
		S << In.rdbuf();
		Out = S.str();
		return true;
	}

	size_t Count(const std::string& Text, const std::string& What)
	{
		size_t N = 0;
		for (size_t I = Text.find(What); I != std::string::npos; I = Text.find(What, I + What.size())) ++N;
		return N;
	}

	double Len(const Vec& V) { return std::sqrt(V.Dot(V)); }

	/** Where a point falls in a picture 16 by 9 through a lens Lens degrees across: -1 to 1 across and up inside it. */
	bool InPicture(const AirDesk::BombEye::Shot& Shot, const Vec& P, double& X, double& Y, double& Z)
	{
		Vec F = Shot.Look - Shot.Eye;
		F = F * (1.0 / std::max(1e-6, Len(F)));
		Vec R(F.Y, -F.X, 0.0);
		R = R * (1.0 / std::max(1e-6, Len(R)));
		const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X), D = P - Shot.Eye;
		const double Tan = std::tan(0.5 * Shot.Lens * Pi / 180.0);
		Z = D.Dot(F);
		if (Z <= 0.0) return false;
		X = D.Dot(R) / (Z * Tan);
		Y = D.Dot(U) / (Z * Tan * 9.0 / 16.0);
		return std::fabs(X) <= 1.0 && std::fabs(Y) <= 1.0;
	}

	/** The kit's recipe out of the game's own files, each laid over the ones before it as FBattleEffects::LayOver does. */
	class JsonRecipe : public TheaterFx::Recipe
	{
	public:
		bool Lay(const std::string& Path)
		{
			std::string Text, Why;
			LandJson::Json J;
			if (!LandJson::ReadFile(Path, Text) || !LandJson::Parse(Text, J, Why)) return false;
			Walk(J, "");
			return true;
		}
		bool Find(const char* Path, double& Out) const override
		{
			const auto I = Numbers.find(Path);
			if (I == Numbers.end()) return false;
			Out = I->second;
			return true;
		}
		bool FindWord(const char* Path, std::string& Out) const override
		{
			const auto I = Words.find(Path);
			if (I == Words.end()) return false;
			Out = I->second;
			return true;
		}

	private:
		void Walk(const LandJson::Json& J, const std::string& Path)
		{
			using Type = LandJson::Json::Type;
			const auto Under = [&Path](const std::string& Key) { return Path.empty() ? Key : Path + "." + Key; };
			if (J.Kind == Type::Object)
			{
				for (size_t I = 0; I < J.Keys.size(); ++I) Walk(J.Values[I], Under(J.Keys[I]));
			}
			else if (J.Kind == Type::Array)
			{
				for (size_t I = 0; I < J.Items.size(); ++I) Walk(J.Items[I], Under(std::to_string(I)));
			}
			else if (J.Kind == Type::Number || J.Kind == Type::Bool) Numbers[Path] = J.Num();
			else if (J.Kind == Type::String) Words[Path] = J.Text;
		}
		std::map<std::string, double> Numbers;
		std::map<std::string, std::string> Words;
	};

	bool Recipe(const std::string& Effects, bool bFilmed, JsonRecipe& Out)
	{
		bool bRead = Out.Lay(Effects + "/battle-fx.json") && Out.Lay(Effects + "/battle-fx-air-flak.json") && Out.Lay(Effects + "/battle-fx-air-shipflak.json");
		return bRead && (!bFilmed || Out.Lay(Effects + "/battle-fx-air-flakfilm.json"));
	}

	void Begin(TheaterFx::Battle& Fx, const JsonRecipe& R, bool bFilm)
	{
		Fx.Setup(&R, +[](void*, double, double) { return 0.0; }, nullptr, 7);
		Fx.SetWind(FxVec(AirSky::Wind.X, AirSky::Wind.Y, 0.0));
		Fx.SetDrawBeyond(4000.0);
		Fx.SetSky(0.75, 0.78, 0.82);
		if (bFilm) Fx.SetFilmFires(false, true);
	}

	TheaterFx::Battle::View Eye(const FxVec& From, const FxVec& At, double Lens = 50.0)
	{
		TheaterFx::Battle::View V;
		V.Eye = From;
		V.Forward = (At - From).Unit();
		V.Right = V.Forward.Cross(FxVec(0.0, 0.0, 1.0)).Unit();
		V.Up = V.Right.Cross(V.Forward).Unit();
		V.HalfAcross = std::tan(0.5 * Lens * Pi / 180.0);
		V.HalfUp = V.HalfAcross * 9.0 / 16.0;
		V.PixelsPerRadian = 720.0 / V.HalfAcross;
		V.Sun = FxVec(0.5, -0.5, 0.55).Unit();
		return V;
	}

	void PartGuns()
	{
		std::printf("A. the batteries alone\n");
		// (straight over the target at 90 m/s from 14 km before it to 14 km behind)
		AirFlakField::Guns Guns(41);
		int All = 0, Ahead = 0, Behind = 0, Near = 0;
		double Farthest = 0.0;
		std::map<int, int> ByKm;
		const double Dt = 1.0 / 60.0;
		for (double Along = -14000.0; Along < 14000.0; Along += 90.0 * Dt)
		{
			AirFlakField::Box Box;
			Box.At = Vec(0.0, Along, 4500.0);
			Box.Way = Vec(0.0, 1.0, 0.0);
			Box.ToTarget = std::fabs(Along);
			Box.Reach = 12000.0;
			Guns.Step(Dt, Box, [&](const Vec& At)
			{
				++All;
				const double Before = At.Y - Along, Off = Len(At - Box.At);
				Ahead += Before > 200.0 ? 1 : 0;
				Behind += Before < -700.0 ? 1 : 0;
				Near += Off < 260.0 ? 1 : 0;
				Farthest = std::max(Farthest, Off);
				++ByKm[static_cast<int>(std::floor(Along / 1000.0))];
			});
		}
		const auto Between = [&ByKm](int From, int To) { int N = 0; for (int K = From; K < To; ++K) { const auto I = ByKm.find(K); N += I == ByKm.end() ? 0 : I->second; } return N; };
		Check(All > 600 && All < 2400, "a raid's worth of bursts", Said("%d", All));
		Check(Between(-14, -12) == 0 && Between(12, 14) == 0, "none out of the guns' reach", Said("%d before, %d behind", Between(-14, -12), Between(12, 14)));
		Check(Between(-4, 0) > 2 * Between(-12, -8), "thicker near the target than at the ring's edge", Said("%d in the last 4 km, %d in the first", Between(-4, 0), Between(-12, -8)));
		Check(Between(1, 5) < Between(-5, -1), "and dying away behind it", Said("%d against %d", Between(1, 5), Between(-5, -1)));
		Check(Ahead > All / 4 && Near > All / 8, "a barrage ahead of the box, and fire about it", Said("%d ahead, %d within 260 m, of %d", Ahead, Near, All));
		Check(Behind < All / 12 && Farthest < 3200.0, "and none thrown away behind it or far off", Said("%d behind, the farthest %.0f m off", Behind, Farthest));
	}

	/** One raid played, by the switches given: what is told of it, frame by frame, but for the field's own bursts. */
	struct Run
	{
		uint64_t Told = 1469598103934665603ull;
		int Field = 0, Hung = 0, InPlane = 0, AtEye = 0, InGround = 0, RunFrames = 0, LeadOut = 0, LeadHid = 0, Through = 0, NowDrawn = 0, MostDrawn = 0, OldBursts = 0;
		double Others = 0.0, Jump = 0.0, Lit = 0.0;
		uint64_t EyeTold = 1469598103934665603ull;
	};

	void Mix(uint64_t& Hash, const void* Data, size_t Bytes)
	{
		const unsigned char* P = static_cast<const unsigned char*>(Data);
		for (size_t I = 0; I < Bytes; ++I) Hash = (Hash ^ P[I]) * 1099511628211ull;
	}

	void Mix(uint64_t& Hash, const Vec& V)
	{
		const double D[3] = { V.X, V.Y, V.Z };
		Mix(Hash, D, sizeof D);
	}

	enum class EyeAt { Run, Beside, Fleet };

	/** With Beside the eye keeps to the bombers from first to last, 120 m before the first of them and looking back at them and their flak; else it
	    is the bomb run's while that is on. */
	bool Play(const AirFeed::Recording& Rec, bool bField, bool bCrowd, bool bShipFlak, EyeAt From, const JsonRecipe* Kit, Run& Out)
	{
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		// (every row of the ship list the air battle flies with)
		Show.SetSmooth(true);
		Show.SetBombRun(true);
		Show.SetBoxKeep(true);
		Show.SetBoxClose(true);
		Show.SetTightBox(true);
		Show.SetBoxApart(true);
		Show.SetEscortOver(true);
		Show.SetStragFall(true);
		Show.SetFallLooks(true);
		Show.SetFlakHits(true);
		Show.SetGoHome(true);
		Show.SetHitRun(true);
		Show.SetPressOn(true);
		Show.SetPassFire(true);
		Show.SetGunTrue(true);
		Show.SetEngineOut(true);
		Show.SetShipFlak(bShipFlak);
		Show.SetFlakField(bField);
		const std::shared_ptr<const AirGround::BoardLand> Land = Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		AirDesk::Desk Desk;
		Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
		AirDesk::Clock Clock;
		Clock.Speed = 1.0;
		Clock.SetRealPace(true);
		AirDesk::BombEye Watch;
		Watch.SetRide(true);
		Watch.SetCrowd(bCrowd);
		// (the raid's own sun, as AAirBattle::TowardSun has it)
		Vec Sun(0.5, -0.5, 0.55);
		if (Rec.Board.StageKey.empty() && std::isfinite(Rec.Board.Latitude)) AirLand::SunAt(Rec.Board.Latitude, Rec.Board.Month + 1, 12.5, Rec.Board.NorthX, Rec.Board.NorthY, Sun.X, Sun.Y, Sun.Z);
		Sun = Sun * (1.0 / std::max(1e-6, Len(Sun)));
		Watch.SetSun(Sun);
		TheaterFx::Battle Fx;
		if (Kit) Begin(Fx, *Kit, true);
		const double Scale = std::max(0.1, Rec.Board.Scale), Real = 1.0 / 30.0, EndT = Rec.Views.back().Head.T;
		double T = Rec.Views.front().Head.T;
		size_t Taken = 0;
		const auto TakeNext = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Desk.Take(F);
		};
		while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		Show.Effects.clear();
		Vec Was, WasLead, Wall, Look(0.0, 1.0, 0.0);
		int LeadWas = -1;
		int Frame = 0;
		while (T < EndT - 1e-9)
		{
			Clock.bStrike = Show.StrikeOn() || Watch.Stays();
			std::string Tag;
			const double Clocked = Clock.Step(Real, Desk.Head(), Scale, Tag);
			if (Clocked <= 0.0 && Desk.Head().bOver) break;
			T = std::min(EndT, T + Clocked);
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Desk.Reach(Show.Shown());
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				Mix(Out.Told, &P.Key, sizeof P.Key);
				Mix(Out.Told, P.At);
				const double Turned[3] = { P.Heading, P.Pitch, P.Bank };
				Mix(Out.Told, Turned, sizeof Turned);
			}
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind == AirShow::FxKind::Flak && Kit) Fx.AirFlak(Show.AirNow(), FxVec(E.At.X, E.At.Y, E.At.Z), E.What.c_str());
				if (E.Kind == AirShow::FxKind::Flak && E.Text == "field")
				{
					++Out.Field;
					for (const AirShow::PlaneOut& P : Show.Planes()) Out.InPlane += P.bShown && Len(P.At - E.At) < 1.2 * P.Span ? 1 : 0;
					Out.AtEye += Len(E.At - Show.Eye) < AirShow::Show::FieldEyeM - 1.0 ? 1 : 0;
					Out.InGround += E.At.Z < (Show.Ground ? Show.Ground(E.At.X, E.At.Y) : 0.0) + 99.0 ? 1 : 0;
					continue;
				}
				Out.OldBursts += E.Kind == AirShow::FxKind::Flak ? 1 : 0;
				if (E.Kind == AirShow::FxKind::Flak) Wall = Wall + (E.At - Wall) * (Out.OldBursts == 1 ? 1.0 : 0.05);
				Mix(Out.Told, &E.Kind, sizeof E.Kind);
				Mix(Out.Told, E.At);
				Mix(Out.Told, E.What.data(), E.What.size());
			}
			Show.Effects.clear();
			Watch.Watch(Show, Desk.MySideIndex());
			const AirDesk::BombEye::Shot& Shot = Watch.Now();
			const bool bRun = Shot.What == AirDesk::BombEye::Part::Run;
			if (From == EyeAt::Fleet)
			{
				// (1.6 km off the middle of the last bursts, the whole wall of the ships' fire in the picture)
				Show.Eye = Wall + Vec(-1100.0, -1100.0, -300.0);
				Look = Wall;
			}
			else if (From == EyeAt::Beside)
			{
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (P.bFighter || !P.bShown || P.bFalling) continue;
					const double H = P.Heading * Pi / 180.0;
					Show.Eye = P.At + Vec(120.0 * std::sin(H), 120.0 * std::cos(H), 20.0);
					Look = P.At;
					break;
				}
			}
			else if (Shot.What != AirDesk::BombEye::Part::None)
			{
				Show.Eye = Shot.Eye;
				Look = Shot.Look;
			}
			if (Kit && (bRun || ++Frame % 5 == 0))
			{
				const Vec &At = Show.Eye, &To = Look;
				Out.NowDrawn = Fx.Draw(Show.AirNow(), Eye(FxVec(At.X, At.Y, At.Z), FxVec(To.X, To.Y, To.Z)));
				Out.MostDrawn = std::max(Out.MostDrawn, Out.NowDrawn);
			}
			if (!bRun)
			{
				LeadWas = -1;
				continue;
			}
			++Out.RunFrames;
			Mix(Out.EyeTold, Shot.Eye);
			Mix(Out.EyeTold, Shot.Look);
			const AirShow::PlaneOut* Lead = nullptr;
			for (const AirShow::PlaneOut& P : Show.Planes()) if (P.Key == Shot.Plane) Lead = &P;
			if (!Lead) continue;
			// (the light on the flank that is seen: her own right or left, against the sun's side)
			const double H = Lead->Heading * Pi / 180.0, Flank = (Shot.Eye.X - Lead->At.X) * std::cos(H) - (Shot.Eye.Y - Lead->At.Y) * std::sin(H);
			Out.Lit += (Flank < 0.0 ? -1.0 : 1.0) * (Sun.X * std::cos(H) - Sun.Y * std::sin(H)) / std::max(1e-6, std::hypot(Sun.X, Sun.Y));
			double X = 0.0, Y = 0.0, Z = 0.0;
			Out.LeadOut += !InPicture(Shot, Lead->At, X, Y, Z) || std::fabs(X) > 0.72 || std::fabs(Y) > 0.72 ? 1 : 0;
			const double Tan = std::tan(0.5 * Shot.Lens * Pi / 180.0), HerX = X, HerY = Y, HerZ = Z, HerHalf = 0.5 * Lead->Span / (Z * Tan);
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (&P == Lead || !P.bShown || P.bFighter || P.Side != Lead->Side || P.bFalling) continue;
				Out.Through += Len(P.At - Shot.Eye) < 1.3 * P.Span ? 1 : 0;
				if (!InPicture(Shot, P.At, X, Y, Z)) continue;
				Out.Others += 1.0;
				const double Half = 0.5 * P.Span / (Z * Tan);
				Out.LeadHid += Z < HerZ && std::fabs(X - HerX) < 0.5 * (HerHalf + Half) && std::fabs(Y - HerY) < 0.2 * (HerHalf + Half) ? 1 : 0;
			}
			if (LeadWas == Lead->Key) Out.Jump = std::max(Out.Jump, Len((Shot.Eye - Lead->At) - (Was - WasLead)));
			LeadWas = Lead->Key;
			Was = Shot.Eye;
			WasLead = Lead->At;
		}
		Out.Hung = Show.FlakFieldHung();
		return true;
	}

	void PartRaid(const std::string& Path, const JsonRecipe& Painted, const JsonRecipe& Filmed)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error)) { Check(false, "a recording to read", Path); return; }
		const bool bFleet = !Rec.Views.empty() && !Rec.Views.front().Ships.empty();
		std::printf("B, C. %s%s\n", Rec.Key.c_str(), bFleet ? " (over ships)" : "");
		Run Was, Now, NoFar, Bare, Beside;
		Play(Rec, false, false, true, EyeAt::Run, nullptr, Was);
		Play(Rec, true, true, true, EyeAt::Run, &Filmed, Now);
		Play(Rec, false, false, true, EyeAt::Beside, nullptr, Bare);
		Play(Rec, true, false, true, EyeAt::Beside, &Filmed, Beside);
		Check(Bare.Told == Beside.Told, "every aircraft and every other effect as without it", Said("%d bursts of the battle's own", Now.OldBursts));
		if (bFleet)
		{
			Check(Now.Field == 0, "no land guns over a fleet", Said("%d", Now.Field));
			// (the ships' own guns lay up to 650 hanging bursts: filmed, they must not crowd the rest out of the kit)
			Run Old, Wall;
			Play(Rec, true, false, true, EyeAt::Fleet, &Painted, Old);
			Play(Rec, true, false, true, EyeAt::Fleet, &Filmed, Wall);
			Check(Beside.MostDrawn <= 2200 && Wall.MostDrawn <= 2200, "the ships' own flak, filmed, in the kit's 3,000 pieces with room to spare", Said("%d at most by an eye with the bombers, %d by one that has the whole wall before it, where the painted took %d", Beside.MostDrawn, Wall.MostDrawn, Old.MostDrawn));
			return;
		}
		Play(Rec, true, false, false, EyeAt::Run, nullptr, NoFar);
		Check(NoFar.Field == 0 && NoFar.EyeTold == Was.EyeTold, "without the row for the cheap far bursts none, and without SetCrowd the eye as it was", Said("%d", NoFar.Field));
		Check(Now.Field >= 500, "a sky of flak", Said("%d bursts", Now.Field));
		Check(Now.InPlane == 0 && Now.AtEye == 0 && Now.InGround == 0, "clear of every aircraft, of the eye and of the ground", Said("%d, %d, %d", Now.InPlane, Now.AtEye, Now.InGround));
		Check(Now.Hung <= AirShow::Show::FlakFieldMost, "no more hanging than its bound", Said("%d of %d", Now.Hung, AirShow::Show::FlakFieldMost));
		Check(Now.MostDrawn <= 1400 && Beside.MostDrawn <= 1400, "in half of the kit's 3,000 pieces", Said("%d at most by the run's eye, %d by one that stays with the bombers", Now.MostDrawn, Beside.MostDrawn));
		if (Was.RunFrames == 0) { std::printf("  (no bomb run to watch)\n"); return; }
		const double WasIn = Was.Others / Was.RunFrames, NowIn = Now.Others / std::max(1, Now.RunFrames);
		Check(NowIn >= WasIn + 0.5 || NowIn >= 3.5, "her box in the picture with her", Said("%.1f others, before %.1f", NowIn, WasIn));
		Check(Now.Lit / std::max(1, Now.RunFrames) > -0.2, "not from her shaded side", Said("%.2f of the sun on the flank that is seen; under 0 it is the dark one", Now.Lit / std::max(1, Now.RunFrames)));
		Check(Now.LeadOut == 0, "the lead in the picture's middle part throughout", Said("%d of %d frames not", Now.LeadOut, Now.RunFrames));
		Check(Now.LeadHid == 0, "no other before her", Said("%d frames", Now.LeadHid));
		Check(Now.Through == 0, "no bomber through the eye", Said("%d frames", Now.Through));
		Check(Now.Jump <= 1.5, "no jump: the eye moves about her a little at a time", Said("%.2f m in a frame at most", Now.Jump));
	}

	/** One burst drawn alone from Off metres: pieces, how wide, and how dark its thick pieces are. */
	struct Look
	{
		int Pieces = 0, Filmed = 0;
		double Wide = 0.0, Tone = 0.0, Thick = 0.0;
	};

	Look BurstAt(const JsonRecipe& R, const char* Kind, double Age, uint32_t Shift)
	{
		TheaterFx::Battle Fx;
		Begin(Fx, R, true);
		const FxVec At(1000.0 + 37.0 * Shift, 500.0, 4500.0), From = At - FxVec(0.0, 160.0, 0.0);
		Fx.Draw(0.0, Eye(From, At));
		Fx.AirFlak(1.0, At, Kind);
		Look L;
		for (double T = 1.0; T <= 1.0 + Age; T += 1.0 / 30.0) L.Pieces = Fx.Draw(T, Eye(From, At));
		double Least = 1e9, Most = -1e9, Ink = 0.0;
		const int Per = Fx.PerPuff();
		for (int I = 0; I < L.Pieces; ++I)
		{
			const bool bFilm = Fx.Films().size() >= static_cast<size_t>(I + 1) * TheaterFx::Battle::FilmTold && std::lround(Fx.Films()[static_cast<size_t>(I) * TheaterFx::Battle::FilmTold]) == 2;
			L.Filmed += bFilm ? 1 : 0;
			const size_t C = static_cast<size_t>(I * Per) * 4;
			const double A = Fx.Colours()[C + 3] / 255.0;
			Ink += A;
			L.Tone += A * (0.3 * Fx.Colours()[C] + 0.59 * Fx.Colours()[C + 1] + 0.11 * Fx.Colours()[C + 2]) / 255.0;
			L.Thick = std::max(L.Thick, A);
			for (int K = 0; K < Per; ++K)
			{
				const double X = Fx.Points()[static_cast<size_t>(I * Per + K)].X;
				Least = std::min(Least, X);
				Most = std::max(Most, X);
			}
		}
		L.Tone /= std::max(1e-6, Ink);
		L.Wide = L.Pieces > 0 ? Most - Least : 0.0;
		return L;
	}

	uint64_t Laid(const JsonRecipe& R, bool bFilm)
	{
		TheaterFx::Battle Fx;
		Begin(Fx, R, bFilm);
		uint64_t Hash = 1469598103934665603ull;
		const char* const Kinds[] = { "heavy", "medium", "light", "ship_heavy", "heavy_far", "ship_speck" };
		for (int F = 0; F < 400; ++F)
		{
			const double T = F / 30.0;
			if (F % 9 == 0) Fx.AirFlak(T, FxVec(40.0 * (F % 7) - 120.0, 500.0 + 3.0 * F, 3000.0 + F % 50), Kinds[(F / 9) % 6]);
			const int N = Fx.Draw(T, Eye(FxVec(0.0, 0.0, 3000.0), FxVec(0.0, 600.0, 3000.0)));
			Mix(Hash, &N, sizeof N);
			Mix(Hash, Fx.Points().data(), static_cast<size_t>(N * Fx.PerPuff()) * sizeof(FxVec));
			Mix(Hash, Fx.Colours().data(), static_cast<size_t>(N * Fx.PerPuff()) * 4);
		}
		return Hash;
	}

	void PartBurst(const JsonRecipe& Painted, const JsonRecipe& Filmed)
	{
		std::printf("D. a burst of the filmed smoke\n");
		double Tone = 0.0, Wide[4] = {}, Thick = 0.0;
		int Most = 0, NotFilmed = 0, Left = 0;
		constexpr uint32_t Many = 12;
		for (uint32_t K = 0; K < Many; ++K)
		{
			const Look Half = BurstAt(Filmed, "heavy", 0.6, K), Five = BurstAt(Filmed, "heavy", 5.0, K), Dozen = BurstAt(Filmed, "heavy", 12.0, K);
			Tone += Half.Tone / Many;
			Most = std::max(Most, Half.Pieces);
			NotFilmed += Half.Pieces - Half.Filmed;
			Wide[0] += BurstAt(Filmed, "heavy", 0.07, K).Wide / Many;
			Wide[1] += Half.Wide / Many;
			Wide[2] += Five.Wide / Many;
			Wide[3] += Dozen.Wide / Many;
			Left += BurstAt(Filmed, "heavy", 60.0, K).Pieces;
			Thick = std::max(Thick, BurstAt(Filmed, "heavy", 30.0, K).Thick);
		}
		Check(NotFilmed == 0 && Most <= 11, "all of it billows, eleven at most", Said("%d painted, %d at most", NotFilmed, Most));
		Check(Tone < 0.32, "black within half a second", Said("%.2f of white as written", Tone));
		Check(Wide[1] > 12.0 && Wide[1] < 40.0 && Wide[0] < Wide[1] && Wide[1] < Wide[2] && Wide[2] < Wide[3], "a small hard knot that swells", Said("%.0f, %.0f, %.0f and %.0f m wide at 0.1, 0.6, 5 and 12 s", Wide[0], Wide[1], Wide[2], Wide[3]));
		Check(Left == 0, "gone within a minute", Said("%d pieces", Left));
		const Look Far = BurstAt(Filmed, "heavy_far", 3.0, 3), Speck = BurstAt(Filmed, "ship_speck", 3.0, 3);
		Check(Far.Pieces <= 4 && Speck.Pieces <= 2 && Far.Filmed == Far.Pieces && Speck.Filmed == Speck.Pieces, "the far ones cheap, and billows too, for the raid flies on into them", Said("%d and %d pieces", Far.Pieces, Speck.Pieces));
		Check(Laid(Painted, false) == Laid(Filmed, false), "without a filmed fire every puff to the byte as before", "");
		Check(Laid(Painted, true) == Laid(Painted, false), "and without the recipe", "");
	}

	int Source(const std::string& Root)
	{
		std::string Battle;
		if (!ReadText(Root + "/Battle/AirBattle.cpp", Battle)) { std::printf("FAIL: no source at %s\n", Root.c_str()); return 1; }
		std::printf("the scene's side\n");
		Check(Count(Battle, "S.Show.SetFlakField(S.bShipFlak && !S.Board.bNight && !FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirOldFlakField\")));") == 1, "the field with the ships' row, by day, and -TheaterAirOldFlakField", "");
		Check(Count(Battle, "\tShipFlakRead(S);") == 2, "read as a battle opens, a recording's and the player's own", "");
		Check(Count(Battle, "S.BombEye.SetCrowd(S.bBombEye && !FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirOldBombRun\")));") == 1, "the run's eye, and -TheaterAirOldBombRun", "");
		const size_t Rows = Battle.find("auto LayRows = "), Flak = Battle.find("Kit.LayOver(TEXT(\"battle-fx-air-flak.json\"));", Rows), Ship = Battle.find("Kit.LayOver(TEXT(\"battle-fx-air-shipflak.json\"));", Rows),
			Film = Battle.find("Kit.LayOver(TEXT(\"battle-fx-air-flakfilm.json\"));", Rows), Laid = Battle.find("LayRows(*Effects);", Rows);
		Check(Rows != std::string::npos && Flak < Ship && Ship < Film && Film < Laid && Laid != std::string::npos && Count(Battle, "TEXT(\"TheaterAirOldFlakPuffs\")") == 1, "the bursts laid over both kits, after the rows whose kinds they film; -TheaterAirOldFlakPuffs", "");
		const size_t Tick = Battle.find("void AAirBattle::Tick(float DeltaSeconds)"), Eyed = Battle.find("S.Show.Eye = ", Tick);
		Check(Count(Battle, "\t\tS.BombEye.SetSun(AirShow::Vec(S.SkyPlace.Sun.X, S.SkyPlace.Sun.Y, S.SkyPlace.Sun.Z));\n\t\tS.BombEye.Watch(") == 1, "the run's eye told where the sun is", "");
		Check(Eyed != std::string::npos, "the show told where the eye is", "");
		return Failures ? 1 : 0;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source") return Source(Argv[2]);
	if (Argc < 2) { std::printf("usage: air_flak_field_test <Content/Effects> <recording.json> ...\n"); return 1; }
	JsonRecipe Painted, Filmed;
	if (!Recipe(Argv[1], false, Painted) || !Recipe(Argv[1], true, Filmed)) { std::printf("FAIL: no recipes in %s\n", Argv[1]); return 1; }
	PartGuns();
	PartBurst(Painted, Filmed);
	for (int I = 2; I < Argc; ++I) PartRaid(Argv[I], Painted, Filmed);
	std::printf("%d failed\n", Failures);
	return Failures ? 1 : 0;
}
