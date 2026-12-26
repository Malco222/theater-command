// The convoy night's order desk as the game will draw it, written out as a list for the admiral's desk's painter
// (Tools/sea_admiral/picture.py) to paint: the desk of Battle/ConvoyDesk on a real night of the rules (live.ts), brought
// to one of the moments below. The sea behind it is the painter's plain one, with the ships as dark shapes: the night's
// real picture, above and under the water, is the sea scene's.
//   convoy_desk_draw <live.mjs> <widths.txt> <moment> <wide> <high> <out.list>
#include "bench.h"

using namespace Bench;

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
				if (C >= 0xE0 && I + 2 < S.size()) { Code = (C & 15u) << 12 | (static_cast<unsigned char>(S[I + 1]) & 63u) << 6 | (static_cast<unsigned char>(S[I + 2]) & 63u); N = 3; }
				else if (C >= 0xC0 && I + 1 < S.size()) { Code = (C & 31u) << 6 | (static_cast<unsigned char>(S[I + 1]) & 63u); N = 2; }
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
			// (a boat under water is not on the painter's sea; every hull is painted as its smallest ship)
			if (Q["kind"].Str("") == "ss" && Q["extra"]["dive"].Str("surfaced") != "surfaced") continue;
			F << "ship dd " << Q["x"].Num() << ' ' << Q["y"].Num() << ' ' << Q["face"].Num() * 180.0 / M_PI << " 1 0 " << Q["str"].Num(1.0) << '\n';
		}
		for (const Item& T : P.Items)
		{
			F << "item " << static_cast<int>(T.What) << ' ' << static_cast<int>(T.Layer) << ' ' << T.X << ' ' << T.Y << ' ' << T.W << ' ' << T.H << ' ' << T.Radius << ' ' << T.Thick << ' '
			  << T.Fill.Rgb << ' ' << T.Fill.A << ' ' << T.Edge.Rgb << ' ' << T.Edge.A << ' ' << static_cast<int>(T.Size) << ' ' << (T.bBold ? 1 : 0) << ' ' << static_cast<int>(T.Picture) << ' ' << T.Count;
			for (int I = 0; I < T.Count; ++I) F << ' ' << P.Points[static_cast<size_t>(T.First + I)].X << ' ' << P.Points[static_cast<size_t>(T.First + I)].Y;
			F << " |" << (T.Word >= 0 ? P.WordOf(T) : std::string()) << '\n';
		}
	}

	const SeaAdmiral::Spot* Find(const Sheet& P, const std::string& Name)
	{
		for (size_t K = P.Spots.size(); K-- > 0;)
			if (P.Book->Text(P.Spots[K].Name) == Name) return &P.Spots[K];
		return nullptr;
	}
	bool Click(Scene& S, const std::string& Name)
	{
		const SeaAdmiral::Spot* At = Find(S.Look(0.0), Name);
		if (!At) return false;
		const double X = At->X + At->W * 0.5, Y = At->Y + At->H * 0.5;
		S.D.Move(X, Y);
		const bool bTook = S.D.Down(0, X, Y, false, false);
		S.D.Up(0, X, Y);
		return bTook;
	}
	/** The pointer over a button: its tip shows. */
	void Hover(Scene& S, const std::string& Name)
	{
		if (const SeaAdmiral::Spot* At = Find(S.Look(0.0), Name)) S.D.Move(At->X + At->W * 0.5, At->Y + At->H * 0.5);
		S.Look(0.0);
	}
	template <class F> bool Till(Scene& S, Rules& R, F Until, int Most = 20000)
	{
		for (int K = 0; K < Most; ++K)
		{
			if (Until()) return true;
			S.Frame(R, 0.25);
		}
		return Until();
	}
	std::vector<const Json*> Pieces(const Scene& S, bool bMine, const char* Kind)
	{
		std::vector<const Json*> Out;
		const Json& U = S.Last["units"];
		for (size_t K = 0; K < U.Count(); ++K)
		{
			const Json& Q = U.At(K);
			const std::string State = Q["state"].Str("");
			if ((Q["side"].Str("") == S.Last["me"].Str("")) == bMine && Q["kind"].Str("") == Kind && State != "gone" && State != "withdrawn") Out.push_back(&Q);
		}
		return Out;
	}
	std::string Tempo(const Scene& S) { return S.Last["convoy"]["pace"]["tempo"].Str(""); }
}

int main(int Argc, char** Argv)
{
	if (Argc < 7) { std::puts("usage: convoy_desk_draw <live.mjs> <widths.txt> <moment> <wide> <high> <out.list>"); return 2; }
	try
	{
		const std::string Script = Argv[1], Moment = Argv[3];
		const Letters Wide(Argv[2]);
		Scene S;
		S.How = [&Wide](const std::string& W, int Points, bool bBold) { return Wide(W, Points, bBold); };
		S.Window(std::atof(Argv[4]), std::atof(Argv[5]));
		S.Back = 12500.0;
		S.Cam.Z = 3600.0;
		S.Cam.Pitch = -19.0;
		const bool bEscorts = Moment.rfind("escort", 0) == 0 || Moment == "great";
		Rules R(Script, Moment == "great" ? 6 : bEscorts ? 3 : 1, bEscorts ? 5 : 7, !bEscorts);
		S.Open(R.Opened);
		const auto Begin = [&] { Click(S, "begin"); S.D.Press("speed:4"); S.Frame(R, 0.25); };
		const auto Boats = [&](size_t N) { return Till(S, R, [&] { return Pieces(S, true, "ss").size() >= N; }); };

		if (Moment == "opening") { /* (the card as it opens) */ }
		else if (Moment == "plan")
		{
			Begin();
			Click(S, "plan:pack:together");
			Boats(4);
			Hover(S, "plan:pack:together");
		}
		else if (Moment == "boat" || Moment == "boat-tip")
		{
			Begin();
			Click(S, "plan:pack:together");
			Boats(5);
			Click(S, "pick:" + std::to_string((*Pieces(S, true, "ss")[1])["id"].Int()));
			S.D.Press("speed:1");
			if (Moment == "boat-tip") Hover(S, "order:deep");
			else S.D.Move(S.Wide() * 0.5, S.High() * 0.45);
		}
		else if (Moment == "aim")
		{
			Begin();
			Boats(3);
			Till(S, R, [&] { return Tempo(S) == "tense" || Tempo(S) == "run" || Tempo(S) == "scene"; });
			S.D.Press("pause");
			Click(S, "pick:" + std::to_string((*Pieces(S, true, "ss")[0])["id"].Int()));
			Click(S, "order:attack");
			S.Frame(R, 0.0);
		}
		else if (Moment == "strike")
		{
			Begin();
			Click(S, "plan:pack:together");
			// (the first torpedo home, and the clock back to the action's own pace)
			Till(S, R, [&] { return S.Last["convoy"]["score"]["sunk"].Int() >= 1 && (Tempo(S) == "scene" || Tempo(S) == "run"); }, 60000);
			S.D.Press("next");
			double X = 0.0, Y = 0.0;
			S.D.TakeLook(X, Y);
		}
		else if (Moment == "escorts" || Moment == "escorts-hunt")
		{
			Begin();
			Click(S, "plan:screen:balanced");
			Till(S, R, [&] { return !Pieces(S, false, "ss").empty() && S.T > 1500.0; }, 60000);
			S.D.Press("pause");
			S.D.Press("next");
			double X = 0.0, Y = 0.0;
			S.D.TakeLook(X, Y);
			if (Moment == "escorts-hunt") Click(S, "order:hunt");
			else Hover(S, "plan:screen:hard");
		}
		else if (Moment == "great")
		{
			Begin();
			Till(S, R, [&] { return S.T > 3000.0; });
			S.D.Press("next");
			double X = 0.0, Y = 0.0;
			S.D.TakeLook(X, Y);
		}
		else if (Moment == "ask")
		{
			Begin();
			Boats(4);
			Click(S, "hand");
		}
		else if (Moment == "count" || Moment == "after")
		{
			Begin();
			Click(S, "plan:pack:together");
			Till(S, R, [&] { return S.Last["convoy"]["score"]["sunk"].Int() >= 2; }, 60000);
			Click(S, "hand");
			Click(S, "yes");
			S.Frame(R, 0.25);
			if (Moment == "after") Till(S, R, [&] { return S.D.Closing() && !S.D.Over(); }, 60000);
		}
		else { std::printf("no such moment: %s\n", Moment.c_str()); return 2; }

		const Sheet& P = S.Look(0.0);
		for (const std::string& F : { Fault(P), SlateFault(P, true) })
			if (!F.empty()) std::printf("page fault at %s: %s\n", Moment.c_str(), F.c_str());
		Write(S, P, Argv[6]);
		std::printf("%s: t %.0f, %s, %zu things, %zu buttons\n", Moment.c_str(), S.T, Tempo(S).c_str(), P.Items.size(), P.Spots.size());
	}
	catch (const std::exception& E)
	{
		std::printf("FAIL: %s\n", E.what());
		return 1;
	}
	return 0;
}
