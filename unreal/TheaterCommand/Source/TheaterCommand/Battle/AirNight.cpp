#include "Battle/AirNight.h"

#include "Battle/AirSky.h"

#include <algorithm>
#include <cmath>

namespace AirNight
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846, Rad = Pi / 180.0;

		// The searchlights. A battery is one radar-laid master and three that take the target from it; a pencil of about a
		// degree, seen some 9 km up a clear night; swung by hand at up to 14 degrees a second, swept at 3.
		constexpr int ToABattery = 4, MostBatteries = 10, ToAHold = 6;
		constexpr double Reaches = 9500.0, Highest = 8600.0, Sweeps = 3.2 * Rad, Swings = 14.0 * Rad, Snaps = 24.0 * Rad, Hunts = 7.0 * Rad, Gathers = 30.0 * Rad;
		constexpr double LitWithin = 27000.0, OutBeyond = 24000.0, LeastUp = 0.30; // (LeastUp: the sine of the lowest a lamp holds)
		// A target flare's case: 60 candles thrown out some 900 m up, down in a quarter of a minute, three minutes on the ground.
		constexpr int ToACase = 48;
		constexpr double BurstsUp = 900.0, CaseLasts = 185.0, BurnsAir = 170.0;

		const Ink BeamInk{ 0.80, 0.90, 1.00 }, MasterInk{ 0.58, 0.78, 1.00 };
		const Ink RedInk{ 1.00, 0.10, 0.06 }, GreenInk{ 0.16, 1.00, 0.30 };
		const Ink HotInk{ 1.00, 0.88, 0.66 }, EmberInk{ 1.00, 0.36, 0.08 }, FireInk{ 1.00, 0.43, 0.13 }, FlashInk{ 0.90, 0.95, 1.00 };

		double Clamp(double V, double Low, double High) { return std::min(std::max(V, Low), High); }
		double Smooth(double From, double To, double V)
		{
			const double T = Clamp((V - From) / (To - From), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}
		Ink Mix(const Ink& A, const Ink& B, double T) { return Ink{ A.R + (B.R - A.R) * T, A.G + (B.G - A.G) * T, A.B + (B.B - A.B) * T }; }

		uint64_t Stirred(uint64_t X)
		{
			X += 0x9E3779B97F4A7C15ull;
			X = (X ^ (X >> 30)) * 0xBF58476D1CE4E5B9ull;
			X = (X ^ (X >> 27)) * 0x94D049BB133111EBull;
			return X ^ (X >> 31);
		}
		/** A number of its own for the Nth thing about one light: 0 to under 1, the same each time. */
		double Own(uint32_t Number, uint32_t Nth) { return static_cast<double>(Stirred(static_cast<uint64_t>(Number) << 32 | Nth) >> 11) * (1.0 / 9007199254740992.0); }

		Vec Unit(const Vec& V)
		{
			const double L = V.Length();
			return L > 1e-9 ? V * (1.0 / L) : Vec(0.0, 0.0, 1.0);
		}
		Vec Across(const Vec& A, const Vec& B) { return Vec(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X); }
		double Flat(double X, double Y) { return std::sqrt(X * X + Y * Y); }
		/** From (X, Y) unit turned by a compass way and raised. */
		Vec Pointing(double Way, double Up) { return Vec(std::sin(Way) * std::cos(Up), std::cos(Way) * std::cos(Up), std::sin(Up)); }

		Spot Disc(const Vec& At, double Wide, const Ink& Colour, double Light)
		{
			Spot S;
			S.At = At;
			S.Across = Wide;
			S.Colour = Colour;
			S.Light = Light;
			return S;
		}
		Spot Pool(const Vec& At, double Wide, const Ink& Colour, double Light)
		{
			Spot S = Disc(At, Wide, Colour, Light);
			S.bFlat = true;
			return S;
		}
		Spot Point(const Vec& At, double Wide, const Ink& Colour, double Light)
		{
			Spot S = Disc(At, Wide, Colour, Light);
			S.bPoint = true;
			return S;
		}
	}

	Rig LightOf(double Moon, double Cover)
	{
		// (weighed in the cloud's pictures against the day's own: the ground under a half moon just told from black, the
		// aircraft dark with a pale edge, and flame, flare and beam the only bright things. The lens is opened by less than
		// the eye would open, so that a fire's flames keep their colour)
		Rig R;
		const double Lit = Clamp(Moon, 0.0, 1.0), Open = 1.0 - 0.75 * Smooth(0.5, 1.0, Cover);
		const double Shine = std::sqrt(Lit) * Open;
		R.Key = 0.030 + 0.210 * Shine;
		R.Fill = 0.020 + 0.035 * Shine;
		R.Sky = 0.100 + 0.140 * Shine;
		R.Air = 0.012 + 0.016 * Shine;
		R.Kelvin = 8000.0;
		R.Stops = 0.7;
		R.Contrast = 1.18;
		R.Darks = 0.85;
		R.Middles = 0.90;
		R.Red = 0.98;
		R.Blue = 1.04;
		const double Dark = 0.05 + 0.07 * Shine;
		R.Smoke = Ink{ 0.78 * Dark, 0.90 * Dark, 1.25 * Dark };
		// (the haze behind them is what the aircraft are seen by: at half of this the player's own camera, some 800 m behind
		// his bombers, showed black shapes on black, and at half as much again the night was a blue evening)
		R.Haze = Ink{ 0.0100 + 0.0120 * Shine, 0.0132 + 0.0172 * Shine, 0.0220 + 0.0300 * Shine };
		const double Pale = 0.012 + 0.036 * Shine;
		R.Cloud = Ink{ 0.84 * Pale, 0.93 * Pale, 1.14 * Pale };
		R.Stars = 1.0 - 0.45 * Lit;
		return R;
	}

	Vec TowardMoon(double InX, double InY)
	{
		const double Way = std::atan2(InX, InY) + 58.0 * Rad;
		return Pointing(Way, 27.0 * Rad);
	}

	double Scene::Dice()
	{
		Roll = Stirred(Roll);
		return static_cast<double>(Roll >> 11) * (1.0 / 9007199254740992.0);
	}

	void Scene::Begin(const Place& InPlace)
	{
		const std::function<double(double, double)> WasGround = Ground;
		const std::function<double(const Vec&, const Vec&)> WasClear = Clear;
		*this = Scene();
		Ground = WasGround;
		Clear = WasClear;
		Here = InPlace;
		bOn = true;
		Roll = Stirred(InPlace.Seed ^ 0x4E49474854ull);
		// The batteries, from the raid's way in round to either side of the target, none behind it nearer than the rest.
		const double In = std::atan2(-Here.InX, -Here.InY); // (the way they come from)
		const int Batteries = std::min(std::max(Here.Lamps, 0), MostBatteries);
		for (int B = 0; B < Batteries; ++B)
		{
			const double Share = Batteries > 1 ? static_cast<double>(B) / (Batteries - 1) * 2.0 - 1.0 : 0.0; // (-1 to 1)
			const double Way = In + (Share * 118.0 + Dice(-14.0, 14.0)) * Rad;
			const double Out = B % 2 == 0 ? Dice(1900.0, 3400.0) : Dice(4200.0, 6400.0);
			const double MX = Here.X + std::sin(Way) * Out, MY = Here.Y + std::cos(Way) * Out;
			for (int K = 0; K < ToABattery; ++K)
			{
				Light L;
				const double Round = Way + (K * 120.0 + Dice(-25.0, 25.0)) * Rad, Off = K == 0 ? 0.0 : Dice(520.0, 1100.0);
				const double X = MX + std::sin(Round) * Off, Y = MY + std::cos(Round) * Off;
				L.At = Vec(X, Y, FloorAt(X, Y) + 2.0);
				L.bMaster = K == 0;
				L.Number = static_cast<int>(Battery.size());
				const double Turn = Dice(-60.0, 60.0), Up = Dice(45.0, 75.0); // (one after the other: a compiler may ask for a call's two in either order)
				L.Dir = L.Want = Pointing(In + Turn * Rad, Up * Rad);
				L.OnAt = K == 0 ? Dice(0.0, 9.0) : Dice(4.0, 22.0);
				L.LookAt = 0.2 * Own(static_cast<uint32_t>(L.Number), 7);
				Battery.push_back(L);
			}
		}
	}

	void Scene::Scatter(double Now, double X, double Y, int HowMany, double Wide)
	{
		for (int K = 0; K < HowMany; ++K)
		{
			const double Way = Dice(0.0, 2.0 * Pi), Far = std::sqrt(Dice()), Out = Wide * Far * (0.4 + 0.6 * Dice());
			Ember E;
			E.X = static_cast<float>(X + std::sin(Way) * Out);
			E.Y = static_cast<float>(Y + std::cos(Way) * Out);
			E.Z = static_cast<float>(FloorAt(E.X, E.Y) + 3.0);
			E.T0 = static_cast<float>(Now + Dice(0.0, 2.8));
			E.Lasts = static_cast<float>(Dice(45.0, 110.0));
			E.Size = static_cast<float>(Dice(2.0, 3.6));
			E.Number = Next++;
			if (Burning.size() < MostEmbers)
			{
				Burning.push_back(E);
			}
			else
			{
				Burning[E.Number % MostEmbers] = E; // (one of the oldest: they were filled in this order)
			}
		}
	}

	void Scene::BombDown(double Now, double X, double Y, bool bFirst)
	{
		if (!bOn)
		{
			return;
		}
		LastBombed = Now;
		Scatter(Now, X, Y, 4, 95.0);
		if (bFirst)
		{
			// (the photograph each crew must bring back: its flash goes off over the burst, and no two within half a second)
			const double Before = Photos.empty() ? -1e9 : Photos.back().T0;
			const double At = std::max(Now + Dice(0.5, 1.7), Before + 0.5);
			if (At < Now + 5.0)
			{
				Flash F;
				F.T0 = At;
				F.X = X + Dice(-120.0, 120.0);
				F.Y = Y + Dice(-120.0, 120.0);
				F.Z = FloorAt(F.X, F.Y) + Dice(650.0, 900.0);
				Photos.push_back(F);
				FlashTimes.push_back(At);
			}
		}
	}

	std::vector<Start> Scene::Started(double Now)
	{
		std::vector<Start> Out;
		for (size_t K = 0; K < Starts.size();)
		{
			if (Starts[K].At <= Now)
			{
				Out.push_back(Starts[K]);
				Starts.erase(Starts.begin() + static_cast<std::ptrdiff_t>(K));
			}
			else
			{
				++K;
			}
		}
		return Out;
	}

	void Scene::StepFlares(double Now, const AirFeed::NightNow& Night)
	{
		bool bHave[2] = { false, false };
		for (const AirFeed::NightNow::Flares& F : Night.Fallen)
		{
			const int K = F.bGreen ? 1 : 0;
			bHave[K] = true;
			int More = 0;
			double Wide = 150.0;
			if (CaseAt[K] < 0.0)
			{
				More = 4;
				Wide = 110.0;
				CaseAt[K] = Now + Dice(85.0, 105.0);
				if (K == 0)
				{
					// (the crews who drop the first flares bring fire bombs with them)
					for (int S = 0; S < 6; ++S)
					{
						Start One;
						One.At = Now + 20.0 + 8.0 * S + Dice(0.0, 5.0);
						One.X = F.X + Dice(-420.0, 420.0);
						One.Y = F.Y + Dice(-420.0, 420.0);
						One.Kilograms = 500.0;
						Starts.push_back(One);
						Scatter(One.At - 4.0, One.X, One.Y, 18, 170.0);
					}
				}
			}
			else if (Now >= CaseAt[K])
			{
				CaseAt[K] = Now + Dice(70.0, 105.0);
				// (renewed while there are bombers still to come; the red no more once the green have fallen)
				More = bAnyToBomb && !(K == 0 && Night.Of(true)) ? 2 : 0;
			}
			for (int M = 0; M < More; ++M)
			{
				Case C;
				C.bGreen = F.bGreen;
				const double Way = Dice(0.0, 2.0 * Pi), Out = Wide * std::sqrt(Dice()) * (M == 0 && More == 4 ? 0.3 : 1.0);
				C.X = F.X + std::sin(Way) * Out;
				C.Y = F.Y + std::cos(Way) * Out;
				C.T0 = Now + 5.2 * M + (M > 0 ? Dice(-1.5, 1.5) : 0.0);
				C.Number = Next++;
				Cases.push_back(C);
			}
		}
		for (int K = 0; K < 2; ++K)
		{
			if (!bHave[K])
			{
				CaseAt[K] = -1.0;
			}
		}
		Cases.erase(std::remove_if(Cases.begin(), Cases.end(), [Now](const Case& C) { return Now - C.T0 > CaseLasts + 20.0; }), Cases.end());
	}

	void Scene::StepLights(double Now, double Dt, const AirShow::Show& Show)
	{
		// Lit as the raid comes near, one after another; out again once it has bombed and gone.
		if (LitFrom < 0.0 && Nearest < LitWithin && bAnyToBomb)
		{
			LitFrom = Now;
		}
		const bool bOver = LitFrom >= 0.0 && !bAnyToBomb && Nearest > OutBeyond;
		const std::vector<AirShow::PlaneOut>& Planes = Show.Planes();
		const auto Find = [&Planes](int Key) -> const AirShow::PlaneOut*
		{
			for (const AirShow::PlaneOut& P : Planes)
			{
				if (P.Key == Key)
				{
					return P.bOnGround ? nullptr : &P;
				}
			}
			return nullptr;
		};
		const auto LetGo = [this, Now](int Plane)
		{
			for (Light& L : Battery)
			{
				if (L.Plane == Plane)
				{
					L.Plane = -1;
					L.bOnHer = false;
					L.HuntTill = Now + 3.0 + 3.0 * Own(static_cast<uint32_t>(L.Number), 11);
				}
			}
		};
		for (const auto& Pair : Show.Groups())
		{
			const AirShow::Group& G = Pair.second;
			if (G.bFighter || !G.Dark.bTold)
			{
				continue;
			}
			Hold& H = Holds[Pair.first];
			const auto Pick = [&]
			{
				// (one of those in the middle of the group, always the same one for the same hold)
				double MX = 0.0, MY = 0.0;
				int Count = 0;
				for (const AirShow::PlaneOut& P : Planes)
				{
					if (P.Group == Pair.first && P.bShown && !P.bFalling && !P.bOnGround)
					{
						MX += P.At.X;
						MY += P.At.Y;
						++Count;
					}
				}
				H.Plane = -1;
				H.FellAt = -1.0;
				double Best = 1e18;
				for (const AirShow::PlaneOut& P : Planes)
				{
					if (P.Group == Pair.first && P.bShown && !P.bFalling && !P.bOnGround)
					{
						const double Off = Flat(P.At.X - MX / Count, P.At.Y - MY / Count);
						const double Score = 2500.0 * std::floor(Off / 1200.0) + 2000.0 * Own(static_cast<uint32_t>(P.Key), static_cast<uint32_t>(H.Lit) + 40u);
						if (Score < Best)
						{
							Best = Score;
							H.Plane = P.Key;
						}
					}
				}
			};
			if (G.Dark.Lit != H.Lit)
			{
				const AirShow::PlaneOut* Was = H.Plane >= 0 ? Find(H.Plane) : nullptr;
				H.Lit = G.Dark.Lit;
				if (!(Was && Was->bFalling)) // (one on her way down out of the cone is followed: below)
				{
					if (H.Plane >= 0)
					{
						LetGo(H.Plane);
					}
					H.Plane = -1;
					if (H.Lit >= 0)
					{
						Pick();
					}
				}
			}
			if (H.Plane >= 0)
			{
				const AirShow::PlaneOut* Her = Find(H.Plane);
				if (Her && Her->bFalling && H.FellAt < 0.0)
				{
					H.FellAt = Now;
				}
				if (!Her || (H.FellAt >= 0.0 && Now - H.FellAt > 10.0))
				{
					LetGo(H.Plane);
					H.Plane = -1;
					if (H.Lit >= 0)
					{
						Pick();
					}
				}
			}
			else if (H.Lit >= 0)
			{
				Pick();
			}
		}
		// Each lamp in turn: which it holds, where it wants to point, and the beam as it stands.
		for (auto& Pair : Holds)
		{
			const AirShow::PlaneOut* Her = Pair.second.Plane >= 0 ? Find(Pair.second.Plane) : nullptr;
			if (!Her)
			{
				continue;
			}
			int Have = 0;
			double Newest = -1e9;
			for (const Light& L : Battery)
			{
				if (L.Plane == Her->Key)
				{
					++Have;
					Newest = std::max(Newest, L.SwingAt);
				}
			}
			while (Have < ToAHold)
			{
				Light* Best = nullptr;
				double Least = 1e18;
				for (Light& L : Battery)
				{
					const Vec To = Her->At - L.At;
					const double Far = To.Length();
					if (L.Plane >= 0 || L.On < 0.5 || Far > Reaches || To.Z < LeastUp * Far)
					{
						continue;
					}
					// (the nearest, but from batteries all round, so that the beams meet on her as a cone)
					double Score = Far - (Have == 0 && L.bMaster ? 20000.0 : 0.0);
					for (const Light& Other : Battery)
					{
						Score += Other.Plane == Her->Key && Other.Number / ToABattery == L.Number / ToABattery ? 2600.0 : 0.0;
					}
					if (Score < Least)
					{
						Least = Score;
						Best = &L;
					}
				}
				if (!Best)
				{
					break;
				}
				Best->Plane = Her->Key;
				Best->bOnHer = false;
				// (the master at once; the rest see where it points and swing over, one after another)
				Best->SwingAt = Have == 0 ? Now : std::max(Now, Newest) + 0.35 + 0.5 * Own(static_cast<uint32_t>(Best->Number), static_cast<uint32_t>(Her->Key));
				Newest = Best->SwingAt;
				++Have;
			}
		}
		HeldAt.clear();
		Beams.clear();
		for (Light& L : Battery)
		{
			const uint32_t N = static_cast<uint32_t>(L.Number);
			const bool bWant = LitFrom >= 0.0 && Now >= LitFrom + L.OnAt && !(bOver && Now > L.OffAt);
			if (!bOver)
			{
				L.OffAt = Now + 14.0 * Own(N, 13);
			}
			L.On = Clamp(L.On + (bWant ? Dt / 0.5 : -Dt / 0.8), 0.0, 1.0);
			if (L.On <= 0.0)
			{
				L.Long = 0.0; // (lit again, it looks afresh how far it is seen)
				continue;
			}
			const AirShow::PlaneOut* Her = L.Plane >= 0 ? Find(L.Plane) : nullptr;
			double Most = Sweeps;
			if (Her)
			{
				const Vec To = Her->At - L.At;
				const double Far = To.Length();
				if (Far > Reaches + 300.0 || To.Z < (LeastUp - 0.06) * Far)
				{
					L.Plane = -1;
					L.bOnHer = false;
					Her = nullptr;
				}
				else if (Now >= L.SwingAt)
				{
					L.Want = To * (1.0 / Far);
					Most = L.bMaster ? Snaps : Swings;
				}
			}
			else if (L.Plane >= 0)
			{
				L.Plane = -1;
				L.bOnHer = false;
			}
			if (!Her && Now < L.HuntTill)
			{
				// (round where they had her, wider and wider)
				const double Way = std::atan2(L.Want.X, L.Want.Y), Up = std::asin(Clamp(L.Want.Z, -1.0, 1.0));
				const double T = Now * (0.7 + 0.5 * Own(N, 17));
				L.Want = Pointing(Way + 5.0 * Rad * std::cos(T + N) * Dt, Clamp(Up + 4.0 * Rad * std::sin(1.3 * T + 2.0 * N) * Dt, 0.4, 1.4));
				Most = Hunts;
			}
			const double Off = std::acos(Clamp(L.Dir.Dot(L.Want), -1.0, 1.0));
			if (!Her && Now >= L.HuntTill && Off < 0.6 * Rad)
			{
				// (there: a moment's rest, then somewhere else over the way in)
				if (L.RestTill < Now)
				{
					if (L.RestTill >= 0.0)
					{
						const double In = std::atan2(Here.X - L.At.X, Here.Y - L.At.Y) + Dice(-1.0, 1.0) * 95.0 * Rad;
						const double From = std::atan2(-Here.InX, -Here.InY);
						const double Turn = Dice() < 0.65 ? From + Dice(-75.0, 75.0) * Rad : In, Up = Dice(36.0, 78.0) * Rad;
						L.Want = Pointing(Turn, Up);
						L.RestTill = -1.0;
					}
					else
					{
						L.RestTill = Now + Dice(0.3, 2.4);
					}
				}
			}
			L.Rate = std::min({ L.Rate + Gathers * Dt, Most, std::max(Off * 3.0, 0.15 * Rad) });
			if (Her && (L.bOnHer || Off < 0.3 * Rad) && Now >= L.SwingAt)
			{
				// (on her, and laid by hand: never quite still)
				L.bOnHer = true;
				const Vec Side = Unit(Across(L.Want, Vec(0.0, 0.0, 1.0)));
				L.Dir = Unit(L.Want + Side * (0.0016 * std::sin(Now * 1.7 + N)) + Vec(0.0, 0.0, 0.0013 * std::sin(Now * 2.3 + 3.0 * N)));
			}
			else if (Off > 1e-6)
			{
				const double Turn = std::min(Off, L.Rate * Dt);
				const Vec Round = Unit(L.Want - L.Dir * L.Dir.Dot(L.Want));
				L.Dir = Unit(L.Dir * std::cos(Turn) + Round * std::sin(Turn));
			}
			if (L.bOnHer && Her)
			{
				bool bSeen = false;
				for (const Vec& P : HeldAt)
				{
					bSeen = bSeen || (P - Her->At).Length() < 1.0;
				}
				if (!bSeen)
				{
					HeldAt.push_back(Her->At);
				}
			}
			// How far it is seen: to where the air gives out, or to the cloud that stops it (looked at five times a second).
			const double Open = std::min(Reaches, (Highest - L.At.Z) / std::max(L.Dir.Z, 0.25));
			if (Now >= L.LookAt || L.Long <= 0.0)
			{
				L.LookAt = Now + 0.2;
				const double Share = Clear ? Clamp(Clear(L.At, L.At + L.Dir * Open), 0.0, 1.0) : 1.0;
				L.bCloud = Share < 0.999;
				L.LongWant = Open * Share;
			}
			L.Long = L.Long <= 0.0 ? L.LongWant : L.Long + (L.LongWant - L.Long) * Clamp(Dt * 9.0, 0.0, 1.0);
			Shaft B;
			B.From = L.At;
			B.To = L.At + L.Dir * L.Long;
			B.Light = L.On * (0.94 + 0.06 * std::sin(Now * 23.0 + 5.0 * N) * std::sin(Now * 7.0 + N)); // (a carbon arc's flicker)
			B.Fades = L.bCloud ? 0.35 : 0.0;
			B.bMaster = L.bMaster;
			B.Plane = L.Plane;
			Beams.push_back(B);
		}
	}

	void Scene::StepGuns(double Now, double Dt)
	{
		if (Bombers.empty() || Dt <= 0.0)
		{
			return;
		}
		// Heavy bursts among them, none nearer than a wing's length or four to any, and the rest of the barrage about them.
		const double Among = 6.0 * std::min(1.0, static_cast<double>(Bombers.size()) / 8.0) * Dt, About = 3.0 * Dt;
		const auto Lay = [this, Now](const Vec& At, double Size)
		{
			for (const Vec& B : Bombers)
			{
				if ((B - At).Length() < 170.0)
				{
					return;
				}
			}
			Burst One;
			One.At = At;
			One.T0 = Now + Dice(0.0, 0.1);
			One.Size = Size;
			Bursts.push_back(One);
		};
		if (Dice() < Among)
		{
			const Vec Near = Bombers[static_cast<size_t>(Dice() * static_cast<double>(Bombers.size())) % Bombers.size()];
			const double X = Dice(-650.0, 650.0), Y = Dice(-650.0, 650.0), Z = Dice(-330.0, 260.0), Size = Dice(0.8, 1.25);
			if (Flat(Near.X - Here.X, Near.Y - Here.Y) < Here.Guns)
			{
				Lay(Near + Vec(X, Y, Z), Size);
			}
		}
		if (Dice() < About)
		{
			const double Way = Dice(0.0, 2.0 * Pi), Out = 7000.0 * std::sqrt(Dice()), Z = Bombers.front().Z + Dice(-700.0, 500.0);
			Lay(Vec(Here.X + std::sin(Way) * Out, Here.Y + std::cos(Way) * Out, Z), Dice(0.8, 1.3));
		}
		// The light guns, which cannot reach them, and fire all the same.
		if (Strings.size() < 14 && Dice() < 1.1 * Dt)
		{
			String S;
			const int Site = static_cast<int>(Dice() * 9.0);
			const double Way = 2.0 * Pi * Own(static_cast<uint32_t>(Site), 23), Out = 700.0 + 3800.0 * Own(static_cast<uint32_t>(Site), 29);
			const double X = Here.X + std::sin(Way) * Out, Y = Here.Y + std::cos(Way) * Out;
			S.From = Vec(X, Y, FloorAt(X, Y) + 3.0);
			const double Turn = Dice(0.0, 2.0 * Pi), Up = Dice(62.0, 86.0) * Rad;
			S.Way = Pointing(Turn, Up);
			S.T0 = Now;
			S.Rounds = 4 + static_cast<int>(Dice() * 6.0);
			S.Colour = Site % 3;
			Strings.push_back(S);
		}
	}

	void Scene::Candles(double Now, const Case& C)
	{
		const double Age = Now - C.T0;
		if (Age < 0.0 || CandleCount + ToACase > static_cast<int>(MostCandles))
		{
			return;
		}
		const Ink& Colour = C.bGreen ? GreenInk : RedInk;
		const double Floor = FloorAt(C.X, C.Y);
		// (with the city shut in under cloud they are hung over it on parachutes, and sink with it)
		const bool bHung = Here.CloudTop > 0.0 && Here.Cover > 0.85;
		const double Whole = std::min(1.0, Age / 0.4) * (1.0 - Smooth(CaseLasts - 40.0, CaseLasts, Age));
		if (Whole <= 0.0)
		{
			return;
		}
		double SumZ = 0.0;
		int Down = 0;
		for (int K = 0; K < ToACase; ++K)
		{
			const uint32_t N = static_cast<uint32_t>(K) * 8u;
			const double Way = 2.0 * Pi * Own(C.Number, N), Wide = std::sqrt(Own(C.Number, N + 1u));
			const double Out = (8.0 + 78.0 * Wide) * (1.0 - std::exp(-Age / 3.4));
			const double Sinks = bHung ? 2.2 + 0.8 * Own(C.Number, N + 2u) : 58.0 + 22.0 * Own(C.Number, N + 2u);
			const double Fell = Sinks * (Age - 1.3 * (1.0 - std::exp(-Age / 1.3)));
			const double X = C.X + std::sin(Way) * Out * (bHung ? 2.0 : 1.0), Y = C.Y + std::cos(Way) * Out * (bHung ? 2.0 : 1.0);
			const double Start = bHung ? Here.CloudTop + 650.0 + 160.0 * Own(C.Number, N + 3u) : Floor + BurstsUp;
			double Z = Start - Fell;
			const bool bDown = Z <= FloorAt(X, Y) + 2.0;
			if (bDown)
			{
				Z = FloorAt(X, Y) + 2.0;
				++Down;
				if (Age > BurnsAir * (0.62 + 0.38 * Own(C.Number, N + 4u)))
				{
					continue; // (burnt out before the last of them)
				}
			}
			SumZ += Z;
			const double Flicker = 0.80 + 0.20 * std::sin(Now * (9.0 + 7.0 * Own(C.Number, N + 5u)) + 6.0 * Own(C.Number, N + 6u));
			Spot S = Point(Vec(X, Y, Z), bDown ? 4.2 : 3.4, Colour, (bDown ? 1.5 : 2.6) * (0.45 + 0.9 * Own(C.Number, N + 7u)) * Flicker * Whole);
			if (!bDown && !bHung)
			{
				S.Along = Vec(0.0, 0.0, 0.16 * Sinks);
			}
			Hard.push_back(S);
			++CandleCount;
		}
		// The haze about them, and what they light under them once they are low.
		const double Low = bHung ? 0.0 : static_cast<double>(Down) / ToACase, Mid = SumZ / ToACase;
		if (Low < 1.0)
		{
			Soft.push_back(Disc(Vec(C.X, C.Y, std::max(Mid, Floor + 230.0)), 230.0, Colour, 0.055 * Whole * (1.0 - Low)));
		}
		if (!bHung)
		{
			const double Lights = Whole * Smooth(700.0, 60.0, Mid - Floor);
			if (Lights > 0.01)
			{
				// (ragged, as the candles lie: one round pool for each case would stand on the streets like a ball)
				for (uint32_t K = 0; K < 4; ++K)
				{
					const uint32_t N = 600u + K * 4u;
					const double Way = 2.0 * Pi * (K + 0.8 * Own(C.Number, N)) / 4.0, Out = 50.0 + 150.0 * Own(C.Number, N + 1u);
					const double Wide = 110.0 + 190.0 * Own(C.Number, N + 2u), Bright = 0.007 + 0.013 * Own(C.Number, N + 3u);
					Soft.push_back(Pool(Vec(C.X + std::sin(Way) * Out, C.Y + std::cos(Way) * Out, Floor + 6.0), Wide, Colour, Bright * Lights));
				}
				Spot Haze = Disc(Vec(C.X + 90.0 * (Own(C.Number, 620u) - 0.5), C.Y + 90.0 * (Own(C.Number, 621u) - 0.5), Floor), 150.0 + 90.0 * Own(C.Number, 622u), Colour, 0.015 * Lights);
				Haze.bStand = true;
				Soft.push_back(Haze);
			}
			if (Down > 0)
			{
				Lamp L;
				L.At = Vec(C.X, C.Y, Floor + 60.0);
				L.Candela = 6.0e3 * Whole * Low;
				L.Reach = 750.0;
				L.Colour = Colour;
				Lit.push_back(L);
			}
		}
	}

	void Scene::LayFlares(double Now)
	{
		CandleCount = 0;
		// (the newest first, so that the oldest go without where there are too many)
		for (size_t K = Cases.size(); K-- > 0;)
		{
			Candles(Now, Cases[K]);
		}
	}

	void Scene::LayEmbers(double Now)
	{
		if (LaidEmbers >= 0.0 && Now - LaidEmbers < 0.1 && Now >= LaidEmbers)
		{
			return;
		}
		LaidEmbers = Now;
		Glitter.clear();
		for (const Ember& E : Burning)
		{
			const double Age = Now - static_cast<double>(E.T0);
			if (Age < 0.0)
			{
				continue;
			}
			const double Lasts = static_cast<double>(E.Lasts), Turned = Smooth(0.55, 1.15, Age / Lasts);
			if (Turned >= 1.0 && Own(E.Number, 1) < 0.35)
			{
				continue; // (put out, or fallen where there was nothing to burn)
			}
			const double Shakes = std::sin(Now * (11.0 + 9.0 * Own(E.Number, 2)) + 6.3 * Own(E.Number, 3));
			// (few of them bright, most only just seen)
			const double Force = 0.16 + 0.84 * std::pow(Own(E.Number, 4), 3.0);
			const double White = (0.36 + 0.24 * Shakes) * Force * Smooth(0.0, 0.5, Age), Red = (0.16 + 0.05 * Shakes) * (1.0 - 0.6 * Smooth(120.0, 420.0, Age));
			Glitter.push_back(Point(Vec(static_cast<double>(E.X), static_cast<double>(E.Y), static_cast<double>(E.Z)), static_cast<double>(E.Size) * (1.0 + 0.6 * Turned), Mix(HotInk, EmberInk, Turned),
				3.4 * (White + (Red - White) * Turned)));
		}
	}

	void Scene::LayRest(double Now)
	{
		// The city's own glow, by how much of it burns.
		double Much = 0.0;
		Vec Middle;
		for (const Vec& F : Fires)
		{
			const double Breathes = 0.88 + 0.12 * std::sin(Now * 1.9 + F.X * 0.01);
			Soft.push_back(Pool(Vec(F.X, F.Y, F.Z + 5.0), 170.0, FireInk, 0.07 * Breathes));
			Middle = Middle + F;
			Much += 1.0;
		}
		if (Much > 0.0)
		{
			Middle = Middle * (1.0 / Much);
			const double Share = std::min(1.0, (Much + static_cast<double>(Glitter.size()) / 160.0) / 14.0);
			for (const auto& [Wide, Bright] : { std::pair<double, double>{ 620.0, 0.026 }, { 1300.0, 0.015 }, { 2600.0, 0.008 } })
			{
				Spot Dome = Disc(Middle, Wide, FireInk, Bright * Share);
				Dome.bStand = true;
				Soft.push_back(Dome);
			}
			// (its light on the streets, and on the undersides of those who fly over it)
			Lamp L;
			L.At = Middle + Vec(0.0, 0.0, 700.0);
			L.Candela = 9.0e6 * Share;
			L.Reach = 7000.0;
			L.Colour = FireInk;
			Lit.push_back(L);
		}
		// Those the searchlights hold: a silver moth where the beams meet, seen from far off, and white in the lamps near by.
		for (const Vec& P : HeldAt)
		{
			int Count = 0;
			for (const Shaft& B : Beams)
			{
				const Vec To = P - B.From;
				const double Far = To.Length();
				if (Far > 1.0 && Unit(B.To - B.From).Dot(To * (1.0 / Far)) > 0.99999)
				{
					if (Count < 3)
					{
						const Vec Way = To * (1.0 / Far);
						Lamp L;
						L.At = P - Way * 260.0;
						L.Way = Way;
						L.Candela = 4.5e6 * B.Light;
						L.Reach = 620.0;
						L.Colour = B.bMaster ? MasterInk : BeamInk;
						Lit.push_back(L);
					}
					++Count;
				}
			}
			const double Share = std::min(1.0, Count / 4.0);
			Spot Halo = Disc(P, 52.0, BeamInk, 0.075 * Share);
			Halo.Near = 160.0;
			Halo.Behind = 40.0; // (through her, it would whiten the half of her beyond it)
			Soft.push_back(Halo);
			Spot Glint = Point(P, 5.0, BeamInk, 3.2 * Share);
			Glint.Near = 700.0;
			Hard.push_back(Glint);
		}
		for (const Shaft& B : Beams)
		{
			// (the lamp itself, and where its beam meets a cloud)
			const Ink& Colour = B.bMaster ? MasterInk : BeamInk;
			Hard.push_back(Point(B.From + Vec(0.0, 0.0, 2.0), 3.0, Colour, 3.2 * B.Light));
			Soft.push_back(Disc(B.From + Vec(0.0, 0.0, 60.0), 60.0, Colour, 0.10 * B.Light));
			if (B.Fades > 0.0)
			{
				Soft.push_back(Pool(B.To, 190.0, Colour, 0.10 * B.Light));
			}
		}
		// The guns.
		for (const Burst& B : Bursts)
		{
			const double Age = Now - B.T0;
			if (Age < 0.0 || Age > 0.6)
			{
				continue;
			}
			const double Bright = Age < 0.03 ? Age / 0.03 : std::exp(-(Age - 0.03) / 0.055);
			Hard.push_back(Point(B.At, 8.0 * B.Size, Ink{ 1.0, 0.86, 0.58 }, 6.5 * Bright));
			Soft.push_back(Disc(B.At, 62.0 * B.Size, Ink{ 1.0, 0.62, 0.30 }, 0.16 * Bright));
		}
		for (const String& S : Strings)
		{
			static const Ink Colours[3] = { { 1.0, 0.80, 0.42 }, { 1.0, 0.24, 0.10 }, { 0.36, 1.0, 0.42 } };
			for (int K = 0; K < S.Rounds; ++K)
			{
				const double Age = Now - S.T0 - 0.12 * K;
				if (Age < 0.0 || Age > 5.2)
				{
					continue;
				}
				const double Slows = std::exp(-Age / 3.2);
				const Vec At = S.From + S.Way * (780.0 * 3.2 * (1.0 - Slows)) + Vec(0.0, 0.0, -3.4 * Age * Age);
				const Vec Way = S.Way * (780.0 * Slows) + Vec(0.0, 0.0, -6.8 * Age);
				Spot Round = Point(At, 1.7, Colours[S.Colour % 3], 3.4 * (1.0 - Smooth(3.6, 5.2, Age)));
				Round.Along = Way * 0.022;
				Hard.push_back(Round);
			}
		}
		for (const Flash& F : Photos)
		{
			const double Age = Now - F.T0;
			if (Age < 0.0 || Age > 0.9)
			{
				continue;
			}
			const double Bright = Age < 0.03 ? Age / 0.03 : std::exp(-(Age - 0.03) / 0.14);
			const Vec At(F.X, F.Y, F.Z);
			Hard.push_back(Point(At, 34.0, FlashInk, 8.0 * Bright));
			Soft.push_back(Disc(At, 460.0, FlashInk, 0.30 * Bright));
			Soft.push_back(Pool(Vec(F.X, F.Y, FloorAt(F.X, F.Y) + 7.0), 1250.0, FlashInk, 0.10 * Bright));
			Lamp L;
			L.At = At;
			L.Candela = 2.4e6 * Bright;
			L.Reach = 2400.0;
			L.Colour = FlashInk;
			Lit.push_back(L);
		}
	}

	void Scene::Step(double Now, const AirShow::Show& Show, const AirFeed::NightNow& Night)
	{
		if (!bOn)
		{
			return;
		}
		if (bBegun && Now < Last - 0.5)
		{
			Begin(Place(Here)); // (the recording wound back: as it was at the start)
		}
		const double Dt = bBegun ? Clamp(Now - Last, 0.0, 0.25) : 0.0;
		Last = Now;
		bBegun = true;
		// The raid as it is now.
		Bombers.clear();
		Nearest = 1e9;
		bAnyToBomb = false;
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.bFighter || P.Side != 0 || !P.bShown || P.bFalling || P.bOnGround)
			{
				continue;
			}
			const double Far = Flat(P.At.X - Here.X, P.At.Y - Here.Y);
			Nearest = std::min(Nearest, Far);
			if (Far < Here.Guns + 900.0) // (and those a burst's throw beyond, so that none is laid on one of them)
			{
				Bombers.push_back(P.At);
			}
			const auto G = Show.Groups().find(P.Group);
			bAnyToBomb = bAnyToBomb || (P.StickAway == 0 && G != Show.Groups().end() && G->second.Job != "home");
		}
		const auto Spent = [Now](double From, double Lasts) { return Now - From > Lasts; };
		Bursts.erase(std::remove_if(Bursts.begin(), Bursts.end(), [&](const Burst& B) { return Spent(B.T0, 0.7); }), Bursts.end());
		Strings.erase(std::remove_if(Strings.begin(), Strings.end(), [&](const String& S) { return Spent(S.T0, 7.0); }), Strings.end());
		Photos.erase(std::remove_if(Photos.begin(), Photos.end(), [&](const Flash& F) { return Spent(F.T0, 1.0); }), Photos.end());
		StepFlares(Now, Night);
		StepLights(Now, Dt, Show);
		StepGuns(Now, Dt);
		Soft.clear();
		Hard.clear();
		Lit.clear();
		LayEmbers(Now);
		LayRest(Now);
		LayFlares(Now);
		std::stable_sort(Lit.begin(), Lit.end(), [](const Lamp& A, const Lamp& B) { return A.Candela > B.Candela; });
		if (Lit.size() > MostLamps)
		{
			Lit.resize(MostLamps);
		}
	}

	double ClearTo(const AirSky::Field& Sky, const Vec& Drift, const Vec& From, const Vec& To)
	{
		const Vec Way = To - From;
		if (Way.Z < 1.0)
		{
			return 1.0;
		}
		const auto At = [&](double Z) { return Clamp((Z - From.Z) / Way.Z, 0.0, 1.0); };
		if (Sky.DeckTop > 0.0)
		{
			const double Middle = At(0.5 * (Sky.Base + Sky.Top));
			if (Middle <= 0.0 || Middle >= 1.0)
			{
				return 1.0;
			}
			const Vec Cross = From + Way * Middle;
			return Sky.DeckAt(Cross.X, Cross.Y) > 0.0 ? At(Sky.Base) : 1.0;
		}
		double Least = 1.0;
		for (size_t K = 0; K < Sky.Clouds.size(); ++K)
		{
			const AirSky::Cloud& C = Sky.Clouds[K];
			const double T = At(C.At.Z);
			if (T <= 0.0 || T >= Least || C.bScrap)
			{
				continue;
			}
			const Vec Cross = From + Way * T - Drift;
			const Vec Shift = Sky.ShiftNear(static_cast<int>(K), Cross.X, Cross.Y);
			if (Flat(C.At.X + Shift.X - Cross.X, C.At.Y + Shift.Y - Cross.Y) < 0.8 * C.HeartReach)
			{
				Least = At(C.At.Z - 0.25 * C.H);
			}
		}
		return Least;
	}

	namespace
	{
		Laid::Point Dot(const Vec& At, const Ink& Colour, double Strength)
		{
			const auto Byte = [](double V) { return static_cast<uint8_t>(std::lround(Clamp(V, 0.0, 1.0) * 255.0)); };
			Laid::Point P;
			P.X = static_cast<float>(At.X);
			P.Y = static_cast<float>(At.Y);
			P.Z = static_cast<float>(At.Z);
			P.R = Byte(Colour.R);
			P.G = Byte(Colour.G);
			P.B = Byte(Colour.B);
			P.A = Byte(Strength);
			return P;
		}
		void Piece(Laid& Out, const Laid::Point& A, const Laid::Point& B, const Laid::Point& C, const Laid::Point& D)
		{
			Out.Points.insert(Out.Points.end(), { A, B, C, D });
		}
	}

	void LayShafts(const std::vector<Shaft>& Shafts, const Vec& Eye, Laid& Out)
	{
		constexpr int Rings = 14, Wide = 7;
		static const double Side[Wide] = { -1.0, -0.62, -0.28, 0.0, 0.28, 0.62, 1.0 }, Share[Wide] = { 0.0, 0.20, 0.68, 1.0, 0.68, 0.20, 0.0 };
		for (const Shaft& B : Shafts)
		{
			const Vec All = B.To - B.From;
			const double Long = All.Length();
			if (B.Light <= 0.0 || Long < 1.0)
			{
				continue;
			}
			const Vec Way = All * (1.0 / Long);
			Laid::Point Before[Wide];
			for (int Ring = 0; Ring <= Rings; ++Ring)
			{
				// (closer together by the lamp, where it narrows)
				const double Part = static_cast<double>(Ring) / Rings, Along = Long * Part * (0.35 + 0.65 * Part);
				const Vec At = B.From + Way * Along;
				const double Half = 0.9 + Along * 0.0098;
				const double Ends = B.Fades > 0.0 ? 1.0 : 1.0 - Smooth(0.42, 1.0, Along / Long);
				const double Light = (B.bMaster ? 0.150 : 0.105) * (0.30 + 0.70 * std::exp(-Along / 2600.0)) * Ends * B.Light * Smooth(60.0, 520.0, (At - Eye).Length());
				const Vec To = Unit(Across(Way, At - Eye));
				Laid::Point Now[Wide];
				for (int K = 0; K < Wide; ++K)
				{
					Now[K] = Dot(At + To * (Side[K] * Half), B.bMaster ? MasterInk : BeamInk, Light * Share[K] / ShaftTop);
				}
				for (int K = 0; Ring > 0 && K + 1 < Wide; ++K)
				{
					Piece(Out, Before[K], Now[K], Now[K + 1], Before[K + 1]);
				}
				std::copy(Now, Now + Wide, Before);
			}
		}
	}

	void LaySpots(const std::vector<Spot>& Spots, const Vec& Eye, double Pixel, double Top, Laid& Out, double Low, double High)
	{
		constexpr int MostRound = 24;
		for (const Spot& S : Spots)
		{
			if (S.At.Z < Low || S.At.Z >= High)
			{
				continue;
			}
			const Vec To = S.At - Eye;
			const double Far = To.Length();
			double Wide = S.Across, Light = S.Light;
			Light *= S.Near > 0.0 ? Smooth(S.Near, 2.0 * S.Near, Far) : Smooth(0.6 * Wide, 2.2 * Wide, Far);
			if (Light <= 0.0 || Far < 0.5)
			{
				continue;
			}
			if (S.bPoint)
			{
				const double Least = 1.15 * Pixel * Far;
				if (Wide < Least)
				{
					Light *= Wide / Least; // (dimmer, by less than the picture's own sum of it, so that it is not lost)
					Wide = Least;
				}
			}
			const double Strength = Light / Top;
			if (Strength < 0.5 / 255.0)
			{
				continue;
			}
			const Vec Look = To * (1.0 / Far);
			Vec At = S.At + Look * S.Behind;
			if (S.Along.Length() > 0.0)
			{
				// (a streak: a kite, bright in the middle)
				const Vec Over = Unit(Across(S.Along, Look)) * Wide;
				const Laid::Point Mid = Dot(At, S.Colour, Strength), Head = Dot(At + S.Along, S.Colour, 0.0), Tail = Dot(At - S.Along, S.Colour, 0.0);
				const Laid::Point Left = Dot(At + Over, S.Colour, 0.0), Right = Dot(At - Over, S.Colour, 0.0);
				Piece(Out, Mid, Head, Left, Tail);
				Piece(Out, Mid, Tail, Right, Head);
				continue;
			}
			Vec Right(1.0, 0.0, 0.0), Up(0.0, 1.0, 0.0);
			if (!S.bFlat)
			{
				Right = Unit(Across(Look, Vec(0.0, 0.0, 1.0)));
				Up = Across(Right, Look);
				if (S.bStand)
				{
					At.Z += 0.86 * Wide * std::fabs(Up.Z);
				}
			}
			const double Seen = Wide / (Far * std::max(Pixel, 1e-6));
			const int Round = Seen < 3.0 ? 4 : Seen < 9.0 ? 8 : Seen < 40.0 ? 12 : MostRound, Rings = Seen < 9.0 ? 1 : 4;
			// (a bell's falling away, by quarters of the way out)
			static const double Bell[5] = { 1.0, 0.78, 0.38, 0.10, 0.0 };
			const Laid::Point Mid = Dot(At, S.Colour, Strength);
			Laid::Point Before[MostRound], Now[MostRound];
			for (int Ring = 1; Ring <= Rings; ++Ring)
			{
				const double Way = Wide * Ring / Rings;
				for (int K = 0; K < Round; ++K)
				{
					const double Turn = 2.0 * Pi * K / Round;
					Now[K] = Dot(At + Right * (Way * std::cos(Turn)) + Up * (Way * std::sin(Turn)), S.Colour, Strength * (Rings == 1 ? 0.0 : Bell[Ring]));
				}
				if (Ring == 1)
				{
					for (int K = 0; K < Round; K += 2)
					{
						Piece(Out, Mid, Now[K], Now[K + 1], Now[(K + 2) % Round]);
					}
				}
				else
				{
					for (int K = 0; K < Round; ++K)
					{
						Piece(Out, Before[K], Now[K], Now[(K + 1) % Round], Before[(K + 1) % Round]);
					}
				}
				std::copy(Now, Now + Round, Before);
			}
		}
	}
}
