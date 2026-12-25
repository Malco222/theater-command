// The film maker's hooks with the war beyond the field in them (Battle/LandFront, the row "farfront"), drawn as the game's
// M_LandFront draws it: HOOKS=Tools/land_film/film_war.cpp Tools/land_film/run.sh ...
#include "film_cards.h"
#include "Battle/LandFront.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace LandFilm
{
	namespace
	{
		std::vector<LandFront::Piece> Front;
		bool bMade = false;

		/** LAND_WAR_WITHOUT="front,pall" leaves them out. */
		bool Wanted(const char* Part)
		{
			const char* Out = std::getenv("LAND_WAR_WITHOUT");
			return !Out || !std::strstr(Out, Part);
		}
	}

	void Cards(const Moment& M, std::vector<Card>& Out)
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
		}
		for (const LandFront::Piece& P : Front)
		{
			if (!Wanted("front")) break;
			const LandFront::Seen Is = LandFront::At(P, M.Life, M.Eye.X, M.Eye.Y, M.Sight);
			if (!Is.bShown) continue;
			Card C;
			C.At = { Is.X, Is.Y, Is.Z };
			C.HalfWide = Is.HalfWide;
			C.HalfHigh = Is.HalfHigh;
			C.Roll = P.Roll;
			C.bHaze = false;
			C.bLit = false;
			C.Alpha = Is.Alpha;
			C.Contact = 12.0;
			C.Side = P.Side;
			C.Above = P.Above;
			C.Picture = Is.Picture;
			C.Worn = Is.Worn;
			const P3 Ink{ P.Ink[0] * M.Haze.X, P.Ink[1] * M.Haze.Y, P.Ink[2] * M.Haze.Z };
			if (P.Of == LandFront::Kind::Smoke || P.Of == LandFront::Kind::Burst)
			{
				const bool bBurst = P.Of == LandFront::Kind::Burst;
				C.Of = bBurst ? Sheet::Burst : Sheet::Smoke;
				C.bUpright = bBurst;
				C.Foot = bBurst ? LandFront::BurstFoot : 0.0;
				C.Paint = { 0.9 * Ink.X, 0.9 * Ink.Y, 0.9 * Ink.Z };
				C.InShade = { 0.6 * Ink.X, 0.6 * Ink.Y, 0.6 * Ink.Z };
			}
			else
			{
				C.Soft = P.Of == LandFront::Kind::Bank ? 1.3 : 2.0;
				C.Paint = Ink;
			}
			Out.push_back(C);
		}
		if (!M.Pall || !Wanted("pall")) return;
		if (std::getenv("LAND_WAR_SAY"))
		{
			std::printf("pall at %.1f: %.1f in all, haze by %.2f\n", M.T, M.Pall->Total(), M.Pall->Haze());
			for (const LandPall::Bank& B : M.Pall->Banks())
				if (B.Alpha >= 0.004) std::printf("  %7.0f %7.0f  %3.0f x %2.0f m  hides %.2f  black %.2f\n", B.X, B.Y, B.HalfWide, B.HalfHigh, B.Alpha, B.Black);
		}
		for (const LandPall::Bank& B : M.Pall->Banks())
		{
			if (B.Alpha < 0.004) continue;
			Card C;
			const double Ground = M.GroundAt ? M.GroundAt(B.X, B.Y) : 0.0;
			C.At = { B.X, B.Y, Ground + 0.62 * B.HalfHigh };
			C.HalfWide = B.HalfWide;
			C.HalfHigh = B.HalfHigh;
			C.bUpright = true;
			C.bFlip = B.bFlip;
			C.Of = Sheet::Smoke;
			C.Picture = B.Picture;
			C.Worn = 0.15;
			C.Above = 0.6;
			const double K = 1.0 - 0.75 * B.Black;
			C.Paint = { 0.200 * K, 0.185 * K, 0.165 * K };
			C.Alpha = B.Alpha;
			C.Contact = 14.0;
			C.NearGone = LandPall::Pall::NearGone;
			C.NearWhole = LandPall::Pall::NearWhole;
			Out.push_back(C);
		}
	}

	double Haze(const Moment& M) { return M.Pall && Wanted("pall") ? M.Pall->Haze() : 1.0; }
}
