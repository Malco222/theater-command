// The film maker's hooks with the war beyond the field in them (Battle/LandFront, the row "farfront") and the smoke that
// gathers over a long fight (Battle/LandPall, the row "battlesmoke") and the fields that burn (Battle/LandGrassFire, the row
// "fieldfires"), the very cards the game lays (Battle/LandVeil) as its
// paint M_LandVeil draws them: HOOKS=Tools/land_film/film_war.cpp Tools/land_film/run.sh ...
// LAND_WAR_WITHOUT="front,pall,fires" leaves them out, LAND_FRONT_SEED=3 lays another front, LAND_WAR_SAY=1 tells the banks.
#include "film_cards.h"
#include "Battle/LandVeil.h"

#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace LandFilm
{
	namespace
	{
		std::vector<LandFront::Piece> Front;
		bool bMade = false;

		bool Wanted(const char* Part)
		{
			const char* Out = std::getenv("LAND_WAR_WITHOUT");
			return !Out || !std::strstr(Out, Part);
		}

		Card Shown(const LandVeil::Card& Is, const Moment& M)
		{
			Card C;
			C.At = { Is.X, Is.Y, Is.Z };
			C.HalfWide = Is.HalfWide;
			C.HalfHigh = Is.HalfHigh;
			C.bUpright = Is.bUpright;
			C.Roll = Is.Roll;
			C.bFlip = Is.bFlip;
			C.Of = Is.Of == LandVeil::Show::Flame ? Sheet::SeaFire : Is.Of == LandVeil::Show::Plume ? Sheet::Plume : Is.Of == LandVeil::Show::Smoke ? Sheet::Smoke : Is.Of == LandVeil::Show::Burst ? Sheet::Burst : Sheet::Puff;
			C.Picture = Is.Picture;
			C.Side = Is.Side;
			C.Above = Is.Above;
			C.Worn = Is.Worn;
			C.Soft = 2.0;
			C.bLit = false;
			C.bHaze = false;
			C.Alpha = Is.Alpha;
			C.Contact = LandVeil::Contact;
			C.Foot = Is.Of == LandVeil::Show::Burst ? LandVeil::BurstFoot : 0.0;
			C.From = Is.From;
			C.To = Is.To;
			C.NearGone = 0.6;
			C.NearWhole = 4.0;
			C.bBand = Is.bBand;
			for (int K = 0; K < 4 && Is.bBand; ++K)
			{
				C.Corner[K] = { Is.At[K][0], Is.At[K][1], Is.At[K][2] };
				C.Down[K] = Is.Spot[K];
				C.Sides[K] = Is.Sides[K];
				C.Aboves[K] = Is.Aboves[K];
				C.Worns[K] = Is.Worns[K];
				C.Alphas[K] = Is.Alphas[K];
			}
			if (Is.Of == LandVeil::Show::Flame)
			{
				// (its own light; the film maker's fires are three times their picture already)
				C.Contact = LandVeil::FlameContact;
				C.Tips = LandVeil::FlameTips;
				C.Rims = LandVeil::FlameSides;
				C.SootFrom = LandVeil::FlameSoot;
				C.SootTo = LandVeil::FlameWhole;
				C.SootLeft = LandVeil::SootLeft;
				C.Paint = { Is.Ink[0] * LandVeil::FlameGain / 3.0, Is.Ink[1] * LandVeil::FlameGain / 3.0, Is.Ink[2] * LandVeil::FlameGain / 3.0 };
				return C;
			}
			const P3 Ink{ Is.Ink[0] * M.Haze.X, Is.Ink[1] * M.Haze.Y, Is.Ink[2] * M.Haze.Z };
			const double Dim = Is.bBand ? 0.25 * (Is.Dims[0] + Is.Dims[1] + Is.Dims[2] + Is.Dims[3]) : 1.0; // (a stretch's four are much alike)
			const double Lamp = Is.Of == LandVeil::Show::Soft ? 1.0 : Dim * LandVeil::Lamp, Open = Is.Of == LandVeil::Show::Soft ? 0.0 : Dim * LandVeil::Open;
			C.Paint = { Lamp * Ink.X, Lamp * Ink.Y, Lamp * Ink.Z };
			C.InShade = { Open * Ink.X, Open * Ink.Y, Open * Ink.Z };
			return C;
		}
	}

	void Cards(const Moment& M, std::vector<Card>& Out)
	{
		LandVeil::View V;
		V.X = M.Eye.X;
		V.Y = M.Eye.Y;
		V.Z = M.Eye.Z;
		V.Sight = M.Sight;
		V.SunX = M.Sun.X;
		V.SunY = M.Sun.Y;
		V.SunZ = M.Sun.Z;
		V.Lens = 2.0 * std::atan(M.TanHalf * M.High / std::max(1, M.Wide)) * 180.0 / 3.14159265358979;
		LandVeil::Card Is;
		if (Wanted("front"))
		{
			if (!bMade)
			{
				bMade = true;
				LandFront::Settings S;
				S.Wide = M.FieldWide;
				S.Deep = M.FieldDeep;
				S.WindX = M.Wind.X;
				S.WindY = M.Wind.Y;
				S.SunX = M.Sun.X;
				S.SunY = M.Sun.Y;
				S.SunZ = M.Sun.Z;
				S.Dark = M.Dark;
				S.Ground = M.GroundAt;
				if (const char* Seed = std::getenv("LAND_FRONT_SEED")) S.Seed = static_cast<uint32_t>(std::atoi(Seed));
				Front = LandFront::Make(S);
				if (std::getenv("LAND_WAR_SAY"))
					for (const LandFront::Piece& P : Front)
						if (P.Of == LandFront::Kind::Burst) std::printf("  far shells fall about %.0f %.0f, %.0f m from the middle\n", P.X, P.Y, P.Away);
			}
			for (const LandFront::Piece& P : Front)
				if (LandVeil::OfPiece(P, M.Life, V, Is)) Out.push_back(Shown(Is, M));
		}
		if (M.Fields && Wanted("fires"))
		{
			std::vector<LandVeil::Card> Burn;
			M.Fields->Cards(V, Burn);
			for (const LandVeil::Card& C : Burn) Out.push_back(Shown(C, M));
			if (std::getenv("LAND_WAR_SAY")) std::printf("fires at %.1f: %d lit, %d squares burn, %d burnt, %zu cards\n", M.T, M.Fields->Lit(), M.Fields->Burning(), M.Fields->Burnt(), Burn.size());
		}
		if (M.Pall && Wanted("pall"))
		{
			if (std::getenv("LAND_WAR_SAY")) std::printf("pall at %.1f: %.1f in all, haze by %.2f\n", M.T, M.Pall->Total(), M.Pall->Haze());
			if (std::getenv("LAND_WAR_SAY"))
				for (const LandPall::Bank& B : M.Pall->Banks())
					if (B.Alpha >= 0.004) std::printf("  %7.0f %7.0f  %3.0f x %2.0f m  hides %.2f  black %.2f\n", B.X, B.Y, B.HalfWide, B.HalfHigh, B.Alpha, B.Black);
			std::vector<LandVeil::Card> Lying;
			LandVeil::PallCards(*M.Pall, [](const void* Of, double X, double Y) { const Moment& Now = *static_cast<const Moment*>(Of); return Now.GroundAt ? Now.GroundAt(X, Y) : 0.0; }, &M, V, Lying);
			for (const LandVeil::Card& C : Lying) Out.push_back(Shown(C, M));
		}
	}

	double Haze(const Moment& M) { return M.Pall && Wanted("pall") ? M.Pall->Haze() : 1.0; }
}
