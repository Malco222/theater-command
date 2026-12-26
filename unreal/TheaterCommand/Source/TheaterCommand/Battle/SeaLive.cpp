#include "Battle/SeaLive.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <utility>

namespace SeaLive
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		size_t PastSpace(const std::string& S, size_t At)
		{
			while (At < S.size() && (S[At] == ' ' || S[At] == '\n' || S[At] == '\r' || S[At] == '\t')) ++At;
			return At;
		}

		/** Past the string whose opening quote stands at At. */
		size_t PastString(const std::string& S, size_t At)
		{
			for (++At; At < S.size() && S[At] != '"'; ++At)
				if (S[At] == '\\') ++At;
			return std::min(At + 1, S.size());
		}

		size_t PastValue(const std::string& S, size_t At)
		{
			int Deep = 0;
			while (At < S.size())
			{
				const char C = S[At];
				if (C == '"')
				{
					At = PastString(S, At);
					if (Deep == 0) return At;
					continue;
				}
				if (C == '{' || C == '[') ++Deep;
				if (C == '}' || C == ']')
				{
					if (Deep == 0) return At; // (a number's or a word's end: the object's own bracket)
					if (--Deep == 0) return At + 1;
				}
				if (C == ',' && Deep == 0) return At;
				++At;
			}
			return At;
		}

		/** A number of the battle's own from its opening (FNV-1a), so its hour, its waves and its dice are the same each time
		 * it is opened and another battle's are others. */
		uint32_t SeedOf(const std::string& Text)
		{
			uint32_t H = 2166136261u;
			for (const char C : Text) H = (H ^ static_cast<unsigned char>(C)) * 16777619u;
			return H % 1000000007u + 1u;
		}

		std::string Numbered(double V)
		{
			char B[40];
			std::snprintf(B, sizeof(B), "%.3f", V);
			return B;
		}

		/** The night's pace in what the rules are asked for (TC.convoyPace), battle seconds to a real one by its tempo: the empty
		 * hours their own; what he watches quicker than it is shown, for it is fetched by the second and shown by this clock. */
		constexpr double NightRate[] = { 600.0, 90.0, 8.0, 4.0 };
		double RateOf(SeaNight::Tempo Goes) { return NightRate[static_cast<size_t>(Goes)]; }
	}

	std::string FieldText(const std::string& Source, const char* Key)
	{
		size_t At = PastSpace(Source, 0);
		if (At >= Source.size() || Source[At] != '{') return {};
		++At;
		while (At < Source.size())
		{
			At = PastSpace(Source, At);
			if (At >= Source.size() || Source[At] != '"') return {};
			const size_t NameEnd = PastString(Source, At);
			const std::string Name = Source.substr(At + 1, NameEnd - At - 2);
			At = PastSpace(Source, NameEnd);
			if (At >= Source.size() || Source[At] != ':') return {};
			At = PastSpace(Source, At + 1);
			const size_t ValueEnd = PastValue(Source, At);
			if (Name == Key) return Source.substr(At, ValueEnd - At);
			At = PastSpace(Source, ValueEnd);
			if (At >= Source.size() || Source[At] != ',') return {};
			++At;
		}
		return {};
	}

	bool Action::Ask(const char* Function, const std::string& Arguments, std::string& Reply)
	{
		std::string Error;
		Reply.clear();
		if (Call && Call(Function, Arguments, Reply, Error))
		{
			InARow = 0;
			return true;
		}
		++Failures;
		++InARow;
		LastError = std::string(Function) + ": " + (Error.empty() ? "no answer" : Error);
		return false;
	}

	bool Action::Read(const std::string& Reply, SeaFeed::Frame& Out, bool bNow)
	{
		Json J;
		std::string Error;
		if (!AirFeed::Parse(Reply, J, Error) || !J["units"].IsArray() || !SeaFeed::ReadView(J, Kept, Out))
		{
			++Failures;
			++InARow;
			LastError = "a view does not read: " + (Error.empty() ? Reply.substr(0, 80) : Error);
			return false;
		}
		++Views;
		if (bNight) Hour = SeaNight::ReadWord(J);
		His.Take(J);
		if (bNight)
		{
			Unread.emplace_back(Out.Head.T, std::move(J));
			if (bNow) Reaches(Out.Head.T, true);
		}
		return true;
	}

	void Action::Reaches(double At, bool bAll)
	{
		while (!Unread.empty() && (bAll || Unread.front().first <= At + 1e-9))
		{
			Pack.Take(Unread.front().second);
			ReadAt = Unread.front().first;
			Unread.pop_front();
		}
	}

	void Action::NightAhead(double& X, double& Y) const
	{
		double ShownX = 0.0, ShownY = 0.0;
		X = Y = 0.0;
		if (!bNight || ReadAt <= T + 1e-9) return;
		Night.Middle(ReadAt, X, Y);
		Night.Middle(T, ShownX, ShownY);
		X -= ShownX;
		Y -= ShownY;
	}

	bool Action::NightLook()
	{
		double X = 0.0, Y = 0.0, Ax = 0.0, Ay = 0.0;
		if (!bNight || !Pack.TakeLook(X, Y)) return false;
		NightAhead(Ax, Ay);
		His.Visit(X - Ax, Y - Ay);
		return true;
	}

	std::vector<std::string> Action::NightSounds()
	{
		std::vector<std::string> Out;
		if (bNight) Out = Pack.TakeSounds();
		if (!Out.empty()) His.Touched();
		return Out;
	}

	ConvoyDesk::Lens Action::NightGlass(const SeaAdmiral::Lens& Of) const
	{
		double Ax = 0.0, Ay = 0.0;
		NightAhead(Ax, Ay);
		ConvoyDesk::Lens L;
		if (Of.OnScreen) L.OnScreen = [On = Of.OnScreen, Ax, Ay](double X, double Y, double Up, double& U, double& V, double& Deep) { return On(X - Ax, Y - Ay, Up, U, V, Deep); };
		if (Of.SeaUnder) L.SeaUnder = [Under = Of.SeaUnder, Ax, Ay](double U, double V, double& X, double& Y)
		{
			const bool bSea = Under(U, V, X, Y);
			X += Ax;
			Y += Ay;
			return bSea;
		};
		return L;
	}

	void Action::Count()
	{
		if (bCounted || Over()) return;
		std::string Reply, Error;
		Json J;
		// (rules without it, or with nothing to work at: never asked again; it is no trouble of the night's)
		bCounted = !Call || !Call("convoyCount", "[2]", Reply, Error) || !AirFeed::Parse(Reply, J, Error) || !J.IsObject() || J["done"].Truth();
	}

	bool Action::Begin(const Rules& InRules, const std::string& Function, const std::string& Arguments, std::string& OutWhy)
	{
		Call = InRules;
		std::string Reply;
		if (!Ask(Function.c_str(), Arguments, Reply))
		{
			OutWhy = LastError;
			return false;
		}
		Json J;
		std::string Error;
		if (!AirFeed::Parse(Reply, J, Error) || !J["view"]["units"].IsArray() || !J["look"].IsObject())
		{
			OutWhy = Reply == "null" || Reply.empty() ? "the rules have no such battle" : "its opening does not read" + (Error.empty() ? std::string() : ": " + Error);
			return false;
		}
		const std::string Look = FieldText(Reply, "look"), View = FieldText(Reply, "view");
		Opening = "{\"key\":\"live\",\"seed\":" + std::to_string(SeedOf(Look)) + ",\"step\":1,\"field\":" + Look + ",\"views\":[" + View + "]}";
		if (!SeaFeed::ReadView(J["view"], Kept, Last))
		{
			OutWhy = "its first view does not read";
			return false;
		}
		T = Fed = Last.Head.T;
		His.Begin(J);
		Hour = SeaNight::ReadWord(J["view"]);
		bNight = Hour.bIs;
		if (bNight)
		{
			Night.Begin(T, Hour);
			Pack.Begin(J);
			ReadAt = T;
			if (!Ask("convoyPace", "[{\"quiet\":600,\"tense\":90,\"run\":8,\"scene\":4}]", Reply))
			{
				OutWhy = LastError;
				return false;
			}
		}
		// (the shared clock opens held; from here on a battle second asked is one given)
		if (!Ask("battleSpeed", "[1]", Reply))
		{
			OutWhy = LastError;
			return false;
		}
		return true;
	}

	void Action::Fail(const std::string& Why)
	{
		if (bFailed) return;
		bFailed = true;
		LastError = Why;
		End.clear();
		His.Failed();
		if (bNight) Pack.Failed();
	}

	void Action::Orders()
	{
		bool bAny = false;
		if (bNight) His.TakeOrders(); // (the fleets' desk has no word in it)
		for (const std::string& Order : bNight ? Pack.TakeOrders() : His.TakeOrders())
		{
			bool bOk = false;
			std::string Reply;
			if (!bOver && !bFailed && Ask(bNight ? "convoyOrder" : "battleOrder", "[" + Order + "]", Reply))
			{
				Json J;
				std::string Error;
				bOk = AirFeed::Parse(Reply, J, Error) && J["ok"].Truth();
				bAny = true;
				bHanded = bHanded || (bOk && Order.find("\"dice\"") != std::string::npos);
			}
			++OrdersSent;
			OrdersRefused += bOk ? 0 : 1;
			if (bNight) Pack.Answered(bOk);
			else His.Answered(bOk);
		}
		std::string Reply;
		SeaFeed::Frame F;
		if (!bAny || !Ask("battleView", "[]", Reply) || !Read(Reply, F, true)) return;
		// (the rules tell an event once: what this view tells is shown with the next that is)
		Owed.insert(Owed.end(), F.Events.begin(), F.Events.end());
		if (F.bZones)
		{
			OwedZones = F.Zones;
			bOwedZones = true;
		}
		if (F.Head.bOver && !bOver)
		{
			bOver = true;
			OverAt = T;
			Last.Head = F.Head;
		}
	}

	bool Action::Fetch(double Seconds, std::vector<SeaFeed::Frame>& Given)
	{
		std::string Reply;
		SeaFeed::Frame F;
		if (!Ask("battleTick", "[" + Numbered(Seconds) + "]", Reply) || !Read(Reply, F))
		{
			if (InARow >= FailuresMost) Fail(LastError);
			return false;
		}
		if (!Owed.empty())
		{
			F.Events.insert(F.Events.begin(), Owed.begin(), Owed.end());
			Owed.clear();
		}
		if (bOwedZones && !F.bZones)
		{
			F.Zones = OwedZones;
			F.bZones = true;
		}
		bOwedZones = false;
		if (F.Head.bOver)
		{
			bOver = true;
			OverAt = F.Head.T;
		}
		else if (F.Head.T <= Fed + 1e-9)
		{
			// (the rules' clock stands: asked again next frame, and given up when it never moves)
			if (++InARow >= FailuresMost * 10) Fail("the battle's clock stands still");
			return false;
		}
		if (F.Head.T > Fed + 1e-9)
		{
			Fed = F.Head.T;
			Last = F;
			Given.push_back(std::move(F));
		}
		else
		{
			// (over on the very second it was asked: what it told goes with the first of the seconds after)
			Owed = F.Events;
			F.Events.clear();
			Last = F;
		}
		return true;
	}

	double Action::RunOn(std::vector<SeaFeed::Frame>& Given)
	{
		double Goal = T + std::min(Owing, LongestRun);
		if (Awaits >= T) Goal = std::min(Goal, Awaits);
		const bool bChase = His.Chases();
		// (the battle time of the first ship lost in the views that are not shown yet)
		const auto Loss = [&]()
		{
			double First = 1e18;
			for (auto View = Given.rbegin(); bChase && View != Given.rend() && View->Head.T > T + 1e-9; ++View)
				if (std::any_of(View->Events.begin(), View->Events.end(), [](const SeaShow::Event& E) { return E.What == "sea:sunk" || E.What == "sea:burning"; })) First = View->Head.T;
			return First;
		};
		const auto Hurries = [&]() { return bChase ? His.Chases() : His.Hurries(); };
		while (!bOver && !bFailed && Hurries() && Fed <= Goal + 1e-9 && Loss() > Goal + LongStride && Fetch(LongStride, Given)) {}
		// (stopped short by the first contact, or by the loss of a ship: the picture goes on from just before it)
		const double To = std::max(T, std::min({ Goal, Hurries() && !Over() ? Fed : Fed - LongStride, Loss() - LongStride }));
		Owing = std::max(Owing - (To - T), 0.0);
		return T = To;
	}

	bool Action::FetchNight(const SeaNight::Clock::Question& Q, std::vector<SeaFeed::Frame>& Given)
	{
		char Real[40];
		std::snprintf(Real, sizeof(Real), "[%.9f]", Q.bInStep ? Q.Seconds / RateOf(Hour.Goes) : Q.Seconds);
		std::string Reply;
		SeaFeed::Frame F;
		if (!Ask("battleTick", Real, Reply) || !Read(Reply, F))
		{
			if (InARow >= FailuresMost) Fail(LastError);
			return false;
		}
		if (!Owed.empty())
		{
			F.Events.insert(F.Events.begin(), Owed.begin(), Owed.end());
			Owed.clear();
		}
		if (bOwedZones && !F.bZones)
		{
			F.Zones = OwedZones;
			F.bZones = true;
		}
		bOwedZones = false;
		if (F.Head.bOver && !bOver)
		{
			bOver = true;
			OverAt = std::max(F.Head.T, Fed);
		}
		if (F.Head.T <= Fed + 1e-9)
		{
			// (held, or done: the clock stands, and what it told goes with the next that moves it)
			Owed = std::move(F.Events);
			if (F.bZones)
			{
				OwedZones = std::move(F.Zones);
				bOwedZones = true;
			}
			Last.Head.bOver = F.Head.bOver;
			if (Q.Seconds > 1e-6 && !Hour.bDone && !bOver && ++Stood >= FailuresMost * 200) Fail("the night's clock stands still");
			return false;
		}
		Stood = 0;
		Fed = F.Head.T;
		Night.Told(Fed, Hour, F.Events);
		Last = F;
		Given.push_back(std::move(F));
		return true;
	}

	double Action::StepNight(double Real, std::vector<SeaFeed::Frame>& Given)
	{
		// (his desk's card read, the camera's part begins too)
		if (His.Waiting() && !Pack.Waiting()) His.Press("begin");
		// (his x2 and x4 are this clock's: the rules' own shared one runs on at 1, Begin)
		double Said = 1.0;
		Pack.TakeSpeed(Said);
		Night.Frame(Real, Over() ? 1.0 : Pack.Speed());
		bool bFetched = false;
		for (int K = 0; K < 12 && !Over(); ++K)
		{
			const SeaNight::Clock::Question Q = Night.Next();
			if (Q.Seconds <= 0.0) break;
			bFetched = true;
			if (!FetchNight(Q, Given)) break;
		}
		if (!bFetched) Count();
		const bool bDone = Over() || Hour.bDone;
		while (bDone && Fed <= Night.Now() + 2.0 * Stride)
		{
			SteamOn(Given);
			Night.Told(Fed, Hour, Last.Events);
		}
		T = Night.Show(Over() ? 0.0 : Holds, bDone);
		Reaches(T, Over());
		AskEnd();
		return T;
	}

	void Action::SteamOn(std::vector<SeaFeed::Frame>& Given)
	{
		Last.Events = std::exchange(Owed, {});
		Last.bZones = false;
		Last.Head.T = Fed = Fed + Stride;
		for (SeaShow::Piece& P : Last.Pieces)
		{
			P.Engaged = P.Run = -1;
			if (P.State == "gone" || P.State == "withdrawn") continue;
			P.X += std::sin(P.Face) * P.Speed * Stride;
			P.Y += std::cos(P.Face) * P.Speed * Stride;
		}
		Given.push_back(Last);
	}

	double Action::Step(double RealSeconds, std::vector<SeaFeed::Frame>& Given)
	{
		const double Real = std::isfinite(RealSeconds) ? std::clamp(RealSeconds, 0.0, LongestFrame) : 0.0;
		if (bNight) return StepNight(Real, Given);
		const double Pace = this->Pace();
		Owing = Strolls() ? Owing + Real * std::max(His.Pace() - Pace, 0.0) : 0.0;
		T += Real * Pace;
		int Asked = 0;
		while (!bOver && !bFailed && Fed <= T + 1e-9 && Pace > 0.0 && Fetch(Pace > 4.0 + 1e-9 ? LongStride : Stride, Given))
		{
			// (as fast as N goes the frame's strides are counted, not its seconds; and what stopped it is not run past)
			if (Pace > ApproachPace && (++Asked >= LeapStrides || this->Pace() < Pace)) break;
		}
		// The end: the ships steam on as they lay, their guns silent.
		while (Over() && Fed <= T + 1e-9) SteamOn(Given);
		T = std::min(T, Fed);
		AskEnd();
		return T;
	}

	void Action::AskEnd()
	{
		if (bOver && !bAsked && !bFailed && T >= OverAt + (bHanded ? 0.0 : Linger))
		{
			std::string Reply;
			Json J;
			std::string Error;
			if (Ask("battleEnd", "[]", Reply) && AirFeed::Parse(Reply, J, Error) && J["after"].IsObject())
			{
				bAsked = true;
				End = Reply;
				His.Ended(J);
				if (bNight) Pack.Ended(J);
			}
			else if (++InARow >= FailuresMost)
			{
				Fail(LastError.empty() ? "no after card" : LastError);
			}
		}
	}

	void StandsOf(const SeaShow::Show& Show, const SeaFreeEye::Lengths& Long, std::vector<SeaAdmiral::Stand>& Out)
	{
		Out.clear();
		std::map<int, const SeaShow::ShipOut*> Best;
		for (const SeaShow::ShipOut& Ship : Show.Ships())
		{
			if (Ship.Doing == SeaShow::Fate::Gone) continue;
			const SeaShow::ShipOut*& Is = Best[Ship.Piece];
			// (in her line before limping, limping before going down, the lowest slot of those alike)
			if (!Is || Ship.Doing < Is->Doing || (Ship.Doing == Is->Doing && Ship.Slot < Is->Slot)) Is = &Ship;
		}
		for (const auto& [Piece, Found] : Best)
		{
			const SeaShow::ShipOut* Lead = Show.Ship(Show.LeaderOf(Piece));
			const SeaShow::ShipOut& Ship = Lead ? *Lead : *Found;
			SeaAdmiral::Stand S;
			S.Piece = Piece;
			S.X = Ship.At.X;
			S.Y = Ship.At.Y;
			S.Face = Ship.Heading;
			S.Long = Long.DrawnLong(Ship);
			S.bShown = Ship.bShown;
			S.bAfire = Ship.bBurning;
			for (const SeaShow::ShipOut& Each : Show.Ships())
			{
				const std::string Dye = Each.Piece == Piece && Each.Doing != SeaShow::Fate::Gone && Each.Doing != SeaShow::Fate::Sinking ? Show.DyeOf(Each.Key) : std::string();
				if (!Dye.empty()) S.Dyes.push_back(Dye);
			}
			for (const SeaShow::PlaneOut& Plane : Show.Planes())
			{
				if (Plane.Side == Ship.Side || !Plane.bShown || Plane.bFalling || S.bRaided) continue;
				// (coming on within three kilometres of her, or about her ears)
				const double Dx = Ship.At.X - Plane.At.X, Dy = Ship.At.Y - Plane.At.Y, Off = std::hypot(Dx, Dy), H = Plane.Heading * Pi / 180.0;
				S.bRaided = Off < 900.0 || (Off < 3000.0 && Dx * std::sin(H) + Dy * std::cos(H) > 0.85 * Off);
			}
			Out.push_back(S);
		}
	}

	SeaAdmiral::Lens GlassOf(const FreeEye::Vec& Eye, const FreeEye::Vec& Look, double Lens, double Aspect, double Roll)
	{
		using FreeEye::Vec;
		const Vec F = (Look - Eye).Length() > 1e-6 ? (Look - Eye).Unit() : Vec{ 0.0, 1.0, 0.0 };
		const double Flat = std::hypot(F.X, F.Y);
		const Vec Level = Flat > 1e-6 ? Vec{ F.Y / Flat, -F.X / Flat, 0.0 } : Vec{ 1.0, 0.0, 0.0 };
		const Vec Upright{ Level.Y * F.Z, -Level.X * F.Z, Level.X * F.Y - Level.Y * F.X };
		const double Over = Roll * Pi / 180.0;
		const Vec R = Roll != 0.0 ? Level * std::cos(Over) - Upright * std::sin(Over) : Level;
		const Vec U = Roll != 0.0 ? Upright * std::cos(Over) + Level * std::sin(Over) : Upright;
		const double Wide = std::tan(std::clamp(Lens, 1.0, 170.0) * Pi / 360.0), High = Wide / std::max(Aspect, 0.1);
		SeaAdmiral::Lens L;
		L.OnScreen = [=](double X, double Y, double Up, double& Uo, double& Vo, double& Deep)
		{
			const Vec D{ X - Eye.X, Y - Eye.Y, Up - Eye.Z };
			Deep = D.X * F.X + D.Y * F.Y + D.Z * F.Z;
			if (Deep < 1.0) return false;
			Uo = 0.5 + 0.5 * (D.X * R.X + D.Y * R.Y + D.Z * R.Z) / (Deep * Wide);
			Vo = 0.5 - 0.5 * (D.X * U.X + D.Y * U.Y + D.Z * U.Z) / (Deep * High);
			return true;
		};
		L.SeaUnder = [=](double Us, double Vs, double& X, double& Y)
		{
			const double A = (2.0 * Us - 1.0) * Wide, B = (1.0 - 2.0 * Vs) * High;
			const Vec D = F + R * A + U * B;
			if (D.Z > -1e-4 || Eye.Z <= 0.0) return false;
			const double K = Eye.Z / -D.Z;
			if (K * D.Length() > 80000.0) return false;
			X = Eye.X + D.X * K;
			Y = Eye.Y + D.Y * K;
			return true;
		};
		return L;
	}
}
