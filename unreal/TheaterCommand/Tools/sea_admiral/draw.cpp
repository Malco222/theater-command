// The admiral's screen as the game will draw it, written out as a list for picture.py to paint: the desk of
// Battle/SeaAdmiral on a real battle of the rules (live.ts), brought to one of the moments below.
//   sea_admiral_draw <live.mjs> <widths.txt> <moment> <wide> <high> <out.list>
#include "bench.h"

#include <map>

using namespace Bench;
using SeaAdmiral::Item;
using SeaAdmiral::Shape;
using SeaAdmiral::Sheet;

namespace
{
	/** The picture's own letters' widths (picture.py writes them), so that what is laid out here is what is drawn there. */
	struct Letters
	{
		std::map<unsigned, double> Wide[2];
		explicit Letters(const std::string& Path)
		{
			std::ifstream F(Path);
			int Bold = 0;
			unsigned Code = 0;
			double W = 0.0;
			while (F >> Bold >> Code >> W) Wide[Bold ? 1 : 0][Code] = W;
		}
		double operator()(const std::string& S, int Points, bool bBold) const
		{
			double Sum = 0.0;
			for (size_t I = 0; I < S.size();)
			{
				const unsigned char C = static_cast<unsigned char>(S[I]);
				unsigned Code = C;
				size_t N = 1;
				if (C >= 0xE0) { Code = (C & 15u) << 12 | (static_cast<unsigned char>(S[I + 1]) & 63u) << 6 | (static_cast<unsigned char>(S[I + 2]) & 63u); N = 3; }
				else if (C >= 0xC0) { Code = (C & 31u) << 6 | (static_cast<unsigned char>(S[I + 1]) & 63u); N = 2; }
				const auto It = Wide[bBold].find(Code);
				Sum += It == Wide[bBold].end() ? 0.56 : It->second;
				I += N;
			}
			return Sum * Points * 4.0 / 3.0;
		}
	};

	void Write(const Scene& S, const Sheet& P, const std::string& Path)
	{
		std::ofstream F(Path);
		F << "window " << S.Pw << ' ' << S.Ph << ' ' << S.Scale << '\n';
		F << "eye " << S.Cam.X << ' ' << S.Cam.Y << ' ' << S.Cam.Z << ' ' << S.Cam.Heading << ' ' << S.Cam.Pitch << ' ' << S.Cam.Fov << '\n';
		const Json& U = S.Last["units"];
		for (size_t I = 0; I < U.Count(); ++I)
		{
			const Json& Q = U.At(I);
			if (Q["state"].Str("") == "gone" || Q["state"].Str("") == "withdrawn") continue;
			F << "ship " << Q["extra"]["cls"].Str("dd") << ' ' << Q["x"].Num() << ' ' << Q["y"].Num() << ' ' << Q["face"].Num() * 180.0 / M_PI << ' ' << Q["extra"]["ships"].Int(1) << ' '
			  << (Q["engaged"].Int(-1) >= 0 ? 1 : 0) << ' ' << Q["str"].Num() << '\n';
		}
		for (const Item& T : P.Items)
		{
			F << "item " << static_cast<int>(T.What) << ' ' << static_cast<int>(T.Layer) << ' ' << T.X << ' ' << T.Y << ' ' << T.W << ' ' << T.H << ' ' << T.Radius << ' ' << T.Thick << ' '
			  << T.Fill.Rgb << ' ' << T.Fill.A << ' ' << T.Edge.Rgb << ' ' << T.Edge.A << ' ' << static_cast<int>(T.Size) << ' ' << (T.bBold ? 1 : 0) << ' ' << static_cast<int>(T.Picture) << ' ' << T.Count;
			for (int I = 0; I < T.Count; ++I) F << ' ' << P.Points[static_cast<size_t>(T.First + I)].X << ' ' << P.Points[static_cast<size_t>(T.First + I)].Y;
			F << " |" << (T.Word >= 0 ? P.WordOf(T) : std::string()) << '\n';
		}
	}

	/** Where a piece stands on the screen (its own units), or false. */
	bool Spot(const Scene& S, int Id, double& X, double& Y)
	{
		for (const SeaAdmiral::Stand& A : S.Ships)
			if (A.Piece == Id)
			{
				double U = 0.0, V = 0.0, D = 0.0;
				if (!A.bShown || !S.Cam.On(A.X, A.Y, 6.0, U, V, D) || U < 0.05 || U > 0.95 || V < 0.12 || V > 0.86) return false;
				X = U * S.Wide();
				Y = V * S.High();
				return true;
			}
		return false;
	}

	std::vector<int> Of(const Scene& S, bool bMine, const char* Cls)
	{
		std::vector<int> Ids;
		const Json& U = S.Last["units"];
		for (size_t I = 0; I < U.Count(); ++I)
			if ((U.At(I)["side"].Str("") == S.Last["me"].Str("")) == bMine && U.At(I)["extra"]["cls"].Str("") == Cls && U.At(I)["state"].Str("") == "steady") Ids.push_back(U.At(I)["id"].Int());
		return Ids;
	}

	/** The eye behind his fleet, or behind the middle of both, looking at the enemy's. */
	void Behind(Scene& S, double Back, double High, double Down, double Share, double Turn = 0.0)
	{
		double M[2][3] = {};
		const Json& U = S.Last["units"];
		for (size_t I = 0; I < U.Count(); ++I)
		{
			if (U.At(I)["state"].Str("") == "gone" || U.At(I)["state"].Str("") == "withdrawn") continue;
			double(&A)[3] = M[U.At(I)["side"].Str("") == S.Last["me"].Str("") ? 0 : 1];
			A[0] += U.At(I)["x"].Num();
			A[1] += U.At(I)["y"].Num();
			A[2] += 1.0;
		}
		for (auto& A : M) { A[0] /= std::max(1.0, A[2]); A[1] /= std::max(1.0, A[2]); }
		const double H = std::atan2(M[1][0] - M[0][0], M[1][1] - M[0][1]) * 180.0 / M_PI + Turn;
		S.Cam.Over(M[0][0] + (M[1][0] - M[0][0]) * Share, M[0][1] + (M[1][1] - M[0][1]) * Share, H, Back, High, Down);
	}

	void Rest(Scene& S, Rules& R, double Seconds)
	{
		for (double T = 0.0; T < Seconds; T += 0.05) S.Frame(R, 0.05);
	}

	/** On to a time of the battle, or to its end. (Their fleet breaks off and he is asked whether to pursue: the battle holds
	 * till he says, so the tool says it for him, or it would wait here for ever.) */
	void Till(Scene& S, Rules& R, double BattleT)
	{
		while (S.T < BattleT && !S.D.Over() && S.Last["over"].IsNull())
		{
			S.Frame(R, 0.05);
			if (S.D.AsksChase(1.0)) S.D.Press("no");
		}
	}
}

int main(int N, char** V)
{
	if (N < 7) return 2;
	// (a "+" at its end: with the admiral's orders, BROADSIDE and the dodge, by live.ts's stand-in for them; "*": a night action, with
	// them too)
	std::string Moment = V[3];
	const bool bNight = !Moment.empty() && Moment.back() == '*', bAdmiral = bNight || (!Moment.empty() && Moment.back() == '+');
	if (bAdmiral) Moment.pop_back();
	// ("-rest" at its end: with the row "stepback", and he has touched nothing for nine seconds since)
	const bool bSitsBack = Moment.size() > 5 && Moment.compare(Moment.size() - 5, 5, "-rest") == 0;
	if (bSitsBack) Moment.resize(Moment.size() - 5);
	// (the fleets: "-few" two small lines, "-18" eighteen pieces a side, else the largest)
	const bool bSmall = Moment.find("few") != std::string::npos, bEighteen = Moment.find("-18") != std::string::npos;
	Rules R(V[1], Moment == "after-lost" ? 6 : bSmall ? 0 : bEighteen ? 7 : 5, Moment == "after" ? 3 : Moment.compare(0, 5, "chase") == 0 ? 1 : Moment.find("moon") != std::string::npos ? 4 : 7, true, bAdmiral, bNight);
	Scene S;
	S.D.SetMeasure(Letters(V[2]));
	S.Window(std::atof(V[4]), std::atof(V[5]));
	S.Open(R.Opened);
	Behind(S, 2300.0, 420.0, 8.0, 0.0);
	S.Look(0.05);
	const bool bTips = Moment.compare(0, 5, "setup") == 0 || Moment == "first-order" || Moment.find("tip") != std::string::npos;
	if (!bTips) S.D.Knows({ "pick", "engage", "pace", "plot", "film", "broadside", "focus", "dodge", "silence", "openfire" });
	Rest(S, R, 0.6);
	double X = 0.0, Y = 0.0;

	const auto PointAt = [&](const std::vector<int>& Ids)
	{
		for (const int Id : Ids)
			if (Spot(S, Id, X, Y)) { S.D.Move(X, Y); return Id; }
		return -1;
	};
	const auto Click = [&](int Button) { S.D.Down(Button, X, Y, false, false); S.D.Up(Button, X, Y); };
	/** The guns have been at it for a while. */
	const auto Fight = [&](double T)
	{
		S.D.Press("begin");
		S.D.Key("F", true, false, false, false);
		S.D.Key("Esc", true, false, false, false);
		Till(S, R, T);
	};

	if (Moment.compare(0, 5, "setup") == 0) {}
	else if (Moment == "first-order" || Moment == "first-few")
	{
		for (const int Id : Of(S, true, "bb")) if (S.D.InHand().empty()) S.D.Press("pick:" + std::to_string(Id));
		PointAt(Of(S, false, "bb"));
	}
	else if (Moment == "tip") { S.D.Press("begin"); Rest(S, R, 2.0); }
	else if (Moment == "closing" || Moment == "skip")
	{
		S.D.Press("begin");
		Behind(S, 1500.0, 330.0, 7.0, 0.05);
		Rest(S, R, 2.0);
		if (Moment == "skip") { S.D.Press("nextmoment"); Rest(S, R, 0.8); }
	}
	else if (Moment.compare(0, 5, "range") == 0)
	{
		// (nearly in range: the last two minutes of the way)
		S.D.Press("begin");
		while (S.Last["sea"]["quiet"].Truth() && S.Last["sea"]["minutes"].Int(9) > 2) S.Frame(R, 0.05);
		Behind(S, 1500.0, 330.0, 7.0, 0.05);
		Rest(S, R, 1.0);
	}
	else if (Moment.compare(0, 5, "night") == 0)
	{
		// (the fleets close in the dark; "sight": the enemy just made out; "silent": guns silent till he is near; "guns": the fight)
		S.D.Press("begin");
		if (Moment.find("silent") != std::string::npos) S.D.Press("holdfire");
		if (Moment.find("sight") != std::string::npos || Moment.find("silent") != std::string::npos)
			while (!S.Last["sea"]["night"]["sighted"].Truth() && S.Last["over"].IsNull()) S.Frame(R, 0.05);
		if (Moment.find("silent") != std::string::npos)
			while (S.Last["sea"]["night"]["near"].Num(9999.0) > 2400.0 && !S.Last["sea"]["night"]["met"].Truth()) S.Frame(R, 0.05);
		if (Moment.find("guns") != std::string::npos)
		{
			while (!S.Last["sea"]["night"]["met"].Truth() && S.Last["over"].IsNull()) S.Frame(R, 0.05);
			Till(S, R, S.T + 40.0);
		}
		Behind(S, 1100.0, 330.0, 9.0, 0.0);
		Rest(S, R, 1.0);
	}
	else if (Moment.compare(0, 6, "engage") == 0)
	{
		S.D.Press("begin");
		Till(S, R, 205.0);
		Behind(S, 1500.0, 330.0, 7.0, 0.05);
		S.Look(0.05);
		const std::vector<int> Bb = Of(S, true, "bb");
		for (size_t I = 0; I < Bb.size() && I < 2; ++I) S.D.Press("pick:" + std::to_string(Bb[I]));
		if (Bb.size() > 2)
		{
			S.D.Press("pick:" + std::to_string(Bb[2]));
			PointAt(Of(S, false, "ca"));
			Click(1);
			Rest(S, R, 0.4);
		}
		PointAt(Of(S, false, "bb"));
		S.D.Key("Space", true, false, false, false);
	}
	else if (Moment.compare(0, 5, "fight") == 0)
	{
		Fight(bSmall ? 330.0 : 390.0);
		Behind(S, 900.0, 520.0, 13.0, 0.0, 24.0);
		S.Look(0.05);
		const std::vector<int> Bb = Of(S, true, "bb"), Foe = Of(S, false, "bb");
		if (!Bb.empty()) S.Dyes[Bb.front()] = { "red" };
		if (!Bb.empty()) S.D.Press("pick:" + std::to_string(Bb.front()));
		if (PointAt(Foe) >= 0) Click(1);
		X = S.Wide() * 0.5; Y = S.High() * 0.62;
		S.D.Move(X, Y);
		Rest(S, R, 0.4);
	}
	else if (Moment.compare(0, 5, "group") == 0)
	{
		// (a large fleet's tray, the destroyers taken up; "-big": the battleships, whose small cards have names)
		Fight(390.0);
		Behind(S, 900.0, 520.0, 13.0, 0.0, 24.0);
		Rest(S, R, 0.6);
		S.D.Press(Moment.find("-big") != std::string::npos ? "group:0" : "group:3");
		S.D.Leave();
		Rest(S, R, 0.4);
	}
	else if (Moment == "calm")
	{
		Fight(300.0);
		Behind(S, 700.0, 260.0, 8.0, 0.0, 30.0);
		Rest(S, R, 1.0);
		S.D.Leave();
	}
	else if (Moment == "plot")
	{
		Fight(400.0);
		Behind(S, 900.0, 520.0, 13.0, 0.0, 24.0);
		const std::vector<int> Bb = Of(S, true, "bb"), Foe = Of(S, false, "bb");
		if (!Bb.empty()) S.D.Press("pick:" + std::to_string(Bb.front()));
		S.Look(0.05);
		if (PointAt(Foe) >= 0) Click(1);
		S.D.Leave();
		S.D.Press("plot");
		Rest(S, R, 0.6);
	}
	else if (Moment == "film" || Moment == "film-moved" || Moment == "film-foot")
	{
		Fight(350.0);
		Behind(S, 600.0, 90.0, 2.0, 0.05, 30.0);
		S.D.Press("film");
		Rest(S, R, 4.0);
		if (Moment == "film-moved") { S.D.Move(700.0, 500.0); Rest(S, R, 0.4); }
		if (Moment == "film-foot") { S.D.Move(900.0, S.High() - 30.0); Rest(S, R, 0.5); }
	}
	else if (Moment == "ride")
	{
		Fight(350.0);
		S.D.Press("ride");
		Behind(S, 500.0, 60.0, 2.0, 0.05, 30.0);
		Rest(S, R, 4.0);
	}
	else if (Moment.compare(0, 3, "ask") == 0)
	{
		Fight(400.0);
		Behind(S, 900.0, 420.0, 10.0, 0.0, 20.0);
		S.D.Press(Moment == "ask-staff" ? "staff" : "allbreak");
		Rest(S, R, 0.5);
	}
	else if (Moment.compare(0, 7, "torpedo") == 0)
	{
		S.D.Press("begin");
		const auto Coming = [&]()
		{
			const Json& Z = S.Last["zones"];
			for (size_t I = 0; I < Z.Count(); ++I)
				if (Z.At(I)["kind"].Str("") == "torpedo" && Z.At(I)["side"].Str("") != S.Last["me"].Str("")) return true;
			return false;
		};
		while (!Coming() && S.Last["over"].IsNull())
		{
			S.Frame(R, 0.05);
			if (S.D.AsksChase(1.0)) S.D.Press("no");
		}
		Rest(S, R, 3.0);
		Behind(S, 700.0, 330.0, 9.0, 0.0, 15.0);
	}
	else if (Moment.compare(0, 5, "chase") == 0)
	{
		S.D.Press("begin");
		while (!S.D.AsksChase(0.5) && S.Last["over"].IsNull()) S.Frame(R, 0.05);
		Behind(S, 900.0, 420.0, 10.0, 0.0, 20.0);
		Rest(S, R, 0.4);
	}
	else if (Moment.compare(0, 5, "after") == 0)
	{
		// ("next": left to his captains and lost, so the card has its one lesson, NEXT TIME)
		if (Moment.find("next") != std::string::npos) { S.D.Press("begin"); Till(S, R, 9999.0); }
		else Fight(9999.0);
		for (int I = 0; I < 40; ++I) S.Frame(R, 0.05);
	}
	else if (Moment == "failed") { S.D.Failed(); }
	else if (Moment == "box")
	{
		Behind(S, 1500.0, 520.0, 14.0, 0.0);
		S.D.Press("begin");
		Rest(S, R, 0.5);
		S.D.Down(0, S.Wide() * 0.3, S.High() * 0.4, false, false);
		S.D.Move(S.Wide() * 0.62, S.High() * 0.68);
	}
	else { std::fprintf(stderr, "no moment %s\n", Moment.c_str()); return 2; }
	// (the names slide to their places: let them)
	if (Moment != "film" && Moment != "ride") for (int I = 0; I < 12; ++I) S.Look(0.05);
	if (bSitsBack)
	{
		S.D.StepsAside(true);
		for (int I = 0; I < 190; ++I) S.Look(0.05);
	}
	const Sheet& P = S.Look(0.001);
	Write(S, P, V[6]);
	std::printf("%s: %zu things, t %.0f, %d orders, %d refused\n", Moment.c_str(), P.Items.size(), S.T, S.Orders, S.Refused);
	return S.Refused ? 1 : 0;
}
