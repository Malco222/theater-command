// The cloud test of the crews on the campaign's cards (release 2, Quick building: Battle/LandCrewPicture). Every army's
// machine gun, mortar and anti-tank gun is set up with its crew, as the game makes them for its studio, and checked: all her
// men there, none under the ground, none out of the picture's ground, their hands at their work, every triangle facing the
// way its points do. Each is painted as the studio's small picture frames it.
// And one man alone in a pose, as the cards of foot troops show him (Campaign/CampaignBattlePortraits' PoseOf and OrderFor):
// "man:<soldier file>:<army whose colours he wears>:<clip>:<seconds into it>".
// Usage: crew_pictures_test <Content folder> <out folder> <army:weapon file:turn | man:file:army:clip:seconds> ...
#include "Battle/LandCrewPicture.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Failures = 0;
	void Check(bool bOk, const std::string& What)
	{
		if (bOk) return;
		++Failures;
		std::printf("  FAIL: %s\n", What.c_str());
	}

	bool ReadFile(const std::string& Path, std::string& Out)
	{
		std::ifstream F(Path, std::ios::binary);
		if (!F) return false;
		std::stringstream S;
		S << F.rdbuf();
		Out = S.str();
		return true;
	}

	struct V { double X, Y, Z; };
	V operator-(const V& A, const V& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
	double Dot(const V& A, const V& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	V Cross(const V& A, const V& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
	V Unit(const V& A) { const double L = std::sqrt(std::max(1e-12, Dot(A, A))); return { A.X / L, A.Y / L, A.Z / L }; }

	/** The studio's small picture, four times its size: the camera in front, to one side and above, fitted to the whole. */
	void Paint(const LandCrewPicture::Picture& P, const std::string& Path)
	{
		const int Wide = 736, High = 448;
		const V From = Unit({ -0.78, -0.5, 0.36 });
		// (the studio's axes are Unreal's: x away, y right, z up, left-handed)
		const V Ahead = { -From.X, -From.Y, -From.Z }, Across = Unit(Cross({ 0, 0, 1 }, Ahead)), Upward = Cross(Ahead, Across);
		const size_t N = P.Points.size() / 3;
		std::vector<V> At(N), Facing(N);
		for (size_t K = 0; K < N; ++K)
		{
			At[K] = { -P.Points[K * 3], -P.Points[K * 3 + 1], P.Points[K * 3 + 2] };
			Facing[K] = { -P.Facings[K * 3], -P.Facings[K * 3 + 1], P.Facings[K * 3 + 2] };
		}
		const double Tan = std::tan(10.0 * 3.14159265 / 180.0), TanHigh = Tan * High / Wide;
		V Aim { 0, 0, 0 };
		double Back = 12.0;
		for (int Try = 0; Try < 8; ++Try)
		{
			double Lo[2] = { 1e9, 1e9 }, Hi[2] = { -1e9, -1e9 };
			for (const V& Each : At)
			{
				const V Off = Each - Aim;
				const double D = std::max(Back + Dot(Off, Ahead), 0.01), A = Dot(Off, Across) / D, U = Dot(Off, Upward) / D;
				Lo[0] = std::min(Lo[0], A); Hi[0] = std::max(Hi[0], A); Lo[1] = std::min(Lo[1], U); Hi[1] = std::max(Hi[1], U);
			}
			const double Sa = (Lo[0] + Hi[0]) * 0.5 * Back, Su = (Lo[1] + Hi[1]) * 0.5 * Back;
			Aim = { Aim.X + Across.X * Sa + Upward.X * Su, Aim.Y + Across.Y * Sa + Upward.Y * Su, Aim.Z + Across.Z * Sa + Upward.Z * Su };
			Back *= std::clamp(std::max((Hi[0] - Lo[0]) * 0.5 / (Tan * 0.92), (Hi[1] - Lo[1]) * 0.5 / (TanHigh * 0.92)), 0.2, 5.0);
		}
		std::vector<unsigned char> Rgb(static_cast<size_t>(Wide) * static_cast<size_t>(High) * 3);
		std::vector<double> Depth(static_cast<size_t>(Wide) * static_cast<size_t>(High), 1e9);
		// (the ground: the plane at 0; the sky over it)
		for (int Y = 0; Y < High; ++Y) for (int X = 0; X < Wide; ++X)
		{
			const double A = ((X + 0.5) / Wide * 2.0 - 1.0) * Tan, U = (1.0 - (Y + 0.5) / High * 2.0) * TanHigh;
			const V Ray = { Ahead.X + Across.X * A + Upward.X * U, Ahead.Y + Across.Y * A + Upward.Y * U, Ahead.Z + Across.Z * A + Upward.Z * U };
			const V Eye = { Aim.X - Ahead.X * Back, Aim.Y - Ahead.Y * Back, Aim.Z - Ahead.Z * Back };
			const size_t K = static_cast<size_t>(Y) * static_cast<size_t>(Wide) + static_cast<size_t>(X);
			double G[3] = { 190, 198, 200 };
			if (Ray.Z < 0)
			{
				const double T = -Eye.Z / Ray.Z, Far = std::clamp((T / Back - 1.05) * 1.6, 0.0, 1.0);
				const double Grass[3] = { 110, 122, 78 };
				for (int C = 0; C < 3; ++C) G[C] = Grass[C] + (G[C] - Grass[C]) * Far;
				Depth[K] = T * 1.0;
			}
			for (int C = 0; C < 3; ++C) Rgb[K * 3 + static_cast<size_t>(C)] = static_cast<unsigned char>(G[C]);
		}
		const V Sun = Unit({ -0.5, -0.7, 0.9 });
		for (size_t T = 0; T + 2 < P.Triangles.size(); T += 3)
		{
			double Sx[3], Sy[3], Sd[3], Lit[3][3];
			for (size_t C = 0; C < 3; ++C)
			{
				const size_t K = P.Triangles[T + C];
				const V Off = At[K] - Aim;
				Sd[C] = std::max(Back + Dot(Off, Ahead), 0.01);
				Sx[C] = (Dot(Off, Across) / Sd[C] / Tan + 1.0) * 0.5 * Wide;
				Sy[C] = (1.0 - Dot(Off, Upward) / Sd[C] / TanHigh) * 0.5 * High;
				const double L = 0.42 + 0.75 * std::max(0.0, Dot(Facing[K], Sun));
				for (size_t I = 0; I < 3; ++I) Lit[C][I] = P.Colours[K * 4 + I] * L * 1.25;
			}
			const double Area = (Sx[1] - Sx[0]) * (Sy[2] - Sy[0]) - (Sx[2] - Sx[0]) * (Sy[1] - Sy[0]);
			if (Area >= -1e-9) continue; // (the far side: culled as Unreal culls it)
			const int X0 = std::max(0, static_cast<int>(std::floor(std::min({ Sx[0], Sx[1], Sx[2] })))), X1 = std::min(Wide - 1, static_cast<int>(std::ceil(std::max({ Sx[0], Sx[1], Sx[2] }))));
			const int Y0 = std::max(0, static_cast<int>(std::floor(std::min({ Sy[0], Sy[1], Sy[2] })))), Y1 = std::min(High - 1, static_cast<int>(std::ceil(std::max({ Sy[0], Sy[1], Sy[2] }))));
			for (int Y = Y0; Y <= Y1; ++Y) for (int X = X0; X <= X1; ++X)
			{
				const double Px = X + 0.5, Py = Y + 0.5;
				const double W0 = ((Sx[1] - Px) * (Sy[2] - Py) - (Sx[2] - Px) * (Sy[1] - Py)) / Area, W1 = ((Sx[2] - Px) * (Sy[0] - Py) - (Sx[0] - Px) * (Sy[2] - Py)) / Area, W2 = 1.0 - W0 - W1;
				if (W0 < 0 || W1 < 0 || W2 < 0) continue;
				const double D = W0 * Sd[0] + W1 * Sd[1] + W2 * Sd[2];
				const size_t K = static_cast<size_t>(Y) * static_cast<size_t>(Wide) + static_cast<size_t>(X);
				if (D >= Depth[K]) continue;
				Depth[K] = D;
				for (size_t I = 0; I < 3; ++I) Rgb[K * 3 + I] = static_cast<unsigned char>(std::clamp(W0 * Lit[0][I] + W1 * Lit[1][I] + W2 * Lit[2][I], 0.0, 255.0));
			}
		}
		std::ofstream F(Path, std::ios::binary);
		F << "P6\n" << Wide << " " << High << "\n255\n";
		F.write(reinterpret_cast<const char*>(Rgb.data()), static_cast<std::streamsize>(Rgb.size()));
	}
}

namespace
{
	/** One man of a soldier file, painted by an army's row, in one of his clips: as BattleStudio::MakeFigure stands him. */
	void OneMan(const std::string& Content, const std::string& Into, const std::string& Armies, std::stringstream& Split)
	{
		std::string File, Row, Clip, At, Text, Error;
		std::getline(Split, File, ':');
		std::getline(Split, Row, ':');
		std::getline(Split, Clip, ':');
		std::getline(Split, At, ':');
		const std::string Name = "man-" + File + "-" + Row + "-" + Clip;
		const std::shared_ptr<LandMen::Soldier> Him = std::make_shared<LandMen::Soldier>();
		if (!ReadFile(Content + "/Models/Soldiers/soldier_" + File + ".json", Text) || !Him->Load(Text, Error, false))
		{
			Check(false, Name + ": his file: " + Error);
			return;
		}
		LandMen::Crowd Crowd;
		LandMen::Crowd::Options With;
		With.Front = "west";
		With.bReadRounds = false;
		const LandMen::GroundFn Flat = [](double, double) { return LandMen::Ground(); };
		bool bMade = Crowd.ReadArmies(Armies, Error);
		Crowd.AddSoldier(Row, Him);
		bMade = bMade && Crowd.Build("{\"seed\": 1, \"date\": \"June 1943\", \"blocks\": [], \"men\": []}", Flat, With, Error);
		const int Man = bMade ? Crowd.AddRider(Row, Row, 17u, Row) : -1, Which = Him->ClipIndex(Clip);
		if (Man < 0 || Which < 0)
		{
			Check(false, Name + ": " + (Which < 0 ? std::string("no such clip") : Error));
			return;
		}
		LandMen::Placing Stand;
		Stand.Facing = 3.14159265358979f;
		LandMen::Crowd::Ride Ride;
		Ride.bShown = true;
		Ride.Seat = LandMen::WorldOf(Stand, Flat);
		Ride.Clip = Which;
		Ride.Time = At.empty() ? 0.0f : std::stof(At);
		Crowd.SetRide(Man, Ride);
		Crowd.SetEye(0.0, -4.0, 1.6);
		Crowd.Update(0.0);
		const int Points = Crowd.PointsOf(Man, LandMen::Near);
		std::vector<float> Where(static_cast<size_t>(std::max(Points, 0)) * 3), Facing(Where.size());
		const int Skinned = Points > 0 ? Crowd.Skin(Man, LandMen::Near, Where.data(), Facing.data()) : 0;
		const LandMen::Look& Look = Crowd.LookOf(Man, LandMen::Near);
		if (Points <= 0 || Skinned != Points || Look.Points != Points || Look.Rgb.size() < Where.size())
		{
			Check(false, Name + ": his near mesh did not come whole");
			return;
		}
		// (the field's x east, y north, to the picture's own axes, which Paint turns into the studio's: x the way he faces, y his right)
		LandCrewPicture::Picture P;
		P.Men = 1;
		double Low = 1e9, High = -1e9;
		for (size_t K = 0; K < static_cast<size_t>(Points); ++K)
		{
			for (std::vector<float>* Of : { &P.Points, &P.Facings })
			{
				const std::vector<float>& From = Of == &P.Points ? Where : Facing;
				Of->insert(Of->end(), { -From[K * 3 + 1], -From[K * 3], From[K * 3 + 2] });
			}
			Low = std::min(Low, static_cast<double>(Where[K * 3 + 2]));
			High = std::max(High, static_cast<double>(Where[K * 3 + 2]));
			P.Colours.insert(P.Colours.end(), { Look.Rgb[K * 3], Look.Rgb[K * 3 + 1], Look.Rgb[K * 3 + 2], 255 });
		}
		P.Triangles.assign(Look.Triangles.begin(), Look.Triangles.end());
		Check(Low > -0.12 && High > 0.4 && High < 2.4, Name + ": not a man on the ground");
		std::printf("%-44s %d points, high %.2f m, low %.3f m\n", Name.c_str(), Points, High, Low);
		Paint(P, Into + "/" + Name + ".ppm");
	}
}

int main(int Count, char** Words)
{
	if (Count < 4)
	{
		std::printf("usage: crew_pictures_test <Content> <out> <army:weapon:turn> ...\n");
		return 2;
	}
	const std::string Content = Words[1], Into = Words[2];
	std::string Armies, Error;
	Check(ReadFile(Content + "/Data/LandBattles/armies.json", Armies), "armies.json");
	std::string FileWas;
	std::shared_ptr<LandMen::Soldier> Men;
	for (int A = 3; A < Count; ++A)
	{
		std::stringstream Split(Words[A]);
		std::string Army, Weapon, Turn;
		std::getline(Split, Army, ':');
		if (Army == "man")
		{
			OneMan(Content, Into, Armies, Split);
			continue;
		}
		std::getline(Split, Weapon, ':');
		std::getline(Split, Turn, ':');
		const std::string Name = Army + "-" + Weapon;
		if (FileWas != Army)
		{
			std::string Text;
			Men = std::make_shared<LandMen::Soldier>();
			if (!ReadFile(Content + "/Models/Soldiers/soldier_" + Army + ".json", Text) || !Men->Load(Text, Error, false))
			{
				Check(false, Army + "'s soldier file: " + Error);
				continue;
			}
			FileWas = Army;
		}
		std::string Text;
		Check(ReadFile(Content + "/Models/Battle/" + Weapon + ".json", Text), Weapon + ".json");
		LandMen::Crowd Crowd;
		Check(Crowd.ReadArmies(Armies, Error), Name + ": " + Error);
		Crowd.AddSoldier(Army, Men);
		LandMen::Crowd::Options With;
		With.Front = "west";
		With.bReadRounds = false;
		Check(Crowd.Build("{\"seed\": 1, \"date\": \"June 1943\", \"blocks\": [], \"men\": []}", [](double, double) { return LandMen::Ground(); }, With, Error), Name + ": " + Error);
		LandKit::Dress Dress;
		Dress.Nation = Army;
		Dress.Year = 1942;
		Dress.Month = 6;
		LandCrewPicture::Picture P;
		if (!LandCrewPicture::Make(Crowd, *Men, Army, Army, 17, Text, Dress, P, Error))
		{
			Check(false, Name + ": " + Error);
			continue;
		}
		Check(P.Men == (Weapon.rfind("Hmg", 0) == 0 || Weapon.rfind("Mortar", 0) == 0 ? 2 : 4), Name + ": not all her men");
		P.Settle(Turn.empty() ? 0.f : std::stof(Turn), 1.2f);
		double Low = 1e9, High = -1e9, Far = 0.0;
		for (size_t K = 0; K + 2 < P.Points.size(); K += 3)
		{
			Low = std::min(Low, static_cast<double>(P.Points[K + 2]));
			High = std::max(High, static_cast<double>(P.Points[K + 2]));
			Far = std::max(Far, static_cast<double>(std::hypot(P.Points[K], P.Points[K + 1])));
		}
		Check(Low > -0.12, Name + ": a point " + std::to_string(Low) + " m under the ground");
		Check(Far < 1.201, Name + ": off her ground");
		// (the way a triangle is wound against the way its points face: clockwise from outside, as Unreal's faces are)
		size_t Good = 0, Bad = 0;
		for (size_t T = 0; T + 2 < P.Triangles.size(); T += 3)
		{
			V C[3], F { 0, 0, 0 };
			for (size_t I = 0; I < 3; ++I)
			{
				const size_t K = P.Triangles[T + I] * size_t(3);
				C[I] = { P.Points[K], P.Points[K + 1], P.Points[K + 2] };
				F = { F.X + P.Facings[K], F.Y + P.Facings[K + 1], F.Z + P.Facings[K + 2] };
			}
			const double Way = Dot(Cross(C[1] - C[0], C[2] - C[0]), F);
			if (Way > 0) ++Good;
			else if (Way < 0) ++Bad;
		}
		Check(Good * 20 < Good + Bad, Name + ": faces wound inside out");
		std::printf("%-22s %-44s %d men, %zu points, %zu triangles (%.1f%% wound inside out), high %.2f m, low %.3f m\n", Name.c_str(), P.Title.c_str(), P.Men, P.Points.size() / 3, P.Triangles.size() / 3,
			100.0 * static_cast<double>(Good) / static_cast<double>(std::max<size_t>(1, Good + Bad)), High, Low);
		Paint(P, Into + "/" + Name + ".ppm");
	}
	std::printf("%s\n", Failures ? "FAILED" : "crew pictures: all well");
	return Failures ? 1 : 0;
}
