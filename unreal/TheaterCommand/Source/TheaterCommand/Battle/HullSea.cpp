#include "Battle/HullSea.h"

#include <algorithm>
#include <cmath>

namespace HullSea
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846, G = 9.81, Deg = Pi / 180.0;

		double Ease(double A, double B, double X)
		{
			const double T = std::clamp((X - A) / (B - A), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}
		uint32_t Dealt(uint32_t A, uint32_t B)
		{
			uint32_t H = A * 374761393u + B * 2246822519u + 668265263u;
			H = (H ^ (H >> 13)) * 1274126177u;
			return H ^ (H >> 16);
		}
		double Unit(uint32_t A, uint32_t B)
		{
			return static_cast<double>(Dealt(A, B) & 0xFFFFFFu) / 16777215.0;
		}
		/** A number from 0 to 1 that wanders smoothly along a line, the same each time. */
		double Stray(double X, uint32_t Seed)
		{
			const double F = std::floor(X), T = X - F;
			const uint32_t I = static_cast<uint32_t>(static_cast<int32_t>(F));
			const double A = Unit(I, Seed), B = Unit(I + 1u, Seed);
			return A + (B - A) * T * T * (3.0 - 2.0 * T);
		}

		/** [EST] How much more than a plain spring she goes after the waves: the owner wants to see it from the fleet's camera, and
		 * the show's table (the art director's) has ships livelier than the wind's own waves would make them. */
		constexpr double PitchGain = 1.3, RollGain = 1.8, HeaveGain = 1.0;
		/** [P] Of a ship's own swing the water takes this share each way: pitch and heave are damped hard, roll hardly at all. */
		constexpr double PitchDamp = 0.32, HeaveDamp = 0.38, RollDamp = 0.11;
		/** [EST] The water that climbs her side: from how fast it has to come up to be thrown (metres a second), and how fast it comes
		 * up when it is thrown as hard as it can be. */
		constexpr double HitFrom = 1.25, HitFull = 5.4;
		/** [EST] What is worth telling the spray of. */
		constexpr float HitLeast = 0.18f;
		/** [EST] Over the table's most, which is a hard end: this one is come to softly. */
		constexpr double LivelyMost = 1.25;
		/** [EST] How far the black band at a ship's waterline reaches under water: about half a metre, on the small ones as on the big. */
		constexpr double BandDeep = 0.45;

		/** A body on a damped spring, after Goal: Of and its speed Moves, Dt on. */
		void Follow(double& Of, double& Moves, double Goal, double Period, double Damp, double Dt)
		{
			const double W = 2.0 * Pi / std::max(Period, 1.0);
			const int Steps = std::clamp(static_cast<int>(std::ceil(Dt * 30.0)), 1, 60);
			const double H = Dt / Steps;
			for (int K = 0; K < Steps; ++K)
			{
				Moves += (W * W * (Goal - Of) - 2.0 * Damp * W * Moves) * H;
				Of += Moves * H;
			}
		}
		double Soft(double X, double Most)
		{
			return Most > 1e-6 ? Most * std::tanh(X / Most) : 0.0;
		}
		/** What has to come off X so that it stays under Most; nothing up to six tenths of it. */
		double Over(double X, double Most)
		{
			const double Free = 0.6 * Most;
			return X > Free ? X - Free - Soft(X - Free, Most - Free) : 0.0;
		}
	}

	// ---- The stage's sea's waves

	void Swells::Begin(double Wind, double Toward, uint64_t Seed)
	{
		All.clear();
		const uint32_t Mine = static_cast<uint32_t>(Seed ^ (Seed >> 32));
		const double U = std::clamp(Wind, 0.5, 13.8), Long = std::max(2.0 * Pi * U * U / (0.769 * G), 9.0); // [P] (Pierson and Moskowitz's longest wave)
		const double WindSea = 0.019 * U * U;
		// (the swell a third of a quarter off the wind, as Battle/FleetSwell has it)
		static constexpr double SwellAt[4] = { 0.78, 1.0, 1.24, 1.55 }, SwellShare[4] = { 0.18, 0.36, 0.30, 0.16 };
		static constexpr double WindAt[9] = { 1.35, 1.08, 0.88, 0.70, 0.54, 0.40, 0.29, 0.20, 0.14 }, WindShare[9] = { 0.12, 0.20, 0.22, 0.17, 0.11, 0.08, 0.05, 0.03, 0.02 };
		auto Add = [&](double Length, double Height, double Share, double Off)
		{
			const uint32_t I = static_cast<uint32_t>(All.size());
			const double K = 2.0 * Pi / Length, Way = Toward + Off;
			All.push_back({ K * std::cos(Way), K * std::sin(Way), std::sqrt(G * K), std::sqrt(2.0 * Share * Height * Height / 16.0), 2.0 * Pi * Unit(I + 17u, Mine), 0.0 });
		};
		for (uint32_t I = 0; I < 4; ++I)
		{
			Add(SwellLong * SwellAt[I], LeastSwell, SwellShare[I], 0.62 + 0.36 * (Unit(I + 71u, Mine) - 0.5));
		}
		for (uint32_t I = 0; I < 9; ++I)
		{
			const double Length = Long * WindAt[I];
			if (Length > 5.0)
			{
				Add(Length, WindSea, WindShare[I], 1.1 * (Unit(I + 131u, Mine) - 0.5));
			}
		}
		Hs = std::hypot(WindSea, LeastSwell);
		SetTime(0.0);
	}

	void Swells::SetTime(double T)
	{
		for (Wave& One : All)
		{
			One.Now = std::remainder(One.Phase - One.W * T, 2.0 * Pi);
		}
	}

	double Swells::At(double X, double Y) const
	{
		double Up = 0.0;
		for (const Wave& One : All)
		{
			Up += One.Tall * std::cos(One.Kx * X + One.Ky * Y + One.Now);
		}
		return Up;
	}

	// ---- The ships

	void Usual(Ask& Her, double Significant)
	{
		// [SHOW] SeaShow.cpp's RideOf: at Beaufort 3, 4, 5 and 6, for ships of 110, 180 and 250 metres.
		struct Row
		{
			double Roll[4], Pitch[4], RollT, PitchT;
		};
		static constexpr Row Rows[3] = { { { 1.5, 3.0, 5.5, 9.5 }, { 0.5, 1.25, 2.5, 4.0 }, 9.0, 5.5 }, { { 0.75, 1.5, 3.0, 5.5 }, { 0.3, 0.75, 1.25, 2.0 }, 12.5, 7.5 }, { { 0.35, 0.75, 1.5, 3.0 }, { 0.2, 0.4, 0.75, 1.25 }, 16.0, 10.0 } };
		const double K = std::clamp((Her.Long - 110.0) / 140.0, 0.0, 1.0) * 2.0;
		const int I = std::min(static_cast<int>(K), 1);
		const Row &A = Rows[I], &B = Rows[I + 1];
		const double S = K - I;
		// (the wind that raises such waves, as the show has it: 0.021 U^2; and its Beaufort number)
		const double Wind = std::sqrt(std::max(Significant, 0.0) / 0.021), Force = std::clamp(std::pow(Wind / 0.836, 2.0 / 3.0), 0.0, 6.0);
		auto At = [Force](const double (&Of)[4])
		{
			if (Force <= 3.0)
			{
				return Of[0] * Force / 3.0;
			}
			const int J = std::min(static_cast<int>(Force - 3.0), 2);
			return Of[J] + (Of[J + 1] - Of[J]) * (Force - 3.0 - J);
		};
		Her.RollT = A.RollT + (B.RollT - A.RollT) * S;
		Her.PitchT = A.PitchT + (B.PitchT - A.PitchT) * S;
		Her.RollMost = LivelyMost * (At(A.Roll) + (At(B.Roll) - At(A.Roll)) * S);
		Her.PitchMost = LivelyMost * (At(A.Pitch) + (At(B.Pitch) - At(A.Pitch)) * S);
	}

	float Read(const float (&Of)[Places], double Along, double Waterline)
	{
		const double P = std::clamp(Along / std::max(Waterline, 1.0), 0.0, 1.0) * (Places - 1);
		const int I = std::min(static_cast<int>(P), Places - 2);
		const float F = static_cast<float>(P - I);
		return Of[I] + (Of[I + 1] - Of[I]) * F;
	}

	void Tell(const Ship* Of, bool bDrawn, FleetWake::Ship& Out)
	{
		Out.Wash.clear();
		// (what her bows throw up is drawn on her plating and not as a heap beside them; and as she is lost and that goes from her
		// side, no heap may rise in its place)
		Out.bLow = Of && (Of->Any() || Of->Now.bLost);
		if (!Of || !Of->Any())
		{
			return;
		}
		if (!bDrawn)
		{
			// (her stem rakes forward as it goes up: plunging, she meets the level sea metres farther ahead than riding high)
			const double Sinks = 0.5 * (Of->Sides[0].Lies[0] + Of->Sides[1].Lies[0]);
			Out.Rake = std::max(FleetWake::StemAft(Out) - Of->Now.Shows * (Sinks > 0.0 ? 0.70 : 0.40) * std::clamp(Sinks, -3.0, 4.0), 0.0);
		}
		Out.Wash.resize(2);
		Out.Washes = std::clamp(Of->Now.Shows, 0.0, 1.0);
		const float Shows = static_cast<float>(Out.Washes);
		for (int Hand = 0; Hand < 2; ++Hand)
		{
			const Side& From = Of->Sides[Hand];
			FleetWake::SideWash& Into = Out.Wash[static_cast<size_t>(Hand)];
			for (int K = 0; K < Places; ++K)
			{
				// (over a level sea the foam beside her lifts a little and no more: lifted with the whole wave, which is not drawn,
				// it stood over the water like an arch)
				Into.Up[K] = Shows * (bDrawn ? From.Up[K] : static_cast<float>(Soft(std::max(From.Off[K] + From.Up[K], 0.0f), 0.45)));
				// (and at the foot of what is thrown up the sea is white: it comes down there)
				Into.Fresh[K] = Shows * std::max(From.Fresh[K], 0.9f * From.White[K] * static_cast<float>(Ease(0.15, 1.2, From.Climb[K] - From.Lies[K])));
				Into.Old[K] = Shows * From.Old[K];
			}
		}
	}

	void Fleet::Begin(const Water* Of, double Toward)
	{
		Clear();
		Sea = Of;
		WayX = std::cos(Toward);
		WayY = std::sin(Toward);
	}

	void Fleet::Clear()
	{
		Ships.clear();
		Near.clear();
		Hits.clear();
	}

	void Fleet::Look(bool bDrawn, double EyeX, double EyeY, int LookAt)
	{
		bSeen = bDrawn;
		// (nobody asks for the hits)
		if (Hits.size() > 512)
		{
			Hits.clear();
		}
		std::vector<std::pair<double, int>> By;
		for (const auto& One : Ships)
		{
			const double Off = std::max(std::hypot(One.second.Now.X - EyeX, One.second.Now.Y - EyeY) - 0.5 * One.second.Now.Long, 0.0);
			if (!One.second.Now.bSide)
			{
				continue;
			}
			if (One.first == LookAt)
			{
				By.push_back({ -1.0, One.first });
			}
			else if (Off < NearFar)
			{
				By.push_back({ Off, One.first });
			}
		}
		std::sort(By.begin(), By.end());
		Near.clear();
		for (size_t K = 0; K < By.size() && K < static_cast<size_t>(NearMost); ++K)
		{
			Near.push_back(By[K].second);
		}
	}

	const Ship* Fleet::Of(int Key) const
	{
		const auto It = Ships.find(Key);
		return It == Ships.end() ? nullptr : &It->second;
	}

	void Fleet::TakeHits(std::vector<Hit>& Out)
	{
		Out.clear();
		Out.swap(Hits);
	}

	Ride Fleet::Move(double T, const Ask& Her)
	{
		Ship& Mine = Ships[Her.Key];
		const bool bFirst = Mine.T < 0.0 || T < Mine.T - 1e-6 || T > Mine.T + 3.0;
		const double Dt = bFirst ? 0.0 : T - Mine.T;
		Mine.Now = Her;
		if (!Sea || (!bFirst && Dt < 1e-9))
		{
			return Mine.Lies;
		}
		Mine.T = T;
		Mine.Ran += Her.Speed * Dt;
		const double Rake = Her.Rake >= 0.0 ? std::min(Her.Rake, 0.1 * Her.Long) : 0.034 * Her.Long;
		Mine.Stem = 0.5 * Her.Long - Rake;
		Mine.Waterline = 0.98 * Her.Long - Rake;
		const bool bWas = Mine.bNear;
		Mine.bNear = Her.bSide && std::find(Near.begin(), Near.end(), Her.Key) != Near.end();
		// (the sea's own picture may be a frame or two behind a jump in time)
		Mine.Fresh = bFirst ? 3 : std::max(Mine.Fresh - 1, 0);

		// What the sea does under her: how high it stands down both her sides.
		const double Ax = std::sin(Her.Heading), Ay = std::cos(Her.Heading), Rx = Ay, Ry = -Ax; // (ahead, and to starboard)
		float Off[2][Places] = {};
		double Sum = 0.0, Lift = 0.0, First = 0.0, Second = 0.0, Turns = 0.0, Lean = 0.0, LeanBy = 0.0;
		const int Every = Mine.bNear ? 1 : 4;
		for (int K = 0; K < Places; K += Every)
		{
			const double Along = Mine.Waterline * K / (Places - 1), Fore = Mine.Stem - Along, Half = std::max(FleetWake::HullHalf(Her.Long, Her.Beam, Along), 0.3);
			const double X = Her.X + Ax * Fore, Y = Her.Y + Ay * Fore;
			const double Port = Sea->At(X - Rx * Half, Y - Ry * Half), Starboard = Sea->At(X + Rx * Half, Y + Ry * Half);
			Off[0][K] = static_cast<float>(Port);
			Off[1][K] = static_cast<float>(Starboard);
			const double Bears = Half * (K == 0 || K == Places - 1 ? 0.5 : 1.0), Mid = 0.5 * (Port + Starboard), Cube = Bears * Half * Half;
			Sum += Bears;
			Lift += Bears * Mid;
			First += Bears * Fore;
			Second += Bears * Fore * Fore;
			Turns += Bears * Fore * Mid;
			Lean += Cube * (Port - Starboard) / (2.0 * Half);
			LeanBy += Cube;
		}
		Mine.AtStem = 0.5 * (Off[0][0] + Off[1][0]);
		const double Middle = First / Sum, Level = Lift / Sum;
		const double Slope = (Turns - Middle * Lift) / std::max(Second - Middle * First, 1e-6);
		const double WantHeave = HeaveGain * (Level - Slope * Middle), WantPitch = PitchGain * std::atan(Slope) / Deg, WantRoll = RollGain * std::atan(Lean / LeanBy) / Deg;
		if (Mine.Fresh > 0)
		{
			Mine.Swings = { WantRoll, WantPitch, WantHeave };
			Mine.Moves = {};
			Mine.Turning = Her.TurnHeel;
		}
		else
		{
			Follow(Mine.Swings.Heave, Mine.Moves.Heave, WantHeave, 0.92 * Her.PitchT, HeaveDamp, Dt);
			Follow(Mine.Swings.Pitch, Mine.Moves.Pitch, WantPitch, Her.PitchT, PitchDamp, Dt);
			Follow(Mine.Swings.Heel, Mine.Moves.Heel, WantRoll, Her.RollT, RollDamp, Dt);
			// (a ship is heavy: in short steep seas she is thrown over no faster than her own swing would take her)
			const double Fastest = 1.2 * 2.0 * Pi / Her.RollT * Her.RollMost;
			Mine.Moves.Heel = std::clamp(Mine.Moves.Heel, -Fastest, Fastest);
		}
		Mine.Turning += (Her.TurnHeel - Mine.Turning) * std::min(Dt / 2.0, 1.0);
		Mine.Lies = { Mine.Turning + Soft(Mine.Swings.Heel, Her.RollMost), Soft(Mine.Swings.Pitch, Her.PitchMost), Mine.Swings.Heave };
		// Neither her forefoot nor her screws come far out of the water that is seen (a warship draws about a third of her beam).
		const double Aft = Mine.Waterline - Mine.Stem, Steep = std::sin(Mine.Lies.Pitch * Deg);
		const double BowSea = bSeen ? 0.5 * (Off[0][0] + Off[1][0]) : 0.0, SternSea = bSeen ? 0.5 * (Off[0][Places - 1] + Off[1][Places - 1]) : 0.0;
		const double Bow = Over(Mine.Lies.Heave + Mine.Stem * Steep - BowSea, 0.21 * Her.Beam), Stern = Over(Mine.Lies.Heave - Aft * Steep - SternSea, 0.08 * Her.Beam);
		Mine.Lies.Pitch -= 0.75 * (Bow / Mine.Stem - Stern / Aft) / Deg;
		Mine.Lies.Heave -= 0.25 * (Bow + Stern);
		if (!bSeen)
		{
			// On a sea that is drawn level her sides come up by the black band at her waterline and hardly farther, whatever wave she
			// rides, or her red bottom lies bare over still water (as SeaShow's InTheWater holds her stern): she lies the deeper for it.
			const double Tilt = std::sin(Mine.Lies.Pitch * Deg), Leans = std::fabs(std::sin(Mine.Lies.Heel * Deg));
			double Highest = -100.0;
			for (int K = Places / 8; K < Places; K += 4)
			{
				const double Along = Mine.Waterline * K / (Places - 1);
				Highest = std::max(Highest, (Mine.Stem - Along) * Tilt + std::max(FleetWake::HullHalf(Her.Long, Her.Beam, Along), 0.3) * Leans);
			}
			// (she settles into it: at once, a stern that comes up fast would jerk all of her down)
			const double Goal = Over(Mine.Lies.Heave + Highest, BandDeep);
			Mine.Sits = Mine.Fresh > 0 ? Goal : Mine.Sits + (Goal - Mine.Sits) * (1.0 - std::exp(-Dt / 0.35));
			Mine.Lies.Heave -= Mine.Sits;
		}
		if (Mine.bNear)
		{
			const bool bAnew = !bWas || Mine.Fresh > 0;
			if (bAnew)
			{
				for (Side& One : Mine.Sides)
				{
					One = Side();
				}
			}
			if (std::fabs(Her.Speed - Mine.OwnFor) > 0.15 || bAnew)
			{
				FleetWake::Ship By;
				By.Long = Her.Long;
				By.Beam = Her.Beam;
				By.Rake = Her.Rake;
				By.Speed = std::fabs(Her.Speed);
				By.Made = Her.Made;
				for (int K = 0; K < Places; ++K)
				{
					Mine.Sides[0].Own[K] = Mine.Sides[1].Own[K] = static_cast<float>(FleetWake::SideRise(By, Mine.Waterline * K / (Places - 1)));
				}
				Mine.OwnFor = Her.Speed;
			}
			Mine.bLevel = !bSeen;
			Wash(Mine, Off, bAnew ? 0.0 : Dt);
		}
		return Mine.Lies;
	}

	void Fleet::Wash(Ship& Of, const float (&Off)[2][Places], double Dt)
	{
		const Ask& Her = Of.Now;
		const double Ax = std::sin(Her.Heading), Ay = std::cos(Her.Heading), Rx = Ay, Ry = -Ax;
		const double Pitch = std::sin((Of.Lies.Pitch + Her.MorePitch) * Deg), Heel = std::sin((Of.Lies.Heel + Her.MoreHeel) * Deg), Heave = Of.Lies.Heave + Her.MoreHeave;
		const double Quick = std::clamp(std::fabs(Her.Speed) / 13.0, 0.0, 1.3), Step = Of.Waterline / (Places - 1);
		for (int Hand = 0; Hand < 2; ++Hand)
		{
			Side& One = Of.Sides[Hand];
			const double Out = Hand ? 1.0 : -1.0;
			// How squarely the waves come at this side (1: straight at it; below 0 she shelters it).
			const double Meets = -(WayX * Rx + WayY * Ry) * Out;
			// Foam lies still in the water, so along her it goes aft as she goes on; close to her she drags some of it with her.
			if (Dt > 0.0)
			{
				const double Back = 0.85 * Her.Speed * Dt / Step;
				float Fresh[Places], Old[Places];
				std::copy(std::begin(One.Fresh), std::end(One.Fresh), std::begin(Fresh));
				std::copy(std::begin(One.Old), std::end(One.Old), std::begin(Old));
				for (int K = 0; K < Places; ++K)
				{
					const double From = K - Back;
					if (From < 0.0 || From > Places - 1)
					{
						One.Fresh[K] = One.Old[K] = 0.0f;
						continue;
					}
					const int I = std::min(static_cast<int>(From), Places - 2);
					const float F = static_cast<float>(From - I);
					One.Fresh[K] = Fresh[I] + (Fresh[I + 1] - Fresh[I]) * F;
					One.Old[K] = Old[I] + (Old[I + 1] - Old[I]) * F;
				}
			}
			float Hard[Places] = {};
			for (int K = 0; K < Places; ++K)
			{
				const double Along = Step * K, Fore = Of.Stem - Along, Half = std::max(FleetWake::HullHalf(Her.Long, Her.Beam, Along), 0.3);
				const double Bow = Ease(0.30 * Of.Waterline, 0.04 * Of.Waterline, Along);
				// (her bows and her quarters face partly ahead and astern: a wave from ahead strikes both her bows)
				const double Ahead = -(WayX * Ax + WayY * Ay), Faces = std::clamp(Meets * (1.0 - 0.45 * Bow) + 0.75 * Bow * Ahead, -1.0, 1.0);
				const double Stands = Heave + Fore * Pitch - Out * Half * Heel; // (her still waterline there, over the still sea)
				const double Free = Off[Hand][K] - Stands;
				// Heaped against the side it comes to, and drawn down there after; low on the side she shelters. And where her bows
				// come down into it the water has to go somewhere: out and up.
				const double Against = (Faces > 0.0 ? 0.55 : 0.30) * Faces * (Free > 0.0 ? Free : 0.4 * Free), Heaped = Against + 0.30 * Bow * Quick * std::clamp(static_cast<double>(One.Rises[K]), 0.0, 4.0);
				// (water clings to her: it never falls far below her waterline at her very side, or she would show her red bottom)
				const double Bare = std::max(-(Free + Heaped) - (0.25 + 1.0 * Bow), 0.0), Clings = Bare - Soft(Bare, 0.35 + 1.1 * Bow);
				const double Was = One.Met[K];
				One.Met[K] = static_cast<float>(Free + Against);
				One.Off[K] = Off[Hand][K];
				// (a level sea is drawn at its still height, whatever wave she rides)
				One.Lies[K] = static_cast<float>(-Stands);
				if (Dt <= 0.0)
				{
					One.Up[K] = static_cast<float>(Heaped + Clings);
					One.Sea[K] = One.Climb[K] = One.Wet[K] = static_cast<float>(Free + One.Up[K]);
					One.Lies[K] = bSeen ? One.Sea[K] : One.Lies[K];
					continue;
				}
				One.Up[K] += static_cast<float>((Heaped + Clings - One.Up[K]) * std::min(Dt / 0.16, 1.0));
				const double Now = Free + One.Up[K];
				One.Sea[K] = static_cast<float>(Now);
				One.Lies[K] = bSeen ? One.Sea[K] : One.Lies[K];
				One.Rises[K] += static_cast<float>(((One.Met[K] - Was) / Dt - One.Rises[K]) * std::min(Dt / 0.12, 1.0));

				// Thrown up: the harder the faster it comes, the squarer it meets her and, at her bows, the faster she goes into it. No
				// two metres of a wave are alike, so it is thrown in rags.
				const double Rag = 0.55 + 0.9 * Stray((Along - 0.85 * Of.Ran) / 6.5, static_cast<uint32_t>(Her.Key * 2 + Hand)) * (0.55 + 0.9 * Stray(Along / 11.0 + 0.9 * Of.T, static_cast<uint32_t>(Her.Key * 2 + Hand + 7919)))
					* (0.45 + 0.75 * Ease(0.15, 0.65, Stray((Along - 0.85 * Of.Ran) / 15.0, static_cast<uint32_t>(Her.Key * 2 + Hand + 104729))));
				const double Rise = One.Rises[K], Comes = Rise <= 0.0 ? 0.0 : Rise * (1.0 + 0.45 * std::max(Faces, 0.0)) * Rag * (1.0 + 0.7 * Bow * Quick);
				const double Strikes = std::clamp((Comes - HitFrom) / (HitFull - HitFrom), 0.0, 1.0);
				Hard[K] = static_cast<float>(Strikes);
				One.Climb[K] += static_cast<float>(One.Speed[K] * Dt);
				One.Speed[K] -= static_cast<float>(8.0 * Dt); // (a little under a free fall: it clings to the plating)
				if (One.Climb[K] <= Now)
				{
					// (what falls back breaks on the water it meets)
					if (One.Speed[K] < -0.5f)
					{
						One.Fresh[K] = std::min(One.Fresh[K] + 0.55f * One.White[K] * std::min(-One.Speed[K] / 4.0f, 1.0f), 1.0f);
					}
					One.Climb[K] = static_cast<float>(Now);
					One.Speed[K] = static_cast<float>(std::max(Rise, 0.0));
				}
				if (Strikes > 0.0 && One.Climb[K] < Now + 0.35)
				{
					One.Speed[K] = std::max(One.Speed[K], static_cast<float>(Soft(Comes * (0.95 + 0.6 * Strikes), 6.0 + 5.5 * Bow * Quick)));
					One.White[K] = std::max(One.White[K], static_cast<float>(0.30 + 0.70 * std::sqrt(Strikes)));
					One.Fresh[K] = std::min(One.Fresh[K] + static_cast<float>(3.2 * Strikes * Dt), 1.0f);
				}
				One.White[K] *= static_cast<float>(std::exp(-Dt / (One.Speed[K] > 0.0f ? 2.2 : 0.75)));
				One.Wet[K] = std::max(One.Wet[K] - static_cast<float>(0.22 * Dt), One.Climb[K]);
				One.Old[K] = std::min(One.Old[K] + static_cast<float>(0.55 * One.Fresh[K] * Dt), 0.85f) * static_cast<float>(std::exp(-Dt / 10.0));
				One.Fresh[K] *= static_cast<float>(std::exp(-Dt / 2.4));
				One.Rests[K] = std::max(One.Rests[K] - static_cast<float>(Dt), 0.0f);
			}
			// The hits: where it strikes harder than on either hand, and not where one was just now. (None on one that is lost: they
			// call for spray over her bows and for the film's camera.)
			for (int K = 0; K < Places; ++K)
			{
				const float Mine = Hard[K];
				if (Her.bLost || Mine < HitLeast || One.Rests[K] > 0.0f || (K > 0 && Hard[K - 1] > Mine) || (K + 1 < Places && Hard[K + 1] >= Mine))
				{
					continue;
				}
				const double Along = Step * K, Fore = Of.Stem - Along, Half = std::max(FleetWake::HullHalf(Her.Long, Her.Beam, Along), 0.3);
				Hit Struck;
				Struck.Key = Her.Key;
				Struck.Hand = Hand;
				Struck.T = Of.T;
				Struck.X = Her.X + Ax * Fore + Rx * Out * Half;
				Struck.Y = Her.Y + Ay * Fore + Ry * Out * Half;
				Struck.Z = One.Off[K] + One.Up[K];
				Struck.OutX = Rx * Out;
				Struck.OutY = Ry * Out;
				Struck.Along = Along;
				Struck.Strength = Mine;
				Struck.Rise = One.Speed[K];
				Hits.push_back(Struck);
				const int Wide = std::max(1, static_cast<int>(std::lround(12.0 / Step)));
				for (int J = std::max(0, K - Wide); J <= std::min(Places - 1, K + Wide); ++J)
				{
					One.Rests[J] = 1.8f;
				}
			}
		}
	}
}
