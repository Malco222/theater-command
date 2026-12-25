#include "Battle/SeaLiveEye.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace SeaLiveEye
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846, Rad = Pi / 180.0;
		constexpr double Kept = std::numeric_limits<double>::quiet_NaN();

		/** 0 to 1, still at both ends in speed and push. */
		double Soft(double U)
		{
			U = std::clamp(U, 0.0, 1.0);
			return U * U * U * (U * (U * 6.0 - 15.0) + 10.0);
		}

		double Turned(double A)
		{
			return std::remainder(A, 2.0 * Pi);
		}

		bool Fights(const SeaShow::ShipOut& Ship)
		{
			return Ship.bShown && (Ship.Doing == SeaShow::Fate::Line || Ship.Doing == SeaShow::Fate::Limping);
		}

		int WeightOf(const std::string& Class)
		{
			return Class == "bb" ? 5 : Class == "cv" ? 4 : Class == "ca" ? 3 : Class == "dd" ? 2 : 1;
		}

		/** How far round a hull the floor slopes up, metres. */
		constexpr double Skirt = 45.0;
	}

	// ---- The ships as a floor ------------------------------------------------------------------------------------------

	void Hulls::Take(const Seen& In)
	{
		All.clear();
		Sea = In.Sea;
		if (!In.Show) return;
		for (const SeaShow::ShipOut& Ship : In.Show->Ships())
		{
			if (!Ship.bShown || Ship.Doing == SeaShow::Fate::Gone || (Ship.Doing == SeaShow::Fate::Sinking && Ship.Down > 0.6)) continue;
			const double Long = In.Long ? In.Long->DrawnLong(Ship) : Ship.Long, H = Ship.Heading * Rad;
			// (her masthead, near enough: 40 m on a battleship, 17 m on a destroyer)
			All.push_back({ Ship.Key, Ship.At.X, Ship.At.Y, std::sin(H), std::cos(H), 0.5 * Long, 0.5 * Ship.Beam, std::clamp(0.155 * Long, 8.0, 42.0) });
		}
	}

	double Hulls::FloorBut(double X, double Y, int Key) const
	{
		double Up = Sea ? Sea->Floor(X, Y) : 0.0;
		for (const Hull& H : All)
		{
			if (Key >= 0 && H.Key == Key) continue;
			const double Dx = X - H.X, Dy = Y - H.Y;
			if (std::fabs(Dx) > H.Half + H.Side + Skirt || std::fabs(Dy) > H.Half + H.Side + Skirt) continue;
			const double Off = std::hypot(std::max(std::fabs(Dx * H.S + Dy * H.C) - H.Half, 0.0), std::max(std::fabs(Dx * H.C - Dy * H.S) - H.Side, 0.0));
			if (Off < Skirt) Up = std::max(Up, H.High * (1.0 - Soft(Off / Skirt)));
		}
		return Up;
	}

	double NearestHull(const Seen& In, double X, double Y, int* OutKey)
	{
		double Best = 1e9;
		if (OutKey) *OutKey = -1;
		if (!In.Show) return Best;
		for (const SeaShow::ShipOut& Ship : In.Show->Ships())
		{
			if (!Ship.bShown || Ship.Doing == SeaShow::Fate::Gone) continue;
			const double Long = In.Long ? In.Long->DrawnLong(Ship) : Ship.Long, H = Ship.Heading * Rad, S = std::sin(H), C = std::cos(H);
			const double Dx = X - Ship.At.X, Dy = Y - Ship.At.Y;
			const double A = std::fabs(Dx * S + Dy * C) - 0.5 * Long, B = std::fabs(Dx * C - Dy * S) - 0.5 * Ship.Beam;
			const double Off = std::max(A, B) <= 0.0 ? std::max(A, B) : std::hypot(std::max(A, 0.0), std::max(B, 0.0));
			if (Off >= Best) continue;
			Best = Off;
			if (OutKey) *OutKey = Ship.Key;
		}
		return Best;
	}

	// ---- A way with a soft start and a soft end ---------------------------------------------------------------------------

	void Keeper::Curve::To(const Vec& From, const Vec& Speed, const Vec& Push, const Vec& End, double Over)
	{
		T = 0.0;
		For = std::max(Over, 0.05);
		const double D = For, D2 = D * D, D3 = D2 * D;
		const double P[3] = { From.X, From.Y, From.Z }, V[3] = { Speed.X, Speed.Y, Speed.Z }, A[3] = { Push.X, Push.Y, Push.Z }, E[3] = { End.X, End.Y, End.Z };
		for (int I = 0; I < 3; ++I)
		{
			const double Go = E[I] - P[I];
			C[I][0] = P[I];
			C[I][1] = V[I];
			C[I][2] = 0.5 * A[I];
			C[I][3] = (20.0 * Go - 12.0 * V[I] * D - 3.0 * A[I] * D2) / (2.0 * D3);
			C[I][4] = (-30.0 * Go + 16.0 * V[I] * D + 3.0 * A[I] * D2) / (2.0 * D3 * D);
			C[I][5] = (12.0 * Go - 6.0 * V[I] * D - A[I] * D2) / (2.0 * D3 * D2);
		}
	}

	Vec Keeper::Curve::At(double S) const
	{
		const double U = std::clamp(S, 0.0, For);
		double Out[3];
		for (int I = 0; I < 3; ++I) Out[I] = C[I][0] + U * (C[I][1] + U * (C[I][2] + U * (C[I][3] + U * (C[I][4] + U * C[I][5]))));
		return Vec{ Out[0], Out[1], Out[2] };
	}

	void Keeper::Curve::Now(Vec& Place, Vec& Speed, Vec& Push) const
	{
		Place = Speed = Push = Vec{};
		if (!On()) return;
		Place = At(T);
		double V[3], A[3];
		for (int I = 0; I < 3; ++I)
		{
			V[I] = C[I][1] + T * (2.0 * C[I][2] + T * (3.0 * C[I][3] + T * (4.0 * C[I][4] + T * 5.0 * C[I][5])));
			A[I] = 2.0 * C[I][2] + T * (6.0 * C[I][3] + T * (12.0 * C[I][4] + T * 20.0 * C[I][5]));
		}
		Speed = Vec{ V[0], V[1], V[2] };
		Push = Vec{ A[0], A[1], A[2] };
	}

	// ---- What it looks at --------------------------------------------------------------------------------------------------

	const SeaShow::ShipOut* Keeper::Lead(const Seen& In, int Piece) const
	{
		if (!In.Show || Piece < 0) return nullptr;
		if (const SeaShow::ShipOut* Ship = In.Show->Ship(In.Show->LeaderOf(Piece)); Ship && Fights(*Ship)) return Ship;
		for (const SeaShow::ShipOut& Ship : In.Show->Ships())
			if (Ship.Piece == Piece && Fights(Ship)) return &Ship;
		return nullptr;
	}

	double Keeper::LongOf(const Seen& In, const SeaShow::ShipOut& Ship) const
	{
		return In.Long ? In.Long->DrawnLong(Ship) : Ship.Long;
	}

	double Keeper::TowardEnemy(const Seen& In, const Vec& From, double Else) const
	{
		double X = 0.0, Y = 0.0;
		if (In.Show)
			for (const SeaShow::ShipOut& Ship : In.Show->Ships())
			{
				if (Ship.Side == In.MySide || !Fights(Ship)) continue;
				const double Dx = Ship.At.X - From.X, Dy = Ship.At.Y - From.Y, D = std::max(std::hypot(Dx, Dy), 1.0);
				X += Dx / (D * D);
				Y += Dy / (D * D);
			}
		return std::hypot(X, Y) > 1e-9 ? std::atan2(X, Y) : Else;
	}

	void Keeper::Drift(const Seen& In)
	{
		const double Dt = std::clamp(In.RealDt, 0.0, 0.25);
		if (With >= 0)
		{
			const SeaShow::ShipOut* Ship = In.Show ? In.Show->Ship(With) : nullptr;
			if (Ship && Ship->bShown && Ship->Doing != SeaShow::Fate::Gone)
			{
				Water.X += Ship->At.X - WithX;
				Water.Y += Ship->At.Y - WithY;
				WithX = Ship->At.X;
				WithY = Ship->At.Y;
				DriftX = Ship->Speed * std::sin(Ship->Heading * Rad);
				DriftY = Ship->Speed * std::cos(Ship->Heading * Rad);
				return;
			}
			With = -1;
		}
		// The ships about the place he looks at carry the view along, the nearest most; from high up they are many and go
		// all ways, so it hardly moves, and low beside a line it keeps pace with her.
		const Vec At = Free.Pivot();
		const double Reach = std::max(600.0, 0.8 * Free.Arm());
		double W = 0.0, X = 0.0, Y = 0.0;
		if (In.Show)
			for (const SeaShow::ShipOut& Ship : In.Show->Ships())
			{
				if (!Fights(Ship)) continue;
				const double Dx = (Ship.At.X - At.X) / Reach, Dy = (Ship.At.Y - At.Y) / Reach, D2 = Dx * Dx + Dy * Dy;
				if (D2 > 9.0) continue;
				const double K = std::exp(-D2), H = Ship.Heading * Rad;
				W += K;
				X += K * Ship.Speed * std::sin(H);
				Y += K * Ship.Speed * std::cos(H);
			}
		const double Ease = 1.0 - std::exp(-Dt / 0.8), Over = std::max(W, 0.25);
		DriftX += (X / Over - DriftX) * Ease;
		DriftY += (Y / Over - DriftY) * Ease;
		Water.X += DriftX * Dt * In.Pace;
		Water.Y += DriftY * Dt * In.Pace;
	}

	bool Keeper::OverFleet(const Seen& In, double Else, Vec& OutMid, double& OutHeading) const
	{
		double Mx = 0.0, My = 0.0;
		int N = 0;
		if (In.Show)
			for (const SeaShow::ShipOut& Ship : In.Show->Ships())
			{
				if (Ship.Side != In.MySide || !Fights(Ship)) continue;
				Mx += Ship.At.X;
				My += Ship.At.Y;
				++N;
			}
		if (N == 0) return false;
		OutMid = Vec{ Mx / N, My / N, 0.0 };
		OutHeading = TowardEnemy(In, OutMid, Else);
		// (a little toward the enemy)
		OutMid += Vec{ 500.0 * std::sin(OutHeading), 500.0 * std::cos(OutHeading), 0.0 };
		return true;
	}

	bool Keeper::HasHis(const Seen& In) const
	{
		if (!In.Show) return false;
		const double H = Free.Heading(), Arm = Free.Arm(), Back = Arm * std::cos(Free.Tilt()), Half = std::tan(0.46 * Lens * Rad);
		const Vec At = Free.Pivot();
		const double Ex = At.X - Back * std::sin(H), Ey = At.Y - Back * std::cos(H);
		for (const SeaShow::ShipOut& Ship : In.Show->Ships())
		{
			if (Ship.Side != In.MySide || !Fights(Ship)) continue;
			const double Dx = Ship.At.X - Ex, Dy = Ship.At.Y - Ey, Ahead = Dx * std::sin(H) + Dy * std::cos(H), Aside = Dx * std::cos(H) - Dy * std::sin(H);
			if (Ahead > 0.4 * Back && Ahead < 2.0 * Back + 1500.0 && std::fabs(Aside) < Half * Ahead) return true;
		}
		return false;
	}

	void Keeper::KeepWith(const SeaShow::ShipOut* Ship)
	{
		With = Ship ? Ship->Key : -1;
		if (!Ship) return;
		WithX = Ship->At.X;
		WithY = Ship->At.Y;
	}

	void Keeper::GoTo(const Vec& Place, double Arm, double Heading, double Tilt)
	{
		const bool bWasLow = IsLow();
		const double Zoom = Free.ZoomOf(Arm);
		Vec Left, Speed, Push;
		Glide.Now(Left, Speed, Push);
		// (from where the view comes to rest by his own hand)
		const Vec Go = Place - (Free.Ref() + Free.WantRel());
		const double Far = std::hypot(Go.X, Go.Y), Near = std::max(std::min(Free.Arm(), Arm), 60.0);
		const double ToTilt = std::isfinite(Tilt) ? Tilt : Free.WantTilt();
		bDown = !bWasLow && ToTilt < 6.0 * Rad && Arm < 500.0 && Far > 2.0 * Near;
		DownTilt = ToTilt;
		DownZoom = Zoom;
		// So far for so near a view that a glide would be a smear; and along the water sooner still, for ships stand in the way.
		if (Far > (bWasLow && ToTilt < 6.0 * Rad ? 6.0 : 14.0) * Near)
		{
			const double To = std::isfinite(Heading) ? Heading : Free.Heading();
			const Vec F{ std::sin(To) * std::cos(ToTilt), std::cos(To) * std::cos(ToTilt), -std::sin(ToTilt) };
			Free.Begin(Place - F * Arm, Place, Water);
			Glide.For = 0.0;
			bOwedCut = true;
			bDown = false;
			return;
		}
		Free.Want(Heading, bDown ? Kept : Tilt, bDown ? Kept : Zoom);
		Glide.To(Vec{}, Speed, Push, Go, std::clamp(0.7 + 0.42 * std::sqrt(Far / Near), 0.8, 3.4));
	}

	bool Keeper::IsLow() const
	{
		return bDown || (Free.WantTilt() < 6.0 * Rad && Free.ArmOf(Free.WantZoom()) < 500.0);
	}

	void Keeper::Low(const Seen& In, int Piece)
	{
		if (IsLow())
		{
			Free.Want(Kept, bBack ? BackTilt : FleetTilt * Rad, bBack ? BackZoom : Free.ZoomOf(FleetArm));
			bBack = bDown = false;
			return;
		}
		BackTilt = Free.WantTilt();
		BackZoom = Free.WantZoom();
		bBack = true;
		const SeaShow::ShipOut* Ship = Lead(In, Piece);
		if (!Ship && In.Show)
		{
			// (nobody in hand: the ship nearest the middle of the picture, if there is one near)
			const Vec At = Free.Pivot();
			double Best = std::max(1500.0, 0.6 * Free.Arm());
			for (const SeaShow::ShipOut& One : In.Show->Ships())
				if (const double D = std::hypot(One.At.X - At.X, One.At.Y - At.Y); Fights(One) && D < Best) { Best = D; Ship = &One; }
		}
		if (!Ship)
		{
			Free.Want(Kept, 2.5 * Rad, Free.ZoomOf(220.0));
			return;
		}
		const double Long = LongOf(In, *Ship), H = Ship->Heading * Rad, Arm = std::clamp(1.15 * Long, 110.0, 300.0);
		const Vec At{ Ship->At.X + 0.1 * Long * std::sin(H), Ship->At.Y + 0.1 * Long * std::cos(H), 10.0 };
		const double To = TowardEnemy(In, At, H), Hand = Turned(Free.Heading() - To) >= 0.0 ? 1.0 : -1.0;
		// (a ship of his: past her at the enemy, she to one side; one of theirs: from where he looks at her now)
		GoTo(At, Arm, Ship->Side == In.MySide ? To + Hand * 18.0 * Rad : Kept, 2.5 * Rad);
		KeepWith(Ship);
	}

	void Keeper::Follow(const Seen& In, SeaAdmiral::Desk& Desk, FreeEye::Input& Feed)
	{
		const bool bRide = Desk.Looking() == SeaAdmiral::View::Ride;
		const int Piece = bRide ? Desk.RideOn() : Desk.Looking() == SeaAdmiral::View::Fleet ? Desk.Locked() : -1;
		const SeaShow::ShipOut* Ship = Lead(In, Piece);
		if (Piece >= 0 && !Ship) Desk.LetGo();
		const bool bNew = Ship && (Piece != WasPiece || (bRide && Was != SeaAdmiral::View::Ride));
		if (Was == SeaAdmiral::View::Ride && (!Ship || !bRide) && bBack)
		{
			// (ashore from her: up again to where he looked from)
			Free.Want(Free.Heading(), BackTilt, BackZoom);
			bBack = false;
		}
		if (!Ship)
		{
			WasPiece = Followed = -1;
			return;
		}
		const double Long = LongOf(In, *Ship), H = Ship->Heading * Rad, Fast = Ship->Speed * In.Pace;
		if (bNew)
		{
			CraneT = -1.0;
			With = -1;
			Vec Place, Speed, Push;
			Glide.Now(Place, Speed, Push);
			if (Glide.On()) Glide.To(Vec{}, Speed, Push, Speed * 0.2, 0.4);
			if (bRide)
			{
				if (!bBack)
				{
					BackTilt = Free.WantTilt();
					BackZoom = Free.WantZoom();
					bBack = true;
				}
				const SeaShow::ShipOut* Foe = In.Show->Ship(Ship->Aim);
				const Vec At{ Ship->At.X, Ship->At.Y, 0.0 };
				const double To = Foe && Fights(*Foe) ? std::atan2(Foe->At.X - At.X, Foe->At.Y - At.Y) : TowardEnemy(In, At, H);
				// (behind her shoulder: she fills one side of the picture, whom she fights stands in the other)
				const double Off = Turned(To - H), Hand = Off >= 0.0 ? -1.0 : 1.0;
				Free.Want(To + Hand * 20.0 * Rad, 5.0 * Rad, Free.ZoomOf(0.8 * Long + 40.0));
			}
			else if (Free.ArmOf(Free.WantZoom()) > 2500.0)
			{
				Free.Want(Kept, Kept, Free.ZoomOf(1100.0));
			}
			// (near the water already and she is some way off: a cut to her, for the glide would run through the ships between)
			const Vec At{ Ship->At.X, Ship->At.Y, Ship->Heave + 0.045 * Long }, From = Free.Pivot();
			const double Arm = Free.ArmOf(Free.WantZoom());
			if (Free.Arm() < 500.0 && std::hypot(At.X - From.X, At.Y - From.Y) > 2.0 * std::max(std::min(Free.Arm(), Arm), 60.0))
			{
				const double To = Free.WantHeading(), Tilt = Free.WantTilt();
				const Vec F{ std::sin(To) * std::cos(Tilt), std::cos(To) * std::cos(Tilt), -std::sin(Tilt) };
				Free.Begin(At - F * Arm, At, Water);
				bOwedCut = true;
				bDown = false;
			}
		}
		// Aboard her the view turns as she turns, but never faster than an easy swing of the head: at a fast pace she would
		// whip it round.
		const double Dt = std::clamp(In.RealDt, 0.0, 0.25);
		// (from following her to riding her the heading goes on as it stood: the eye takes any step of it as her turn)
		if (bNew && Followed != Ship->Key)
		{
			RideHead = H;
			RideTurn = 0.0;
		}
		RideTurn += (std::clamp(2.0 * Turned(H - RideHead), -RideFastest * Rad, RideFastest * Rad) - RideTurn) * (1.0 - std::exp(-Dt / 0.35));
		RideHead += RideTurn * Dt;
		WasPiece = Piece;
		Followed = Ship->Key;
		Feed.bLock = true;
		Feed.AnchorId = Ship->Key;
		Feed.Anchor = Vec{ Ship->At.X, Ship->At.Y, Ship->Heave + 0.045 * Long };
		Feed.bAnchorVel = true;
		Feed.AnchorVel = Vec{ Fast * std::sin(H), Fast * std::cos(H), 0.0 };
		Feed.AnchorHeading = RideHead;
		Feed.bRide = bRide;
		Feed.AnchorClear = 0.5 * Long + 12.0;
	}

	// ---- The opening ----------------------------------------------------------------------------------------------------------

	void Keeper::Open(const Seen& In)
	{
		*this = Keeper();
		bOpen = true;
		Free.Set = SeaFreeEye::SeaSettings(In.Aspect, In.Ceiling);
		AspectFitted = In.Aspect;
		const SeaShow::ShipOut* Flag = nullptr;
		if (In.Show)
			for (const SeaShow::ShipOut& Ship : In.Show->Ships())
			{
				if (Ship.Side != In.MySide || !Fights(Ship)) continue;
				// (his heaviest, the van of his line first)
				if (!Flag || WeightOf(Ship.Class) > WeightOf(Flag->Class) || (WeightOf(Ship.Class) == WeightOf(Flag->Class) && Ship.Key < Flag->Key)) Flag = &Ship;
			}
		if (!Flag)
		{
			const double Mid = 0.5 * In.BoardSize;
			Free.Begin(Vec{ Mid, Mid - 2000.0, 600.0 }, Vec{ Mid, Mid, 0.0 }, Water);
			return;
		}
		const double Long = LongOf(In, *Flag), H = Flag->Heading * Rad, Arm = 0.72 * Long + 30.0, Tilt = 2.2 * Rad;
		const Vec At{ Flag->At.X + 0.12 * Long * std::sin(H), Flag->At.Y + 0.12 * Long * std::cos(H), 11.0 };
		const double To = TowardEnemy(In, At, H);
		// Off which quarter: the one with the more open water about the eye and on the way it looks, and she not square
		// between him and the enemy.
		double Best = -1e18, View = To;
		Vec Stand = At;
		for (const double Hand : { 26.0, -26.0, 40.0, -40.0 })
		{
			const double Head = To + Hand * Rad;
			const Vec Eye = At - Vec{ std::sin(Head), std::cos(Head), 0.0 } * Arm;
			const double Clear = std::min(NearestHull(In, Eye.X, Eye.Y), 45.0), Across = std::fabs(std::sin(Head - H));
			const double Good = Clear * 2.0 - std::fabs(Hand) + 60.0 * std::min(Across, 0.5);
			if (Good <= Best) continue;
			Best = Good;
			Stand = Eye;
			// (she stands in one half of the picture, the enemy's bearing in the other)
			View = To + 0.5 * Hand * Rad;
		}
		const Vec F{ std::sin(View), std::cos(View), 0.0 }, Aim = Stand + F * (Arm * std::cos(Tilt));
		Free.Begin(Stand + Vec{ 0.0, 0.0, Arm * std::sin(Tilt) }, Aim, Water);
		CraneT = 0.0;
		CraneH[0] = View;
		Vec Mid;
		double Toward = View;
		OverFleet(In, View, Mid, Toward);
		CraneH[1] = View + Turned(Toward - View);
		CraneTilt[0] = Tilt;
		CraneTilt[1] = FleetTilt * Rad;
		CraneZoom[0] = Free.ZoomOf(Arm);
		CraneZoom[1] = Free.ZoomOf(FleetArm);
		// (it comes to rest over the middle of his ships)
		CraneTo = Mid - Aim;
	}

	void Keeper::Crane(double Dt)
	{
		if (CraneT < 0.0) return;
		CraneT += Dt;
		if (CraneT <= CraneHold) return;
		const double S = Soft((CraneT - CraneHold) / CraneFor);
		if (!bCraneGone)
		{
			bCraneGone = true;
			Glide.To(Vec{}, Vec{}, Vec{}, CraneTo, CraneFor);
		}
		Free.Want(CraneH[0] + (CraneH[1] - CraneH[0]) * S, CraneTilt[0] + (CraneTilt[1] - CraneTilt[0]) * S, CraneZoom[0] + (CraneZoom[1] - CraneZoom[0]) * S);
		if (CraneT >= CraneHold + CraneFor) CraneT = -1.0;
	}

	// ---- One frame -------------------------------------------------------------------------------------------------------------

	double Keeper::Swell::Floor(double X, double Y) const
	{
		return std::max(Sea ? Sea->Floor(X, Y) : 0.0, Least);
	}

	double Keeper::ClimbBy(const Seen& In, double Dt)
	{
		const double Arm = Free.Arm(), Way = Free.ArmOf(Free.WantZoom()) - Arm, Fast = Dt > 0.0 && ArmWas > 0.0 ? std::fabs(Arm - ArmWas) / Dt : 0.0;
		ArmWas = Arm;
		const double Level = std::cos(Free.Tilt());
		const Vec Back{ -std::sin(Free.Heading()) * Level, -std::cos(Free.Heading()) * Level, std::sin(Free.Tilt()) }, Eye = Free.Pivot() + Back * Arm - Vec{ 0.0, 0.0, Free.Lift() };
		double Lifts = 0.0;
		if (In.Show && std::fabs(Way) > 5.0)
		{
			// (along the boom, as far as it goes in the next two seconds; it starts slowly, and will be faster than it is)
			constexpr double Whole = 0.8, Ahead = 2.0;
			const double Speed = std::max(Fast, std::fabs(Way));
			for (double T = 0.0; T < Ahead; T += 0.04)
			{
				const double Gone = std::min(Speed * T, std::fabs(Way));
				const Vec At = Eye + Back * (Way < 0.0 ? -Gone : Gone);
				Lifts = std::max(Lifts, (Floor.Floor(At.X, At.Y) + Free.Set.FloorClear - At.Z) * (1.0 - Soft((T - Whole) / (Ahead - Whole))));
				if (Gone >= std::fabs(Way)) break;
			}
		}
		// (the wheel asks all at once; the climb begins and ends softly)
		constexpr double Ease = 5.0;
		for (double Left = Dt; Left > 0.0; Left -= 0.01)
		{
			const double Step = std::min(Left, 0.01);
			Climbing += (Ease * Ease * (Lifts - Climbed) - 2.0 * Ease * Climbing) * Step;
			Climbed += Climbing * Step;
		}
		return Climbed > 0.01 ? Eye.Z - Free.Set.FloorClear + Climbed : -1.0e9;
	}

	bool Keeper::Films(const SeaAdmiral::Desk& Desk, double RealDt)
	{
		if (!Desk.Closing()) OverFor = 0.0;
		else if (std::isfinite(RealDt)) OverFor += std::clamp(RealDt, 0.0, 0.25);
		// (the last blow is seen where he saw it fall)
		return Desk.Looking() == SeaAdmiral::View::Film || OverFor > 1.6;
	}

	Shot Keeper::Frame(const Seen& In, SeaAdmiral::Desk& Desk, SeaFreeEye::Hands& Hands, const Shot* Film)
	{
		// (N has passed the quiet over: as the battle opened, low past his flagship at the enemy, now in range)
		const bool bArrives = Desk.TakeArrival() && !Film;
		if (!bOpen || bArrives) Open(In);
		if (bArrives) bOwedCut = true;
		const double Dt = std::isfinite(In.RealDt) ? std::clamp(In.RealDt, 0.0, 0.25) : 0.0;
		const double Aspect = std::isfinite(In.Aspect) && In.Aspect > 0.1 ? In.Aspect : 16.0 / 9.0;
		Free.Set.EyeMost = In.Ceiling;
		// (a ship to follow this far off in the picture is glided to, farther is a cut)
		Free.Set.CutBeyond = std::max(SeaFreeEye::CutBeyond, 2.0 * Free.Arm());
		if (Aspect != AspectFitted)
		{
			SeaFreeEye::FitLens(Free.Set, Aspect);
			AspectFitted = Aspect;
		}
		Floor.Take(In);

		bool bHis = SeaFreeEye::HandsMove(Hands);
		// (a film that has found nothing to show yet has no picture)
		bool bFilm = Film && (Film->Look - Film->Eye).Length() > 1.0;
		if (bFilm && !bFilmed)
		{
			FilmFor = 0.0;
			// (his hand on the camera as the battle ends, his ships before him: the film waits. A key still down as it begins
			// does not call it off.)
			if (bHis && Desk.Looking() != SeaAdmiral::View::Film && HasHis(In))
			{
				OverFor = 0.6;
				bFilm = false;
			}
		}
		if (bFilm && bHis && FilmFor < 0.5) bHis = false;
		FilmFor += Dt;
		if (bFilm && bHis)
		{
			// (his hand on the camera while the film runs: it is his from where it stands, the film's own cut in this frame with it)
			if (Desk.Looking() == SeaAdmiral::View::Film) Desk.Press("back");
			OverFor = -8.0;
			bFilm = bFilmed = false;
			bOwedCut = bOwedCut || Film->bCut;
			Free.Begin(Film->Eye, Film->Look, Water);
			Glide.For = 0.0;
			CraneT = -1.0;
			With = -1;
			bBack = false;
			Lens = Film->Lens;
			LensSwing = 0.0;
			Was = SeaAdmiral::View::Fleet;
		}
		if (bFilmed && !bFilm)
		{
			bOwedCut = true;
			// (the battle has gone on while he watched: back to his ships, if they have left the place he looked at)
			Vec Mid;
			double To = Free.Heading();
			if (Desk.Looking() == SeaAdmiral::View::Fleet && Desk.Locked() < 0 && !HasHis(In) && OverFleet(In, To, Mid, To))
			{
				const double Tilt = FleetTilt * Rad;
				const Vec F{ std::sin(To) * std::cos(Tilt), std::cos(To) * std::cos(Tilt), -std::sin(Tilt) };
				Free.Begin(Mid - F * FleetArm, Mid, Water);
				Glide.For = 0.0;
				With = -1;
				bBack = bDown = false;
			}
		}
		bFilmed = bFilm;
		if (bFilm) CraneT = -1.0;

		Drift(In);
		if (bHis && CraneT >= 0.0)
		{
			CraneT = -1.0;
			// (what the crane had still to go comes to a soft stop)
			Vec Place, Speed, Push;
			Glide.Now(Place, Speed, Push);
			if (Glide.On()) Glide.To(Vec{}, Speed, Push, Speed * 0.3, 0.6);
			Free.Want(Free.Heading(), Free.Tilt(), Free.Zoom());
		}
		double X = 0.0, Y = 0.0;
		if (Desk.TakeLook(X, Y))
		{
			CraneT = -1.0;
			const double Arm = Free.ArmOf(Free.WantZoom());
			GoTo(Vec{ X, Y, Arm < 500.0 ? 10.0 : 0.0 }, Arm, Kept, Kept);
			// (sent to a ship, it stays with her)
			int Key = -1;
			KeepWith(In.Show && NearestHull(In, X, Y, &Key) < 60.0 ? In.Show->Ship(Key) : nullptr);
		}
		int Piece = -1;
		if (Desk.TakeLow(Piece))
		{
			CraneT = -1.0;
			if (Desk.Looking() == SeaAdmiral::View::Fleet) Low(In, Piece);
		}
		const bool bPans = Hands.SlideRight != 0.0 || Hands.SlideAhead != 0.0 || (Hands.Bits & (SeaFreeEye::PanLeft | SeaFreeEye::PanRight | SeaFreeEye::PanAhead | SeaFreeEye::PanBack));
		// (sliding the view off a ship he follows lets go of her; turning, tilting and the wheel do not)
		if (bPans && !bFilm)
		{
			With = -1;
			if (Followed >= 0) Desk.LetGo();
		}

		FreeEye::Input Feed = bFilm ? FreeEye::Input() : SeaFreeEye::InputOf(Hands, Dt, Aspect);
		Hands.Wheel = Hands.Pinch = Hands.Twist = Hands.SlideRight = Hands.SlideAhead = 0.0;
		Hands.bJ = Hands.bC = Hands.bClick = Hands.bDouble = false;
		Hands.Tab = 0;
		Crane(Dt);
		if (Glide.On())
		{
			const Vec Before = Glide.At(Glide.T);
			Glide.T += Dt;
			Water += Glide.At(Glide.T) - Before;
		}
		if (bDown && (bHis || Followed >= 0 || Glide.T >= 0.55 * Glide.For))
		{
			if (!bHis && Followed < 0) Free.Want(Kept, DownTilt, DownZoom);
			bDown = false;
		}
		Feed.Aspect = Aspect;
		Feed.Frame = Water;
		Feed.bBox = true;
		Feed.BoxMin = Vec{ -SeaFreeEye::BoxMargin, -SeaFreeEye::BoxMargin, SeaFreeEye::BoxLow };
		Feed.BoxMax = Vec{ In.BoardSize + SeaFreeEye::BoxMargin, In.BoardSize + SeaFreeEye::BoxMargin, In.Ceiling };
		Follow(In, Desk, Feed);
		Was = Desk.Looking();
		if (Free.Locked() >= 0 && !Feed.bLock && Free.WantZoom() < Free.Zoom() && !bBack) Free.Want(Kept, Kept, Free.Zoom());
		if (Feed.Rise > 0.0)
		{
			// (as SeaFreeEye::Step: a rise is never more than the ceiling has room for)
			const double Arm = std::max(Free.Arm(), Free.ArmOf(Free.WantZoom())), Up = std::max({ std::sin(Free.Tilt()), std::sin(Free.WantTilt()), 0.0 });
			const double Room = In.Ceiling - (Free.Ref().Z + Free.WantRel().Z + Free.Lift()) - Arm * Up;
			const double Step = Free.Set.RiseRate * std::max(Free.Arm(), Free.Set.PanArmLeast) * Dt;
			Feed.Rise = Step > 0.0 ? std::clamp(Room / Step, 0.0, Feed.Rise) : 0.0;
		}
		Climb.Least = ClimbBy(In, Dt);
		Climb.Sea = Floor.Sea;
		Floor.Sea = &Climb;
		const FreeEye::Pose P = Free.Update(Feed, Dt, &Floor);
		if (const double Nearest = Free.ZoomOf(ArmNear); Free.WantZoom() < Nearest) Free.Want(Kept, Kept, Nearest);
		if (bFilm) return *Film;

		Shot Out;
		Out.Eye = P.Eye;
		Out.Look = P.Look;
		Out.bCut = P.bCut || bOwedCut;
		bOwedCut = false;
		const double Want = SeaFreeEye::HorizontalLens(P.Fov, Aspect);
		if (Out.bCut)
		{
			Lens = Want;
			LensSwing = 0.0;
		}
		else SeaFreeEye::EaseLens(Lens, LensSwing, Want, Dt);
		Out.Lens = Lens;
		return Out;
	}
}
