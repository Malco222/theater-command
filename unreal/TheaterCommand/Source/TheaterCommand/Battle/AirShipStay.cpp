#include "Battle/AirShipStay.h"

#include "Battle/AirDesk.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace AirShipStay
{
	namespace
	{
		using Vec = AirShow::Vec;
		constexpr double Pi = 3.14159265358979323846;

		/** How many degrees either side of straight down wind her smoke is taken to fill. */
		constexpr double SmokeDeg = 55.0;

		std::string KindOf(const std::string& Class)
		{
			if (Class == "bb") return "battleship";
			if (Class == "cv") return "aircraft carrier";
			if (Class == "ca") return "cruiser";
			if (Class == "dd") return "destroyer";
			if (Class == "ss") return "submarine";
			if (Class == "mv") return "merchant ship";
			return "ship";
		}
	}

	const AirShow::Ship* ShipOf(const AirShow::Show& Show, int Key)
	{
		const int Id = IdOf(Key);
		for (const AirShow::Ship& S : Show.Ships())
		{
			if (Id >= 0 && S.Id == Id) return &S;
		}
		return nullptr;
	}

	int ShipAt(const std::vector<Hull>& Hulls, double X, double Y)
	{
		int Best = -1;
		double BestShare = 1e300, BestDepth = 1e300;
		for (const Hull& H : Hulls)
		{
			if (H.Id < 0 || !(H.Depth > 0.0) || !std::isfinite(H.BowX + H.BowY + H.SternX + H.SternY)) continue;
			// (as far as the pixel lies from the line from her bow to her stern)
			const double Dx = H.SternX - H.BowX, Dy = H.SternY - H.BowY, Long = Dx * Dx + Dy * Dy;
			const double Along = Long > 0.0 ? std::clamp(((X - H.BowX) * Dx + (Y - H.BowY) * Dy) / Long, 0.0, 1.0) : 0.0;
			const double Share = std::hypot(X - H.BowX - Dx * Along, Y - H.BowY - Dy * Along) / std::max(H.About, PickLeast);
			if (Share > 1.0) continue;
			if (Share < BestShare - 0.1 || (Share <= BestShare + 0.1 && H.Depth < BestDepth))
			{
				Best = H.Id;
				BestShare = std::min(Share, BestShare);
				BestDepth = H.Depth;
			}
		}
		return Best;
	}

	FreeEye::Settings Boom(double Aspect)
	{
		FreeEye::Settings Set;
		Set.ArmNear = BoomNear;
		Set.ArmFar = BoomFar;
		// (the sea is under her: looked up at from the waterline, and no lower)
		Set.TiltLeast = -4.0;
		Set.FovNear = Set.FovFar = AirDesk::LockFov(AirDesk::LockLens, Aspect);
		Set.FloorClear = OverSea;
		// (a ship is heavy and so is the eye about her: a slower swing than about an aircraft)
		Set.TurnFastest = 85.0;
		Set.TurnPush = 280.0;
		// (a fleet is kilometres across: the eye goes to her in one movement from the strategy camera, however far; from
		// close by one ship to another across the fleet it is a cut, as it would skim the sea for ten seconds)
		Set.CutBeyond = 60000.0;
		Set.GlideLongest = 6.0;
		return Set;
	}

	FreeEye::Vec Middle(const AirShow::Ship& Her)
	{
		return FreeEye::Vec{ Her.At.X, Her.At.Y, std::max(Her.At.Z, 0.0) + High * Her.Long };
	}

	double Arm(const AirShow::Ship& Her)
	{
		return std::max(ArmLongs * Her.Long, ArmLeast);
	}

	FreeEye::Vec LooksAt(const AirShow::Ship& Her, const FreeEye::Vec& Eye, const FreeEye::Vec& Way)
	{
		const FreeEye::Vec On = Way.Unit(), At = Middle(Her);
		const double Off = std::clamp((At - Eye).Length(), BoomNear, BoomFar);
		const double Down = On.Z < -1e-3 ? (Eye.Z - At.Z) / -On.Z : Off;
		return Eye + On * std::clamp(std::min(Down, 1.3 * Off), BoomNear, BoomFar);
	}

	double Clear(const AirShow::Ship& Her, double Heading, double Tilt)
	{
		// (an egg about her: OffEnds past her bow and stern, OffSide off her sides, and clear of her masts)
		const double Ends = 0.5 * Her.Long + OffEnds, Side = 0.5 * Her.Beam + OffSide, Top = 0.17 * Her.Long + 0.6 * OffSide;
		const double Off = Heading - Her.Face, Flat = std::cos(Tilt);
		return 1.0 / std::sqrt(std::pow(Flat * std::cos(Off) / Ends, 2.0) + std::pow(Flat * std::sin(Off) / Side, 2.0) + std::pow(std::sin(Tilt) / Top, 2.0));
	}

	double KeptOff(const AirShow::Ship& Her, const FreeEye::Eye& Eye)
	{
		double Off = 0.0;
		for (const double Ahead : { -0.65, 0.0, 0.65 })
		{
			Off = std::max({ Off, Clear(Her, Eye.Heading() + Ahead, Eye.Tilt()), Clear(Her, Eye.WantHeading() + Ahead, Eye.WantTilt()) });
		}
		return Off;
	}

	int Hidden(const AirShow::Show& Show, const AirShow::Ship& Her, const Vec& Way, double Off, double Tilt)
	{
		const double Rise = std::tan(Tilt), Foot = High * Her.Long;
		int Out = 0;
		for (const AirShow::Ship& O : Show.Ships())
		{
			if (O.Id == Her.Id) continue;
			// (how far out along the sight she lies, how far off it as her hull lies, and how high the sight is there: it
			// goes over a ship moored alongside where it is over her funnels)
			const Vec To = O.At - Her.At;
			const double Along = To.Dot(Way);
			if (Along <= 0.0 || Along >= Off) continue;
			const double Aside = std::sqrt(std::max(0.0, To.X * To.X + To.Y * To.Y - Along * Along));
			const double Lies = std::fabs(std::sin(O.Face) * Way.Y - std::cos(O.Face) * Way.X); // (1: across the sight)
			const double Wide = 0.5 * (O.Long * Lies + O.Beam) + 0.25 * Her.Long;
			Out += Aside < Wide && Foot + Along * Rise < 0.13 * O.Long ? 1 : 0;
		}
		if (Show.Ground)
		{
			for (const double Share : { 0.2, 0.4, 0.6, 0.8, 1.0 })
			{
				const Vec On = Her.At + Way * (Off * Share);
				Out += Show.Ground(On.X, On.Y) > Foot + Off * Share * Rise - 6.0 ? 1 : 0;
			}
		}
		return Out;
	}

	View ViewOf(const AirShow::Show& Show, const AirShow::Ship& Her, const Vec& Eye, const Vec& Sun, const Vec& Wind)
	{
		const auto Level = [](const Vec& Of) {
			const double F = std::hypot(Of.X, Of.Y);
			return F > 1e-6 ? Vec(Of.X / F, Of.Y / F, 0.0) : Vec();
		};
		const Vec From = Level(Eye - Her.At), Light = Level(Sun), Lee = Level(Wind);
		const double Smoke = std::cos(SmokeDeg * Pi / 180.0);
		double Best = -1e300;
		View Out;
		for (const double Down : { LookDown * Pi / 180.0, LookOver * Pi / 180.0 })
		{
			for (int K = 0; K < 48; ++K)
			{
				const double Bearing = K * Pi / 24.0;
				const Vec Way(std::sin(Bearing), std::cos(Bearing), 0.0); // (from her to the eye)
				const double Across = std::fabs(std::sin(Bearing - Her.Face)), Blown = Way.Dot(Lee);
				double Worth = 1.6 * std::min(1.0, Across / 0.7) + 0.9 * Way.Dot(From) + 0.3 * Way.Dot(Light);
				Worth -= Blown > Smoke ? 1.5 + 4.0 * (Blown - Smoke) / (1.0 - Smoke) : 0.0;
				Worth -= 2.0 * Hidden(Show, Her, Way, Arm(Her) * std::cos(Down), Down) + (Down > 0.4 ? 0.4 : 0.0);
				if (Worth > Best)
				{
					Best = Worth;
					Out = View{ Bearing + Pi, Down };
				}
			}
		}
		return Out;
	}

	std::string Words(const AirShow::Ship& Her, int Seen, const std::string& Join)
	{
		std::string Out = KindOf(Her.Class);
		if (Her.Name.empty())
		{
			Out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(Out[0])));
		}
		else
		{
			Out = Her.Name + Join + Out;
		}
		return Seen > 0 ? Out + Join + (Seen > 1 ? "lost" : "hit") : Out;
	}
}
