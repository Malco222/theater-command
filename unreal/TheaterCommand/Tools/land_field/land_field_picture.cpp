// The land field's pictures: a software painter for the ground the game is given (Battle/LandField), so the cloud can
// see the ground at a soldier's eye, from 30 m up and from above without the engine. Triangles are rasterised with a
// depth buffer into a buffer twice the picture's size each way (its samples averaged down at the end), lit per sample by
// the July morning sun from the recording's place and hour, with soft shadows from two shadow maps (one fine round the
// eye, one wide), a sky lit by the sun and the hemisphere, and the distance haze of a summer morning (some 3.5 km to
// lose the land). Vertex colours are taken as the paint (sRGB) and made linear; a filmic curve brings the light back
// to the picture. What it paints is the game's meshes and instances only: no texture, no grass the game does not lay.

#include "land_field_picture.h"

#include "Battle/LandTree.h"
#include "Battle/LandBladesNear.h"
#include "Battle/LandLeavesNear.h"
#include "Battle/LandCarpet.h"
#include "Battle/LandCrater.h"
#include "Battle/LandGrass.h"
#include "Battle/LandRiver.h"
#include "Battle/LandDay.h"
#include "Battle/LandDome.h"
#include "Battle/LandScape.h"
#include "land_surface_picture.h"
#include "../fleet_sea/chip.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace LandFieldPicture
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;
		constexpr float Empty = std::numeric_limits<float>::infinity();

		struct V3
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
			V3 operator+(const V3& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
			V3 operator-(const V3& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
			V3 operator*(double S) const { return { X * S, Y * S, Z * S }; }
		};
		double Dot(const V3& A, const V3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		V3 Cross(const V3& A, const V3& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
		V3 Unit(const V3& A)
		{
			const double L = std::sqrt(Dot(A, A));
			return L > 1e-12 ? A * (1.0 / L) : V3{ 0, 0, 1 };
		}

		double Linear(double C255)
		{
			const double C = C255 / 255.0;
			return C <= 0.04045 ? C / 12.92 : std::pow((C + 0.055) / 1.055, 2.4);
		}
		double ToPicture(double L)
		{
			L = std::clamp(L, 0.0, 1.0);
			return 255.0 * (L <= 0.0031308 ? L * 12.92 : 1.055 * std::pow(L, 1.0 / 2.4) - 0.055);
		}
		/** The filmic curve (Narkowicz's fit of ACES): the sunlit ground's highlights roll off instead of clipping. */
		double Filmic(double X) { return std::clamp(X * (2.51 * X + 0.03) / (X * (2.43 * X + 0.59) + 0.14), 0.0, 1.0); }

		float LinearOf[256];

		// ------------------------------------------------------------------ noise (the sky's clouds)

		uint64_t Mix(uint64_t H)
		{
			H ^= H >> 33;
			H *= 0xFF51AFD7ED558CCDull;
			H ^= H >> 33;
			H *= 0xC4CEB9FE1A85EC53ull;
			H ^= H >> 33;
			return H;
		}
		double Lattice(int64_t I, int64_t J, uint64_t Seed) { return static_cast<double>(Mix(static_cast<uint64_t>(I) * 0x9E3779B97F4A7C15ull ^ Mix(static_cast<uint64_t>(J) + Seed)) >> 11) / 9007199254740992.0; }
		double Noise(double X, double Y, uint64_t Seed)
		{
			const double FX = std::floor(X), FY = std::floor(Y);
			const int64_t I = static_cast<int64_t>(FX), J = static_cast<int64_t>(FY);
			double U = X - FX, V = Y - FY;
			U = U * U * (3.0 - 2.0 * U);
			V = V * V * (3.0 - 2.0 * V);
			const double A = Lattice(I, J, Seed), B = Lattice(I + 1, J, Seed), C = Lattice(I, J + 1, Seed), D = Lattice(I + 1, J + 1, Seed);
			return (A + (B - A) * U) * (1.0 - V) + (C + (D - C) * U) * V;
		}

		// ------------------------------------------------------------------ views

		/** A camera: perspective (Tan: half the picture's width as a tangent) or straight along Fwd (Half: half its width, metres). */
		struct View
		{
			V3 Eye, Fwd, Right, Up;
			double Tan = 0.6, Half = 100.0, Near = 0.05;
			bool bOrtho = false;
			int W = 0, H = 0;

			V3 ToView(const V3& P) const
			{
				const V3 Q = P - Eye;
				return { Dot(Q, Right), Dot(Q, Up), Dot(Q, Fwd) };
			}
			void ToScreen(double X, double Y, double Z, double& SX, double& SY) const
			{
				const double K = bOrtho ? 1.0 / Half : 1.0 / (Z * Tan);
				SX = 0.5 * W * (1.0 + X * K);
				SY = 0.5 * H - 0.5 * W * Y * K;
			}
			V3 FromSample(double SX, double SY, double Z) const
			{
				const double U = (SX - 0.5 * W) / (0.5 * W), V = (0.5 * H - SY) / (0.5 * W);
				if (bOrtho) return Eye + Right * (U * Half) + Up * (V * Half) + Fwd * Z;
				return Eye + Fwd * Z + Right * (U * Tan * Z) + Up * (V * Tan * Z);
			}
			V3 RayOf(double SX, double SY) const
			{
				const double U = (SX - 0.5 * W) / (0.5 * W), V = (0.5 * H - SY) / (0.5 * W);
				return Unit(Fwd + Right * (U * Tan) + Up * (V * Tan));
			}
			/** Whether a ball might be seen. */
			bool Sees(const V3& C, double R) const
			{
				const V3 Q = ToView(C);
				const double Aspect = static_cast<double>(H) / W;
				if (bOrtho) return std::fabs(Q.X) <= Half + R && std::fabs(Q.Y) <= Half * Aspect + R;
				if (Q.Z < Near - R) return false;
				const double Slack = R * std::sqrt(1.0 + Tan * Tan);
				return std::fabs(Q.X) <= Q.Z * Tan + Slack && std::fabs(Q.Y) <= Q.Z * Tan * Aspect + Slack;
			}
		};

		View Looking(const V3& Eye, double Yaw, double Pitch, double FovDeg, int W, int H)
		{
			View V;
			V.Eye = Eye;
			V.Fwd = { std::cos(Pitch) * std::cos(Yaw), std::cos(Pitch) * std::sin(Yaw), std::sin(Pitch) };
			V.Right = Unit(Cross(V.Fwd, { 0, 0, 1 }));
			V.Up = Cross(V.Right, V.Fwd);
			V.Tan = std::tan(0.5 * FovDeg * Pi / 180.0);
			V.W = W;
			V.H = H;
			return V;
		}

		/** The view from the sun over a square of ground (for a shadow map). */
		View FromSun(const V3& Sun, const V3& Centre, double Size, int N)
		{
			View V;
			V.bOrtho = true;
			V.Fwd = Sun * -1.0;
			V.Right = Unit(Cross(V.Fwd, { 0, 0, 1 }));
			V.Up = Cross(V.Right, V.Fwd);
			V.Eye = Centre + Sun * 3000.0;
			V.Half = 0.5 * Size;
			V.W = V.H = N;
			return V;
		}

		// ------------------------------------------------------------------ what is drawn

		enum Material : uint8_t
		{
			MatGround,
			MatLeaves,
			MatBlades,
			MatField, // (the ground's own tiles, on M_LandSurface in the game: lit as MatGround)
			MatWater  // (a river's sheet: its own light, M_LandRiver's)
		};

		/** The game's ground surface over the tiles' colours (LAND_FIELD_SURFACE=1; land_surface_picture.h). */
		// The river's water as M_LandRiver draws it: the same text (Battle/LandRiverInk.inl), compiled here through the sea's
		// stand-ins for the chip's types, over the pictures the game hands it.
		struct RiverPicture
		{
			Chip::Picture Over;          // (the ripples: smaller and smaller, repeated)
			int W = 0, H = 0;            // (or one of the river's own pictures)
			std::vector<uint8_t> Px;
			Chip::float4 At(Chip::float2 Uv) const
			{
				if (W <= 0) return {};
				const double U = std::clamp(static_cast<double>(Uv.x) * W - 0.5, 0.0, W - 1.0), V = std::clamp(static_cast<double>(Uv.y) * H - 0.5, 0.0, H - 1.0);
				const int X = std::min(static_cast<int>(U), W - 1), Y = std::min(static_cast<int>(V), H - 1), X1 = std::min(X + 1, W - 1), Y1 = std::min(Y + 1, H - 1);
				const double A = U - X, B = V - Y;
				float Out[4];
				for (int C = 0; C < 4; ++C)
				{
					auto Px1 = [&](int I, int J) { return static_cast<double>(Px[(static_cast<size_t>(J) * static_cast<size_t>(W) + static_cast<size_t>(I)) * 4 + static_cast<size_t>(C)]); };
					Out[C] = static_cast<float>(((Px1(X, Y) * (1.0 - A) + Px1(X1, Y) * A) * (1.0 - B) + (Px1(X, Y1) * (1.0 - A) + Px1(X1, Y1) * A) * B) / 255.0);
				}
				return { Out[0], Out[1], Out[2], Out[3] };
			}
		};
#define LR_TEXTURE(Name) const RiverPicture& Name
#define LR_PASS(Name) Name
#define LR_READ(Name, Uv, X, Y) (Name).Over.Grad(Uv, X, Y)
#define LR_READ_AT(Name, Uv) (Name).At(Uv)
#define LR_READ_LOD(Name, Uv, L) (Name).Over.Level(Uv, L)
#define LR_BRANCH
		namespace RiverInk
		{
			using namespace Chip;
#include "Battle/LandRiverInk.inl"
		}
		struct RiverWater
		{
			bool bOn = false;
			float Ice = 0.0f;
			RiverPicture Ripples, Lies, Looks;
			Chip::float4 Place;
			float Spare = 0.0f; // (as LandBattle's LayRiver: how far short of the most its picture can say the tallest thing stays)
			void Load(const LandField::Ground::RiverMap& Map, double Snow)
			{
				bOn = !Map.Lies.empty();
				Ice = static_cast<float>(Snow > 0.0 ? std::clamp(0.4 + Snow, 0.0, 1.0) : 0.0); // (as LandBattle's LayRiver)
				if (!bOn) return;
				constexpr int Side = 256;
				const std::vector<uint8_t> Px = LandRiver::Ripples(Side);
				Ripples.Over.Shape(Side, 9, true);
				for (size_t K = 0; K < Px.size(); ++K) Ripples.Over.At[K] = static_cast<float>(Px[K]) / 255.0f;
				Ripples.Over.Shrink();
				Lies.W = Looks.W = Map.W;
				Lies.H = Looks.H = Map.H;
				Lies.Px = Map.Lies;
				Looks.Px = Map.Looks;
				Spare = static_cast<float>(std::max(0.0, 31.865 - Map.Tallest));
				Place = { static_cast<float>(Map.X0), static_cast<float>(Map.Y0), static_cast<float>(1.0 / (Map.W * Map.Metre)), static_cast<float>(1.0 / (Map.H * Map.Metre)) };
			}
		};
		RiverWater& RiverOf()
		{
			static RiverWater Of;
			return Of;
		}

		// A vehicle's marks as M_LandTracks draws them ("trackprints"): the same text (Battle/LandTrackInk.inl) over the same two
		// pictures (Tools/land_look/make_track_textures.py). LAND_TRACK_HOW: its four numbers.
#define LT_TEXTURE(Name) const Picture& Name
#define LT_READ(Name, Uv, X, Y) (Name).Grad(Uv, X, Y)
#define LT_READ_LOD(Name, Uv, L) (Name).Level(Uv, L)
		namespace TrackInk
		{
			using namespace Chip;
#include "Battle/LandTrackInk.inl"
		}
		struct TrackPictures
		{
			bool bOk = false;
			Chip::Picture Prints, Torn;
			Chip::float4 How{ 1.0f, 1.0f, 1.0f, 0.0f };
			TrackPictures()
			{
				const LandSurfacePicture::Tiled P = LandSurfacePicture::Read("T_LandTracks.png"), T = LandSurfacePicture::Read("T_LandTorn.png");
				bOk = P.Ok() && T.Ok();
				if (!bOk) return;
				for (const auto& [From, To] : { std::pair<const LandSurfacePicture::Tiled*, Chip::Picture*>{ &P, &Prints }, { &T, &Torn } })
				{
					const std::vector<uint8_t>& Px = From->Sizes[0].Px;
					To->Shape(From->Sizes[0].N, 11, true);
					for (size_t K = 0; K < Px.size(); ++K) To->At[K] = static_cast<float>(Px[K]) / 255.0f;
					To->Shrink();
				}
				if (const char* Asked = std::getenv("LAND_TRACK_HOW")) std::sscanf(Asked, "%f %f %f %f", &How.x, &How.y, &How.z, &How.w);
			}
		};
		/** How dry the earth lies (LandScape::DryEarth), where LAND_TRACK_HOW doesn't say. */
		float& TracksDry()
		{
			static float Of = 0.0f;
			return Of;
		}
		const TrackPictures& TracksOf()
		{
			static const TrackPictures Of;
			return Of;
		}

		// What buildings, walls and bridges are made of, as M_LandWall draws it ("wallwork"): Battle/LandWallInk.inl over the two
		// pictures of Tools/land_look/make_wall_textures.py. LAND_WALL_HOW: its four numbers.
		namespace WallInk
		{
			using namespace Chip;
#include "Battle/LandWallInk.inl"
		}
		struct WallPictures
		{
			bool bOk = false;
			Chip::Picture Stone, Daub;
			Chip::float4 How{ 1.0f, 1.0f, 1.0f, 0.0f };
			WallPictures()
			{
				const LandSurfacePicture::Tiled S = LandSurfacePicture::Read("T_LandStone.png"), D = LandSurfacePicture::Read("T_LandDaub.png");
				bOk = S.Ok() && D.Ok();
				if (!bOk) return;
				for (const auto& [From, To] : { std::pair<const LandSurfacePicture::Tiled*, Chip::Picture*>{ &S, &Stone }, { &D, &Daub } })
				{
					const std::vector<uint8_t>& Px = From->Sizes[0].Px;
					To->Shape(From->Sizes[0].N, 11, true);
					for (size_t K = 0; K < Px.size(); ++K) To->At[K] = static_cast<float>(Px[K]) / 255.0f;
					To->Shrink();
				}
				if (const char* Asked = std::getenv("LAND_WALL_HOW")) std::sscanf(Asked, "%f %f %f %f", &How.x, &How.y, &How.z, &How.w);
			}
		};
		const WallPictures& WallsOf()
		{
			static const WallPictures Of;
			return Of;
		}

		LandSurfacePicture::Surface& GroundSurface()
		{
			static LandSurfacePicture::Surface S = [] {
				LandSurfacePicture::Surface Out;
				Out.Open();
				return Out;
			}();
			return S;
		}

		/**
		 * The leaves' picture (Tools/land_look/T_LandLeaves.png, read once through ImageMagick), as the game's leaf cards
		 * carry it: RGB linear numbers (0.5 as painted), A the leaves. Empty where it cannot be read: the cards are then not
		 * drawn, and the sprigs that stand in for them where the game has no leaves' material are.
		 */
		struct Leaves
		{
			int W = 0, H = 0;
			std::vector<uint8_t> Px; // RGBA
			std::vector<std::vector<uint8_t>> Small; // its smaller pictures, each half the last (Shrink)
			bool bThinEdges = false; // its cards let go where they are seen edge on (the boughs')
			bool bBothInMesh = false; // both faces of a card in its mesh, each drawn from its own side (the grass's)
			const Leaves* Lean = nullptr; // which way each of its leaves looks off the card's face (T_LandBoughsLean), where the game reads it
			bool bRinds = false;          // not leaves but the barks (T_LandBark), read by LandTree::RindStep's places
			bool Ok() const { return W > 0 && H > 0; }
			const uint8_t* At(double U, double V) const
			{
				const int X = std::clamp(static_cast<int>(std::floor(U * W)), 0, W - 1), Y = std::clamp(static_cast<int>(std::floor(V * H)), 0, H - 1);
				return &Px[(static_cast<size_t>(Y) * W + X) * 4];
			}
			/** The same in its smaller picture Level (0 the full one), as a card far off is drawn. */
			const uint8_t* At(double U, double V, int Level) const
			{
				Level = std::min(Level, static_cast<int>(Small.size()));
				if (Level <= 0) return At(U, V);
				const int SW = W >> Level, SH = H >> Level;
				const int X = std::clamp(static_cast<int>(std::floor(U * SW)), 0, SW - 1), Y = std::clamp(static_cast<int>(std::floor(V * SH)), 0, SH - 1);
				return &Small[static_cast<size_t>(Level) - 1][(static_cast<size_t>(Y) * SW + X) * 4];
			}
			/** The same as the engine reads it: between four pixels of a smaller picture and between that and the next (Level
			 * 2.3: three tenths of the way from the third to the fourth). A bough of twigs read so from far off is a blur. */
			std::array<uint8_t, 4> Smooth(double U, double V, double Level) const
			{
				const int Low = std::clamp(static_cast<int>(Level), 0, static_cast<int>(Small.size())), High = std::min(Low + 1, static_cast<int>(Small.size()));
				const double Between = std::clamp(Level - Low, 0.0, 1.0);
				std::array<double, 4> Sum{};
				for (const auto& [L, Share] : { std::pair<int, double>{ Low, 1.0 - Between }, { High, Between } })
				{
					const int SW = W >> L, SH = H >> L;
					const std::vector<uint8_t>& From = L ? Small[static_cast<size_t>(L) - 1] : Px;
					const double X = U * SW - 0.5, Y = V * SH - 0.5, FX = X - std::floor(X), FY = Y - std::floor(Y);
					for (int J = 0; J < 2; ++J)
						for (int I = 0; I < 2; ++I)
						{
							const int PX = std::clamp(static_cast<int>(std::floor(X)) + I, 0, SW - 1), PY = std::clamp(static_cast<int>(std::floor(Y)) + J, 0, SH - 1);
							const double Part = Share * (I ? FX : 1.0 - FX) * (J ? FY : 1.0 - FY);
							for (size_t C = 0; C < 4; ++C) Sum[C] += Part * From[(static_cast<size_t>(PY) * SW + PX) * 4 + C];
						}
				}
				std::array<uint8_t, 4> Out{};
				for (size_t C = 0; C < 4; ++C) Out[C] = static_cast<uint8_t>(std::lround(Sum[C]));
				return Out;
			}
			/** Whether a place in the boughs' picture is in one of its cells of bare twigs (build_content.py's TWIG_CUT_HLSL). */
			static bool BareTwig(double U, double V)
			{
				const int Row = static_cast<int>(V * 8.0);
				return Row == 4 || (Row == 7 && U < 0.75);
			}
			/** Whether it is in one of its two cells of a fir's boughs under their snow. */
			static bool SnowyFir(double U, double V) { return static_cast<int>(V * 8.0) == 5 && U < 0.5; }
			/** Its smaller pictures as the engine makes a cut-out's (build_content.py's land_texture, cut_out): each pixel the
			 * mean of four, and each picture's alpha raised or lowered until as much of it is over the clip as in the full
			 * one, so a tree does not thin to twigs with distance. */
			void Shrink(bool bCutOut = true)
			{
				Small.clear();
				size_t Over = 0;
				for (size_t K = 3; K < Px.size(); K += 4) Over += Px[K] >= 128 ? 1 : 0;
				const double Want = static_cast<double>(Over) / std::max<size_t>(1, Px.size() / 4);
				std::vector<uint8_t> Last = Px;
				for (int SW = W / 2, SH = H / 2; SW >= 8 && SH >= 8; SW /= 2, SH /= 2)
				{
					std::vector<uint8_t> Next(static_cast<size_t>(SW) * SH * 4);
					for (int Y = 0; Y < SH; ++Y)
						for (int X = 0; X < SW; ++X)
							for (int C = 0; C < 4; ++C)
							{
								const size_t LW = static_cast<size_t>(SW) * 2, A = (static_cast<size_t>(Y) * 2 * LW + static_cast<size_t>(X) * 2) * 4 + static_cast<size_t>(C);
								Next[(static_cast<size_t>(Y) * SW + X) * 4 + C] = static_cast<uint8_t>((Last[A] + Last[A + 4] + Last[A + LW * 4] + Last[A + LW * 4 + 4] + 2) / 4);
							}
					Last = Next;
					if (!bCutOut)
					{
						Small.push_back(std::move(Next));
						continue;
					}
					std::array<size_t, 256> Of{};
					for (size_t K = 3; K < Next.size(); K += 4) ++Of[Next[K]];
					size_t Sum = 0;
					int Cut = 255;
					while (Cut > 1 && static_cast<double>(Sum + Of[static_cast<size_t>(Cut)]) < Want * SW * SH) Sum += Of[static_cast<size_t>(Cut--)];
					for (size_t K = 3; K < Next.size(); K += 4) Next[K] = static_cast<uint8_t>(std::min(255, Next[K] * 128 / Cut));
					Small.push_back(std::move(Next));
				}
			}
		};

		Leaves ReadLeaves(const char* Asked, const std::string& Name, bool bCutOut = true, bool bWide = false)
		{
			{
				Leaves Out;
				std::string Path;
				if (const char* Env = std::getenv(Asked)) Path = Env;
				else
				{
					Path = __FILE__;
					const size_t Cut = Path.rfind("land_field/");
					Path = Cut == std::string::npos ? "Tools/land_look/" + Name : Path.substr(0, Cut) + "land_look/" + Name;
				}
				const std::string Cmd = "convert '" + Path + "' -depth 8 RGBA:- 2>/dev/null";
				FILE* P = popen(Cmd.c_str(), "r");
				if (!P) return Out;
				std::vector<uint8_t> Buf;
				uint8_t Chunk[65536];
				size_t Got;
				while ((Got = std::fread(Chunk, 1, sizeof(Chunk), P)) > 0) Buf.insert(Buf.end(), Chunk, Chunk + Got);
				pclose(P);
				// (square, or twice as high as it is wide: the boughs' eight rows of four; the barks' two rows of four, bWide)
				if (const size_t High = static_cast<size_t>(std::lround(std::sqrt(static_cast<double>(Buf.size() / 8)))); bWide && High > 0 && High * High * 8 == Buf.size())
				{
					Out.W = static_cast<int>(2 * High);
					Out.H = static_cast<int>(High);
					Out.Px = std::move(Buf);
				}
				for (const size_t Tall : { size_t{ 1 }, size_t{ 2 } })
				{
					if (bWide) break;
					const size_t Side = static_cast<size_t>(std::lround(std::sqrt(static_cast<double>(Buf.size() / 4 / Tall))));
					if (Side == 0 || Side * Side * 4 * Tall != Buf.size()) continue;
					Out.W = static_cast<int>(Side);
					Out.H = static_cast<int>(Side * Tall);
					Out.Px = std::move(Buf);
					break;
				}
				std::printf("  leaves' picture %s: %s\n", Path.c_str(), Out.Ok() ? (std::to_string(Out.W) + " px").c_str() : "not read (the sprigs are drawn)");
				if (Out.Ok()) Out.Shrink(bCutOut);
				return Out;
			}
		}
		const Leaves& LeafPicture()
		{
			static const Leaves L = ReadLeaves("LAND_LEAVES", "T_LandLeaves.png");
			return L;
		}
		/** The boughs' picture (Tools/land_look/T_LandBoughs.png): the cards of the trees and hedges LandTree grows. */
		const Leaves& BoughPicture()
		{
			static const Leaves L = [] {
				Leaves Out = ReadLeaves("LAND_BOUGHS", "T_LandBoughs.png");
				Out.bThinEdges = true;
				return Out;
			}();
			return L;
		}
		/** The same with its firs drawn anew and each leaf lit by its own lean (T_LandBoughsFilm.png and T_LandBoughsLean.png:
		 * the trial "filmtrees"; M_LandBoughsFilm). */
		const Leaves& FilmBoughPicture()
		{
			static const Leaves L = [] {
				static const Leaves Lean = ReadLeaves("LAND_BOUGHS_LEAN", "T_LandBoughsLean.png", false);
				Leaves Out = ReadLeaves("LAND_BOUGHS_FILM", "T_LandBoughsFilm.png");
				Out.bThinEdges = true;
				if (Lean.Ok() && Lean.W == Out.W && Lean.H == Out.H) Out.Lean = &Lean;
				return Out;
			}();
			return L;
		}
		/** The barks' picture (Tools/land_look/T_LandBark.png): the trees' wood near the eye on the same trial (M_LandBark). */
		const Leaves& RindPicture()
		{
			static const Leaves L = [] {
				Leaves Out = ReadLeaves("LAND_BARK", "T_LandBark.png", false, true);
				Out.bRinds = true;
				return Out;
			}();
			return L;
		}
		/** Each tree's own shade of its kind's green, by where it stands (M_LandBoughsFilm's TREE_TINT_HLSL). */
		void TreeTint(double X, double Y, float* Tint)
		{
			const double A = X * 0.7548777 + Y * 0.5698403, B = X * 0.3819660 + Y * 0.8191725;
			const double Light = A - std::floor(A) - 0.5, Warm = B - std::floor(B) - 0.5;
			const double Own[3] = { 1.0 + 0.36 * Light + 0.2 * Warm, 1.0 + 0.36 * Light + 0.02 * Warm, 1.0 + 0.36 * Light - 0.16 * Warm };
			for (int C = 0; C < 3; ++C) Tint[C] = static_cast<float>(Tint[C] * Own[C]);
		}

		/** The grass's and the corn's picture (Tools/land_look/T_LandGrass.png): the cards of LandGrass's clumps. */
		const Leaves& GrassPicture()
		{
			static const Leaves L = [] {
				Leaves Out = ReadLeaves("LAND_GRASS", "T_LandGrass.png");
				Out.bBothInMesh = true;
				return Out;
			}();
			return L;
		}

		/** The air over the field (Tools/land_look/T_LandCloudWind.png, make_sky_textures.py): red the clouds, green the
		 * gusts, as the game's materials read it (M_LandCloudShade, wind_sheen in build_content.py). */
		const Leaves& AirPicture()
		{
			static const Leaves L = [] {
				Leaves Out;
				std::string Path = __FILE__;
				const size_t Cut = Path.rfind("land_field/");
				Path = Cut == std::string::npos ? std::string("Tools/land_look/T_LandCloudWind.png") : Path.substr(0, Cut) + "land_look/T_LandCloudWind.png";
				const std::string Cmd = "convert '" + Path + "' -depth 8 RGBA:- 2>/dev/null";
				FILE* P = popen(Cmd.c_str(), "r");
				if (!P) return Out;
				std::vector<uint8_t> Buf;
				uint8_t Chunk[65536];
				size_t Got;
				while ((Got = std::fread(Chunk, 1, sizeof(Chunk), P)) > 0) Buf.insert(Buf.end(), Chunk, Chunk + Got);
				pclose(P);
				const size_t Side = static_cast<size_t>(std::lround(std::sqrt(static_cast<double>(Buf.size() / 4))));
				if (Side > 0 && Side * Side * 4 == Buf.size())
				{
					Out.W = Out.H = static_cast<int>(Side);
					Out.Px = std::move(Buf);
				}
				return Out;
			}();
			return L;
		}

		/** One channel of the air's picture at (U, V) in repeats, wrapping, read between its pixels as a material does. */
		double AirAt(double U, double V, int Channel)
		{
			const Leaves& A = AirPicture();
			if (!A.Ok()) return 0.5;
			const double X = (U - std::floor(U)) * A.W - 0.5, Y = (V - std::floor(V)) * A.H - 0.5;
			const int X0 = static_cast<int>(std::floor(X)), Y0 = static_cast<int>(std::floor(Y));
			const double FX = X - X0, FY = Y - Y0;
			auto Px = [&](int I, int J) { return A.Px[(static_cast<size_t>((J % A.H + A.H) % A.H) * A.W + (I % A.W + A.W) % A.W) * 4 + Channel] / 255.0; };
			return (Px(X0, Y0) * (1 - FX) + Px(X0 + 1, Y0) * FX) * (1 - FY) + (Px(X0, Y0 + 1) * (1 - FX) + Px(X0 + 1, Y0 + 1) * FX) * FY;
		}

		/** The game's switches for the wind and the clouds' shadows, as the painter shows them in a still (release 2,
		 * 23 November): LAND_FIELD_CLOUD_SHADE=dark (-TheaterLandCloudShadows: the share of the sun left under a cloud) and
		 * LAND_FIELD_SHEEN=s (the gusts' sheen over the grass, the game's 0.06 at a breeze; ripe grain 11 of its 6), each at the battle's start (the clouds not yet carried, the gusts where they stand). */
		struct Air
		{
			double Dark = -1.0, Sheen = 0.0;
		};
		const Air& AirAsked()
		{
			static const Air A = [] {
				Air Out;
				if (const char* E = std::getenv("LAND_FIELD_CLOUD_SHADE")) Out.Dark = std::clamp(std::atof(E), 0.0, 1.0);
				if (const char* E = std::getenv("LAND_FIELD_SHEEN")) Out.Sheen = std::clamp(std::atof(E), 0.0, 0.5);
				if (Out.Dark >= 0.0 || Out.Sheen > 0.0)
					std::printf("  the air (the game's wind and clouds' shadows): clouds' shadows %s, gusts' sheen %.2f%s\n", Out.Dark >= 0.0 ? ("leave " + std::to_string(Out.Dark).substr(0, 4) + " of the sun").c_str() : "off",
					            Out.Sheen, AirPicture().Ok() ? "" : " (T_LandCloudWind.png not read: nothing shown)");
				return Out;
			}();
			return A;
		}

		/** The shell holes' earth here (LandBattle's Holes.SetEarth), and the soil a shell throws out of it. */
		bool bSteppeDrawn = false;
		std::string EarthOn(const LandField::Ground& G) { return bSteppeDrawn ? "blackearth" : G.EarthWord(); }
		LandField::Rgb8 ThrownOn(const LandField::Ground& G) { return LandCrater::ThrownOn(G, bSteppeDrawn); }

		/** A tile's colours as M_LandFields takes them (LandField::Ground::Unpaint), once for each mesh drawn. */
		using Unpainted = LandField::ThinPaint;
		std::unordered_map<const LandField::Mesh*, Unpainted>& UnpaintedTiles()
		{
			static std::unordered_map<const LandField::Mesh*, Unpainted> Kept;
			return Kept;
		}
		const Unpainted* UnpaintedOf(const LandField::Ground& G, const LandField::Mesh& M, double Apart, const std::vector<std::pair<uint32_t, uint32_t>>& Burnt = {})
		{
			if (GroundSurface().Map.Paint.empty()) return nullptr;
			const auto Put = UnpaintedTiles().try_emplace(&M);
			if (Put.second)
			{
				Put.first->second.Burnt = Burnt;
				if (Apart < 0.0) G.UnpaintLaid(M, ThrownOn(G), Put.first->second); // (what lies on the ground: a shell hole)
				else G.Unpaint(M, Apart, Put.first->second.Colours, Put.first->second.Whole);
			}
			return &Put.first->second;
		}

		/** Shell holes in the pictured ground, as the fight tears them (LandBattle's DrawCraters): "LAND_FIELD_HOLES=x,y,kind;..."
		 * (LandCrater::SizeOf's names: mortar, gun75, howitzer, heavy). None without. */
		struct Torn
		{
			const LandField::Ground* Of = nullptr;
			LandCrater::Field Holes;
			LandCrater::Dug Dug;
		};
		/** Whether the holes' soil lies loose (the trial word "loosesoil", LandCrater::Field::bLoose). */
		bool LooseSoil()
		{
			const char* T = std::getenv("LAND_FIELD_TRIAL");
			return T && (std::string(",") + T + ",").find(",loosesoil,") != std::string::npos;
		}
		const Torn* TornOf(const LandField::Ground& G)
		{
			static std::unique_ptr<Torn> Kept;
			const char* Asked = std::getenv("LAND_FIELD_HOLES");
			if (!Asked) return nullptr;
			if (Kept && Kept->Of == &G) return Kept.get();
			Kept = std::make_unique<Torn>();
			Kept->Of = &G;
			Kept->Holes.Begin([&G](double X, double Y) { return G.HeightAt(X, Y); }, 1, [&G](double X, double Y) { return G.ColourAt(X, Y); });
			Kept->Holes.Lit = [&G](double X, double Y, double& NX, double& NY, double& NZ) { G.DrawnUp(X, Y, NX, NY, NZ); };
			Kept->Holes.Drawn = [&G](double X, double Y) { return G.DrawnZ(X, Y); };
			Kept->Holes.Bank = [&G](double X, double Y) { return G.BankRise(X, Y); };
			Kept->Holes.Dig = LandCrater::Field::DigOn(G, LooseSoil());
			Kept->Holes.SetEarth(EarthOn(G));
			if (!std::getenv("LAND_FIELD_HOLES_CLEAN")) Kept->Holes.Worn = [&G](const LandField::Rgb8& C) { return G.Worn(C); };
			Kept->Holes.bVariety = std::getenv("LAND_FIELD_HOLES_VARY") != nullptr;
			Kept->Holes.bLoose = LooseSoil();
			Kept->Dug.Begin(&G.Tiles());
			double X = 0.0, Y = 0.0;
			char Kind[32];
			for (const char* At = Asked; At && *At; At = std::strchr(At, ';') ? std::strchr(At, ';') + 1 : nullptr)
				if (std::sscanf(At, "%lf,%lf,%31[a-z0-9]", &X, &Y, Kind) != 3) continue;
				else if (std::strcmp(Kind, "scorch") == 0) Kept->Holes.AddScorch(static_cast<int>(Kept->Holes.All().size()), X, Y, 0.6, 0.8, 6.0, 3.0, 1.0, 0.3, 1.0, std::string(G.At(X, Y).Fx));
				else Kept->Holes.Add(X, Y, Kind, 0.0, std::string(G.At(X, Y).Fx));
			for (const std::vector<double>& Cut : Kept->Holes.TakeCuts()) Kept->Dug.Cut(Cut);
			return Kept.get();
		}

		struct Draw
		{
			const LandField::Mesh* M = nullptr;
			const Leaves* Cards = nullptr; // a leaf card mesh: cut out by the picture's alpha, both faces drawn
			bool bPlaced = false;
			double X = 0.0, Y = 0.0, Z = 0.0, C = 1.0, S = 0.0, Scale = 1.0, ScaleZ = 1.0;
			double LeanX = 0.0, LeanY = 0.0; // (LandField::Placed's)
			float Tint[3] = { 1.0f, 1.0f, 1.0f };
			uint8_t Mat = MatGround;
			const Unpainted* Thin = nullptr; // a tile's colours for the painted surface ("fieldrows"), in place of its own
		};

		/** A placed thing's own offset or normal, leant with the ground it stands on. */
		V3 Leant(const Draw& D, const V3& V)
		{
			if (D.LeanX == 0.0 && D.LeanY == 0.0) return V;
			double R[9];
			LandField::LeanTurn(D.LeanX, D.LeanY, R);
			return { R[0] * V.X + R[1] * V.Y + R[2] * V.Z, R[3] * V.X + R[4] * V.Y + R[5] * V.Z, R[6] * V.X + R[7] * V.Y + R[8] * V.Z };
		}

		struct Target
		{
			int W = 0, H = 0;
			bool bDepthOnly = false;
			std::vector<float> Depth, Albedo, Normal;
			std::vector<uint8_t> Mat;
			std::vector<uint8_t> Whole; // (255 where Albedo is the ground's own colour: LandField::Ground::Unpaint)
			std::vector<uint8_t> Lit;   // (two a pixel: Ground::ThinPaint's, 0 on what is no shell's hole; 0 and 255: a vehicle's mark)
			std::vector<uint8_t> Bough; // a card of boughs: OfBough, which side of it is seen, and whether it is a bare twig or snow
			static constexpr uint8_t OfBough = 1, FromBehind = 2, Twig = 4, Snowy = 8, Leaning = 16;
			void Init(int InW, int InH, bool bOnlyDepth)
			{
				W = InW;
				H = InH;
				bDepthOnly = bOnlyDepth;
				const size_t N = static_cast<size_t>(W) * H;
				Depth.assign(N, Empty);
				if (!bDepthOnly)
				{
					Albedo.assign(N * 3, 0.0f);
					Normal.assign(N * 3, 0.0f);
					Mat.assign(N, 0);
					Whole.assign(N, 255);
					Lit.assign(N * 2, 0);
					Bough.assign(N, 0);
				}
			}
		};

		struct Vtx
		{
			double X, Y, Z; // view space
			float C[3], N[3];
			float U = 0.0f, V = 0.0f;
			float Whole = 1.0f; // (LandField::Ground::Unpaint's)
			float Lit[2] = { 0.0f, 0.0f }; // (ThinPaint's)
			int Mark = -1; // (a vehicle's mark on the ground: LandField::Mesh's Marks; -1 none of them)
			int Wall = -1; // (what a building's point is made of: Marks with no Uvs; -1 not said)
		};

		/** How far a leaf's own lean turns the light on it (M_LandBoughs' "LeafLean"). */
		double LeanBy()
		{
			static const double By = std::getenv("LAND_FIELD_LEAN") ? std::atof(std::getenv("LAND_FIELD_LEAN")) : 1.0;
			return By;
		}

		int Threads() { return std::max(1, static_cast<int>(std::thread::hardware_concurrency())); }

		constexpr int Strip = 8;

		/** One triangle into the rows this thread owns (strips of Strip rows dealt round the threads). */
		void Fill(Target& T, const View& V, const Vtx& A, const Vtx& B, const Vtx& C, uint8_t Mat, bool bCull, int Me, int Of, const Leaves* Cards = nullptr)
		{
			// (a piece of wood on its bark's picture: solid, and seen from outside as ever)
			const Leaves* Rind = Cards && Cards->bRinds ? Cards : nullptr;
			if (Rind) Cards = nullptr;
			if (Cards) bCull = Cards->bBothInMesh && !T.bDepthOnly; // (a card is drawn from both sides)
			// (a slab of grass right before the lens lets it through, as M_LandGrass does: whole from 1.5 m, gone at 0.7)
			const bool bNearFade = Cards && Cards->bBothInMesh && !V.bOrtho;
			double AX, AY, BX, BY, CX, CY;
			V.ToScreen(A.X, A.Y, A.Z, AX, AY);
			V.ToScreen(B.X, B.Y, B.Z, BX, BY);
			V.ToScreen(C.X, C.Y, C.Z, CX, CY);
			const double Area = (BX - AX) * (CY - AY) - (BY - AY) * (CX - AX);
			if (std::fabs(Area) < 1e-12 || (bCull && Area >= 0.0)) return;
			const int X0 = std::max(0, static_cast<int>(std::floor(std::min({ AX, BX, CX }) - 0.5)));
			const int X1 = std::min(T.W - 1, static_cast<int>(std::ceil(std::max({ AX, BX, CX }) - 0.5)));
			const int Y0 = std::max(0, static_cast<int>(std::floor(std::min({ AY, BY, CY }) - 0.5)));
			const int Y1 = std::min(T.H - 1, static_cast<int>(std::ceil(std::max({ AY, BY, CY }) - 0.5)));
			if (X0 > X1 || Y0 > Y1) return;
			const double Inv = 1.0 / Area;
			const bool bPersp = !V.bOrtho;
			// (which of the picture's sizes: as many of its pixels to one of ours as the card's own size on the screen gives)
			int Level = 0;
			double Fine = 0.0;
			if (Cards)
			{
				const double Texels = std::fabs(static_cast<double>(B.U - A.U) * (C.V - A.V) - static_cast<double>(B.V - A.V) * (C.U - A.U)) * Cards->W * Cards->H;
				const double Asked = 0.5 * std::log2(std::max(1e-9, Texels / std::fabs(Area)));
				Level = std::max(0, static_cast<int>(std::lround(Asked)));
				// (the picture is painted at twice its size and the game's is not: 0.7 of a step smaller, its sharpening counted)
				Fine = std::max(0.0, Asked + (T.bDepthOnly ? 0.0 : 0.7));
			}
			// The boughs are read as the game reads them, blurred: cut out sharply from the one nearest pixel, a tree of bare
			// twigs is fine here and a heap of paper scraps on the Mac (Orel, 24 December 2026).
			const bool bBoughs = Cards && Cards->bThinEdges;
			const uint8_t Side = static_cast<uint8_t>(Target::OfBough | (Area >= 0.0 ? Target::FromBehind : 0));
			// (a card of boughs seen nearly edge on is let go, as M_LandBoughs does: a thin sliver of smeared leaves else)
			int Clip = 128;
			if (bBoughs)
			{
				const V3 PA{ A.X, A.Y, A.Z }, PB{ B.X, B.Y, B.Z }, PC{ C.X, C.Y, C.Z };
				const V3 Face = Unit(Cross(PB - PA, PC - PA));
				const V3 Eye = V.bOrtho ? V3{ 0, 0, 1 } : Unit((PA + PB + PC) * (1.0 / 3.0));
				const double Seen = std::clamp((std::fabs(Dot(Face, Eye)) - 0.14) * 4.0, 0.0, 1.0);
				if (Seen <= 0.5) return;
				Clip = static_cast<int>(std::lround(128.0 / Seen));
			}
			// (which way the picture's right and its tip lie in the world on this card, turned round where its back is seen:
			// M_LandBoughs' LEAF_LIGHT_HLSL)
			const Leaves* Lean = bBoughs && !T.bDepthOnly ? Cards->Lean : nullptr;
			V3 OnRight, OnTip;
			if (Lean)
			{
				const V3 E1{ B.X - A.X, B.Y - A.Y, B.Z - A.Z }, E2{ C.X - A.X, C.Y - A.Y, C.Z - A.Z };
				const double U1 = B.U - A.U, V1 = B.V - A.V, U2 = C.U - A.U, V2 = C.V - A.V, Det = U1 * V2 - U2 * V1;
				const double Way = (Det < 0.0 ? -1.0 : 1.0) * (Area >= 0.0 ? -1.0 : 1.0);
				const V3 R = Unit(E1 * V2 - E2 * V1) * Way, D = Unit(E2 * U1 - E1 * U2) * Way;
				OnRight = V.Right * R.X + V.Up * R.Y + V.Fwd * R.Z;
				OnTip = (V.Right * D.X + V.Up * D.Y + V.Fwd * D.Z) * -1.0; // (the picture's rows run down)
			}
			const int RindOf = Rind && !T.bDepthOnly ? static_cast<int>(A.U / LandTree::RindStep) : 0;
			if (RindOf > 0)
			{
				const V3 E1{ B.X - A.X, B.Y - A.Y, B.Z - A.Z }, E2{ C.X - A.X, C.Y - A.Y, C.Z - A.Z };
				const double U1 = B.U - A.U, V1 = B.V - A.V, U2 = C.U - A.U, V2 = C.V - A.V, Det = U1 * V2 - U2 * V1, Way = Det < 0.0 ? -1.0 : 1.0;
				const V3 R = Unit(E1 * V2 - E2 * V1) * Way, D = Unit(E2 * U1 - E1 * U2) * Way;
				OnRight = V.Right * R.X + V.Up * R.Y + V.Fwd * R.Z;
				OnTip = V.Right * D.X + V.Up * D.Y + V.Fwd * D.Z;
				Fine = std::clamp(0.5 * std::log2(std::max(1e-9, std::fabs(Det) * 448.0 * 448.0 / std::fabs(Area))) + 0.7, 0.0, 4.5);
			}
			const double IA = bPersp ? 1.0 / A.Z : 1.0, IB = bPersp ? 1.0 / B.Z : 1.0, IC = bPersp ? 1.0 / C.Z : 1.0;
			// (a vehicle's mark: its place on it and on the ground, a sample to the right and one down, for the chip's own slopes)
			const bool bMark = A.Mark >= 0 && !T.bDepthOnly && bPersp && TracksOf().bOk;
			const Chip::float4 TrackHow{ TracksOf().How.x, TracksOf().How.y, TracksOf().How.z, std::getenv("LAND_TRACK_HOW") ? TracksOf().How.w : TracksDry() };
			auto OnMark = [&](double PX, double PY, Chip::float2& Uv, Chip::float2& At) {
				const double M0 = ((BX - PX) * (CY - PY) - (BY - PY) * (CX - PX)) * Inv, M1 = ((CX - PX) * (AY - PY) - (CY - PY) * (AX - PX)) * Inv, M2 = 1.0 - M0 - M1;
				const double Zm = 1.0 / (M0 * IA + M1 * IB + M2 * IC), G0 = M0 * IA * Zm, G1 = M1 * IB * Zm, G2 = M2 * IC * Zm;
				const V3 Q = V.FromSample(PX, PY, Zm);
				Uv = { static_cast<float>(G0 * A.U + G1 * B.U + G2 * C.U), static_cast<float>(G0 * A.V + G1 * B.V + G2 * C.V) };
				At = { static_cast<float>(Q.X), static_cast<float>(Q.Y) };
			};
			// (what a wall is made of: its place in the field, a sample to the right and one down likewise)
			const bool bWall = A.Wall >= 0 && Mat != MatWater && A.Wall < 255 && !T.bDepthOnly && bPersp && WallsOf().bOk;
			auto OnWall = [&](double PX, double PY) {
				const double M0 = ((BX - PX) * (CY - PY) - (BY - PY) * (CX - PX)) * Inv, M1 = ((CX - PX) * (AY - PY) - (CY - PY) * (AX - PX)) * Inv, M2 = 1.0 - M0 - M1;
				const V3 Q = V.FromSample(PX, PY, 1.0 / (M0 * IA + M1 * IB + M2 * IC));
				return Chip::float3{ static_cast<float>(Q.X), static_cast<float>(Q.Y), static_cast<float>(Q.Z) };
			};
			for (int Y = Y0; Y <= Y1; ++Y)
			{
				if ((Y / Strip) % Of != Me)
				{
					Y = (Y / Strip) * Strip + Strip - 1;
					continue;
				}
				const double PY = Y + 0.5;
				for (int X = X0; X <= X1; ++X)
				{
					const double PX = X + 0.5;
					const double L0 = ((BX - PX) * (CY - PY) - (BY - PY) * (CX - PX)) * Inv;
					const double L1 = ((CX - PX) * (AY - PY) - (CY - PY) * (AX - PX)) * Inv;
					const double L2 = 1.0 - L0 - L1;
					if (L0 < 0.0 || L1 < 0.0 || L2 < 0.0) continue;
					double Z, W0 = L0, W1 = L1, W2 = L2;
					if (bPersp)
					{
						const double IZ = L0 * IA + L1 * IB + L2 * IC;
						Z = 1.0 / IZ;
						W0 = L0 * IA * Z;
						W1 = L1 * IB * Z;
						W2 = L2 * IC * Z;
					}
					else Z = L0 * A.Z + L1 * B.Z + L2 * C.Z;
					const size_t K = static_cast<size_t>(Y) * T.W + X;
					if (Z >= T.Depth[K]) continue;
					const uint8_t* Leaf = nullptr;
					std::array<uint8_t, 4> Read;
					uint8_t Seen = 0;
					V3 Leans;
					if (bBoughs)
					{
						const double CU = W0 * A.U + W1 * B.U + W2 * C.U, CV = W0 * A.V + W1 * B.V + W2 * C.V;
						Read = Cards->Smooth(CU, CV, Fine);
						Leaf = Read.data();
						const bool bTwig = Leaves::BareTwig(CU, CV);
						double Need = Clip;
						if (bTwig && !T.bDepthOnly)
						{
							// (TWIG_CUT_HLSL's pattern: a twig by its share of the pixel, a little under it; no frames to lay over each other here,
							// only the four painted pixels to one of the picture's)
							const double Row = 0.06711056 * PX + 0.00583715 * PY, Lot = 52.9829189 * (Row - std::floor(Row)) + 0.61803 * Z;
							// (TwigFar: cut out as a leaf is close by, where a twig is as wide as a pixel of the game's, 1081 to its 1441)
							const double Far = std::clamp((Fine + 0.87 - 1.0) * 0.4, 0.0, 1.0), Cut = Leaf[3] / (2.0 * Clip);
							if (Cut + (std::pow(Cut, 1.5) + 0.5 - (0.03 + 0.94 * (Lot - std::floor(Lot))) - Cut) * Far < 0.5) continue;
							Need = 0.0;
						}
						if (Leaf[3] < Need) continue;
						Seen = static_cast<uint8_t>(Side | (bTwig ? Target::Twig : Leaves::SnowyFir(CU, CV) ? Target::Snowy : 0));
						if (Lean)
						{
							const std::array<uint8_t, 4> Off = Lean->Smooth(CU, CV, Fine);
							Leans = (OnRight * (Off[0] / 127.5 - 1.0) + OnTip * (Off[1] / 127.5 - 1.0)) * LeanBy();
							Seen |= Target::Leaning;
						}
					}
					else if (Cards)
					{
						Leaf = Cards->At(W0 * A.U + W1 * B.U + W2 * C.U, W0 * A.V + W1 * B.V + W2 * C.V, Level);
						if (Leaf[3] < Clip) continue; // (between the leaves)
						if (bNearFade && Z < 1.5 && (Z - 0.7) / 0.8 <= ((X * 7 + Y * 13) % 16 + 0.5) / 16.0) continue;
					}
					TrackInk::LandTrackLook Marked;
					if (bMark)
					{
						Chip::float2 Uv, UvX, UvY, At, AtX, AtY;
						OnMark(PX, PY, Uv, At);
						OnMark(PX + 1.0, PY, UvX, AtX);
						OnMark(PX, PY + 1.0, UvY, AtY);
						float Own[3];
						for (int Q = 0; Q < 3; ++Q) Own[Q] = static_cast<float>(std::pow(std::max(0.0, W0 * A.C[Q] + W1 * B.C[Q] + W2 * C.C[Q]), 1.0 / 2.2));
						// (on the ground as it lies there: snow torn into rags, a street's setts)
						GroundSurface().UnderMark(At.x, At.y, static_cast<double>(AtX.x) - At.x, static_cast<double>(AtX.y) - At.y, static_cast<double>(AtY.x) - At.x, static_cast<double>(AtY.y) - At.y, Own);
						Marked = TrackInk::LandTrackFns().Look(Uv, UvX - Uv, UvY - Uv, At, AtX - At, AtY - At, static_cast<float>(A.Mark) / 255.0f, { Own[0], Own[1], Own[2] }, TrackHow, TracksOf().Prints, TracksOf().Torn);
						if (Marked.Keep < 0.12f) continue; // (as M_LandTracks' mask: the ground under it shows)
					}
					T.Depth[K] = static_cast<float>(Z);
					if (T.bDepthOnly) continue;
					for (int Q = 0; Q < 3; ++Q)
					{
						const double Paint = W0 * A.C[Q] + W1 * B.C[Q] + W2 * C.C[Q];
						T.Albedo[K * 3 + Q] = static_cast<float>(Leaf ? Paint * (2.0 / 255.0) * Leaf[Q] : Paint);
						T.Normal[K * 3 + Q] = static_cast<float>(W0 * A.N[Q] + W1 * B.N[Q] + W2 * C.N[Q]);
					}
					T.Whole[K] = static_cast<uint8_t>(std::lround(255.0 * std::clamp(W0 * A.Whole + W1 * B.Whole + W2 * C.Whole, 0.0, 1.0)));
					for (int Q = 0; Q < 2; ++Q) T.Lit[K * 2 + Q] = static_cast<uint8_t>(std::lround(255.0 * std::clamp(W0 * A.Lit[Q] + W1 * B.Lit[Q] + W2 * C.Lit[Q], 0.0, 1.0)));
					if (bMark)
					{
						const float Paint[3] = { Marked.Paint.x, Marked.Paint.y, Marked.Paint.z };
						for (int Q = 0; Q < 3; ++Q) T.Albedo[K * 3 + Q] = std::pow(std::max(0.0f, Paint[Q]), 2.2f);
						T.Lit[K * 2] = 0;
						T.Lit[K * 2 + 1] = 255;
						T.Normal[K * 3] += Marked.Lean.x;
						T.Normal[K * 3 + 1] += Marked.Lean.y;
					}
					if (bWall)
					{
						float Own[3];
						for (int Q = 0; Q < 3; ++Q) Own[Q] = std::pow(std::max(0.0f, T.Albedo[K * 3 + Q]), 1.0f / 2.2f);
						const V3 Nw = Unit({ T.Normal[K * 3], T.Normal[K * 3 + 1], T.Normal[K * 3 + 2] });
						const Chip::float3 At = OnWall(PX, PY), Fw{ static_cast<float>(Nw.X), static_cast<float>(Nw.Y), static_cast<float>(Nw.Z) };
						const WallInk::LandWallLook Is = WallInk::LandWallFns().Look(At, Fw, OnWall(PX + 1.0, PY) - At, OnWall(PX, PY + 1.0) - At, static_cast<float>(A.Wall) / 255.0f, { Own[0], Own[1], Own[2] }, WallInk::float4(WallsOf().How.x, WallsOf().How.y, WallsOf().How.z, GroundSurface().Rain[0]), WallsOf().Stone, WallsOf().Daub);
						const float Paint[3] = { Is.Paint.x, Is.Paint.y, Is.Paint.z }, Bent[3] = { Is.Lean.x, Is.Lean.y, Is.Lean.z };
						for (int Q = 0; Q < 3; ++Q)
						{
							T.Albedo[K * 3 + Q] = std::pow(std::max(0.0f, Paint[Q]), 2.2f);
							T.Normal[K * 3 + Q] = (Q == 0 ? Fw.x : Q == 1 ? Fw.y : Fw.z) + Bent[Q];
						}
					}
					if (Lean)
					{
						// (LEAF_LEAN_HLSL: its own lean, then "SkyLift")
						V3 Nw = Unit(Unit({ T.Normal[K * 3], T.Normal[K * 3 + 1], T.Normal[K * 3 + 2] }) + Leans);
						Nw.Z += 0.2 * (1.0 - Nw.Z);
						T.Normal[K * 3] = static_cast<float>(Nw.X);
						T.Normal[K * 3 + 1] = static_cast<float>(Nw.Y);
						T.Normal[K * 3 + 2] = static_cast<float>(Nw.Z);
					}
					if (RindOf > 0)
					{
						// (M_LandBark's BARK_HLSL: its cell of the picture, round and round within its own edges)
						const double RU = W0 * A.U + W1 * B.U + W2 * C.U, RV = W0 * A.V + W1 * B.V + W2 * C.V;
						const double PU = (((RindOf - 1) % 4) * 512.0 + 32.0 + 448.0 * (RU - std::floor(RU))) / 2048.0, PV = (((RindOf - 1) / 4) * 512.0 + 32.0 + 448.0 * (RV - std::floor(RV))) / 1024.0;
						const std::array<uint8_t, 4> Skin = Rind->Smooth(PU, PV, Fine);
						const V3 Nw = Unit({ T.Normal[K * 3], T.Normal[K * 3 + 1], T.Normal[K * 3 + 2] }) + (OnRight * (Skin[0] / 127.5 - 1.0) + OnTip * (Skin[1] / 127.5 - 1.0)) * 1.4;
						T.Normal[K * 3] = static_cast<float>(Nw.X);
						T.Normal[K * 3 + 1] = static_cast<float>(Nw.Y);
						T.Normal[K * 3 + 2] = static_cast<float>(Nw.Z);
						for (int Q = 0; Q < 3; ++Q) T.Albedo[K * 3 + Q] *= Skin[2] * (2.0f / 255.0f);
					}
					T.Mat[K] = Mat;
					T.Bough[K] = Seen;
				}
			}
		}

		Vtx Between(const Vtx& A, const Vtx& B, double Near)
		{
			const double T = (Near - A.Z) / (B.Z - A.Z);
			Vtx O;
			O.X = A.X + (B.X - A.X) * T;
			O.Y = A.Y + (B.Y - A.Y) * T;
			O.Z = Near;
			for (int Q = 0; Q < 3; ++Q)
			{
				O.C[Q] = static_cast<float>(A.C[Q] + (B.C[Q] - A.C[Q]) * T);
				O.N[Q] = static_cast<float>(A.N[Q] + (B.N[Q] - A.N[Q]) * T);
			}
			O.U = static_cast<float>(A.U + (B.U - A.U) * T);
			O.V = static_cast<float>(A.V + (B.V - A.V) * T);
			O.Whole = static_cast<float>(A.Whole + (B.Whole - A.Whole) * T);
			for (int Q = 0; Q < 2; ++Q) O.Lit[Q] = static_cast<float>(A.Lit[Q] + (B.Lit[Q] - A.Lit[Q]) * T);
			O.Mark = A.Mark;
			O.Wall = A.Wall;
			return O;
		}

		/** Every draw into the target, the rows shared among the threads; triangles cut at the near plane. */
		void Rasterize(Target& T, const View& V, const std::vector<Draw>& Draws, bool bCull)
		{
			const int Of = Threads();
			auto Work = [&](int Me) {
				std::vector<Vtx> P;
				for (const Draw& D : Draws)
				{
					const LandField::Mesh& M = *D.M;
					const size_t N = M.Points();
					P.resize(N);
					for (size_t K = 0; K < N; ++K)
					{
						V3 W{ M.Positions[K * 3], M.Positions[K * 3 + 1], M.Positions[K * 3 + 2] };
						V3 Nm{ M.Normals[K * 3], M.Normals[K * 3 + 1], M.Normals[K * 3 + 2] };
						if (D.bPlaced)
						{
							const double LX = W.X * D.Scale, LY = W.Y * D.Scale;
							const V3 Off = Leant(D, { LX * D.C - LY * D.S, LX * D.S + LY * D.C, W.Z * D.ScaleZ });
							W = { D.X + Off.X, D.Y + Off.Y, D.Z + Off.Z };
							const double NX = Nm.X / D.Scale, NY = Nm.Y / D.Scale;
							Nm = Leant(D, Unit({ NX * D.C - NY * D.S, NX * D.S + NY * D.C, Nm.Z / D.ScaleZ }));
						}
						const V3 Q = V.ToView(W);
						Vtx& O = P[K];
						O.X = Q.X;
						O.Y = Q.Y;
						O.Z = Q.Z;
						if ((D.Cards || !M.Marks.empty()) && M.Uvs.size() >= 2 * N)
						{
							O.U = M.Uvs[K * 2];
							O.V = M.Uvs[K * 2 + 1];
						}
						O.Mark = M.Marks.empty() || M.Uvs.empty() ? -1 : M.Marks[K];
						O.Wall = M.Marks.empty() || !M.Uvs.empty() ? -1 : M.Marks[K];
						if (!T.bDepthOnly)
						{
							const LandField::Rgb8 Cl = D.Thin && !V.bOrtho ? D.Thin->Colours[K] : M.Colours[K];
							// (the water's own fourth number: under 1 a flooded rice field, the leaf that stands in it)
							O.Whole = D.Mat == MatWater && O.Wall >= 0 ? static_cast<float>(O.Wall) / 255.0f : D.Thin && !V.bOrtho ? static_cast<float>(D.Thin->Whole[K]) / 255.0f : 1.0f;
							for (size_t Pin = 0; Pin < 2 && D.Thin && !V.bOrtho && !D.Thin->Lit.empty(); ++Pin) O.Lit[Pin] = D.Thin->Lit[2 * K + Pin];
							O.C[0] = LinearOf[Cl.R] * D.Tint[0];
							O.C[1] = LinearOf[Cl.G] * D.Tint[1];
							O.C[2] = LinearOf[Cl.B] * D.Tint[2];
							O.N[0] = static_cast<float>(Nm.X);
							O.N[1] = static_cast<float>(Nm.Y);
							O.N[2] = static_cast<float>(Nm.Z);
						}
					}
					for (size_t Tr = 0; Tr + 2 < M.Triangles.size(); Tr += 3)
					{
						const Vtx& A = P[M.Triangles[Tr]];
						const Vtx& B = P[M.Triangles[Tr + 1]];
						const Vtx& C = P[M.Triangles[Tr + 2]];
						if (V.bOrtho)
						{
							Fill(T, V, A, B, C, D.Mat, bCull, Me, Of, D.Cards);
							continue;
						}
						const bool bA = A.Z >= V.Near, bB = B.Z >= V.Near, bC = C.Z >= V.Near;
						if (bA && bB && bC)
						{
							Fill(T, V, A, B, C, D.Mat, bCull, Me, Of, D.Cards);
							continue;
						}
						if (!bA && !bB && !bC) continue;
						// Cut at the near plane: what is left is a triangle or a quad.
						const Vtx* In[3] = { &A, &B, &C };
						Vtx Poly[4];
						int NP = 0;
						for (int K = 0; K < 3; ++K)
						{
							const Vtx& Cur = *In[K];
							const Vtx& Nxt = *In[(K + 1) % 3];
							const bool bCur = Cur.Z >= V.Near, bNxt = Nxt.Z >= V.Near;
							if (bCur) Poly[NP++] = Cur;
							if (bCur != bNxt) Poly[NP++] = Between(Cur, Nxt, V.Near);
						}
						for (int K = 1; K + 1 < NP; ++K) Fill(T, V, Poly[0], Poly[K], Poly[K + 1], D.Mat, bCull, Me, Of, D.Cards);
					}
				}
			};
			std::vector<std::thread> Pool;
			for (int K = 0; K < Of; ++K) Pool.emplace_back(Work, K);
			for (std::thread& Th : Pool) Th.join();
		}

		/** The draws a view needs: tiles (near or far level by distance from the eye), the ring, buildings, instances, clutter. */
		struct Scene
		{
			std::vector<Draw> Draws;
			size_t Tris = 0;
		};

		Material MatOf(LandField::Base B, const LandField::BaseMesh& M)
		{
			using LandField::Base;
			switch (B)
			{
			case Base::ShrubA:
			case Base::ShrubB:
			case Base::ShrubC:
			case Base::Bramble:
			case Base::Oak:
			case Base::Elm:
			case Base::Ash:
			case Base::Beech:
			case Base::Pollard:
			case Base::Apple:
			case Base::Stalks: return MatLeaves; // (the corn's stalks near the lens: M_LandStalks, the light through them)
			case Base::Tuft:
			case Base::TallGrass:
			case Base::Wheat:
			case Base::Poppies:
			case Base::Flowers:
			case Base::Fern:
			case Base::Rosette:
			case Base::Stubble:
			case Base::Sward:
			case Base::Reed:
			case Base::Beet: return MatBlades;
			default: return M.Paint == 1 ? MatLeaves : M.Paint == 2 ? MatBlades : MatGround; // (a region's kit and clutter: its own)
			}
		}

		/** LAND_FIELD_GAME=1: things drawn at the levels the game takes in the bocage (see Gather). */
		bool GameLevels()
		{
			static const bool bOn = std::getenv("LAND_FIELD_GAME") && std::atoi(std::getenv("LAND_FIELD_GAME")) > 0;
			return bOn;
		}
		/** The trial "farcrowns", with LAND_FIELD_TRIAL: trees past a kilometre stand there still. */
		bool TreesBeyond()
		{
			static const bool bOn = [] {
				LandField::Field F;
				if (const char* T = std::getenv("LAND_FIELD_TRIAL")) F.Trial = T;
				return F.FarCrowns();
			}();
			return bOn;
		}
		/** Where a tree's crown gives way to FarCrown or to nothing (LAND_FIELD_CROWNS=600: nearer, to hold the two side by side). */
		double CrownsTo()
		{
			static const double To = std::getenv("LAND_FIELD_CROWNS") ? std::atof(std::getenv("LAND_FIELD_CROWNS")) : 1000.0;
			return To;
		}
		/** A tree of LandTree's past the reach of its crown (LandTree::FarCrown), made once a kind. */
		const LandField::Mesh* FarCrownFor(const LandField::BaseMesh& Bm)
		{
			static std::map<const LandField::BaseMesh*, LandField::Mesh> Made;
			const auto Got = Made.find(&Bm);
			if (Got != Made.end()) return &Got->second;
			return &(Made[&Bm] = LandTree::FarCrown(Bm));
		}
		/** The game's crown for a tree without one of its own (LandField::CrownOf), made once a kind. */
		const LandField::Mesh* CrownFor(const LandField::BaseMesh& Bm)
		{
			static std::map<const LandField::BaseMesh*, LandField::Mesh> Made;
			const auto Got = Made.find(&Bm);
			if (Got != Made.end()) return &Got->second;
			return &(Made[&Bm] = LandField::CrownOf(Bm.Far.Empty() ? Bm.Near : Bm.Far));
		}

		/** LAND_FIELD_BLADES_NEAR=1 (the game's tc.Speed.BladesNear, Battle/LandBladesNear.h): a patch of the paddy's rice
		 * is drawn with one of its solid blades where the game's carpet lays it lean, in a 16 m square whose nearest point
		 * is LandBladesNear::To or more from the eye; and so is a bundle of corn, whose unshadowed mesh the game makes
		 * lean past the same line (its shadowed twin's, CornShadowTo). Counted in the picture, for the line it prints. */
		struct BladesNearTally { long long Whole = 0, Lean = 0, Tris = 0, WereTris = 0; };
		BladesNearTally& BladesNearSeen(bool bCorn = false)
		{
			static BladesNearTally Rice, Corn;
			return bCorn ? Corn : Rice;
		}
		bool BladesNear()
		{
			static const bool bOn = std::getenv("LAND_FIELD_BLADES_NEAR") && std::atoi(std::getenv("LAND_FIELD_BLADES_NEAR")) > 0;
			return bOn;
		}
		/** A bladed base's lean solid part (LandBladesNear::Lean), made once a kind; null where the base is not bladed
		 * (the corn: where it is not cards and thin blades, or one blade already). */
		const LandField::Mesh* LeanFor(const LandField::BaseMesh& Bm, bool bCorn)
		{
			static std::map<const LandField::BaseMesh*, LandField::Mesh> Made;
			auto Got = Made.find(&Bm);
			if (Got == Made.end()) Got = Made.emplace(&Bm, (bCorn ? LandBladesNear::ThinBlades(Bm) : LandBladesNear::Bladed(Bm)) ? LandBladesNear::FirstBlade(Bm.Near) : LandField::Mesh()).first;
			return Got->second.Empty() || Got->second.Tris() >= Bm.Near.Tris() ? nullptr : &Got->second;
		}

		/** LAND_FIELD_LEAVES_NEAR=1 (the game's tc.Speed.LeavesNear, Battle/LandLeavesNear.h): a beet row's leaves are
		 * drawn flat where the game's carpet lays them so, in a 16 m square whose nearest point is LandLeavesNear::To or
		 * more from the eye. A leafy base's flat mesh, made once a kind; null where the base is none, or without the word. */
		const LandField::Mesh* FlatFor(const LandField::BaseMesh& Bm)
		{
			static const bool bOn = std::getenv("LAND_FIELD_LEAVES_NEAR") && std::atoi(std::getenv("LAND_FIELD_LEAVES_NEAR")) > 0;
			if (!bOn) return nullptr;
			static std::map<const LandField::BaseMesh*, LandField::Mesh> Made;
			auto Got = Made.find(&Bm);
			if (Got == Made.end()) Got = Made.emplace(&Bm, LandLeavesNear::Leafy(Bm) ? LandLeavesNear::Flat(Bm.Near) : LandField::Mesh()).first;
			return Got->second.Empty() ? nullptr : &Got->second;
		}
		BladesNearTally& LeavesNearSeen()
		{
			static BladesNearTally Beet;
			return Beet;
		}

		void Gather(Scene& S, const LandField::Ground& G, const View& Cull, const V3& Eye, double NearTiles, bool bAllNear, const std::vector<LandField::Placed>& Clutter, bool bShades = false)
		{
			auto Add = [&S](const LandField::Mesh& M, uint8_t Mat, const Unpainted* Thin = nullptr) {
				if (M.Empty()) return;
				Draw D;
				D.M = &M;
				D.Mat = Mat;
				D.Thin = Thin;
				S.Draws.push_back(D);
				S.Tris += M.Tris();
			};
			auto Boxed = [&Cull](const LandField::Tile& T) {
				const V3 C{ 0.5 * (T.X0 + T.X1), 0.5 * (T.Y0 + T.Y1), 0.5 * (T.ZMin + T.ZMax) };
				const double R = 0.5 * std::sqrt((T.X1 - T.X0) * (T.X1 - T.X0) + (T.Y1 - T.Y0) * (T.Y1 - T.Y0) + (T.ZMax - T.ZMin) * (T.ZMax - T.ZMin));
				return Cull.Sees(C, R + 30.0);
			};
			const Torn* Holes = TornOf(G);
			for (const LandField::Tile& T : G.Tiles())
			{
				if (!Boxed(T)) continue;
				const double DX = std::max({ 0.0, T.X0 - Eye.X, Eye.X - T.X1 }), DY = std::max({ 0.0, T.Y0 - Eye.Y, Eye.Y - T.Y1 });
				const bool bNear = bAllNear || std::hypot(DX, DY) < NearTiles;
				const LandField::Mesh& M = bNear ? T.Near : T.Far;
				const int Number = static_cast<int>(&T - G.Tiles().data());
				if (Holes && bNear && Holes->Dug.IsSplit(Number))
					for (int Part = 0; Part < LandCrater::Dug::Split * LandCrater::Dug::Split; ++Part)
					{
						const LandField::Mesh& Of = Holes->Dug.PartOf({ Number, Part });
						Add(Of, MatField, bShades || bAllNear ? nullptr : UnpaintedOf(G, Of, 0.0));
					}
				else Add(M, MatField, bShades || bAllNear ? nullptr : UnpaintedOf(G, M, bNear ? 0.0 : G.FarApart(T)));
				Add(!bAllNear && !T.BuiltFar.Empty() && std::hypot(DX, DY) > LandField::Tile::BuiltFrom ? T.BuiltFar : T.Built, MatGround);
			}
			for (const LandField::Tile& T : G.Ring())
				if (Boxed(T)) Add(T.Near, MatField);
			if (Holes)
				for (int P = 0; P < Holes->Holes.Patches(); ++P)
					for (int Q = 0; Q < static_cast<int>(Holes->Holes.PatchAt(P).Sections.size()); ++Q)
					{
						const LandField::Mesh& Of = Holes->Holes.PatchAt(P).Sections[static_cast<size_t>(Q)];
						Add(Of, MatField, bShades || bAllNear ? nullptr : UnpaintedOf(G, Of, -1.0, Holes->Holes.BurntPoints({ P, Q })));
					}
			Add(G.WaterSheet(), MatWater);
			auto Place = [&](const LandField::Placed& P) {
				const LandField::BaseMesh& Bm = G.BaseOf(P.Kind);
				const double Dist = bAllNear ? 1e9 : std::hypot(P.X - Eye.X, P.Y - Eye.Y, P.Z - Eye.Z);
				// (LAND_FIELD_GAME=1: the levels at the distances the game takes them in the bocage, LandBattle's third rung:
				// trees plain from 150 m, a crown from 250, none past 1,000; shrubs plain from 80, none past 300)
				bool bNear = Dist < Bm.FarFrom;
				const LandField::Mesh* Round = nullptr;
				bool bBare = false; // (no boughs over it)
				if (GameLevels() && !bAllNear)
				{
					using LandField::Base;
					const bool bTree = Bm.bTree || (P.Kind >= Base::Oak && P.Kind <= Base::Apple) || P.Kind == Base::Birch;
					const bool bShrub = P.Kind == Base::ShrubA || P.Kind == Base::ShrubB || P.Kind == Base::ShrubC;
					const bool bBeyond = bTree && Dist > CrownsTo(); // (the row "farcrowns": there still, with some 20 triangles)
					if ((bBeyond && !TreesBeyond()) || (bShrub && Dist > 300.0)) return;
					bNear = Dist < (bTree && Bm.bBoughs ? std::min(150.0, static_cast<double>(Bm.FarFrom)) : bTree ? 150.0 : bShrub ? 80.0 : Bm.Class == LandField::BaseMesh::Draw::House ? std::min(300.0, 2.1445 * Bm.FarFrom) : static_cast<double>(Bm.FarFrom));
					if (bTree && Dist > 250.0) Round = bBeyond && Bm.bBoughs ? FarCrownFor(Bm) : Bm.bBoughs ? &Bm.Crown : CrownFor(Bm);
					bBare = bBeyond;
				}
				else if (Bm.bBoughs && Dist > 250.0 && !Bm.Crown.Empty()) Round = &Bm.Crown;
				if (!bAllNear && !Bm.bBoughs && Bm.Class == LandField::BaseMesh::Draw::House && !Bm.Crown.Empty() && Dist > LandField::BaseMesh::BlocksFrom) Round = &Bm.Crown;
				const LandField::Mesh* Whole = Round ? Round : bNear ? &Bm.Near : &Bm.Far;
				if (Whole->Empty()) return;
				const double R = std::max(static_cast<double>(Bm.Radius) * P.Scale, 0.5 * Bm.Height * P.ScaleZ) + 0.5;
				if (!Cull.Sees({ P.X, P.Y, P.Z + 0.5 * Bm.Height * P.ScaleZ }, R)) return;
				// (LAND_FIELD_BLADES_NEAR=1: the paddy's rice, and the corn, lean where the game's carpet lays them so, by
				// their square)
				const bool bCorn = P.Kind == LandField::Base::Wheat;
				const LandField::Mesh* Lean = BladesNear() && !bAllNear && Whole == &Bm.Near ? LeanFor(Bm, bCorn) : nullptr;
				if (Lean)
				{
					const double Side = LandCarpet::Squares::Side, X0 = std::floor(P.X / Side) * Side, Y0 = std::floor(P.Y / Side) * Side;
					if (std::hypot(std::clamp(Eye.X, X0, X0 + Side) - Eye.X, std::clamp(Eye.Y, Y0, Y0 + Side) - Eye.Y) < LandBladesNear::To) Lean = nullptr;
					if (!bShades)
					{
						BladesNearTally& Seen = BladesNearSeen(bCorn);
						++(Lean ? Seen.Lean : Seen.Whole);
						Seen.Tris += static_cast<long long>((Lean ? Lean : Whole)->Tris() + Bm.Cards.Tris());
						Seen.WereTris += static_cast<long long>(Whole->Tris() + Bm.Cards.Tris());
					}
				}
				// (LAND_FIELD_LEAVES_NEAR=1: the beet's row, by its square and its own line)
				else if (const LandField::Mesh* Flat = !bAllNear && Whole == &Bm.Near ? FlatFor(Bm) : nullptr)
				{
					const double Side = LandCarpet::Squares::Side, X0 = std::floor(P.X / Side) * Side, Y0 = std::floor(P.Y / Side) * Side;
					if (std::hypot(std::clamp(Eye.X, X0, X0 + Side) - Eye.X, std::clamp(Eye.Y, Y0, Y0 + Side) - Eye.Y) >= LandLeavesNear::To) Lean = Flat;
					if (!bShades)
					{
						BladesNearTally& Seen = LeavesNearSeen();
						++(Lean ? Seen.Lean : Seen.Whole);
						Seen.Tris += static_cast<long long>((Lean ? Lean : Whole)->Tris());
						Seen.WereTris += static_cast<long long>(Whole->Tris());
					}
				}
				const LandField::Mesh& M = Lean ? *Lean : *Whole;
				// (near, its leaves: on cards where the picture was read, else the sprigs, as the game draws them; a tree or
				// a hedge of LandTree's, its boughs at every level)
				const LandField::Mesh& OnCards = Bm.bBoughs && Round ? Bm.CrownCards : Bm.bBoughs && !bNear ? Bm.FarCards : Bm.Cards;
				if ((bNear || Bm.bBoughs) && !bBare && (!OnCards.Empty() || !Bm.Sprigs.Empty()))
				{
					const Leaves& Picture = Bm.bGrass ? GrassPicture() : Bm.bRinds ? FilmBoughPicture() : Bm.bBoughs ? BoughPicture() : LeafPicture();
					const bool bCards = Picture.Ok() && !OnCards.Empty();
					Draw L;
					L.M = bCards ? &OnCards : &Bm.Sprigs;
					L.Cards = bCards ? &Picture : nullptr;
					L.bPlaced = true;
					L.X = P.X;
					L.Y = P.Y;
					L.Z = P.Z;
					L.C = std::cos(P.Yaw);
					L.S = std::sin(P.Yaw);
					L.Scale = P.Scale;
					L.ScaleZ = P.ScaleZ;
					L.LeanX = P.LeanX;
					L.LeanY = P.LeanY;
					L.Tint[0] = P.Tint.R / 128.0f;
					L.Tint[1] = P.Tint.G / 128.0f;
					L.Tint[2] = P.Tint.B / 128.0f;
					if (Bm.bRinds) TreeTint(P.X, P.Y, L.Tint);
					L.Mat = MatLeaves;
					// (LAND_FIELD_GAME=1: the slabs of grass and corn melting into the field, as M_LandGrass's sink)
					if (Bm.bGrass && Bm.FarFrom < 100.0f && GameLevels()) // (not a haycock's, which stands on into its far level)
					{
						const double Own = std::fmod(std::abs(P.X * 7.13 + P.Y * 3.71), 1.0), Up = LandGrass::Stands(std::hypot(P.X - Eye.X, P.Y - Eye.Y), Own);
						if (Up <= 0.0) return;
						L.Z -= 1.1 * (1.0 - Up) * Bm.Height * P.ScaleZ;
					}
					if (!L.M->Empty())
					{
						S.Draws.push_back(L);
						S.Tris += L.M->Tris();
					}
				}
				Draw D;
				D.M = &M;
				D.bPlaced = true;
				D.X = P.X;
				D.Y = P.Y;
				D.Z = P.Z;
				D.C = std::cos(P.Yaw);
				D.S = std::sin(P.Yaw);
				D.Scale = P.Scale;
				D.ScaleZ = P.ScaleZ;
				D.LeanX = P.LeanX;
				D.LeanY = P.LeanY;
				D.Tint[0] = P.Tint.R / 128.0f;
				D.Tint[1] = P.Tint.G / 128.0f;
				D.Tint[2] = P.Tint.B / 128.0f;
				D.Mat = MatOf(P.Kind, G.BaseOf(P.Kind));
				if (Bm.bRinds)
				{
					// (wood is no leaf: lit as a solid thing, its bark on it near the eye)
					D.Mat = MatGround;
					if (&M == &Bm.Near && RindPicture().Ok()) D.Cards = &RindPicture();
				}
				S.Draws.push_back(D);
				S.Tris += M.Tris();
			};
			for (int B = 0; B < static_cast<int>(LandField::Base::Count); ++B)
				for (const LandField::Placed& P : G.Instances(static_cast<LandField::Base>(B))) Place(P);
			// (LAND_FIELD_GAME=1: into the sun's shadows only the clutter that casts one in the game, the corn's bundles within
			// 25 m of the eye and its stalks: LandBattle's MakeField)
			for (const LandField::Placed& P : Clutter)
				if (!bShades || !GameLevels() || ((P.Kind == LandField::Base::Wheat || P.Kind == LandField::Base::Stalks) && std::hypot(P.X - Eye.X, P.Y - Eye.Y) < 25.0)) Place(P);
		}

		// ------------------------------------------------------------------ light

		struct Light
		{
			V3 Sun;          // toward the sun
			double SunCol[3];
			double Sky[3];   // the sky's light on ground facing up
			double Bounce[3];
			double HazeCol[3], HazeSun[3];
			double Beta = 3.912 / 3500.0;
			double Floor = 0.0; // (the field's own height, where the haze is as thick as told: AirBetween)
			double FogTimes = 1.0; // (the haze over the low sky, under rain or snow the thicker)
			double Exposure = 0.85;
			double Cover = 0.45, Base = 900.0;
			/** A grey day's softness (Sky::Overcast): shade lifted toward light by this share, the sky a deck. */
			double Soft = 0.0;
			/** The deck's brightness under rain or snow (Sky::SkyTimes). */
			double DeckTimes = 1.0;
			// (the clouds' shadows' picture moved so its clear disc lies over the field's middle at the start, as the
			// game's LandBattle lays M_LandCloudShade's "Anchor": U along the field's y, V along its x, in repeats)
			double AnchorU = 0.0, AnchorV = 0.0;
			// (the game's own lamps, haze, clouds and grade: GameDay; and of its light on open ground, LandDay::Lamps' Whole
			// less what the rain takes and Shade, for the lens over a hillside: SlopeOpens)
			bool bGame = false;
			double Open = 5.0, Share = 1.0, Snow = 0.0;
			LandDome::Kind Dome = LandDome::Kind::Fair;
			/** What the day does to smoke, dust and flung earth (the row "daysmoke"). */
			LandDay::Drift Smoke;
			bool bDomeTurned = false;
			/** The game's sky light's strength as this picture reckons light (GameDay): what a colour laid under it, the ground's,
			 * is multiplied by (Tools/land_film, SetGroundLight). */
			double SkyLamp = 0.0;
			double CloudSun[3] = { 0, 0, 0 }, CloudSky[3] = { 0, 0, 0 }, Colour = 0.48, Contrast = 1.42, Lens = 1.0, Tight = 4.0, Overhead = 1.0, SkyTint[3] = { 1.0, 1.0, 1.0 }, Glitter = 1.0;
		};

		Light Morning(const Sky& Sk)
		{
			Light L;
			const double Decl = 23.44 * Pi / 180.0 * std::sin(2.0 * Pi * (284.0 + Sk.Day) / 365.0);
			const double Solar = Sk.Hour - Sk.Zone + Sk.Lon / 15.0;
			const double HourAngle = (Solar - 12.0) * 15.0 * Pi / 180.0, Lat = Sk.Lat * Pi / 180.0;
			const double SinAlt = std::sin(Lat) * std::sin(Decl) + std::cos(Lat) * std::cos(Decl) * std::cos(HourAngle);
			const double Alt = std::asin(std::clamp(SinAlt, -1.0, 1.0));
			double CosAz = (std::sin(Decl) - SinAlt * std::sin(Lat)) / std::max(1e-9, std::cos(Alt) * std::cos(Lat));
			double Az = std::acos(std::clamp(CosAz, -1.0, 1.0));
			if (HourAngle > 0.0) Az = 2.0 * Pi - Az;
			const double Up = std::max(Alt, 4.0 * Pi / 180.0);
			L.Sun = { std::sin(Az) * std::cos(Up), std::cos(Az) * std::cos(Up), std::sin(Up) };
			std::printf("  sun %.1f degrees up, %.0f degrees from north (solar time %.2f h)\n", Alt * 180.0 / Pi, Az * 180.0 / Pi, Solar);
			// A clear July morning with some cumulus: a warm sun, a blue sky, a pale blue-grey haze turning warm toward the sun.
			const double Sun[3] = { 1.0, 0.9, 0.76 }, Sky[3] = { 0.36, 0.46, 0.66 }, Bounce[3] = { 0.24, 0.24, 0.16 };
			for (int C = 0; C < 3; ++C)
			{
				L.SunCol[C] = 2.1 * Sun[C];
				L.Sky[C] = 0.62 * Sky[C];
				L.Bounce[C] = 0.3 * Bounce[C];
			}
			const double Haze[3] = { 0.55, 0.62, 0.72 }, Glow[3] = { 0.86, 0.80, 0.68 };
			for (int C = 0; C < 3; ++C)
			{
				L.HazeCol[C] = Haze[C] * Sk.HazeTint[C];
				L.HazeSun[C] = Glow[C] * (0.5 + 0.5 * Sk.HazeTint[C]);
			}
			L.Beta *= Sk.HazeThick;
			L.Cover = Sk.Cover;
			L.Base = Sk.Base;
			// (rain or snow, release 2's G10: a grey day under a deck, as the game lays it for the weather. The sun's
			// light mostly gone into the cloud and its shadows soft; the sky's light greyer and stronger; the haze
			// thicker and drawn toward the weather's grey; the lamps a little duller)
			if (Sk.Overcast > 0.0)
			{
				const double O = std::clamp(Sk.Overcast, 0.0, 1.0);
				const double Grey[3] = { 0.52, 0.54, 0.57 };
				for (int C = 0; C < 3; ++C)
				{
					L.SunCol[C] *= 1.0 - 0.82 * O;
					L.Sky[C] = (L.Sky[C] + (0.62 * Grey[C] - L.Sky[C]) * O) * (1.0 + 0.9 * O);
					L.HazeSun[C] = L.HazeSun[C] + (L.HazeCol[C] - L.HazeSun[C]) * O;
				}
				L.Cover = 0.0;
				L.Soft = O;
			}
			for (int C = 0; C < 3; ++C)
			{
				L.HazeCol[C] += (Sk.FallHaze[C] - L.HazeCol[C]) * std::clamp(Sk.HazeToward, 0.0, 1.0);
				L.HazeSun[C] += (Sk.FallHaze[C] - L.HazeSun[C]) * std::clamp(Sk.HazeToward, 0.0, 1.0);
				L.SunCol[C] *= Sk.LightTimes;
				L.Sky[C] *= Sk.LightTimes;
				L.Bounce[C] *= Sk.LightTimes;
			}
			L.Beta *= std::max(1.0, Sk.HazeTimes);
			L.DeckTimes = std::clamp(Sk.SkyTimes, 0.0, 1.0);
			return L;
		}

		/** The engine's colour of a lamp by its warmth (FLinearColor::MakeFromColorTemperature). */
		void WarmthOf(double T, double Out[3])
		{
			T = std::clamp(T, 1000.0, 15000.0);
			const double U = (0.860117757 + 1.54118254e-4 * T + 1.28641212e-7 * T * T) / (1.0 + 8.42420235e-4 * T + 7.08145163e-7 * T * T);
			const double W = (0.317398726 + 4.22806245e-5 * T + 4.20481691e-8 * T * T) / (1.0 - 2.89741816e-5 * T + 1.61456053e-7 * T * T);
			const double X = 3.0 * U / (2.0 * U - 8.0 * W + 4.0), Y = 2.0 * W / (2.0 * U - 8.0 * W + 4.0), Z = 1.0 - X - Y;
			const double Bx = X / Y, Bz = Z / Y;
			Out[0] = std::max(0.0, 3.2404542 * Bx - 1.5371385 - 0.4985314 * Bz);
			Out[1] = std::max(0.0, -0.9692660 * Bx + 1.8760108 + 0.0415560 * Bz);
			Out[2] = std::max(0.0, 0.0556434 * Bx - 0.2040259 + 1.0572252 * Bz);
		}

		/** What the picture makes of a light in the game: the lamps' by its half stop down and the engine's own measure (0.707 /
		 * 1.2; the Mac's stills of 24 December, one meadow at 103 of 255 by day and 17 at seven in the evening, lie on that
		 * curve), the haze's found from the same stills (the evening's horizon at 175). */
		constexpr double GameStop = 0.589, GameHaze = 0.39;

		/** LAND_FIELD_LAMPS=1: the picture lit as the game lights the battle, by the same sums (LandDay), its haze, its film sky
		 * (LandDome's pictures) and its grade, with the words on trial ("lowsun", "hours"). LAND_FIELD_HOUR=19: at another hour
		 * of sun time; LAND_FIELD_LOWSUN=open,shade,kelvin,colour: other numbers for the low sun. */
		bool GameDay(Light& L, const LandField::Ground& G, const LandField::Field& F, const Sky& Sk)
		{
			TracksDry() = static_cast<float>(LandScape::DryEarth(LandScape::LookOf(G.AirWord()), G.SnowLying(), F.Month) * (1.0 - std::clamp(F.Rain, 0.0, 1.0)));
			const char* Asked = std::getenv("LAND_FIELD_LAMPS");
			if (!Asked || std::atoi(Asked) == 0) return false;
			const bool bDeck = Sk.bDeck || Sk.Cover >= 0.8 || Sk.Overcast >= 1.0;
			double Hour = F.Tried("hours") ? LandDay::HourOf(F.Seed, Sk.Lat, F.Month, Sk.Cover, bDeck, Sk.Hour) : Sk.Hour;
			if (const char* H = std::getenv("LAND_FIELD_HOUR")) Hour = std::atof(H);
			const LandDay::Way Way = LandDay::SunWay(Sk.Lat, F.Month, Hour);
			L.Sun = { Way.X, Way.Y, Way.Z };
			LandDay::Ask Day;
			Day.Cover = Sk.Cover;
			const double T = std::clamp((Sk.Cover - 0.55) / 0.3, 0.0, 1.0);
			Day.Overcast = bDeck ? 1.0 : T * T * (3.0 - 2.0 * T);
			Day.SunZ = Way.Z;
			Day.Snow = G.SnowLying();
			Day.bLow = F.Tried("lowsun") || F.Tried("hours");
			double Colour = LandDay::ColourLow;
			if (const char* N = std::getenv("LAND_FIELD_LOWSUN")) std::sscanf(N, "%lf,%lf,%lf,%lf", &Day.Open, &Day.ShadeLow, &Day.KelvinLow, &Colour);
			const LandDay::Lamps Lit = LandDay::LampsOf(Day);
			double Warm[3], Cool[3];
			WarmthOf(Lit.KeyKelvin, Warm);
			WarmthOf(Lit.FillKelvin, Cool);
			const double Haze[3] = { 0.62 * Sk.HazeTint[0], 0.66 * Sk.HazeTint[1], 0.70 * Sk.HazeTint[2] };
			double Dull[3] = { 0.50, 0.52, 0.54 };
			const LandScape::Air Own = LandScape::AirOf(LandScape::LookOf(G.AirWord()), G.SnowLying(), F.Lat, F.Lon, F.Month, F.Trial);
			if (Own.bSet) std::copy_n(Own.HazeOvercast, 3, Dull);
			double Ink[3];
			for (int C = 0; C < 3; ++C)
			{
				Ink[C] = Haze[C] + (Dull[C] - Haze[C]) * Day.Overcast;
				Ink[C] += (Sk.FallHaze[C] - Ink[C]) * std::clamp(Sk.HazeToward, 0.0, 1.0); // (rain or snow falling: LandWeather's haze, lamps and lid)
			}
			LandDay::Air Air{ { Ink[0], Ink[1], Ink[2] }, { 0.0, 0.0, 0.0 } };
			if (Day.bLow) Air = LandDay::AirOf(Ink, Day.SunZ, Day.Overcast);
			const double Up = std::asin(std::clamp(Way.Z, 0.0, 1.0)) * 180.0 / Pi;
			L.Dome = LandDome::KindOf(bDeck, Sk.Cover, Up, LandScape::DrySky(LandScape::LookOf(G.AirWord()), G.SnowLying()));
			L.bDomeTurned = (F.Seed & 1) != 0;
			const LandDome::Ink Clouds = LandDome::InksOf(L.Dome, Up, Day.Overcast);
			for (int C = 0; C < 3; ++C)
			{
				L.SunCol[C] = GameStop * Lit.Key * Warm[C] / Pi;
				L.Sky[C] = GameStop * Lit.Shade * Lit.Whole * Cool[C] / Pi;
				L.Bounce[C] = 0.10 * GameStop * Lit.Whole * Warm[C] / Pi;
				L.HazeCol[C] = GameHaze * Air.Ink[C];
				L.HazeSun[C] = GameHaze * (Air.Ink[C] + Air.Toward[C]);
				L.CloudSun[C] = Clouds.Sun[C] * Sk.DomeTimes;
				L.CloudSky[C] = Clouds.Sky[C] * Sk.DomeTimes;
				L.SunCol[C] *= Sk.LightTimes;
				L.Sky[C] *= Sk.LightTimes;
				L.Bounce[C] *= Sk.LightTimes;
			}
			L.Smoke = LandDay::SmokeOf(Lit, Day.SunZ, Day.Overcast, LandScape::GoldAlready(LandScape::LookOf(G.AirWord()), G.SnowLying(), F.Month));
			for (double& One : L.Smoke.Light) One *= Sk.LightTimes;
			L.SkyLamp = GameStop * Lit.SkyLight * Sk.LightTimes;
			L.Tight = Air.Tight;
			L.Glitter = Lit.Glitter;
			// (a ground other than the bocage has its own grade: the colour its middle tones keep, its contrast and its stops)
			if (Own.bSet)
			{
				L.Colour = Own.Grade[1];
				L.Contrast = Own.Contrast;
				L.Lens = std::pow(2.0, Own.Stops + 0.5);
			}
			// (the general's own lens on a dark day, the row "darkdays": pictures taken as he sees them say how high he stands)
			if (const char* V = std::getenv("LAND_PICTURE_FROM_ABOVE")) L.Lens *= std::pow(2.0, LandDay::EyeOpens(Lit.Whole * Sk.LightTimes, Day.Overcast, G.SnowLying(), std::atof(V)));
			L.Open = Lit.Whole * Sk.LightTimes;
			L.Share = Lit.Shade;
			L.Snow = G.SnowLying();
			if (Day.bLow) L.Overhead = LandDay::SkyTimes(Day.SunZ, Day.Overcast);
			// (the sky's own pixels lifted under a high sun, as LandBattle lifts them)
			if (Own.bSet)
			{
				L.Overhead *= Own.LiftAt(Up);
				for (int C = 0; C < 3; ++C) L.SkyTint[C] = Own.SkyTint[C];
			}
			if (Day.bLow) L.Colour = LandDay::ColourKept(L.Colour, Own.bSet ? std::min(Colour, Own.GradeLate) : Colour, LandDay::Evening(Day.SunZ, Day.Overcast));
			L.FogTimes = std::max(1.0, Sk.HazeTimes) * (Own.bSet ? Own.HazeDensity / 0.0069 : 1.0) * G.HazeShare();
			L.Exposure = 0.82; // (the haze's strengths are told against this: they stand as they are)
			L.Soft = Day.Overcast;
			L.Cover = Sk.Cover;
			L.bGame = true;
			std::printf("  the game's lamps: %s (%.2f h), the sun %.0f degrees up; key %.2f at %.0f K, fill %.2f, the sky light %.2f, shade %.2f of %.2f; the sky %s%s\n", LandDay::NameOf(Sk.Lat, F.Month, Hour), Hour, Up,
				Lit.Key, Lit.KeyKelvin, Lit.Fill, Lit.SkyLight, Lit.Shade, Lit.Whole, LandDome::NameOf(L.Dome), Day.bLow ? ", lowsun" : "");
			return true;
		}

		/** The film sky's picture for a kind of day (Tools/land_look/T_LandSky*.png), read once. */
		struct DomePicture
		{
			int W = 0, H = 0;
			std::vector<uint8_t> Px;
			explicit DomePicture(const char* Kind)
			{
				std::string Path = __FILE__;
				const size_t Cut = Path.rfind("land_field/");
				Path = (Cut == std::string::npos ? std::string("Tools/") : Path.substr(0, Cut)) + "land_look/T_LandSky" + Kind + ".png";
				FILE* P = popen(("convert '" + Path + "' -resize 4096x512! -depth 8 RGBA:- 2>/dev/null").c_str(), "r");
				if (!P) return;
				Px.resize(4096u * 512u * 4u);
				const size_t Got = std::fread(Px.data(), 1, Px.size(), P);
				pclose(P);
				if (Got == Px.size())
				{
					W = 4096;
					H = 512;
				}
			}
			void At(double U, double V, double Out[4]) const
			{
				const double X = (U - std::floor(U)) * W - 0.5, Y = std::clamp(V * H - 0.5, 0.0, H - 1.001);
				const int I = static_cast<int>(std::floor(X)), J = static_cast<int>(Y);
				const double FX = X - I, FY = Y - J;
				for (int C = 0; C < 4; ++C)
				{
					auto P = [&](int A, int B) { return Px[(static_cast<size_t>(std::min(B, H - 1)) * W + static_cast<size_t>((A + W) % W)) * 4 + static_cast<size_t>(C)] / 255.0; };
					Out[C] = (P(I, J) * (1.0 - FX) + P(I + 1, J) * FX) * (1.0 - FY) + (P(I, J + 1) * (1.0 - FX) + P(I + 1, J + 1) * FX) * FY;
				}
			}
		};
		const DomePicture& DomeOf(LandDome::Kind K)
		{
			static const DomePicture Fair("Fair"), Towers("Towers"), Low("Low"), Deck("Deck"), Dry("Dry");
			return K == LandDome::Kind::Dry ? Dry : K == LandDome::Kind::Fair ? Fair : K == LandDome::Kind::Towers ? Towers : K == LandDome::Kind::Low ? Low : Deck;
		}

		/** What the game's grade and curve make of a light: colour held back, contrast about middle grey, the filmic curve. */
		void GameTone(const Light& L, double Out[3])
		{
			const double Grey = 0.2126 * Out[0] + 0.7152 * Out[1] + 0.0722 * Out[2];
			for (int C = 0; C < 3; ++C)
			{
				const double Held = L.Lens * std::max(0.0, Grey + (Out[C] - Grey) * L.Colour);
				Out[C] = Filmic(0.18 * std::pow(Held / 0.18, L.Contrast));
			}
		}

		/** How thick the game's haze lies between two heights, against its thickness on the field: it halves with every 100 m up
		 * (LandBattle's HazeFalloff 0.1), so far hills' tops stand out of it. 1 where the picture is not lit as the game lights it. */
		double AirBetween(const Light& L, double From, double To)
		{
			if (!L.bGame) return 1.0;
			const double Rise = 0.01 * (To - From), At = std::pow(2.0, -0.01 * std::max(0.0, From - L.Floor));
			return At * (std::fabs(Rise) < 0.01 ? 1.0 : (1.0 - std::pow(2.0, -Rise)) / (0.6931 * Rise));
		}

		/** The haze's colour along a ray: bluish away from the sun, warmer and brighter toward it. */
		void HazeOf(const Light& L, const V3& Ray, double Out[3])
		{
			const double Toward = std::pow(std::max(0.0, Dot(Ray, L.Sun)), L.bGame ? L.Tight : 3.0);
			for (int C = 0; C < 3; ++C) Out[C] = L.HazeCol[C] + (L.HazeSun[C] - L.HazeCol[C]) * Toward;
		}

		void SkyOf(const Light& L, const V3& Eye, const V3& Ray, double Out[3])
		{
			double Haze[3];
			HazeOf(L, Ray, Haze);
			if (L.bGame)
			{
				// (the film sky, M_LandFilmSky's sum with LandDome's inks, the clear sky behind it as the Mac's stills have it, and
				// the low haze over both)
				const double Cos = std::max(0.0, Dot(Ray, L.Sun)), High = std::asin(std::clamp(Ray.Z, 0.0, 1.0)), Fair = 1.0 - L.Soft;
				const double Round = std::atan2(Ray.X, Ray.Y) - std::atan2(L.Sun.X, L.Sun.Y);
				double Of[4];
				DomeOf(L.Dome).At((L.bDomeTurned ? -Round : Round) / (2.0 * Pi), 1.0 - LandDome::UpAt(High * 180.0 / Pi), Of);
				const double Fog = std::min(0.98, 1.0 - std::pow(2.0, -0.055 * L.FogTimes / std::max(Ray.Z, 0.004)));
				const double Blue[3] = { 0.050, 0.060, 0.080 }, Glow[3] = { 1.0, 0.93, 0.8 };
				const double There = Of[3] * std::clamp((High * 180.0 / Pi - 0.35) / 1.65, 0.0, 1.0), Clear = std::pow(Of[2], 0.4);
				for (int C = 0; C < 3; ++C)
				{
					const double Sheer = L.Overhead * L.SkyTint[C] * Blue[C] + 0.01 * std::exp(-4.0 * Ray.Z) + Fair * (0.12 * std::pow(Cos, 12.0) + 0.5 * std::pow(Cos, 200.0) + (Cos > 0.99996 ? 20.0 : 0.0)) * Glow[C];
					const double Cloud = GameHaze * (std::pow(4.0 * Of[0] * Of[0], 1.5) * L.CloudSun[C] + Of[1] * Of[1] * L.CloudSky[C]);
					const double Seen = Haze[C] + (Cloud - Haze[C]) * Clear;
					Out[C] = (GameHaze * Sheer * (1.0 - There) + Seen * There) * (1.0 - Fog) + Haze[C] * Fog;
				}
				return;
			}
			const double Up = std::max(0.0, Ray.Z);
			const double Zenith[3] = { 0.14, 0.26, 0.52 };
			const double T = std::pow(Up, 0.45);
			for (int C = 0; C < 3; ++C) Out[C] = Haze[C] + (Zenith[C] - Haze[C]) * T;
			// The sun's glow and disc.
			const double Cos = Dot(Ray, L.Sun);
			const double Glow = 0.5 * std::pow(std::max(0.0, Cos), 40.0) + (Cos > 0.99996 ? 30.0 : 0.0);
			for (int C = 0; C < 3; ++C) Out[C] += Glow * L.SunCol[C] / 2.1;
			// (a grey day: the deck over everything, lighter overhead, into the haze at the horizon)
			if (L.Soft > 0.0)
			{
				const double Deck[3] = { 0.60, 0.62, 0.66 };
				const double Over = std::pow(std::clamp(Ray.Z / 0.25, 0.0, 1.0), 0.7);
				for (int C = 0; C < 3; ++C)
				{
					const double Grey = Haze[C] + (Deck[C] * L.DeckTimes * (0.85 + 0.25 * Up) - Haze[C]) * Over;
					Out[C] += (Grey - Out[C]) * L.Soft;
				}
				return;
			}
			// Cumulus on a deck at the cloud base: soft, lit on top, greyer underneath, lost in the haze far off.
			if (Ray.Z > 0.01 && L.Cover > 0.0)
			{
				const double Dist = (L.Base - Eye.Z) / Ray.Z;
				const V3 P = Eye + Ray * Dist;
				double N = 0.0, W = 1.0, Sum = 0.0;
				for (int O = 0; O < 4; ++O)
				{
					const double F = std::pow(2.0, O) / 1400.0;
					N += W * Noise(P.X * F + O * 13.1, P.Y * F - O * 7.7, 0xC10D + O);
					Sum += W;
					W *= 0.5;
				}
				N /= Sum;
				const double Edge = 1.0 - L.Cover;
				const double Cloud = std::clamp((N - Edge * 0.85) / 0.12, 0.0, 1.0);
				const double Shade = std::clamp((N - Edge * 0.85) / 0.35, 0.0, 1.0);
				const double Far = 1.0 - std::exp(-Dist / 14000.0);
				const double Lit[3] = { 1.05, 1.02, 0.96 }, Base[3] = { 0.58, 0.6, 0.66 };
				for (int C = 0; C < 3; ++C)
				{
					const double Cl = Lit[C] + (Base[C] - Lit[C]) * Shade * 0.8;
					const double Seen = Cl + (Haze[C] - Cl) * Far;
					Out[C] = Out[C] + (Seen - Out[C]) * Cloud * (1.0 - Far * 0.6);
				}
			}
		}

		/** A shadow map: the sun's view of a square and its depths. */
		struct Shadow
		{
			View V;
			Target T;
			double Texel = 0.1, Soft = 1.5;
		};

		const double Taps[12][2] = { { -0.326, -0.406 }, { -0.840, -0.074 }, { -0.696, 0.457 }, { -0.203, 0.621 }, { 0.962, -0.195 }, { 0.473, -0.480 },
									 { 0.519, 0.767 },   { 0.185, -0.893 }, { 0.507, 0.064 },  { 0.896, 0.412 },  { -0.322, -0.933 }, { -0.792, -0.598 } };

		/** How lit a place is (0 to 1): the finest map that holds it, a dozen taps round it for a soft edge. -1: no map holds it.
		 * bPlane (a solid face, not a leaf or a blade): each tap is tried at the depth the face's own plane has there, so a
		 * wall the sun grazes is not striped by its own depths a tap or two along (the desert's limewashed walls,
		 * 24 November); the run of depth held to eight texels a texel, so the sun does not leak far under what stands on
		 * a face it only skims. */
		double LitBy(const Shadow& S, const V3& P, const V3& N, double Lean, bool bPlane)
		{
			const V3 Q = S.V.ToView(P + N * (S.Texel * (1.5 + Lean)) + S.V.Fwd * -(S.Texel * 0.6));
			double SX, SY;
			S.V.ToScreen(Q.X, Q.Y, Q.Z, SX, SY);
			const double Margin = S.Soft + 2.0;
			if (SX < Margin || SY < Margin || SX > S.T.W - Margin || SY > S.T.H - Margin) return -1.0;
			double GX = 0.0, GY = 0.0;
			const double Away = Dot(N, S.V.Fwd);
			if (bPlane && Away < -1e-3)
			{
				GX = -Dot(N, S.V.Right) / Away * S.Texel;
				GY = Dot(N, S.V.Up) / Away * S.Texel;
				const double Run = std::hypot(GX, GY), Most = 8.0 * S.Texel;
				if (Run > Most)
				{
					GX *= Most / Run;
					GY *= Most / Run;
				}
			}
			int Lit = 0;
			for (const auto& Tp : Taps)
			{
				const int X = static_cast<int>(SX + Tp[0] * S.Soft), Y = static_cast<int>(SY + Tp[1] * S.Soft);
				const double Z = Q.Z + GX * (X + 0.5 - SX) + GY * (Y + 0.5 - SY);
				if (Z <= S.T.Depth[static_cast<size_t>(Y) * S.T.W + X] + S.Texel * 0.5) ++Lit;
			}
			return Lit / 12.0;
		}

		/** What a leaf's skin throws back as it is: a share of the sky (from Up, 1 straight above, 0 the ground) and one of
		 * the sun. */
		struct Sheen
		{
			double Sky = 0.0, Up = 0.0, Sun = 0.0;
		};
		/** The engine's own sheen (its GGX lobe, and its sky by EnvBRDFApprox) at the leaves' roughness of 0.75, for a
		 * material's "Specular" of Gloss. */
		Sheen SheenOf(const V3& N, const V3& Ray, const V3& Sun, double Gloss, double Rough = 0.75)
		{
			const double F0 = 0.08 * Gloss, NV = std::min(1.0, std::fabs(Dot(N, Ray)) + 1e-5), NL = std::max(0.0, Dot(N, Sun));
			Sheen Out;
			const double RX = 1.0 - Rough, RY = 0.0425 - 0.0275 * Rough, RZ = 1.04 - 0.572 * Rough, RW = 0.022 * Rough - 0.04;
			const double A004 = std::min(RX * RX, std::exp2(-9.28 * NV)) * RX + RY;
			Out.Sky = F0 * (RZ - 1.04 * A004) + std::max(0.0, RW + 1.04 * A004) * std::min(1.0, 50.0 * F0);
			Out.Up = std::clamp(0.55 + 0.45 * (Ray.Z - 2.0 * Dot(N, Ray) * N.Z), 0.0, 1.0);
			if (NL > 0.0)
			{
				const V3 Half = Unit(Sun - Ray);
				const double A = Rough * Rough, A2 = A * A, NH = std::clamp(Dot(N, Half), 0.0, 1.0), VH = std::clamp(-Dot(Ray, Half), 0.0, 1.0), Dn = NH * NH * (A2 - 1.0) + 1.0;
				const double Vis = 0.5 / std::max(1e-4, NL * (NV * (1.0 - A) + A) + NV * (NL * (1.0 - A) + A)), Edge = std::pow(1.0 - VH, 5.0);
				Out.Sun = A2 / (Dn * Dn) * Vis * NL * (F0 * (1.0 - Edge) + std::min(1.0, 50.0 * F0) * Edge);
			}
			return Out;
		}
		/** The "Specular" of the boughs' materials (0.3 until 24 December 2026). */
		double LeafGloss()
		{
			static const double Of = std::getenv("LAND_FIELD_GLOSS") ? std::atof(std::getenv("LAND_FIELD_GLOSS")) : 0.08;
			return Of;
		}

		/** A river's water at a place, its light before the haze: M_LandRiver's own text and the engine's lamps on it (Paint: the
		 * sheet's vertex colour, linear as every paint here; Lit: how much of the sun reaches it). */
		void WaterAt(const Light& L, const View& V, const V3& P, const V3& Ray, double Away, int W, double Lit, const float* Paint, float Alpha, double* Out)
		{
			using namespace Chip;
			const RiverWater& Of = RiverOf();
			static const RiverInk::LandRiverFns Ink0;
			RiverInk::LandRiverFns Ink = Ink0;
			auto F = [](double X) { return static_cast<float>(X); };
			auto Coded = [](double X) { return X <= 0.0031308 ? 12.92 * X : 1.055 * std::pow(X, 1.0 / 2.4) - 0.055; };
			const double Across = Away * V.Tan * 2.0 / W, Slant = 1.0 / std::max(0.02, std::fabs(Ray.Z)), Flat = std::max(1e-6, std::hypot(Ray.X, Ray.Y));
			const float2 At{ F(P.X), F(P.Y) }, Gx{ F(-Ray.Y / Flat * Across), F(Ray.X / Flat * Across) }, Gy{ F(Ray.X / Flat * Across * Slant), F(Ray.Y / Flat * Across * Slant) };
			const float2 Uv{ (At.x - Of.Place.x) * Of.Place.z, (At.y - Of.Place.y) * Of.Place.w };
			const float4 Here = Of.Lies.At(Uv);
			const bool bIn = Uv.x > 0.0f && Uv.y > 0.0f && Uv.x < 1.0f && Uv.y < 1.0f && Of.bOn;
			// (a flooded rice field: still, a hand deep, its rice in it)
			const bool bField = Alpha < 0.99f;
			const float In = bField ? 1.0f : bIn ? (Here.x * 255.0f - 128.0f) / 16.0f : 8.0f, Deep1 = bField ? 0.07f : bIn ? Here.w * 2.55f : F(Coded(Paint[2]) * 2.5);
			const float2 Rows{ F(Coded(Paint[0]) * 2.0 - 1.0), F(Coded(Paint[1]) * 2.0 - 1.0) }, Run = Rows * (bField ? 0.0f : 1.0f);
			const float Own1 = F(Coded(Paint[2]));
			const float4 Wind{ 0.22f, 0.10f, 0.45f, 40.0f };
			const float Shelf = Ink.Iced(At, In, Of.Ice, Of.Ripples), Ice = Ink.Ease(-0.12f, 0.12f, Shelf);
			const float4 Crust = Ink.IceLooks(At, Shelf, Of.Ripples);
			const float4 Lean = Ink.Lean(At, Gx, Gy, F(Across * std::sqrt(Slant)), Run, In, Wind, Of.Ripples) * ((1.0f - Ice) * (bField ? 0.4f : 1.0f));
			const float3 Eye{ F(Ray.X), F(Ray.Y), F(Ray.Z) }, Turn = Ink.Turned(Eye, Lean);
			double Above[3];
			SkyOf(L, P, { Turn.x, Turn.y, Turn.z }, Above);
			const float4 Sun{ F(L.Sun.X), F(L.Sun.Y), F(L.Sun.Z), F(0.6 * L.Glitter) }, Key{ F(L.SunCol[0]), F(L.SunCol[1]), F(L.SunCol[2]), Of.Spare }, Shade{ F(0.8 * L.Sky[0]), F(0.8 * L.Sky[1]), F(0.8 * L.Sky[2]), 0.0f };
			const float4 Stands = Of.bOn ? Ink.Stands(At, Turn, Ink.Grain(At), Ink.Clear(Here), Of.Place, Sun, Key, Shade, Of.Lies, Of.Looks) : float4{};
			const float Fr = Ink.Mirrors(Eye, Lean) * (1.0f - (0.35f + 0.6f * Crust.w) * Ice);
			const float3 Body = Ink.Mixed(Ink.Body(Deep1, { 0.040f, 0.045f, 0.026f, 1.9f }, { 0.078f, 0.066f, 0.040f, Of.Ice }, Lean) * (bField ? 2.4f * Own1 : 1.0f), { Crust.x, Crust.y, Crust.z }, Ice);
			const bool bRice = bField && Alpha > 0.002f;
			const float Rice = bRice ? Ink.Rice(At, Rows, Alpha * 2.04f, Eye, F(Across), F(Away), Of.Ripples) : 0.0f;
			const float3 Leaf = bRice ? Ink.RiceLooks(At, Eye, Own1 * 2.0f, Of.Ripples) : float3{};
			const V3 N = Unit({ -Lean.x, -Lean.y, 1.0 });
			const Sheen Glint = SheenOf(N, Ray, L.Sun, 0.255, 0.22 + (0.06 + 0.4 * Crust.w) * Ice);
			const double Mirror[3] = { Stands.x, Stands.y, Stands.z }, Own[3] = { Body.x, Body.y, Body.z }, Green[3] = { Leaf.x, Leaf.y, Leaf.z };
			for (int C = 0; C < 3; ++C)
			{
				const double Shown = Mirror[C] + Above[C] / L.Exposure * 0.82 * (1.0 - Stands.w);
				const double Lamps = L.SunCol[C] * std::max(0.0, Dot(N, L.Sun)) * Lit + L.Sky[C];
				Out[C] = (Own[C] * (1.0 - Fr) * Lamps + Shown * Fr + Glint.Sun * L.SunCol[C] * Lit) * (1.0 - Rice) + Green[C] * Lamps * Rice;
			}
		}

		/** Lights, hazes and tones the samples, then averages them down two to one into the picture's bytes. */
		std::vector<uint8_t> Shade(const Target& T, const View& V, const Light& L, const std::vector<const Shadow*>& Shadows, bool bHaze, int Down,
			const std::vector<float>* OverLight = nullptr, const std::vector<float>* OverCover = nullptr)
		{
			const int W = T.W, H = T.H;
			std::vector<float> Lin(static_cast<size_t>(W) * H * 3);
			auto Work = [&](int Me, int Of) {
				for (int Y = Me; Y < H; Y += Of)
					for (int X = 0; X < W; ++X)
					{
						const size_t K = static_cast<size_t>(Y) * W + X;
						double Out[3];
						if (T.Depth[K] == Empty)
						{
							SkyOf(L, V.Eye, V.RayOf(X + 0.5, Y + 0.5), Out);
						}
						else
						{
							const V3 P = V.FromSample(X + 0.5, Y + 0.5, T.Depth[K]);
							V3 N = Unit({ T.Normal[K * 3], T.Normal[K * 3 + 1], T.Normal[K * 3 + 2] });
							const uint8_t Mat = T.Mat[K] == MatField ? static_cast<uint8_t>(MatGround) : T.Mat[K];
							const V3 Ray = Unit(P - V.Eye);
							float Paint[3] = { T.Albedo[K * 3], T.Albedo[K * 3 + 1], T.Albedo[K * 3 + 2] };
							V3 Face = N; // (as the light finds it; the shadows go by the ground's own)
							LandSurfacePicture::Surface::Wet Rained; // (the sky that wet ground gives back)
							if (T.Mat[K] == MatField && GroundSurface().bOn && !V.bOrtho)
							{
								const double Away = T.Depth[K], Across = Away * V.Tan * 2.0 / W, Slant = 1.0 / std::max(0.05, std::fabs(Dot(N, Ray)));
								const double Flat = std::max(1e-6, std::hypot(Ray.X, Ray.Y));
								double Lean[3] = { N.X, N.Y, N.Z };
								Rained.Ray[0] = Ray.X;
								Rained.Ray[1] = Ray.Y;
								Rained.Ray[2] = Ray.Z;
								// (the way the eye looks along the face itself, a pixel's length of it: a steep face is read by it)
								const V3 Slide = Unit(Ray - N * Dot(N, Ray));
								const double Slid[3] = { Slide.X * Across * Slant, Slide.Y * Across * Slant, Slide.Z * Across * Slant };
								GroundSurface().Lay(P.X, P.Y, P.Z, Away, Across, Ray.X / Flat * Across * Slant, Ray.Y / Flat * Across * Slant, Slid, Paint, Lean, static_cast<float>(T.Whole[K]) / 255.0f, static_cast<float>(T.Lit[2 * K]) / 255.0f, static_cast<float>(T.Lit[2 * K + 1]) / 255.0f, &Rained);
								Face = { Lean[0], Lean[1], Lean[2] };
							}
							// A face seen from behind (a blade's back, a leaf turned away) is lit as its front.
							// (Not a blade or a crop's leaf lit from above, its normal leaning up on both faces: the game draws
							// whichever face looks at the eye with that normal, so a tall crop's leaf over the eye is lit, not
							// black; the art director's black squares on the near gaoliang, 23 November.)
							// (A card of boughs is turned round by the card's own face, as the game does it: its normal is the crown's.)
							const bool bBough = T.Bough[K] != 0 && !V.bOrtho;
							if (bBough ? (T.Bough[K] & (Target::FromBehind | Target::Leaning)) == Target::FromBehind : Mat != MatGround && Dot(N, Ray) > 0.0 && !V.bOrtho && !(Mat == MatBlades && N.Z > 0.5)) N = N * -1.0;
							double Lit = 1.0;
							for (const Shadow* S : Shadows)
							{
								const double Got = LitBy(*S, P, N, Mat == MatLeaves ? 2.0 : 0.0, Mat == MatGround);
								if (Got >= 0.0)
								{
									Lit = Got;
									break;
								}
							}
							Lit += (1.0 - Lit) * (L.bGame ? 0.25 : 0.8) * L.Soft; // (a grey day's shadows soft)
							// (the game's clouds' shadows: where this point's sun ray meets the clouds' base, as M_LandCloudShade lays
							// them: how far inside a cloud (red, metres either side of 0.5 over 400), the edge blurred over 30 m,
							// the clouds the day's cover keeps (blue under four fifths of the cover, at most 0.4, over the 0.41 the
							// picture's clouds shade in all); the field's x is the world's Y)
							const Air& Ai = AirAsked();
							if (Ai.Dark >= 0.0 && L.Cover >= 0.05)
							{
								const double Climb = (L.Base - P.Z) / std::max(L.Sun.Z, 0.15);
								const double QX = P.X + L.Sun.X * Climb, QY = P.Y + L.Sun.Y * Climb;
								const double CU = QY / 4000.0 + L.AnchorU, CV = QX / 4000.0 + L.AnchorV;
								const double Inside = (AirAt(CU, CV, 0) - 0.5) * 800.0;
								const double Kept = std::clamp((std::min(0.8 * L.Cover, 0.4) / 0.41 - AirAt(CU, CV, 2)) * 255.0, 0.0, 1.0);
								const double Ramp = std::clamp(Inside / 30.0 + 0.5, 0.0, 1.0);
								Lit *= 1.0 - Ramp * Ramp * (3.0 - 2.0 * Ramp) * Kept * (1.0 - Ai.Dark);
							}
							double Swept = 1.0;
							if (Ai.Sheen > 0.0 && (Mat == MatGround || Mat == MatBlades))
							{
								// (a plant's paint only, never bare earth, sand or snow: its green well over its blue; the grass at
								// LAND_FIELD_SHEEN, the game's 0.06, ripe grain, its red well over its green, at 11 of its 6)
								const double SR = std::pow(std::max(0.0, static_cast<double>(T.Albedo[K * 3 + 0])), 1.0 / 2.2);
								const double SG = std::pow(std::max(0.0, static_cast<double>(T.Albedo[K * 3 + 1])), 1.0 / 2.2), SB = std::pow(std::max(0.0, static_cast<double>(T.Albedo[K * 3 + 2])), 1.0 / 2.2);
								const double Plant = std::clamp((SG - SB) / (SG + 0.02) * 5.0 - 1.5, 0.0, 1.0) * (Mat == MatGround ? std::clamp((N.Z - 0.55) * 4.0, 0.0, 1.0) : 1.0);
								const double Ripe = std::clamp((SR / (SG + 0.01) - 0.9) * 3.3, 0.0, 1.0);
								Swept = 1.0 + Plant * Ai.Sheen * (1.0 + Ripe * 5.0 / 6.0) * 2.0 * (AirAt(P.Y / 150.0, P.X / 150.0, 1) - 0.5);
							}
							const double NL = Dot(T.Mat[K] == MatField ? Face : N, L.Sun);
							// Leaves and blades let light through and scatter it: their lit side wraps round, and their shade is lighter.
							double Diffuse = Mat == MatGround ? std::max(0.0, NL) : std::clamp((NL + 0.45) / 1.45, 0.0, 1.0) * (Mat == MatLeaves ? 0.9 : 0.95);
							const double SkyK = Mat == MatGround ? 0.55 + 0.45 * N.Z : 0.7 + 0.3 * N.Z;
							const double BounceK = 0.5 - 0.5 * N.Z;
							// A card of boughs is lit as M_LandBoughs is, the engine's two-sided foliage: its lit side, and through it from
							// behind the sun, strongest toward it, and the sky; nothing through a bare twig, and little through snow.
							const double Toward = std::clamp(Dot(Ray, L.Sun), 0.0, 1.0), Narrow = (Toward * 0.1296 - Toward) * Toward + 1.0;
							const double Behind = std::clamp((0.5 - NL) / 2.25, 0.0, 1.0) * 0.1296 / (Narrow * Narrow);
							const double SkyFront = 0.55 + 0.45 * N.Z, SkyBack = 0.55 - 0.45 * N.Z;
							// (and the engine's sheen on it, of the sky and of the sun: grey, however green the leaf, and most of what is
							// seen of a leaf in the shade; without it here, the Mac's pale blue crowns of 24 December 2026 were not seen)
							const Sheen Gloss = bBough ? SheenOf(N, Ray, L.Sun, LeafGloss()) : Sheen{};
							double Water[3] = { 0.0, 0.0, 0.0 };
							if (Mat == MatWater) WaterAt(L, V, P, Ray, T.Depth[K], W, Lit, Paint, static_cast<float>(T.Whole[K]) / 255.0f, Water);
							for (int C = 0; C < 3; ++C)
							{
								const double A = Paint[C] * Swept;
								if (bBough)
								{
									const double Shut = (T.Bough[K] & Target::Twig) != 0 ? 1.0 : (T.Bough[K] & Target::Snowy) != 0 ? 0.8 : 0.0;
									const double Through = (1.0 - Shut) * 0.6 * (C == 0 ? 0.9 : C == 1 ? 1.0 : 0.45);
									Out[C] = A * (L.SunCol[C] * Lit * (std::max(0.0, NL) + Through * Behind) + L.Sky[C] * (SkyFront + Through * SkyBack)
										+ L.Bounce[C] * (1.0 - SkyFront + Through * (1.0 - SkyBack)))
										+ Gloss.Sky * (L.Sky[C] * Gloss.Up + L.Bounce[C] * (1.0 - Gloss.Up)) + Gloss.Sun * L.SunCol[C] * Lit;
								}
								else if (Mat == MatWater) Out[C] = Water[C];
								else Out[C] = A * (L.SunCol[C] * Diffuse * Lit + L.Sky[C] * SkyK + L.Bounce[C] * BounceK) + Rained.Shine[C];
							}
							if (bHaze)
							{
								const double D = std::sqrt(Dot(P - V.Eye, P - V.Eye));
								const double Keep = std::exp(-L.Beta * D * AirBetween(L, V.Eye.Z, P.Z));
								double Haze[3];
								HazeOf(L, Ray, Haze);
								for (int C = 0; C < 3; ++C) Out[C] = Out[C] * Keep + Haze[C] / L.Exposure * 0.82 * (1.0 - Keep);
							}
						}
						// (what falls over the picture: the drops in the haze's colour along the ray, over what lies behind)
						if (OverCover && (*OverCover)[K] > 0.0f)
						{
							double Haze[3];
							HazeOf(L, V.RayOf(X + 0.5, Y + 0.5), Haze);
							const double Hide = std::clamp(static_cast<double>((*OverCover)[K]), 0.0, 1.0), Add = (*OverLight)[K];
							for (int C = 0; C < 3; ++C) Out[C] = Out[C] * (1.0 - Hide) + Haze[C] / L.Exposure * 0.82 * Add;
						}
						if (L.bGame) GameTone(L, Out);
						for (int C = 0; C < 3; ++C) Lin[K * 3 + C] = static_cast<float>(L.bGame ? Out[C] : Filmic(Out[C] * L.Exposure));
					}
			};
			const int Of = Threads();
			std::vector<std::thread> Pool;
			for (int K = 0; K < Of; ++K) Pool.emplace_back(Work, K, Of);
			for (std::thread& Th : Pool) Th.join();
			const int PW = W / Down, PH = H / Down;
			std::vector<uint8_t> Pic(static_cast<size_t>(PW) * PH * 3);
			for (int Y = 0; Y < PH; ++Y)
				for (int X = 0; X < PW; ++X)
					for (int C = 0; C < 3; ++C)
					{
						double Sum = 0.0;
						for (int B = 0; B < Down; ++B)
							for (int A = 0; A < Down; ++A) Sum += Lin[(static_cast<size_t>(Y * Down + B) * W + X * Down + A) * 3 + C];
						Pic[(static_cast<size_t>(Y) * PW + X) * 3 + C] = static_cast<uint8_t>(std::lround(ToPicture(Sum / (Down * Down))));
					}
			return Pic;
		}

		bool Save(const std::string& Path, int W, int H, const std::vector<uint8_t>& Pic)
		{
			const std::string Ppm = Path + ".ppm";
			FILE* F = std::fopen(Ppm.c_str(), "wb");
			if (!F) return false;
			std::fprintf(F, "P6\n%d %d\n255\n", W, H);
			std::fwrite(Pic.data(), 1, Pic.size(), F);
			std::fclose(F);
			const std::string Cmd = "convert '" + Ppm + "' '" + Path + "' && rm -f '" + Ppm + "'";
			const bool bOk = std::system(Cmd.c_str()) == 0;
			std::printf("  wrote %s (%d x %d)%s\n", Path.c_str(), W, H, bOk ? "" : " FAILED");
			return bOk;
		}

		double Seconds(std::chrono::steady_clock::time_point Since) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - Since).count(); }

		/** One picture: its shadows (a fine map round FineAt, a wide one round WideAt), its draws, painted and saved. */
		bool Picture(const LandField::Ground& G, const Light& L, const View& V, const V3& FineAt, double FineSize, const V3& WideAt, double WideSize, double ClutterReach, bool bHaze, const std::string& Path,
			const Sky* Falling = nullptr)
		{
			const auto T0 = std::chrono::steady_clock::now();
			std::vector<LandField::Placed> Clutter;
			if (ClutterReach > 0.0)
			{
				double X0 = V.Eye.X - ClutterReach, Y0 = V.Eye.Y - ClutterReach, X1 = V.Eye.X + ClutterReach, Y1 = V.Eye.Y + ClutterReach;
				if (GameLevels())
				{
					// (LAND_FIELD_GAME=1: the squares the game holds round the eye, LandCarpet's)
					const double Half = G.BaseOf(LandField::Base::Wheat).bGrass ? LandGrass::LaidTo : LandCarpet::Squares::EyeHalf, Side = LandCarpet::Squares::Side;
					X0 = std::floor((V.Eye.X - Half) / Side) * Side;
					Y0 = std::floor((V.Eye.Y - Half) / Side) * Side;
					X1 = (std::floor((V.Eye.X + Half) / Side) + 1.0) * Side;
					Y1 = (std::floor((V.Eye.Y + Half) / Side) + 1.0) * Side;
				}
				G.Clutter(X0, Y0, X1, Y1, Clutter);
				// (what grew where a shell tore the ground is gone with it, as the game leaves it out: LandBattle's LayClutter)
				if (const Torn* Holes = TornOf(G)) std::erase_if(Clutter, [Holes](const LandField::Placed& One) { return Holes->Holes.Bare(One.X, One.Y); });
			}
			std::vector<Shadow> Maps(FineSize > 0.0 ? 2 : 1);
			size_t ShadowTris = 0;
			for (size_t K = 0; K < Maps.size(); ++K)
			{
				Shadow& S = Maps[K];
				const bool bFine = FineSize > 0.0 && K == 0;
				const double Size = bFine ? FineSize : WideSize;
				const int N = 4096;
				S.V = FromSun(L.Sun, bFine ? FineAt : WideAt, Size, N);
				S.Texel = Size / N;
				S.Soft = bFine ? 2.5 : 1.3;
				S.T.Init(N, N, true);
				Scene Sc;
				Gather(Sc, G, S.V, V.Eye, V.bOrtho ? 1e9 : 700.0, V.bOrtho, Clutter, true);
				Rasterize(S.T, S.V, Sc.Draws, false);
				ShadowTris += Sc.Tris;
			}
			Target T;
			T.Init(V.W, V.H, false);
			Scene Sc;
			BladesNearSeen() = {};
			BladesNearSeen(true) = {};
			Gather(Sc, G, V, V.Eye, V.bOrtho ? 1e9 : 700.0, V.bOrtho, Clutter);
			Rasterize(T, V, Sc.Draws, true);
			std::vector<const Shadow*> Order;
			for (const Shadow& S : Maps) Order.push_back(&S);
			std::vector<float> OverLight, OverCover;
			if (Falling && Falling->Over)
			{
				Lens Ln;
				const V3 Axes[4] = { V.Eye, V.Fwd, V.Right, V.Up };
				double* Into[4] = { Ln.Eye, Ln.Fwd, Ln.Right, Ln.Up };
				for (int A = 0; A < 4; ++A)
				{
					Into[A][0] = Axes[A].X;
					Into[A][1] = Axes[A].Y;
					Into[A][2] = Axes[A].Z;
				}
				Ln.Tan = V.Tan;
				Ln.W = V.W;
				Ln.H = V.H;
				Ln.PixelsAcross = V.W / 2;
				OverLight.assign(static_cast<size_t>(V.W) * V.H, 0.0f);
				OverCover.assign(static_cast<size_t>(V.W) * V.H, 0.0f);
				Falling->Over(Ln, T.Depth, OverLight, OverCover);
			}
			const std::vector<uint8_t> Pic = Shade(T, V, L, Order, bHaze, 2, OverCover.empty() ? nullptr : &OverLight, OverCover.empty() ? nullptr : &OverCover);
			std::printf("  %zu draws, %.1f million triangles (%.1f million in the shadows), %zu clutter things, painted in %.1f s\n", Sc.Draws.size(), Sc.Tris / 1e6, ShadowTris / 1e6, Clutter.size(), Seconds(T0));
			if (BladesNear() && !V.bOrtho)
			{
				const BladesNearTally& Seen = BladesNearSeen();
				const BladesNearTally& Corn = BladesNearSeen(true);
				std::printf("  blades near (LAND_FIELD_BLADES_NEAR): %lld patches of rice whole and %lld lean in the picture, %lld triangles for the %lld they were\n", Seen.Whole, Seen.Lean, Seen.Tris, Seen.WereTris);
				std::printf("  blades near (LAND_FIELD_BLADES_NEAR): %lld bundles of corn whole and %lld lean in the picture, %lld triangles for the %lld they were\n", Corn.Whole, Corn.Lean, Corn.Tris, Corn.WereTris);
			}
			if (const BladesNearTally& Beet = LeavesNearSeen(); Beet.Whole + Beet.Lean > 0)
			{
				std::printf("  leaves near (LAND_FIELD_LEAVES_NEAR): %lld rows of beet whole and %lld flat in the picture, %lld triangles for the %lld they were\n", Beet.Whole, Beet.Lean, Beet.Tris, Beet.WereTris);
			}
			return Save(Path, V.W / 2, V.H / 2, Pic);
		}

		/**
		 * The soldier's place: in a field south of the village, a couple of metres off a hedgerow's bank that runs toward
		 * the village, with the field open ahead some 70 to 150 m to the next hedge. He looks along the bank, turned a
		 * little out into the field, so the bank runs away from him down one side of the picture. Found from the ground.
		 */
		bool FindEye(const LandField::Ground& G, const LandField::Field& F, V3& Eye, double& Yaw)
		{
			const double TX = F.bTown ? F.TownX : 0.5 * F.Width(), TY = F.bTown ? F.TownY : F.Depth();
			double Best = -1e9;
			for (const LandField::HedgeLine& H : G.Hedges())
			{
				if (H.Kind > 1) continue;
				for (size_t K = 2; K + 2 < H.Points.size(); K += 2)
				{
					const double MX = H.Points[K].first, MY = H.Points[K].second;
					const double DX = H.Points[K + 2].first - H.Points[K - 2].first, DY = H.Points[K + 2].second - H.Points[K - 2].second, DL = std::hypot(DX, DY);
					const double ToX = TX - MX, ToY = TY - MY, ToL = std::hypot(ToX, ToY);
					if (DL < 1e-6 || ToL < 350.0 || ToL > 700.0 || MY > TY - 250.0) continue;
					const double Along = (DX * ToX + DY * ToY) / (DL * ToL);
					if (std::fabs(Along) < 0.9) continue;
					for (int Side = -1; Side <= 1; Side += 2)
					{
						const double EX = MX - DY / DL * Side * 2.6, EY = MY + DX / DL * Side * 2.6;
						const LandField::Surface At = G.At(EX, EY);
						if (At.What != LandField::Drawn::Crop && At.What != LandField::Drawn::Pasture) continue;
						// Along the bank toward the village, turned 11 degrees away from it into the field.
						const double Way = Along > 0.0 ? 1.0 : -1.0;
						const double Look = std::atan2(DY * Way, DX * Way) + Side * Way * 11.0 * Pi / 180.0;
						const double LX = std::cos(Look), LY = std::sin(Look);
						// How far the field runs on ahead.
						double Open = 0.0;
						for (double S = 2.0; S < 220.0; S += 2.0)
						{
							const LandField::Surface Q = G.At(EX + LX * S, EY + LY * S);
							if (Q.What != At.What || Q.Z > At.Z + 0.6) break;
							Open = S;
						}
						const double Score = -std::fabs(Open - 110.0) + (At.What == LandField::Drawn::Crop ? 15.0 : 0.0) - 0.02 * std::fabs(ToL - 500.0);
						if (Score > Best)
						{
							Best = Score;
							Eye = { EX, EY, At.Z + 1.7 };
							Yaw = Look;
						}
					}
				}
			}
			return Best > -1e8;
		}
	}

	bool Paint(const LandField::Ground& G, const LandField::Field& F, const Sky& Sk, const std::string& Key, const std::string& Dir)
	{
		for (int K = 0; K < 256; ++K) LinearOf[K] = static_cast<float>(Linear(K));
		Light Lamp = Morning(Sk);
		GameDay(Lamp, G, F, Sk);
		{
			const double MidX = 0.5 * F.Width(), MidY = 0.5 * F.Depth(), MidZ = G.At(MidX, MidY).Z;
			const double Climb = (Lamp.Base - MidZ) / std::max(Lamp.Sun.Z, 0.15);
			const double UX = MidX + Lamp.Sun.X * Climb, UY = MidY + Lamp.Sun.Y * Climb;
			Lamp.Floor = MidZ;
			Lamp.AnchorU = 0.5 - (UY / 4000.0 - std::floor(UY / 4000.0));
			Lamp.AnchorV = 0.5 - (UX / 4000.0 - std::floor(UX / 4000.0));
		}
		const Light L = Lamp;
		bool bOk = true;
		bSteppeDrawn = F.Steppe.bOn;
		RiverOf().Load(G.MapRiver(), G.SnowLying());
		if (GroundSurface().bOn)
		{
			const auto T0 = std::chrono::steady_clock::now();
			LandField::Ground::FieldMap Fields = G.MapFields();
			const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count();
			UnpaintedTiles().clear();
			if (!Fields.Px.empty()) std::printf("  the fields' map: %d x %d in %.0f ms\n", Fields.W, Fields.H, Took);
			GroundSurface().LayRows(std::move(Fields));
			// (rain on it: as LandBattle's SoakGround hands it in, the haze's colour at the skyline and a darker one overhead)
			if (F.Rain > 0.0)
			{
				double Haze[3];
				HazeOf(L, { 0.0, 1.0, 0.0 }, Haze);
				const auto Of = [&](int C, double By) { return static_cast<float>(Haze[C] / L.Exposure * 0.82 * By); };
				GroundSurface().Rain = { static_cast<float>(F.Rain), static_cast<float>(std::clamp((F.Rain - 0.55) / 0.45, 0.0, 1.0)), 3.7f, 1.0f };
				GroundSurface().SkyLow = { Of(0, 1.0), Of(1, 1.0), Of(2, 1.0), 5.0f };
				GroundSurface().SkyHigh = { Of(0, 0.85), Of(1, 0.87), Of(2, 0.90), 1.0f };
			}
		}
		const double TX = F.bTown ? F.TownX : 0.5 * F.Width(), TY = F.bTown ? F.TownY : F.Depth();
		const int W = 3200, H = 1800;
		// (a) A soldier's eye in a hedged field, the bank close at one side, looking toward the village.
		{
			V3 Eye;
			double Yaw = 0.5 * Pi;
			if (!FindEye(G, F, Eye, Yaw)) Eye = { TX, TY - 500.0, G.At(TX, TY - 500.0).Z + 1.7 };
			if (const char* E = std::getenv("LAND_FIELD_EYE"))
			{
				double X, Y, A, Up = 1.7;
				const int Got = std::sscanf(E, "%lf %lf %lf %lf", &X, &Y, &A, &Up);
				if (Got >= 3)
				{
					if (Got < 4) Up = 1.7;
					// How far the ground runs on ahead of a place, before a building or a bank stops it.
					const double LX = std::cos(A * Pi / 180.0), LY = std::sin(A * Pi / 180.0);
					auto Ahead = [&G, LX, LY](double QX, double QY) {
						const LandField::Surface Here = G.At(QX, QY);
						double Open = 0.0;
						for (double S = 2.0; S < 300.0; S += 2.0)
						{
							const LandField::Surface Q = G.At(QX + LX * S, QY + LY * S);
							if (Q.What == LandField::Drawn::Floor || Q.Z > Here.Z + 1.2) break;
							Open = S;
						}
						return Open;
					};
					// (a place asked for inside a building, or hard up against one, as a city's streets make easy to hit:
					// the nearest place within 60 m with a street's run ahead of it, so the picture is not a wall)
					if (G.At(X, Y).What == LandField::Drawn::Floor || Ahead(X, Y) < 25.0)
					{
						double Best = Ahead(X, Y) - 0.0, BX = X, BY = Y;
						for (double R = 3.0; R <= 60.0; R += 3.0)
							for (int K = 0; K < 48; ++K)
							{
								const double Th = 2.0 * Pi * K / 48.0;
								const double QX = X + R * std::cos(Th), QY = Y + R * std::sin(Th);
								const LandField::Surface Q = G.At(QX, QY);
								if (Q.What == LandField::Drawn::Floor || Q.What == LandField::Drawn::Water) continue;
								const double Score = Ahead(QX, QY) - 0.35 * R;
								if (Score > Best) { Best = Score; BX = QX; BY = QY; }
							}
						if (BX != X || BY != Y)
						{
							std::printf("  the eye asked for at %.0f, %.0f had no view: moved %.0f m to %.0f, %.0f, where the ground runs %.0f m ahead\n",
								X, Y, std::hypot(BX - X, BY - Y), BX, BY, Ahead(BX, BY));
							X = BX;
							Y = BY;
						}
					}
					Eye = { X, Y, G.At(X, Y).Z + Up };
					Yaw = A * Pi / 180.0;
				}
			}
			std::printf("  eye at %.0f, %.0f, %.1f m up, looking %.0f degrees from north\n", Eye.X, Eye.Y, Eye.Z - G.At(Eye.X, Eye.Y).Z, std::fmod(450.0 - Yaw * 180.0 / Pi, 360.0));
			const View V = Looking(Eye, Yaw, -2.0 * Pi / 180.0, 62.0, W, H);
			const V3 Ahead{ std::cos(Yaw), std::sin(Yaw), 0.0 };
			bOk &= Picture(G, L, V, Eye + Ahead * 45.0, 120.0, Eye + Ahead * 520.0, 1400.0, 70.0, true, Dir + "/" + Key + "-field-eye.png", &Sk);
		}
		// (b) 30 m up over the bocage, south of the village, looking toward it.
		{
			const double EX = TX + 140.0, EY = TY - 560.0;
			const V3 Eye{ EX, EY, G.At(EX, EY).Z + 30.0 };
			const double Yaw = std::atan2(TY - EY, TX - EX);
			const View V = Looking(Eye, Yaw, -9.0 * Pi / 180.0, 60.0, W, H);
			const V3 Ahead{ std::cos(Yaw), std::sin(Yaw), 0.0 };
			bOk &= Picture(G, L, V, Eye + Ahead * 150.0 - V3{ 0, 0, 30.0 }, 320.0, Eye + Ahead * 800.0, 2000.0, 70.0, true, Dir + "/" + Key + "-field-oblique.png", &Sk);
		}
		// (c) The whole field and its band from straight above, north up.
		{
			const double X0 = -250.0, Y0 = -250.0, X1 = F.Width() + 250.0, Y1 = F.Depth() + 250.0;
			View V;
			V.bOrtho = true;
			V.Fwd = { 0, 0, -1 };
			V.Right = { 1, 0, 0 };
			V.Up = { 0, 1, 0 };
			V.Eye = { 0.5 * (X0 + X1), 0.5 * (Y0 + Y1), 3000.0 };
			V.Half = 0.5 * (X1 - X0);
			V.W = 3200;
			V.H = static_cast<int>(std::lround(3200.0 * (Y1 - Y0) / (X1 - X0) / 2.0)) * 2;
			bOk &= Picture(G, L, V, V3{}, 0.0, { V.Eye.X, V.Eye.Y, 0.0 }, std::max(X1 - X0, Y1 - Y0) + 200.0, 0.0, false, Dir + "/" + Key + "-field-map.png");
		}
		return bOk;
	}
}
