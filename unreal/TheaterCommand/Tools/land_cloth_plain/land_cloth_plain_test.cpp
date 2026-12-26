// The far men's plainer body (tc.Speed.PlainMen, 0 as it comes; Source/TheaterCommand/Battle/LandClothPlain.h), looked at in
// the cloud. The thread "Improve graphics while cutting waste", 25 December 2026.
//
// Every soldier file with a dressed one is read as the game reads it (LandMen::Soldier::Load, Dress), and its plainer far
// body is made by the game's own code (LandClothPlain::Make); its gore twin is read too (DressTorn) and must get none (the
// men a shell tears keep their far body). Then both bodies, the farthest level and the plainer one, are bent by the same
// bones in the same poses (standing, running, advancing, kneeling, lying, crawling, cowering, throwing, fallen),
// with the kit a man may have on, and drawn from sixteen sides at the heights he is ever shown at with it: 27 of the
// picture's lines (the nearest: a window drawn pixel for pixel, at the mark with its give), 20, 13 (the MacBook Air's
// picture at the mark), 8 and 5. Each as the ink draws it: a triangle from its front only, the nearest point winning.
// Checked:
//   - the body itself: every list as long as its points, no triangle that is none or twice the same way, every point used,
//     his gun's points and triangles untouched, no point of a paint, kit, kind or bone the level has not got there, made
//     the same twice over;
//   - what it saves: points and triangles, a file and in all;
//   - the picture: the dots he covers beside the level's, how far his outline lies off (the dots that differ over the
//     outline's length), dots well inside him that the plainer body leaves open (holes: none), dots well outside him that
//     it fills (none), and how far the shade of the dots both cover differs.
// Usage: land_cloth_plain_test <soldiers folder> [a folder for pictures [armies.json, for the pictures' colours]]
#include "Battle/LandClothPlain.h"
#include "Battle/LandMen.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

using namespace LandMen;

namespace
{
	int Failed = 0, Checks = 0;
	void Check(bool bOk, const char* Fmt, ...)
	{
		++Checks;
		if (bOk) return;
		++Failed;
		va_list Args;
		va_start(Args, Fmt);
		std::printf("FAILED: ");
		std::vprintf(Fmt, Args);
		std::printf("\n");
		va_end(Args);
	}
	std::string ReadFile(const std::string& Path)
	{
		std::ifstream F(Path, std::ios::binary);
		std::stringstream S;
		S << F.rdbuf();
		return S.str();
	}
	double Quantile(std::vector<double> V, double Q)
	{
		if (V.empty()) return 0.0;
		std::sort(V.begin(), V.end());
		return V[std::min(V.size() - 1, static_cast<size_t>(Q * static_cast<double>(V.size() - 1) + 0.5))];
	}

	/** An army's fifteen paints from armies.json (its "paints", by name, in the soldier files' order), for the pictures: none
	 * where the text has not got them, and the soldier file's own inks are used. */
	std::vector<uint32_t> ArmyPaints(const std::string& Armies, const std::string& Army)
	{
		static const char* Order[] = { "tunic", "trousers", "boots", "lower", "straps", "helmet", "pack", "skin", "wood", "steel", "coat", "coat_dark", "leather", "blanket", "hoof" };
		std::vector<uint32_t> Out;
		const size_t From = Armies.find("\"" + Army + "\":");
		const size_t Paints = From == std::string::npos ? From : Armies.find("\"paints\":", From);
		if (Paints == std::string::npos) return Out;
		for (const char* Name : Order)
		{
			// (the file is laid out over lines: the name, then its "rgb", then the six figures between the next two quotes)
			const size_t At = Armies.find("\"" + std::string(Name) + "\":", Paints);
			const size_t Rgb = At == std::string::npos ? At : Armies.find("\"rgb\":", At);
			const size_t Open = Rgb == std::string::npos ? Rgb : Armies.find('"', Rgb + 6);
			if (Open == std::string::npos || Open > Paints + 60000 || Open + 7 > Armies.size()) { Out.clear(); return Out; }
			Out.push_back(static_cast<uint32_t>(std::strtoul(Armies.substr(Open + 1, 6).c_str(), nullptr, 16)));
		}
		return Out;
	}
	const std::vector<uint32_t>* PaintRow = nullptr;

	/** A level bent by a man's bones, as the chip bends it (a point by its two bones' frames, the second's share), with the
	 * colour of each point as lit by a sun over his left shoulder; and which points his kit leaves on. */
	struct Bent
	{
		std::vector<float> At, Shade;      // 3 a point; 3 a point (0 to 1)
		std::vector<uint8_t> On;
	};
	void Bend(const Soldier& File, const ClothLevel& L, const Xform* X, uint32_t Kit, Bent& Out)
	{
		const size_t N = static_cast<size_t>(L.Points);
		Out.At.assign(N * 3, 0.f);
		Out.Shade.assign(N * 3, 0.f);
		Out.On.assign(N, 0);
		const float Sun[3] = { 0.35f, -0.55f, 0.76f };
		for (size_t I = 0; I < N; ++I)
		{
			const Vec3 P { L.At[I * 3], L.At[I * 3 + 1], L.At[I * 3 + 2] }, F { L.Facing[I * 3], L.Facing[I * 3 + 1], L.Facing[I * 3 + 2] };
			const Xform& A = X[L.Part[I]];
			const Xform& B = X[L.Part2[I]];
			const float W = L.W2[I];
			const Vec3 Pa = A.Point(P), Pb = B.Point(P), Fa = A.Turn(F), Fb = B.Turn(F);
			Out.At[I * 3] = Pa.X + (Pb.X - Pa.X) * W;
			Out.At[I * 3 + 1] = Pa.Y + (Pb.Y - Pa.Y) * W;
			Out.At[I * 3 + 2] = Pa.Z + (Pb.Z - Pa.Z) * W;
			float Nx = Fa.X + (Fb.X - Fa.X) * W, Ny = Fa.Y + (Fb.Y - Fa.Y) * W, Nz = Fa.Z + (Fb.Z - Fa.Z) * W;
			const float Long = std::sqrt(Nx * Nx + Ny * Ny + Nz * Nz);
			if (Long > 1e-6f) { Nx /= Long; Ny /= Long; Nz /= Long; }
			const float Lit = 0.38f + 0.62f * std::max(0.f, Nx * Sun[0] + Ny * Sun[1] + Nz * Sun[2]);
			const int Paint = L.Paint[I];
			uint32_t Rgb = 0x808080u;
			if (PaintRow && Paint < static_cast<int>(PaintRow->size())) Rgb = (*PaintRow)[static_cast<size_t>(Paint)];
			else if (Paint < static_cast<int>(File.Inks.size())) Rgb = File.Inks[static_cast<size_t>(Paint)];
			else if (File.Dressed) { const auto Own = File.Dressed->Paints.find(Paint); if (Own != File.Dressed->Paints.end()) Rgb = Own->second; }
			const float Tone = L.Mul.empty() ? 1.f : (L.Mul[I * 4] * 2.f) * (L.Mul[I * 4] * 2.f);
			for (size_t C = 0; C < 3; ++C)
			{
				const float Channel = static_cast<float>((Rgb >> (16 - 8 * C)) & 0xFFu) / 255.f;
				const float Tint = L.Tint.empty() ? 1.f : L.Tint[I * 3 + C];
				Out.Shade[I * 3 + C] = std::clamp(Channel * Tint * Tone * Lit, 0.f, 1.f);
			}
			Out.On[I] = L.Kit[I] == 255 || (L.Kit[I] < 32 && ((Kit >> L.Kit[I]) & 1u)) ? 1 : 0;
		}
	}

	/** A picture of one body: for each dot the share of it covered (0 to 1) and its colour where covered. */
	struct Seen
	{
		int W = 0, H = 0;
		std::vector<float> Cover, Rgb;
	};
	/** The eye's axes for a side (radians round him, radians above the ground): across, up, away. */
	struct Eye { float Across[3], Up[3], Away[3]; };
	Eye EyeAt(float Round, float Above)
	{
		Eye E;
		const float Ca = std::cos(Above), Sa = std::sin(Above);
		E.Away[0] = -Ca * std::cos(Round); E.Away[1] = -Ca * std::sin(Round); E.Away[2] = -Sa;
		E.Across[0] = -std::sin(Round); E.Across[1] = std::cos(Round); E.Across[2] = 0.f;
		E.Up[0] = E.Across[1] * E.Away[2] - E.Across[2] * E.Away[1];
		E.Up[1] = E.Across[2] * E.Away[0] - E.Across[0] * E.Away[2];
		E.Up[2] = E.Across[0] * E.Away[1] - E.Across[1] * E.Away[0];
		return E;
	}
	constexpr int Fine = 4; // samples a dot's side

	/** Draws a bent level: Scale dots a metre, Middle at the picture's middle, bFrontTurns: the way its fronts wind. */
	void Draw(const ClothLevel& L, const Bent& B, const Eye& E, float Scale, const float Middle[3], int W, int H, bool bFrontTurns, Seen& Out)
	{
		const int Sw = W * Fine, Sh = H * Fine;
		std::vector<float> Depth(static_cast<size_t>(Sw) * Sh, 1e30f), Colour(static_cast<size_t>(Sw) * Sh * 3, 0.f);
		const size_t N = static_cast<size_t>(L.Points);
		std::vector<float> Sx(N), Sy(N), Sz(N);
		for (size_t I = 0; I < N; ++I)
		{
			const float X = B.At[I * 3] - Middle[0], Y = B.At[I * 3 + 1] - Middle[1], Z = B.At[I * 3 + 2] - Middle[2];
			Sx[I] = (X * E.Across[0] + Y * E.Across[1] + Z * E.Across[2]) * Scale * Fine + 0.5f * static_cast<float>(Sw);
			Sy[I] = -(X * E.Up[0] + Y * E.Up[1] + Z * E.Up[2]) * Scale * Fine + 0.5f * static_cast<float>(Sh);
			Sz[I] = X * E.Away[0] + Y * E.Away[1] + Z * E.Away[2];
		}
		for (size_t T = 0; T + 2 < L.Triangles.size(); T += 3)
		{
			const uint32_t I0 = L.Triangles[T], I1 = L.Triangles[T + 1], I2 = L.Triangles[T + 2];
			if (!B.On[I0] || !B.On[I1] || !B.On[I2]) continue;
			const float Area = (Sx[I1] - Sx[I0]) * (Sy[I2] - Sy[I0]) - (Sx[I2] - Sx[I0]) * (Sy[I1] - Sy[I0]);
			// (seen from its front only, as the ink is one-sided)
			if (Area == 0.f || (Area > 0.f) != bFrontTurns) continue;
			const int X0 = std::max(0, static_cast<int>(std::floor(std::min({ Sx[I0], Sx[I1], Sx[I2] }))));
			const int X1 = std::min(Sw - 1, static_cast<int>(std::ceil(std::max({ Sx[I0], Sx[I1], Sx[I2] }))));
			const int Y0 = std::max(0, static_cast<int>(std::floor(std::min({ Sy[I0], Sy[I1], Sy[I2] }))));
			const int Y1 = std::min(Sh - 1, static_cast<int>(std::ceil(std::max({ Sy[I0], Sy[I1], Sy[I2] }))));
			for (int Y = Y0; Y <= Y1; ++Y)
			{
				for (int X = X0; X <= X1; ++X)
				{
					const float Px = static_cast<float>(X) + 0.5f, Py = static_cast<float>(Y) + 0.5f;
					const float W0 = ((Sx[I1] - Px) * (Sy[I2] - Py) - (Sx[I2] - Px) * (Sy[I1] - Py)) / Area;
					const float W1 = ((Sx[I2] - Px) * (Sy[I0] - Py) - (Sx[I0] - Px) * (Sy[I2] - Py)) / Area;
					const float W2 = 1.f - W0 - W1;
					if (W0 < 0.f || W1 < 0.f || W2 < 0.f) continue;
					const float Z = Sz[I0] * W0 + Sz[I1] * W1 + Sz[I2] * W2;
					const size_t At = static_cast<size_t>(Y) * Sw + X;
					if (Z >= Depth[At]) continue;
					Depth[At] = Z;
					for (size_t C = 0; C < 3; ++C) Colour[At * 3 + C] = B.Shade[I0 * 3 + C] * W0 + B.Shade[I1 * 3 + C] * W1 + B.Shade[I2 * 3 + C] * W2;
				}
			}
		}
		Out.W = W;
		Out.H = H;
		Out.Cover.assign(static_cast<size_t>(W) * H, 0.f);
		Out.Rgb.assign(static_cast<size_t>(W) * H * 3, 0.f);
		for (int Y = 0; Y < H; ++Y)
		{
			for (int X = 0; X < W; ++X)
			{
				int Hit = 0;
				float Sum[3] = { 0.f, 0.f, 0.f };
				for (int V = 0; V < Fine; ++V)
				{
					for (int U = 0; U < Fine; ++U)
					{
						const size_t At = static_cast<size_t>(Y * Fine + V) * Sw + (X * Fine + U);
						if (Depth[At] < 1e29f) { ++Hit; Sum[0] += Colour[At * 3]; Sum[1] += Colour[At * 3 + 1]; Sum[2] += Colour[At * 3 + 2]; }
					}
				}
				const size_t To = static_cast<size_t>(Y) * W + X;
				Out.Cover[To] = static_cast<float>(Hit) / static_cast<float>(Fine * Fine);
				for (size_t C = 0; C < 3 && Hit > 0; ++C) Out.Rgb[To * 3 + C] = Sum[C] / static_cast<float>(Hit);
			}
		}
	}

	/** One body beside the other in one picture. */
	struct Beside
	{
		double CoverA = 0.0, CoverB = 0.0, Differ = 0.0, Outline = 0.0;
		int Holes = 0, Lumps = 0;
		std::vector<double> Shade;
	};
	void Compare(const Seen& A, const Seen& B, Beside& Out)
	{
		const auto Full = [](const Seen& S, int X, int Y) { return X >= 0 && Y >= 0 && X < S.W && Y < S.H && S.Cover[static_cast<size_t>(Y) * S.W + X] >= 0.999f; };
		const auto None = [](const Seen& S, int X, int Y) { return X < 0 || Y < 0 || X >= S.W || Y >= S.H || S.Cover[static_cast<size_t>(Y) * S.W + X] <= 0.001f; };
		const auto Half = [](const Seen& S, int X, int Y) { return X >= 0 && Y >= 0 && X < S.W && Y < S.H && S.Cover[static_cast<size_t>(Y) * S.W + X] >= 0.5f; };
		for (int Y = 0; Y < A.H; ++Y)
		{
			for (int X = 0; X < A.W; ++X)
			{
				const size_t At = static_cast<size_t>(Y) * A.W + X;
				const float Ca = A.Cover[At], Cb = B.Cover[At];
				Out.CoverA += Ca;
				Out.CoverB += Cb;
				Out.Differ += std::fabs(Ca - Cb);
				Out.Outline += (Half(A, X, Y) != Half(A, X + 1, Y) ? 1.0 : 0.0) + (Half(A, X, Y) != Half(A, X, Y + 1) ? 1.0 : 0.0);
				if (Full(A, X, Y) && Full(A, X - 1, Y) && Full(A, X + 1, Y) && Full(A, X, Y - 1) && Full(A, X, Y + 1) && Cb < 0.5f) ++Out.Holes;
				if (None(A, X, Y) && None(A, X - 1, Y) && None(A, X + 1, Y) && None(A, X, Y - 1) && None(A, X, Y + 1) && Cb >= 0.5f) ++Out.Lumps;
				if (Ca >= 0.75f && Cb >= 0.75f)
				{
					const auto Grey = [At](const Seen& S) { return 255.0 * (0.3 * S.Rgb[At * 3] + 0.55 * S.Rgb[At * 3 + 1] + 0.15 * S.Rgb[At * 3 + 2]); };
					Out.Shade.push_back(std::fabs(Grey(A) - Grey(B)));
				}
			}
		}
	}

	struct PoseAsked { const char* Clip; float Share; const char* Called; };
	// (a share past 1: the clip's end, held)
	const PoseAsked Poses[] = { { "idle", 0.3f, "standing" }, { "fire_stand", 0.5f, "standing, firing" }, { "run", 0.25f, "running" }, { "run", 0.75f, "running, other foot" },
		{ "advance", 0.5f, "advancing" }, { "fire_kneel", 0.5f, "kneeling, firing" }, { "kneel_down", 2.f, "kneeling" }, { "fire_prone", 0.5f, "lying, firing" }, { "go_prone", 2.f, "lying" },
		{ "crawl", 0.4f, "crawling" }, { "cower", 0.5f, "cowering" }, { "throw_grenade", 0.5f, "throwing" }, { "die_back", 2.f, "fallen on his back" }, { "die_forward", 2.f, "fallen on his face" } };
	const float Tall[] = { 27.3f, 20.f, 13.f, 8.f, 5.f };

	struct Sums
	{
		std::vector<double> Cover, Shift, Shade;
		int Holes = 0, Lumps = 0, Pictures = 0;
	};

	/** The bodies of one file in every pose, kit and side. Pictures: where to, or none. */
	bool LookAt(const Soldier& File, const std::string& Name, const ClothLevel& Far, const ClothLevel& Plain, const std::vector<uint32_t>& Kits, bool bFallsOnly, Sums ByTall[5],
		std::map<std::string, Sums>& ByPose)
	{
		// (which way a front winds: the level's own facings say)
		int Turns = 0;
		for (size_t T = 0; T + 2 < Far.Triangles.size(); T += 3)
		{
			const uint32_t* I = &Far.Triangles[T];
			const float* A = &Far.At[I[0] * 3];
			const float* B = &Far.At[I[1] * 3];
			const float* C = &Far.At[I[2] * 3];
			const float Nx = (B[1] - A[1]) * (C[2] - A[2]) - (B[2] - A[2]) * (C[1] - A[1]), Ny = (B[2] - A[2]) * (C[0] - A[0]) - (B[0] - A[0]) * (C[2] - A[2]),
				Nz = (B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0]);
			float Fx = 0.f, Fy = 0.f, Fz = 0.f;
			for (int K = 0; K < 3; ++K) { Fx += Far.Facing[I[K] * 3]; Fy += Far.Facing[I[K] * 3 + 1]; Fz += Far.Facing[I[K] * 3 + 2]; }
			Turns += Nx * Fx + Ny * Fy + Nz * Fz > 0.f ? 1 : -1;
		}
		Check(std::abs(Turns) * 10 > static_cast<int>(Far.Triangles.size() / 3) * 6, "%s: its far level's triangles do not wind one way by their facings (%d of %zu)", Name.c_str(), Turns, Far.Triangles.size() / 3);
		int Posed = 0;
		// (a gore twin has its own falls only, a limb coming off in each: every fifth, as he falls and as he lies)
		std::vector<std::tuple<int, float, const char*>> Asks;
		for (const PoseAsked& One : Poses)
		{
			if (!bFallsOnly) Asks.emplace_back(File.ClipIndex(One.Clip), One.Share, One.Called);
		}
		for (size_t K = 0; bFallsOnly && K < File.Clips.size(); K += 5)
		{
			Asks.emplace_back(static_cast<int>(K), 0.5f, "hit by a shell, falling");
			Asks.emplace_back(static_cast<int>(K), 2.f, "hit by a shell, fallen");
		}
		for (const auto& [Ix, Share, CalledSo] : Asks)
		{
			const struct { const char* Called; } Asked { CalledSo };
			if (Ix < 0) continue;
			const Clip& C = File.Clips[static_cast<size_t>(Ix)];
			Pose P;
			RestPose(P);
			Sample(C, Share > 1.f ? C.Long : C.Long * Share, P);
			Xform X[MaxBones];
			BoneFrames(File, P, X);
			++Posed;
			for (const uint32_t Kit : Kits)
			{
				Bent A, B;
				Bend(File, Far, X, Kit, A);
				Bend(File, Plain, X, Kit, B);
				float Lo[3] = { 1e9f, 1e9f, 1e9f }, Hi[3] = { -1e9f, -1e9f, -1e9f };
				for (size_t I = 0; I < static_cast<size_t>(Far.Points); ++I)
				{
					if (!A.On[I]) continue;
					for (size_t K = 0; K < 3; ++K) { Lo[K] = std::min(Lo[K], A.At[I * 3 + K]); Hi[K] = std::max(Hi[K], A.At[I * 3 + K]); }
				}
				const float Middle[3] = { 0.5f * (Lo[0] + Hi[0]), 0.5f * (Lo[1] + Hi[1]), 0.5f * (Lo[2] + Hi[2]) };
				const float Reach = 0.5f * std::sqrt((Hi[0] - Lo[0]) * (Hi[0] - Lo[0]) + (Hi[1] - Lo[1]) * (Hi[1] - Lo[1]) + (Hi[2] - Lo[2]) * (Hi[2] - Lo[2])) + 0.1f;
				// (a limb a shell throws lies up to some metres from him)
				Check(Reach < (bFallsOnly ? 12.f : 3.f), "%s, %s: the man reaches %.1f m from his middle", Name.c_str(), Asked.Called, Reach);
				for (int Side = 0; Side < 16; ++Side)
				{
					// (eight sides from a man's own height on the field, eight from the general's)
					const Eye E = EyeAt(static_cast<float>(Side % 8) * 0.7853982f + 0.2f, Side < 8 ? 0.09f : 0.6f);
					for (int S = 0; S < 5; ++S)
					{
						const float Scale = Tall[S] / 1.8f;
						const int W = static_cast<int>(std::ceil(2.f * Reach * Scale)) + 6;
						Seen Sa, Sb;
						Draw(Far, A, E, Scale, Middle, W, W, Turns > 0, Sa);
						Draw(Plain, B, E, Scale, Middle, W, W, Turns > 0, Sb);
						Beside Got;
						Compare(Sa, Sb, Got);
						if (Got.CoverA < 1.0) continue;
						const double Cover = Got.CoverB / Got.CoverA, Shift = Got.Differ / std::max(1.0, Got.Outline);
						for (Sums* To : { &ByTall[S], &ByPose[Asked.Called] })
						{
							To->Cover.push_back(Cover);
							To->Shift.push_back(Shift * (To == &ByTall[S] ? 1.0 : 27.3 / Tall[S]));
							To->Shade.insert(To->Shade.end(), Got.Shade.begin(), Got.Shade.end());
							To->Holes += Got.Holes;
							To->Lumps += Got.Lumps;
							++To->Pictures;
						}
						if (Got.Holes > 0 || Got.Lumps > 0)
						{
							std::printf("  %s, %s, kit %x, side %d, %.0f lines: %d holes, %d lumps\n", Name.c_str(), Asked.Called, Kit, Side, Tall[S], Got.Holes, Got.Lumps);
						}
					}
				}
			}
		}
		Check(Posed >= (bFallsOnly ? 4 : 8), "%s: only %d of the poses could be shown", Name.c_str(), Posed);
		return Turns > 0;
	}

	/** A strip for the eye: the men of some files in four poses, the farthest level above and the plainer body below, at one
	 * height, as a PPM of the dots themselves (Tools/land_cloth_plain/picture.py makes them large). */
	void Strip(const std::string& Path, const std::vector<std::tuple<const Soldier*, const ClothLevel*, const ClothLevel*, uint32_t, std::vector<uint32_t>>>& Men, float Lines, bool bFrontTurns)
	{
		const char* Shown[] = { "fire_stand", "run", "fire_kneel", "fire_prone" };
		const float Scale = Lines / 1.8f;
		const int Cell = static_cast<int>(std::ceil(2.6f * Lines)) + 4;
		const int W = Cell * static_cast<int>(Men.size()) * 4, H = Cell * 2;
		const float Ground[3] = { 0.30f, 0.33f, 0.20f };
		std::vector<float> Sheet(static_cast<size_t>(W) * H * 3);
		for (size_t I = 0; I < Sheet.size(); ++I) Sheet[I] = Ground[I % 3];
		const Eye E = EyeAt(0.75f, 0.42f);
		for (size_t M = 0; M < Men.size(); ++M)
		{
			const auto& [File, Far, Plain, Kit, Paints] = Men[M];
			PaintRow = Paints.empty() ? nullptr : &Paints;
			for (int Ps = 0; Ps < 4; ++Ps)
			{
				const int Ix = File->ClipIndex(Shown[Ps]);
				if (Ix < 0) continue;
				const Clip& C = File->Clips[static_cast<size_t>(Ix)];
				Pose P;
				RestPose(P);
				Sample(C, C.Long * (Ps == 1 ? 0.25f : 0.5f), P);
				Xform X[MaxBones];
				BoneFrames(*File, P, X);
				for (int Row = 0; Row < 2; ++Row)
				{
					const ClothLevel& L = Row ? *Plain : *Far;
					Bent B;
					Bend(*File, L, X, Kit, B);
					const float Middle[3] = { 0.f, 0.f, 0.8f };
					Seen S;
					Draw(L, B, E, Scale, Middle, Cell, Cell, bFrontTurns, S);
					const int Ox = (static_cast<int>(M) * 4 + Ps) * Cell, Oy = Row * Cell;
					for (int Y = 0; Y < Cell; ++Y)
					{
						for (int Xp = 0; Xp < Cell; ++Xp)
						{
							const float Cover = S.Cover[static_cast<size_t>(Y) * Cell + Xp];
							float* To = &Sheet[(static_cast<size_t>(Oy + Y) * W + Ox + Xp) * 3];
							for (size_t K = 0; K < 3; ++K) To[K] = To[K] * (1.f - Cover) + S.Rgb[(static_cast<size_t>(Y) * Cell + Xp) * 3 + K] * Cover;
						}
					}
				}
			}
		}
		PaintRow = nullptr;
		std::ofstream F(Path, std::ios::binary);
		F << "P6\n" << W << " " << H << "\n255\n";
		for (const float V : Sheet) F.put(static_cast<char>(static_cast<unsigned char>(std::lround(255.f * std::pow(std::clamp(V, 0.f, 1.f), 1.f / 1.6f)))));
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2) { std::printf("usage: land_cloth_plain_test <soldiers folder> [a folder for pictures [armies.json]]\n"); return 2; }
	const std::string Folder = Argv[1];
	std::vector<std::string> Names;
	{
		std::error_code None;
		for (const auto& F : std::filesystem::directory_iterator(Folder + "/Cloth", None))
		{
			const std::string Name = F.path().filename().string();
			// (a gore twin is read with its file; a sailor's dressed file has no far level: his far sizes are the plain sailor's)
			if (Name.find("_gore.") != std::string::npos || Name.find("_sailor.") != std::string::npos) continue;
			if (Name.rfind("soldier_", 0) == 0 && F.path().extension() == ".json") Names.push_back(Name.substr(8, Name.size() - 13));
		}
		std::sort(Names.begin(), Names.end());
	}
	Check(Names.size() >= 20, "only %zu dressed files in %s/Cloth", Names.size(), Folder.c_str());
	Check(LandClothPlain::Past(24.6, false) && !LandClothPlain::Past(24.8, false) && LandClothPlain::Past(27.2, true) && !LandClothPlain::Past(27.4, true),
		"the mark's give is not LevelOf's (under 0.95 of it to put the plainer body on, over 1.05 to take it off)");
	Check(LandClothPlain::Mark < 50.0 * 0.95, "the mark (%.0f lines) is not well inside the farthest size, which begins at 50", LandClothPlain::Mark);

	Sums ByTall[5];
	std::map<std::string, Sums> ByPose;
	long Points = 0, FromPoints = 0, Triangles = 0, FromTriangles = 0;
	int Twins = 0, Made = 0;
	bool bFrontsTurn = false;
	std::vector<std::unique_ptr<Soldier>> Kept;
	std::vector<std::unique_ptr<ClothLevel>> KeptPlain;
	std::vector<std::tuple<const Soldier*, const ClothLevel*, const ClothLevel*, uint32_t, std::vector<uint32_t>>> ForStrip;
	for (const std::string& Army : Names)
	{
		for (int Twin = 0; Twin < 2; ++Twin)
		{
			const std::string Name = Army + (Twin ? "_gore" : "");
			const std::string Text = ReadFile(Folder + "/soldier_" + Name + ".json"), Cloth = ReadFile(Folder + "/Cloth/soldier_" + Name + ".json");
			if (Twin && (Text.empty() || Cloth.empty())) continue;
			auto File = std::make_unique<Soldier>();
			std::string Err;
			if (!File->Load(Text, Err)) { Check(false, "cannot read soldier_%s.json: %s", Name.c_str(), Err.c_str()); continue; }
			const Soldier* Own = Twin ? Kept.back().get() : nullptr;
			if (!(Twin ? File->DressTorn(*Own, Cloth, Err) : File->Dress(Cloth, Err))) { Check(false, "cannot dress %s: %s", Name.c_str(), Err.c_str()); continue; }
			const LandMen::Cloth& D = *File->Dressed;
			const ClothLevel& Far = D.Body[LandMen::Cloth::Levels - 1];
			auto Plain = std::make_unique<ClothLevel>();
			LandClothPlain::Tally Tally;
			const bool bMade = LandClothPlain::Make(D, Far, *Plain, &Tally);
			if (Twin)
			{
				// (a gore twin keeps its level: the game makes none for it, and its men are drawn as before)
				Check(!D.Limbs.empty() && !bMade, "%s: a gore twin was given a plainer body", Name.c_str());
				++Twins;
				continue;
			}
			Check(bMade, "%s: no plainer body could be made of its far level (%d points)", Name.c_str(), Far.Points);
			if (!bMade) { Kept.push_back(std::move(File)); continue; }
			++Made;
			const size_t M = static_cast<size_t>(Plain->Points);
			// The body itself.
			Check(Plain->Points > 0 && Plain->At.size() == M * 3 && Plain->Facing.size() == M * 3 && Plain->Part.size() == M && Plain->Part2.size() == M && Plain->W2.size() == M
				&& Plain->Paint.size() == M && Plain->Kit.size() == M && Plain->Kind.size() == M && Plain->Uv.empty() && Plain->Tint.size() == (Far.Tint.empty() ? 0 : M * 3)
				&& Plain->Mul.size() == (Far.Mul.empty() ? 0 : M * 4) && Plain->Triangles.size() % 3 == 0, "%s: the plainer body's lists are not as long as its points", Name.c_str());
			Check(Tally.Points == Plain->Points && Tally.Triangles == static_cast<int>(Plain->Triangles.size() / 3) && Tally.FromPoints == Far.Points, "%s: the tally is not the body's", Name.c_str());
			Check(static_cast<double>(M) <= LandClothPlain::Worth * Far.Points, "%s: %zu points for %d: not worth a mesh", Name.c_str(), M, Far.Points);
			{
				std::vector<uint8_t> Used(M, 0);
				std::set<std::tuple<uint32_t, uint32_t, uint32_t>> Wound;
				bool bWhole = true, bOnce = true, bOneKit = true;
				for (size_t T = 0; T + 2 < Plain->Triangles.size(); T += 3)
				{
					const uint32_t A = Plain->Triangles[T], B = Plain->Triangles[T + 1], C = Plain->Triangles[T + 2];
					if (A >= M || B >= M || C >= M || A == B || B == C || A == C) { bWhole = false; continue; }
					Used[A] = Used[B] = Used[C] = 1;
					bOnce = Wound.insert(A < B && A < C ? std::make_tuple(A, B, C) : B < C ? std::make_tuple(B, C, A) : std::make_tuple(C, A, B)).second && bOnce;
					bOneKit = bOneKit && Plain->Kit[A] == Plain->Kit[B] && Plain->Kit[B] == Plain->Kit[C];
				}
				Check(bWhole, "%s: a triangle of the plainer body is none", Name.c_str());
				Check(bOnce, "%s: a triangle of the plainer body is there twice the same way round", Name.c_str());
				Check(std::count(Used.begin(), Used.end(), 0) == 0, "%s: %ld points of the plainer body are on no triangle", Name.c_str(), static_cast<long>(std::count(Used.begin(), Used.end(), 0)));
				bool bFarOneKit = true;
				for (size_t T = 0; T + 2 < Far.Triangles.size(); T += 3) bFarOneKit = bFarOneKit && Far.Kit[Far.Triangles[T]] == Far.Kit[Far.Triangles[T + 1]] && Far.Kit[Far.Triangles[T + 1]] == Far.Kit[Far.Triangles[T + 2]];
				Check(bOneKit || !bFarOneKit, "%s: a triangle of the plainer body ties two pieces of kit together", Name.c_str());
			}
			{
				// (no point of a paint, kit, kind or bone the level has not got within a cell of there; finite; facings of length one)
				bool bKnown = true, bSound = true;
				for (size_t P = 0; P < M; ++P)
				{
					bool bNear = false;
					for (size_t I = 0; I < static_cast<size_t>(Far.Points) && !bNear; ++I)
					{
						if (Far.Paint[I] != Plain->Paint[P] || Far.Kit[I] != Plain->Kit[P] || Far.Kind[I] != Plain->Kind[P] || Far.Part[I] != Plain->Part[P]) continue;
						const float Dx = Far.At[I * 3] - Plain->At[P * 3], Dy = Far.At[I * 3 + 1] - Plain->At[P * 3 + 1], Dz = Far.At[I * 3 + 2] - Plain->At[P * 3 + 2];
						bNear = Dx * Dx + Dy * Dy + Dz * Dz < 0.12f * 0.12f * 3.f;
					}
					bKnown = bKnown && bNear;
					const float* F = &Plain->Facing[P * 3];
					const float Long = F[0] * F[0] + F[1] * F[1] + F[2] * F[2];
					bSound = bSound && std::isfinite(Plain->At[P * 3]) && std::isfinite(Plain->At[P * 3 + 1]) && std::isfinite(Plain->At[P * 3 + 2]) && Long > 0.98f && Long < 1.02f
						&& Plain->W2[P] >= 0.f && Plain->W2[P] <= 1.f;
				}
				Check(bKnown, "%s: a point of the plainer body has a paint, kit, kind or bone the level has not got there", Name.c_str());
				Check(bSound, "%s: a point of the plainer body is not sound (its place, its facing or its second bone's share)", Name.c_str());
			}
			{
				// (his gun: every point and triangle as it was)
				long GunFar = 0, GunPlain = 0, GunTrisFar = 0, GunTrisPlain = 0;
				const auto IsGun = [&D](uint8_t Kit) { return Kit < 32 && ((D.Gun >> Kit) & 1u) != 0u; };
				for (size_t I = 0; I < static_cast<size_t>(Far.Points); ++I) GunFar += IsGun(Far.Kit[I]) ? 1 : 0;
				for (size_t P = 0; P < M; ++P) GunPlain += IsGun(Plain->Kit[P]) ? 1 : 0;
				// (the level's own, less any that is none or there twice the same way round: two files have one such)
				std::set<std::tuple<uint32_t, uint32_t, uint32_t>> Once;
				for (size_t T = 0; T + 2 < Far.Triangles.size(); T += 3)
				{
					const uint32_t A = Far.Triangles[T], B = Far.Triangles[T + 1], C = Far.Triangles[T + 2];
					if (!IsGun(Far.Kit[A]) || A == B || B == C || A == C) continue;
					GunTrisFar += Once.insert(A < B && A < C ? std::make_tuple(A, B, C) : B < C ? std::make_tuple(B, C, A) : std::make_tuple(C, A, B)).second ? 1 : 0;
				}
				for (size_t T = 0; T + 2 < Plain->Triangles.size(); T += 3) GunTrisPlain += IsGun(Plain->Kit[Plain->Triangles[T]]) ? 1 : 0;
				Check(GunFar == GunPlain && GunTrisFar == GunTrisPlain, "%s: his gun has %ld points and %ld triangles for %ld and %ld", Name.c_str(), GunPlain, GunTrisPlain, GunFar, GunTrisFar);
				Check(GunFar > 0, "%s: no point of his is his gun's (Cloth::Gun)", Name.c_str());
			}
			{
				ClothLevel Again;
				const bool bAgain = LandClothPlain::Make(D, Far, Again);
				Check(bAgain && Again.At == Plain->At && Again.Facing == Plain->Facing && Again.Triangles == Plain->Triangles && Again.Part2 == Plain->Part2 && Again.Mul == Plain->Mul,
					"%s: made twice, the plainer body is not the same", Name.c_str());
			}
			std::printf("%-22s %4d points, %4d triangles for %4d and %4d (%.2f, %.2f); %d pieces on a bone, %d joined finer, %d left as they were\n", Name.c_str(), Tally.Points, Tally.Triangles,
				Tally.FromPoints, Tally.FromTriangles, static_cast<double>(Tally.Points) / Tally.FromPoints, static_cast<double>(Tally.Triangles) / Tally.FromTriangles, Tally.Regions, Tally.Halved, Tally.Left);
			Points += Tally.Points;
			FromPoints += Tally.FromPoints;
			Triangles += Tally.Triangles;
			FromTriangles += Tally.FromTriangles;
			// The kit a man may have on: helmet, gun, the first pack and every small piece; then cap, gun and the last pack.
			std::vector<uint32_t> Kits;
			uint32_t Each = 0;
			for (const LandMen::Cloth::Choice& Ch : D.Each) Each |= Ch.Bits;
			Kits.push_back(D.OwnHelmet | D.Gun | Each | (D.OneOf.empty() ? 0u : D.OneOf.front().Bits));
			Kits.push_back(D.Bare | D.Gun | (D.OneOf.empty() ? 0u : D.OneOf.back().Bits));
			const bool bTurns = LookAt(*File, Name, Far, *Plain, Kits, false, ByTall, ByPose);
			Check(Made == 1 || bTurns == bFrontsTurn, "%s: its fronts wind the other way from the first file's", Name.c_str());
			bFrontsTurn = bTurns;
			if (!Twin && (Army == "GER" || Army == "USA" || Army == "SOV" || Army == "JAP" || Army == "UK"))
			{
				ForStrip.emplace_back(File.get(), &Far, Plain.get(), Kits[0], Argc > 3 ? ArmyPaints(ReadFile(Argv[3]), Army) : std::vector<uint32_t>());
			}
			KeptPlain.push_back(std::move(Plain));
			Kept.push_back(std::move(File));
		}
	}
	std::printf("\n%d bodies made, none for the %d gore twins: %ld points for %ld (%.3f), %ld triangles for %ld (%.3f)\n", Made, Twins, Points, FromPoints,
		static_cast<double>(Points) / std::max(1L, FromPoints), Triangles, FromTriangles, static_cast<double>(Triangles) / std::max(1L, FromTriangles));
	Check(Made == static_cast<int>(Names.size()) && Twins >= 20, "%d bodies for %zu files, %d gore twins looked at", Made, Names.size(), Twins);
	Check(static_cast<double>(Points) < 0.68 * FromPoints, "the plainer bodies have %.3f of the points: not under 0.68", static_cast<double>(Points) / std::max(1L, FromPoints));
	Check(static_cast<double>(Triangles) < 0.88 * FromTriangles, "the plainer bodies have %.3f of the triangles: not under 0.88", static_cast<double>(Triangles) / std::max(1L, FromTriangles));

	const auto Mean = [](const std::vector<double>& V) { double S = 0.0; for (const double X : V) S += X; return V.empty() ? 0.0 : S / static_cast<double>(V.size()); };
	std::printf("\nThe picture, the plainer body beside the farthest level (sixteen sides, every pose and kit):\n");
	for (int S = 0; S < 5; ++S)
	{
		const Sums& Got = ByTall[S];
		const double Cover = Mean(Got.Cover), Low = Quantile(Got.Cover, 0.01), High = Quantile(Got.Cover, 0.99), Shift = Mean(Got.Shift), ShiftMost = Quantile(Got.Shift, 0.99), Shade = Quantile(Got.Shade, 0.95);
		std::printf("  %4.1f lines tall: %d pictures; dots covered %.3f of the level's (1 in 100 under %.3f, over %.3f); outline off %.3f of a dot (1 in 100 over %.3f); shade of shared dots off by %.0f of 255 at most in 19 of 20; holes %d, lumps %d\n",
			Tall[S], Got.Pictures, Cover, Low, High, Shift, ShiftMost, Shade, Got.Holes, Got.Lumps);
		Check(Got.Pictures > 1000, "%.0f lines: only %d pictures", Tall[S], Got.Pictures);
		Check(Cover > 0.985 && Cover < 1.02, "%.0f lines: the plainer body covers %.3f of the dots", Tall[S], Cover);
		Check(Low > 0.93 && High < 1.08, "%.0f lines: 1 picture in 100 covers under %.3f or over %.3f", Tall[S], Low, High);
		Check(Shift < 0.06 && ShiftMost < 0.14, "%.0f lines: the outline is %.3f of a dot off (1 in 100 over %.3f)", Tall[S], Shift, ShiftMost);
		Check(Got.Holes == 0 && Got.Lumps == 0, "%.0f lines: %d holes and %d lumps", Tall[S], Got.Holes, Got.Lumps);
		Check(Shade < 24.0, "%.0f lines: the shade of 1 shared dot in 20 is off by over %.0f of 255", Tall[S], Shade);
	}
	std::printf("\nBy pose (the outline's shift as at 27 lines):\n");
	for (const auto& [Called, Got] : ByPose)
	{
		const double Cover = Mean(Got.Cover), Low = Quantile(Got.Cover, 0.01), Shift = Mean(Got.Shift);
		std::printf("  %-22s %6d pictures; dots covered %.3f (1 in 100 under %.3f); outline off %.3f of a dot; holes %d, lumps %d\n", Called.c_str(), Got.Pictures, Cover, Low, Shift, Got.Holes, Got.Lumps);
		Check(Cover > 0.98 && Cover < 1.025 && Low > 0.92, "%s: the plainer body covers %.3f of the dots (1 in 100 under %.3f)", Called.c_str(), Cover, Low);
		Check(Shift < 0.07, "%s: the outline is %.3f of a dot off", Called.c_str(), Shift);
	}
	Check(ByPose.count("kneeling, firing") && ByPose.count("lying, firing") && ByPose.count("standing, firing") && ByPose.count("fallen on his back"), "a pose of the firing line was not shown");

	if (Argc > 2)
	{
		const std::string To = Argv[2];
		for (const float Lines : { 27.f, 13.f, 8.6f, 5.2f, 90.f })
		{
			char Name[64];
			std::snprintf(Name, sizeof(Name), "/plain-men-%03d.ppm", static_cast<int>(Lines * 10.f));
			Strip(To + Name, ForStrip, Lines, bFrontsTurn);
		}
		std::printf("\npictures in %s\n", To.c_str());
	}
	std::printf("\n%d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
