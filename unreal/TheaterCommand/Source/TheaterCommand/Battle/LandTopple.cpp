#include "Battle/LandTopple.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace LandTopple
{
	namespace
	{
		using LandField::Base;
		using LandField::BaseMesh;

		constexpr double Pi = 3.14159265358979323846;
		constexpr double Gravity = 9.81;
		/** A hull is swept again once it has moved this far, in steps no longer than StepLong; a move longer than Jump is
		 * a vehicle placed anew. */
		constexpr double MoveLeast = 0.25, StepLong = 0.5, Jump = 8.0;
		/** How far ahead of her bow a bush, a trunk and a bank give, metres: the push goes before her, and the scene takes
		 * a frame or three to change a standing copy for a falling one. */
		constexpr double LeadBush = 0.6, LeadTrunk = 0.2, LeadBank = 0.4;
		/** A bank she drives along, not through: the least sine of the angle between her way and its line (some 17
		 * degrees). */
		constexpr double CrossLeast = 0.3;
		/** The least rise that is torn: a tank rolls over less. */
		constexpr double RiseLeast = 0.3;
		/** The big trees: a man's chest, where a trunk is measured; what a vehicle pushes over (PushesOver); and how far into
		 * a trunk too thick for her a hull has come, of its radius and at least, before it goes over all the same (the
		 * drill's FELLS: she is let through one only where there is no way round). */
		constexpr double Chest = 1.3, PushTracks = 0.15, PushSize = 17.0, PushLeast = 0.6, PushMost = 1.15, PushWheels = 0.05;
		constexpr double FellsShare = 0.6, FellsLeast = 0.25;
		/** A tree is pushed this far over by her bow before its own weight takes it (radians), and how fast its fall is
		 * against a bare falling rod's: its leaves hold it back in the air. */
		constexpr double Pushed = 0.27, FallShare = 0.65;

		/** How high a fallen tree's crown holds its trunk off the ground, as a share of the crown's own round: the boughs
		 * under it broken and pressed in. */
		constexpr double CrownLies = 0.32;

		/** A thing's own draw from 0 to 1, the same every run. */
		double Draw(Base Kind, uint32_t Index, uint32_t Salt)
		{
			uint32_t H = (static_cast<uint32_t>(Kind) + 1u) * 0x9E3779B1u ^ (Index + 1u) * 0x85EBCA77u ^ Salt * 0xC2B2AE3Du;
			H ^= H >> 15;
			H *= 0x2C1B3C6Du;
			H ^= H >> 12;
			H *= 0x297A2D39u;
			H ^= H >> 15;
			return static_cast<double>(H) / 4294967296.0;
		}

		double Smooth(double S)
		{
			S = std::clamp(S, 0.0, 1.0);
			return S * S * (3.0 - 2.0 * S);
		}

		bool Has(const std::string& Name, const char* Word) { return Name.find(Word) != std::string::npos; }

		/** The trunk's radius near its foot as built: the widest of the solid mesh's points from a hand's to a knee's
		 * height, the outermost tenth of them left out (a sprout, a root's flare); Else where it has none there. */
		double TrunkOf(const LandField::Mesh& M, double High, double Else)
		{
			std::vector<double> Out;
			for (size_t K = 0; K + 2 < M.Positions.size(); K += 3)
			{
				if (M.Positions[K + 2] >= 0.1f && M.Positions[K + 2] <= std::max(0.9, 0.12 * High))
				{
					Out.push_back(std::hypot(static_cast<double>(M.Positions[K]), static_cast<double>(M.Positions[K + 1])));
				}
			}
			if (Out.size() < 3)
			{
				return Else;
			}
			const size_t At = (Out.size() - 1) * 9 / 10;
			std::nth_element(Out.begin(), Out.begin() + static_cast<std::ptrdiff_t>(At), Out.end());
			return std::clamp(Out[At], 0.6 * Else, 1.6 * Else);
		}

		/** A trunk's radius at a height of its mesh: half the middle of its two widths where the level cuts its solid near
		 * mesh, boughs further out than a trunk is thick left out; 0 where nothing is cut. */
		double WideAt(const LandField::Mesh& M, double Z, double Out)
		{
			double Lx = 1e9, Hx = -1e9, Ly = 1e9, Hy = -1e9;
			for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3)
			{
				for (size_t E = 0; E < 3; ++E)
				{
					const float* A = &M.Positions[3 * static_cast<size_t>(M.Triangles[T + E])];
					const float* B = &M.Positions[3 * static_cast<size_t>(M.Triangles[T + (E + 1) % 3])];
					const double Az = A[2], Bz = B[2];
					if ((Az - Z) * (Bz - Z) >= 0.0)
					{
						continue;
					}
					const double F = (Z - Az) / (Bz - Az), X = A[0] + F * (B[0] - A[0]), Y = A[1] + F * (B[1] - A[1]);
					if (X * X + Y * Y > Out * Out)
					{
						continue;
					}
					Lx = std::min(Lx, X);
					Hx = std::max(Hx, X);
					Ly = std::min(Ly, Y);
					Hy = std::max(Hy, Y);
				}
			}
			return Hx > Lx ? 0.25 * (Hx - Lx + Hy - Ly) : 0.0;
		}

		void Ways(const BaseMesh& M, double& Out0, double& Out1)
		{
			Out0 = 0.0;
			Out1 = 0.0;
			for (size_t K = 0; K + 2 < M.Near.Positions.size(); K += 3)
			{
				Out0 = std::min(Out0, static_cast<double>(M.Near.Positions[K]));
				Out1 = std::max(Out1, static_cast<double>(M.Near.Positions[K]));
			}
		}

		How HowOf(Base B, const BaseMesh& M)
		{
			switch (B)
			{
			case Base::ShrubA:
			case Base::ShrubB:
			case Base::ShrubC:
			case Base::Bramble:
			case Base::Haycock: return How::Bush;
			case Base::Oak:
			case Base::Elm:
			case Base::Ash:
			case Base::Beech:
			case Base::Pollard:
			case Base::Apple:
			case Base::Birch: return How::Tree;
			case Base::Gate:
			case Base::Wattle: return How::Fence;
			case Base::Pole: return How::Pole;
			default: break;
			}
			if (static_cast<int>(B) < static_cast<int>(Base::Kit0) || static_cast<int>(B) > static_cast<int>(Base::Kit63))
			{
				return How::Stays;
			}
			// (a region's kit: by the name its region gives the slot, then by how it is painted. Some of the jungle's slots
			// are named for the file they were laid in, "Boulder", and are thickets built whole: leaves, so bushes)
			const std::string& Name = M.Name;
			for (const char* Word : { "Stump", "Stack", "Grave", "Bund", "Ridge", "House", "Tower", "Wall", "Wreck", "Outcrop", "Stones", "Sangar", "Yurt", "Ovoo", "Sweep", "Chimney", "Hedgehog", "Barricade", "Strike" })
			{
				if (Has(Name, Word))
				{
					return How::Stays;
				}
			}
			if (M.Class == BaseMesh::Draw::House)
			{
				return How::Stays;
			}
			// (an island's palm with its top shot off is no tree to the far draw, but a trunk of nine metres all the same)
			if (M.bTree || M.Class == BaseMesh::Draw::Tree || Has(Name, "Tree") || Has(Name, "Palm"))
			{
				return How::Tree;
			}
			if (Has(Name, "Pole") || Has(Name, "Lamp"))
			{
				return How::Pole;
			}
			if (Has(Name, "Fence") || Has(Name, "Post") || Has(Name, "GardenHut"))
			{
				return How::Fence;
			}
			if (Has(Name, "Stook") || Has(Name, "Shock") || Has(Name, "Thorn") || Has(Name, "Shrub"))
			{
				return How::Bush;
			}
			// (what is painted as leaves: a thicket is a bush, and the jungle's edge, its creepers hung sixteen metres down
			// from the last trees, comes down whole as a tree does)
			return M.Paint == 0 ? How::Stays : M.Height <= 7.0f ? How::Bush : M.Paint == 1 ? How::Tree : How::Stays;
		}

		/** A tree's lean by its own weight Since the push let go of it, from Pushed at Rate (radians a life second): a rod
		 * falling about its foot. The same steps every time, the last one part of a step, so it moves evenly. */
		double DropBy(double Since, double High, double Pushed0, double Rate)
		{
			const double K = FallShare * 1.5 * Gravity / std::max(1.0, High);
			constexpr double Dt = 0.02;
			double A = Pushed0, W = Rate;
			while (Since > 0.0 && A < 2.6)
			{
				const double D = std::min(Dt, Since);
				A += W * D;
				W += K * std::sin(A) * Dt;
				Since -= Dt;
			}
			return A;
		}
		/** How far a tree is pushed before it goes by itself, and how fast it is going then. */
		double PushedTo(const Fall& F) { return std::min(Pushed, 0.45 * F.Rest); }
		double PushRate(const Fall& F)
		{
			return std::min(1.8 * PushedTo(F) / std::max(0.05, F.Push), 0.55 * std::sqrt(8.0 / std::max(2.0, F.High)));
		}

		/** The rock after it lands: up a little and down again, dying. */
		double Rocks(const Fall& F, double T)
		{
			if (T >= F.Still)
			{
				return 0.0;
			}
			const double U = (T - F.Down) / std::max(0.05, F.Still - F.Down);
			return std::fabs(std::sin(2.0 * Pi * U)) * (1.0 - U) * (1.0 - U);
		}

		/** How far over it is, Life seconds after it was struck. */
		double Leans(const Fall& F, double T)
		{
			if (T <= 0.0)
			{
				return 0.0;
			}
			if (F.Goes == How::Tree || F.Goes == How::Pole)
			{
				if (T >= F.Down)
				{
					return F.Rest - 0.07 * Rocks(F, T);
				}
				const double To = PushedTo(F), Rate = PushRate(F);
				if (T < F.Push)
				{
					const double U = T / F.Push;
					return To * U * U * (3.0 - 2.0 * U) + Rate * F.Push * U * U * (U - 1.0);
				}
				return std::min(F.Rest, DropBy(T - F.Push, F.High, To, Rate));
			}
			if (T >= F.Down)
			{
				return F.Rest - (F.bLeans ? 0.12 : 0.05) * Rocks(F, T);
			}
			const double U = T / F.Down;
			return F.Rest * U * U * (2.0 - U);
		}

		/** The turn that takes the mesh's axes to the field's: about itself by Yaw, then the whole tilted toward Dir. */
		void Turn(const Pose& P, const double In[3], double Out[3])
		{
			const double Cy = std::cos(P.Yaw), Sy = std::sin(P.Yaw);
			const double X = In[0] * Cy - In[1] * Sy, Y = In[0] * Sy + In[1] * Cy, Z = In[2];
			// (about the level axis square to Dir: what stood up goes toward Dir, what lay toward Dir goes down)
			const double Ct = std::cos(P.Tilt), St = std::sin(P.Tilt);
			const double Along = X * P.DirX + Y * P.DirY, Off = -X * P.DirY + Y * P.DirX;
			const double A = Along * Ct + Z * St;
			Out[0] = A * P.DirX - Off * P.DirY;
			Out[1] = A * P.DirY + Off * P.DirX;
			Out[2] = Z * Ct - Along * St;
		}
	}

	void Pose::Point(const float* Local, double Out[3]) const
	{
		const double In[3] = { Local[0] * ScaleX, Local[1] * ScaleY, Local[2] * ScaleZ };
		Turn(*this, In, Out);
		Out[0] += X;
		Out[1] += Y;
		Out[2] += Z;
	}

	void Pose::Way(const float* Local, double Out[3]) const
	{
		const double In[3] = { Local[0] / std::max(1e-3, ScaleX), Local[1] / std::max(1e-3, ScaleY), Local[2] / std::max(1e-3, ScaleZ) };
		Turn(*this, In, Out);
		const double L = std::max(1e-9, std::sqrt(Out[0] * Out[0] + Out[1] * Out[1] + Out[2] * Out[2]));
		for (int A = 0; A < 3; ++A)
		{
			Out[A] /= L;
		}
	}

	Make MakeOf(Base B, const BaseMesh& M)
	{
		Make Out;
		// (a hedge shrub in winter has no near mesh left, its solid leaves all gone, only the twigs on its cards)
		if (M.Near.Empty() && M.Cards.Empty() && M.Sprigs.Empty())
		{
			return Out;
		}
		Out.Goes = HowOf(B, M);
		Out.High = std::max(0.2, static_cast<double>(M.Height));
		Out.Round = std::max(0.1, static_cast<double>(M.Radius));
		if (Out.Goes == How::Tree)
		{
			// (the crown's middle and round as the sight takes them: LandSight's own shares)
			double Mid = M.bSight ? M.SightMid : 0.66, Across = M.bSight ? M.SightAcross : 0.85, Trunk = M.bSight ? M.SightTrunk : 0.35;
			switch (B)
			{
			case Base::Pollard: Mid = 0.75; Trunk = 0.4; break;
			case Base::Apple: Mid = 0.65; Trunk = 0.15; break;
			case Base::Birch: Mid = 0.62; Across = 0.7; Trunk = 0.15; break;
			default: break;
			}
			Out.Trunk = std::clamp(TrunkOf(M.Near, Out.High, std::clamp(Trunk, 0.12, 1.3)), 0.08, 1.6);
			Out.CrownAt = Mid * Out.High;
			Out.CrownRound = Across * Out.Round;
			// (never thicker than below: where the first boughs leave it a cut takes them in)
			double Below = Out.Trunk;
			for (size_t K = 0; K < Out.Up.size(); ++K)
			{
				const double Wide = WideAt(M.Near, 0.5 * static_cast<double>(K + 1), std::max(0.5, 2.0 * Out.Trunk));
				Below = Wide > 0.0 ? std::min(Below, Wide) : Below;
				Out.Up[K] = static_cast<float>(Below);
			}
			// (a clump of bamboo is many thin canes: any vehicle goes through it)
			if (Has(M.Name, "Bamboo"))
			{
				Out.Up.fill(0.04f);
			}
		}
		else if (Out.Goes == How::Pole)
		{
			Out.Trunk = std::clamp(TrunkOf(M.Near, Out.High, 0.14), 0.08, 0.3);
			Out.CrownAt = Out.High;
			for (size_t K = 0; K + 2 < M.Near.Positions.size(); K += 3)
			{
				const double X = M.Near.Positions[K], Y = M.Near.Positions[K + 1], To = std::hypot(X, Y);
				if (To > 0.6 * Out.High && To > Out.Wires)
				{
					Out.Wires = To;
					Out.WiresAt = std::atan2(Y, X);
				}
			}
		}
		else if (Out.Goes == How::Fence)
		{
			Ways(M, Out.Along0, Out.Along1);
		}
		return Out;
	}

	double Make::ChestOf(double Scale, double ScaleZ) const
	{
		if (Goes != How::Tree)
		{
			return Trunk * Scale;
		}
		const double At = std::clamp(Chest / std::max(0.05, ScaleZ) / 0.5 - 1.0, 0.0, static_cast<double>(Up.size() - 1));
		const size_t K = std::min(static_cast<size_t>(At), Up.size() - 2);
		const double U = At - static_cast<double>(K);
		return Scale * (Up[K] + U * (Up[K + 1] - Up[K]));
	}

	double PushesOver(bool bTracks, double Long, double Wide)
	{
		return bTracks ? PushTracks * std::clamp(std::sqrt(std::max(0.0, Long * Wide) / PushSize), PushLeast, PushMost) : PushWheels;
	}

	void TrunksOf(const LandField::Ground& G, double Width, double Depth, double Beyond, std::vector<Trunk>& Out)
	{
		Out.clear();
		for (int B = 0; B <= static_cast<int>(Base::Haycock); ++B)
		{
			const Base Kind = static_cast<Base>(B);
			const std::vector<LandField::Placed>& Them = G.Instances(Kind);
			if (Them.empty())
			{
				continue;
			}
			const Make M = MakeOf(Kind, G.BaseOf(Kind));
			if (M.Goes != How::Tree)
			{
				continue;
			}
			for (const LandField::Placed& P : Them)
			{
				if (P.X >= -Beyond && P.Y >= -Beyond && P.X <= Width + Beyond && P.Y <= Depth + Beyond)
				{
					Out.push_back({ P.X, P.Y, M.Trunk * P.Scale, M.ChestOf(P.Scale, P.ScaleZ) });
				}
			}
		}
	}

	Pose PoseAt(const Fall& F, double T, double Life)
	{
		const double Since = (T - F.T0) * Life;
		Pose P;
		P.DirX = F.DirX;
		P.DirY = F.DirY;
		P.Yaw = F.Yaw;
		P.X = F.X;
		P.Y = F.Y;
		P.Z = F.Z;
		P.ScaleX = F.Scale;
		P.ScaleY = F.Scale;
		P.ScaleZ = F.ScaleZ;
		if (!(Since > 0.0))
		{
			return P;
		}
		P.Tilt = Leans(F, Since);
		// (its foot shoved while she pushes it, a little after; the earth from under it gone at once where a bank was torn)
		const double Slid = Smooth(Since / std::max(0.05, 1.3 * F.Push)), Sunk = Smooth(Since / std::clamp(F.Down, 0.1, 0.5));
		P.X += F.SlideX * Slid;
		P.Y += F.SlideY * Slid;
		P.Yaw += F.Spin * Slid;
		const double Over = std::clamp(P.Tilt / std::max(0.1, F.Rest), 0.0, 1.0);
		P.Z += (F.ZDown - F.Z) * Sunk;
		if (F.Goes == How::Tree)
		{
			// (its foot lifts as its plate of roots turns up on edge)
			P.Z += 0.55 * F.Plate * std::sin(std::min(P.Tilt, 0.5 * Pi));
		}
		else if (F.Goes == How::Pole)
		{
			P.Z += F.Trunk * Over;
		}
		else
		{
			const double Pressed = Smooth((Since / std::max(0.05, F.Down) - 0.25) / 0.75);
			P.ScaleX *= 1.0 + (F.DownX - 1.0) * Pressed;
			P.ScaleY *= 1.0 + (F.DownY - 1.0) * Pressed;
			P.ScaleZ *= 1.0 + (F.DownZ - 1.0) * Pressed;
		}
		return P;
	}

	bool StillAt(const Fall& F, double T, double Life)
	{
		return (T - F.T0) * Life >= std::max(F.Still, 1.3 * F.Push);
	}

	Pose PlateAt(const Fall& F, double T, double Life)
	{
		Pose P = PoseAt(F, T, Life);
		P.ScaleX = P.ScaleY = P.ScaleZ = std::max(1e-3, F.Plate);
		return P;
	}

	void PlateMesh(LandField::Mesh& Out, LandField::Rgb8 Soil)
	{
		Out = LandField::Mesh();
		auto Tone = [Soil](double Shade)
		{
			auto One = [Shade](uint8_t V) { return static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(V * Shade)), 0, 255)); };
			return LandField::Rgb8{ One(Soil.R), One(Soil.G), One(Soil.B) };
		};
		auto Put = [&Out](double X, double Y, double Z, double Nx, double Ny, double Nz, LandField::Rgb8 C)
		{
			const double L = std::max(1e-9, std::sqrt(Nx * Nx + Ny * Ny + Nz * Nz));
			Out.Positions.insert(Out.Positions.end(), { static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Z) });
			Out.Normals.insert(Out.Normals.end(), { static_cast<float>(Nx / L), static_cast<float>(Ny / L), static_cast<float>(Nz / L) });
			Out.Colours.push_back(C);
			return static_cast<uint32_t>(Out.Colours.size() - 1);
		};
		// (corners so that (B - A) x (C - A) points out, as the field's own meshes)
		auto Tri = [&Out](uint32_t A, uint32_t B, uint32_t C) { Out.Triangles.insert(Out.Triangles.end(), { A, B, C }); };
		constexpr int Sides = 13;
		double Rim[Sides], Low[Sides];
		for (int K = 0; K < Sides; ++K)
		{
			Rim[K] = 0.78 + 0.34 * Draw(Base::Oak, static_cast<uint32_t>(K), 91);
			Low[K] = -0.12 - 0.12 * Draw(Base::Oak, static_cast<uint32_t>(K), 92);
		}
		auto At = [&](int K, double R, double Z, double Nz, double Shade)
		{
			const double A = 2.0 * Pi * K / Sides, C = std::cos(A), S = std::sin(A);
			return Put(C * R, S * R, Z, C * (Nz > 0.0 ? 0.25 : 0.55), S * (Nz > 0.0 ? 0.25 : 0.55), Nz, Tone(Shade));
		};
		// Its top (the turf and the leaf mould it stood in, just under the ground while it stands), then its torn
		// underside, bellied out below the trunk.
		const uint32_t Top = Put(0.0, 0.0, -0.05, 0.0, 0.0, 1.0, Tone(0.92));
		const uint32_t Under = Put(0.0, 0.0, -0.5, 0.0, 0.0, -1.0, Tone(0.7));
		uint32_t A0 = 0, B0 = 0, C0 = 0, D0 = 0, Ap = 0, Bp = 0, Cp = 0, Dp = 0;
		for (int K = 0; K <= Sides; ++K)
		{
			const int J = K % Sides;
			const double Rough = 0.85 + 0.3 * Draw(Base::Oak, static_cast<uint32_t>(J), 93);
			uint32_t A = 0, B = 0, C = 0, D = 0;
			if (K < Sides)
			{
				A = At(J, Rim[J], -0.05, 1.0, 0.95 * Rough);
				B = At(J, Rim[J], -0.05 + 0.3 * Low[J], -0.35, 0.8 * Rough);
				C = At(J, 0.92 * Rim[J], Low[J] - 0.05, -0.7, 0.72 * Rough);
				D = At(J, 0.52 * Rim[J], -0.4 - 0.12 * Draw(Base::Oak, static_cast<uint32_t>(J), 94), -1.0, 0.62 * Rough);
			}
			else
			{
				A = A0;
				B = B0;
				C = C0;
				D = D0;
			}
			if (K == 0)
			{
				A0 = A;
				B0 = B;
				C0 = C;
				D0 = D;
			}
			else
			{
				Tri(Top, Ap, A);
				Tri(Bp, Cp, C);
				Tri(Bp, C, B);
				Tri(Ap, Bp, B);
				Tri(Ap, B, A);
				Tri(Cp, Dp, D);
				Tri(Cp, D, C);
				Tri(Under, D, Dp);
			}
			Ap = A;
			Bp = B;
			Cp = C;
			Dp = D;
		}
		// The broken roots standing out of its edge and its underside: thin three-sided spikes, paler where they broke.
		for (int K = 0; K < 11; ++K)
		{
			const uint32_t N = static_cast<uint32_t>(K);
			const double A = 2.0 * Pi * (K + 0.7 * Draw(Base::Elm, N, 95)) / 11.0;
			const double C = std::cos(A), S = std::sin(A), From = 0.45 + 0.4 * Draw(Base::Elm, N, 96), Long = 0.35 + 0.5 * Draw(Base::Elm, N, 97);
			const double Down = 0.2 + 0.7 * Draw(Base::Elm, N, 98), Thick = 0.035 + 0.04 * Draw(Base::Elm, N, 99);
			const double Bx = C * From, By = S * From, Bz = -0.18 - 0.2 * (1.0 - From);
			const double Tx = C * (From + Long), Ty = S * (From + Long), Tz = Bz - Down * Long;
			const LandField::Rgb8 Bark = Tone(1.05), Torn = Tone(1.5);
			const double Corner[3][3] = { { -S * Thick, C * Thick, 0.0 }, { S * Thick, -C * Thick, 0.0 }, { 0.0, 0.0, -1.7 * Thick } };
			for (int E = 0; E < 3; ++E)
			{
				const double* P = Corner[E];
				const double* Q = Corner[(E + 1) % 3];
				const double Mx = P[0] + Q[0], My = P[1] + Q[1], Mz = P[2] + Q[2] + (E == 0 ? Thick : 0.0);
				const uint32_t I0 = Put(Bx + P[0], By + P[1], Bz + P[2], Mx, My, Mz, Bark), I1 = Put(Bx + Q[0], By + Q[1], Bz + Q[2], Mx, My, Mz, Bark);
				const uint32_t I2 = Put(Tx, Ty, Tz, Mx, My, Mz, Torn);
				const float* PA = &Out.Positions[I0 * 3];
				const float* PB = &Out.Positions[I1 * 3];
				const float* PC = &Out.Positions[I2 * 3];
				const double Ux = PB[0] - PA[0], Uy = PB[1] - PA[1], Uz = PB[2] - PA[2], Vx = PC[0] - PA[0], Vy = PC[1] - PA[1], Vz = PC[2] - PA[2];
				const double Dot = (Uy * Vz - Uz * Vy) * Mx + (Uz * Vx - Ux * Vz) * My + (Ux * Vy - Uy * Vx) * Mz;
				if (Dot >= 0.0)
				{
					Tri(I0, I1, I2);
				}
				else
				{
					Tri(I0, I2, I1);
				}
			}
		}
	}

	// ====================================================================== the field's things

	void Field::Clear()
	{
		Laid = nullptr;
		Makes.clear();
		Kept.clear();
		First.clear();
		Order.clear();
		Cols = Rows = 0;
		MostReach = 0.0;
		Lasts.clear();
		FallList.clear();
		GapList.clear();
		Falling.clear();
		Refused.clear();
	}

	void Field::Begin(const LandField::Ground& G, double Life)
	{
		Clear();
		Laid = &G;
		LifeRate = std::clamp(Life, 0.1, 10.0);
		const int Kinds = static_cast<int>(Base::Haycock) + 1; // (the clutter after it grows round the eye, and is not kept)
		Makes.resize(static_cast<size_t>(Kinds));
		double Xa = 1e30, Ya = 1e30, Xb = -1e30, Yb = -1e30;
		for (int B = 0; B < Kinds; ++B)
		{
			const Base Kind = static_cast<Base>(B);
			const std::vector<LandField::Placed>& Them = G.Instances(Kind);
			if (Them.empty())
			{
				continue;
			}
			const Make M = MakeOf(Kind, G.BaseOf(Kind));
			Makes[static_cast<size_t>(B)] = M;
			if (M.Goes == How::Stays)
			{
				continue;
			}
			for (size_t K = 0; K < Them.size(); ++K)
			{
				const LandField::Placed& P = Them[K];
				Thing W;
				W.X = P.X;
				W.Y = P.Y;
				W.Kind = Kind;
				W.Index = static_cast<uint32_t>(K);
				const double Reach = M.Goes == How::Bush ? 0.8 * M.Round : M.Goes == How::Fence ? std::max(-M.Along0, M.Along1) : M.Trunk;
				W.Reach = static_cast<float>(Reach * P.Scale);
				MostReach = std::max(MostReach, static_cast<double>(W.Reach));
				Xa = std::min(Xa, static_cast<double>(P.X));
				Ya = std::min(Ya, static_cast<double>(P.Y));
				Xb = std::max(Xb, static_cast<double>(P.X));
				Yb = std::max(Yb, static_cast<double>(P.Y));
				Kept.push_back(W);
			}
		}
		if (Kept.empty())
		{
			return;
		}
		X0 = Xa - 1.0;
		Y0 = Ya - 1.0;
		Cols = static_cast<int>((Xb - X0) / Cell) + 1;
		Rows = static_cast<int>((Yb - Y0) / Cell) + 1;
		auto Square = [this](const Thing& W)
		{
			const int C = std::clamp(static_cast<int>((W.X - X0) / Cell), 0, Cols - 1), R = std::clamp(static_cast<int>((W.Y - Y0) / Cell), 0, Rows - 1);
			return static_cast<size_t>(R) * static_cast<size_t>(Cols) + static_cast<size_t>(C);
		};
		First.assign(static_cast<size_t>(Cols) * static_cast<size_t>(Rows) + 1, 0u);
		for (const Thing& W : Kept)
		{
			++First[Square(W) + 1];
		}
		for (size_t K = 1; K < First.size(); ++K)
		{
			First[K] += First[K - 1];
		}
		std::vector<uint32_t> Next(First.begin(), First.end() - 1);
		Order.resize(Kept.size());
		for (size_t K = 0; K < Kept.size(); ++K)
		{
			Order[Next[Square(Kept[K])]++] = static_cast<uint32_t>(K);
		}
	}

	void Field::Leave(Base Kind, uint32_t Index)
	{
		if (!Laid || static_cast<int>(Kind) > static_cast<int>(Base::Haycock) || Index >= Laid->Instances(Kind).size())
		{
			return;
		}
		const LandField::Placed& P = Laid->Instances(Kind)[Index];
		Near(P.X, P.Y, 0.5, [Kind, Index](Thing& W)
		{
			if (W.Kind == Kind && W.Index == Index)
			{
				W.bDown = 1;
			}
		});
	}

	template <typename FnT>
	void Field::Near(double X, double Y, double R, FnT&& Each)
	{
		if (Kept.empty() || !(X == X) || !(Y == Y))
		{
			return;
		}
		const int C0 = std::max(0, static_cast<int>(std::floor((X - R - X0) / Cell))), C1 = std::min(Cols - 1, static_cast<int>(std::floor((X + R - X0) / Cell)));
		const int R0 = std::max(0, static_cast<int>(std::floor((Y - R - Y0) / Cell))), R1 = std::min(Rows - 1, static_cast<int>(std::floor((Y + R - Y0) / Cell)));
		for (int Row = R0; Row <= R1; ++Row)
		{
			for (int Col = C0; Col <= C1; ++Col)
			{
				const size_t S = static_cast<size_t>(Row) * static_cast<size_t>(Cols) + static_cast<size_t>(Col);
				for (uint32_t K = First[S]; K < First[S + 1]; ++K)
				{
					Thing& W = Kept[Order[K]];
					if (!W.bDown)
					{
						Each(W);
					}
				}
			}
		}
	}

	void Field::Step(double T, const std::vector<Hull>& Hulls, const Scene& S)
	{
		if (!Laid || !S.Under)
		{
			return;
		}
		for (const Hull& H : Hulls)
		{
			if (!(H.X == H.X) || !(H.Y == H.Y) || !(H.Heading == H.Heading))
			{
				continue;
			}
			const auto Found = Lasts.find(H.Id);
			const Last Now{ T, H.X, H.Y, H.Heading };
			if (Found == Lasts.end())
			{
				Lasts.emplace(H.Id, Now);
				continue;
			}
			Last& Was = Found->second;
			const double Dx = H.X - Was.X, Dy = H.Y - Was.Y, Moved = std::sqrt(Dx * Dx + Dy * Dy);
			if (T < Was.T || Moved > Jump)
			{
				Was = Now;
				continue;
			}
			if (Moved < MoveLeast)
			{
				if (Moved < 0.02)
				{
					Was.T = T;
				}
				continue;
			}
			Sweep W;
			W.Id = H.Id;
			W.Half = std::clamp(H.Half, 0.4, 3.0);
			W.bLight = H.bLight;
			W.Push = H.Push;
			const double Took = std::max(1e-3, (T - Was.T) * LifeRate);
			W.Pace = std::clamp(H.Speed > 0.0 ? H.Speed / LifeRate : Moved / Took, 0.7, 15.0);
			double Turned = std::fmod(H.Heading - Was.Heading, 2.0 * Pi);
			Turned = Turned > Pi ? Turned - 2.0 * Pi : Turned < -Pi ? Turned + 2.0 * Pi : Turned;
			const int Steps = std::max(1, static_cast<int>(std::ceil(Moved / StepLong)));
			for (int K = 1; K <= Steps; ++K)
			{
				const double U = static_cast<double>(K) / Steps, Head = Was.Heading + Turned * U;
				const double Sn = std::sin(Head), Cs = std::cos(Head);
				const bool bAstern = Sn * Dx + Cs * Dy < 0.0;
				W.X = Was.X + Dx * U;
				W.Y = Was.Y + Dy * U;
				W.AlongX = bAstern ? -Sn : Sn;
				W.AlongY = bAstern ? -Cs : Cs;
				W.Fore = std::clamp(bAstern ? H.Aft : H.Fore, 0.3, 12.0);
				W.Aft = std::clamp(bAstern ? H.Fore : H.Aft, 0.3, 12.0);
				if (!W.bLight)
				{
					Bank(T, W, S);
				}
				Meet(T, W, S);
			}
			Was = Now;
		}
	}

	bool Field::Holds(const Thing& W, const Sweep& H) const
	{
		if (H.Push > 100.0 || MadeOf(W.Kind).Goes != How::Tree)
		{
			return false;
		}
		const LandField::Placed& P = Laid->Instances(W.Kind)[W.Index];
		return MadeOf(W.Kind).ChestOf(P.Scale, P.ScaleZ) > H.Push;
	}

	void Field::Bank(double T, const Sweep& H, const Scene& S)
	{
		if (!S.Tear)
		{
			return;
		}
		const double BowX = H.X + H.AlongX * H.Fore, BowY = H.Y + H.AlongY * H.Fore;
		LandField::BankPlace By;
		if (!Laid->NearestBank(BowX, BowY, 5.0, By))
		{
			return;
		}
		// Where her middle line meets the bank's: ahead of her middle, and near enough for her bow to be at its foot.
		const double Nx = -std::sin(By.Yaw), Ny = std::cos(By.Yaw);
		const double Cross = H.AlongX * Nx + H.AlongY * Ny;
		if (std::fabs(Cross) < CrossLeast)
		{
			return;
		}
		const double To = ((By.X - H.X) * Nx + (By.Y - H.Y) * Ny) / Cross;
		if (To < 0.0 || To > H.Fore + LeadBank + By.Foot / std::fabs(Cross))
		{
			return;
		}
		LandField::BankPlace At;
		if (!Laid->NearestBank(H.X + H.AlongX * To, H.Y + H.AlongY * To, 1.5, At))
		{
			return;
		}
		const double Ca = std::cos(At.Yaw), Sa = std::sin(At.Yaw), Over = -Sa * H.AlongX + Ca * H.AlongY;
		if (std::fabs(Over) < CrossLeast)
		{
			return;
		}
		Gap G;
		G.X = At.X;
		G.Y = At.Y;
		G.Yaw = At.Yaw;
		G.Foot = At.Foot;
		G.Half = std::clamp((H.Half + 0.35) / std::fabs(Over), 1.2, 4.0);
		G.Through = Over > 0.0 ? 1 : -1;
		G.Id = H.Id;
		G.T = T;
		G.WayX = H.AlongX;
		G.WayY = H.AlongY;
		// Whether enough of it still stands in her way to be torn: five places across her way, two of them.
		int Stands = 0;
		for (int K = -2; K <= 2; ++K)
		{
			const double U = 0.5 * K * (G.Half - 0.2), X = G.X + Ca * U, Y = G.Y + Sa * U;
			Stands += Laid->BankRise(X, Y) >= RiseLeast && !(S.Torn && S.Torn(X, Y)) ? 1 : 0;
		}
		if (Stands < 2 || (S.Kept && S.Kept(G.X, G.Y)))
		{
			return;
		}
		for (const Gap& R : Refused)
		{
			if (std::hypot(R.X - G.X, R.Y - G.Y) < 1.5)
			{
				return;
			}
		}
		if (!S.Tear(G))
		{
			Refused.push_back(G);
			return;
		}
		GapList.push_back(G);
		// What stood on the earth that is gone: a tree with its trunk in the gap goes over, the shrubs in her way go down
		// ahead of her, those at its ends lean in the torn faces.
		const double Cut = G.Half + 1.0, Reach = std::hypot(Cut, G.Foot + 0.5) + 0.5;
		std::vector<Thing*> In;
		Near(G.X, G.Y, Reach, [&](Thing& W)
		{
			const double Dx = W.X - G.X, Dy = W.Y - G.Y, U = Dx * Ca + Dy * Sa, V = -Dx * Sa + Dy * Ca;
			if (std::fabs(U) > Cut + 0.2 || std::fabs(V) > G.Foot + 0.3)
			{
				return;
			}
			// (a tree at the gap's end keeps its footing unless the earth fell away from under it; one too thick for her stands
			// but where its own middle is in the gap)
			if (MadeOf(W.Kind).Goes == How::Bush || std::fabs(U) <= G.Half + (Holds(W, H) ? 0.0 : W.Reach + 0.2)
				|| Laid->Instances(W.Kind)[W.Index].Z - S.Under(W.X, W.Y) > 0.3)
			{
				In.push_back(&W);
			}
		});
		for (Thing* W : In)
		{
			const double Aside = (W->X - H.X) * H.AlongY - (W->Y - H.Y) * H.AlongX;
			Strike(T, *W, H, std::fabs(Aside) > H.Half + 0.45 * W->Reach, S);
		}
	}

	void Field::Meet(double T, const Sweep& H, const Scene& S)
	{
		std::vector<std::pair<Thing*, bool>> Met;
		Near(H.X, H.Y, std::hypot(H.Fore + LeadBush, H.Half) + MostReach, [&](Thing& W)
		{
			const Make& M = MadeOf(W.Kind);
			const double Dx = W.X - H.X, Dy = W.Y - H.Y;
			const double Ahead = Dx * H.AlongX + Dy * H.AlongY, Aside = Dx * H.AlongY - Dy * H.AlongX, Off = std::fabs(Aside);
			if (M.Goes == How::Fence)
			{
				// (its length against her box, as points along it a third of a metre apart)
				const LandField::Placed& P = Laid->Instances(W.Kind)[W.Index];
				const double Cy = std::cos(P.Yaw), Sy = std::sin(P.Yaw), L0 = M.Along0 * P.Scale, L1 = M.Along1 * P.Scale;
				const int N = std::max(1, static_cast<int>((L1 - L0) / 0.33));
				for (int K = 0; K <= N; ++K)
				{
					const double L = L0 + (L1 - L0) * K / N, Px = Dx + Cy * L, Py = Dy + Sy * L;
					const double A = Px * H.AlongX + Py * H.AlongY, B = Px * H.AlongY - Py * H.AlongX;
					if (A >= 0.0 && A <= H.Fore + LeadTrunk && std::fabs(B) <= H.Half)
					{
						Met.emplace_back(&W, false);
						return;
					}
				}
				return;
			}
			if (M.Goes == How::Tree || M.Goes == How::Pole)
			{
				// (behind her middle only one well inside her outline: her tail swung into it as she turned, or she stood
				// in it when she set off)
				const bool bInside = Ahead > -0.7 * H.Aft && Off < H.Half - 0.1;
				if (!H.bLight && (Ahead >= 0.0 || bInside) && Off <= H.Half + W.Reach && Ahead <= H.Fore + LeadTrunk + W.Reach)
				{
					// (one too thick for her: only where she is well into it, bow, tail or side)
					const double Past = std::max(Ahead - H.Fore, -Ahead - H.Aft), Beside = Off - H.Half;
					const double In = W.Reach - (Past > 0.0 || Beside > 0.0 ? std::hypot(std::max(0.0, Past), std::max(0.0, Beside)) : std::max(Past, Beside));
					if (In < std::max(FellsLeast, FellsShare * W.Reach) && Holds(W, H))
					{
						return;
					}
					Met.emplace_back(&W, false);
				}
				return;
			}
			// (a bush behind her middle she has passed, or stood in when she began to move)
			if (Ahead < 0.0 || Ahead > H.Fore + LeadBush + 0.3 * W.Reach || Off > H.Half + W.Reach)
			{
				return;
			}
			// (Reach is some four fifths of its leaves' round: within half of it she is on its stems, past that she brushes
			// it. One she drives along, a lane's hedge, is brushed all day and stands)
			const bool bOn = Off <= H.Half + 0.45 * W.Reach;
			LandField::BankPlace By;
			if (Laid->NearestBank(W.X, W.Y, 2.5, By) && std::fabs(-std::sin(By.Yaw) * H.AlongX + std::cos(By.Yaw) * H.AlongY) < CrossLeast)
			{
				if (Off > H.Half - 0.1)
				{
					return;
				}
			}
			Met.emplace_back(&W, !bOn);
		});
		for (const std::pair<Thing*, bool>& One : Met)
		{
			Strike(T, *One.first, H, One.second, S);
		}
	}

	void Field::Strike(double T, Thing& W, const Sweep& H, bool bLeans, const Scene& S)
	{
		if (W.bDown)
		{
			return;
		}
		W.bDown = 1;
		const Make& M = MadeOf(W.Kind);
		const LandField::Placed& P = Laid->Instances(W.Kind)[W.Index];
		Fall F;
		F.Kind = W.Kind;
		F.Index = W.Index;
		F.Goes = M.Goes;
		F.By = H.Id;
		F.T0 = T;
		F.Pace = H.Pace;
		F.X = P.X;
		F.Y = P.Y;
		F.Z = P.Z;
		F.Yaw = P.Yaw;
		F.Scale = P.Scale;
		F.ScaleZ = P.ScaleZ;
		F.High = M.High * P.ScaleZ;
		F.Trunk = M.Trunk * P.Scale;
		const auto Own = [&W](uint32_t Salt) { return Draw(W.Kind, W.Index, Salt); };
		const double Dx = W.X - H.X, Dy = W.Y - H.Y;
		const double Ahead = Dx * H.AlongX + Dy * H.AlongY, Aside = Dx * H.AlongY - Dy * H.AlongX;
		// (the side it goes to: the one it stands on, a thing dead ahead by its own draw)
		const double Side = std::fabs(Aside) > 0.12 ? (Aside > 0.0 ? 1.0 : -1.0) : (Own(1) < 0.5 ? -1.0 : 1.0);
		const double RightX = H.AlongY, RightY = -H.AlongX;
		// (on ahead of her, or back past her tail where that struck it)
		const double Fro = (M.Goes == How::Tree || M.Goes == How::Pole) && Ahead < 0.0 ? -1.0 : 1.0;
		const auto Toward = [&](double Degrees)
		{
			const double A = Degrees * Pi / 180.0;
			F.DirX = H.AlongX * Fro * std::cos(A) + RightX * Side * std::sin(A);
			F.DirY = H.AlongY * Fro * std::cos(A) + RightY * Side * std::sin(A);
		};
		if (M.Goes == How::Tree || M.Goes == How::Pole)
		{
			Toward(38.0 + 40.0 * std::min(1.0, std::fabs(Aside) / std::max(0.5, H.Half)) + 14.0 * (Own(2) - 0.5));
			if (M.Wires > 0.0)
			{
				const double Along = P.Yaw + M.WiresAt, Nx = -std::sin(Along), Ny = std::cos(Along);
				const double Way = Nx * F.DirX + Ny * F.DirY >= 0.0 ? 1.0 : -1.0;
				F.DirX = Nx * Way;
				F.DirY = Ny * Way;
			}
			F.Plate = M.Goes == How::Tree ? std::clamp(2.1 * F.Trunk + 0.25, 0.4, 2.2) : 0.0;
			// (its foot shoved on with her bow and out of her way to her side)
			const double On = (0.7 + 0.5 * Own(3)), Out = std::clamp(H.Half + F.Trunk + 0.35 - std::fabs(Aside), 0.0, 2.6);
			F.SlideX = H.AlongX * Fro * On + RightX * Side * Out;
			F.SlideY = H.AlongY * Fro * On + RightY * Side * Out;
			F.Push = std::clamp(1.2 / H.Pace, 0.3, 1.3);
			const double Fx = F.X + F.SlideX, Fy = F.Y + F.SlideY;
			F.ZDown = S.Under(Fx, Fy) - (M.Goes == How::Tree ? 0.12 * F.Plate : 0.0);
			// It comes to rest on its crown, or a pole on its top: as far over as the ground under that lets it.
			F.CrownAt = std::max(1.0, M.CrownAt * P.ScaleZ);
			F.CrownRound = M.CrownRound * P.Scale;
			const double Foot = F.ZDown + (M.Goes == How::Tree ? 0.55 * F.Plate : F.Trunk);
			const double Tip = S.Under(Fx + F.DirX * F.CrownAt, Fy + F.DirY * F.CrownAt) + (M.Goes == How::Tree ? CrownLies * F.CrownRound : F.Trunk);
			F.Rest = std::clamp(std::acos(std::clamp((Tip - Foot) / F.CrownAt, -0.6, 0.9)), 0.6, 2.1);
			const double Rate = PushRate(F), From = PushedTo(F);
			double After = 0.0;
			while (After < 12.0 && DropBy(After, F.High, From, Rate) < F.Rest)
			{
				After += 0.02;
			}
			F.Down = F.Push + After;
			F.Still = F.Down + 0.9;
		}
		else if (M.Goes == How::Fence)
		{
			// (flat on the side she drives out to, its foot rail dragged a little)
			const double Nx = -std::sin(P.Yaw), Ny = std::cos(P.Yaw), Way = Nx * H.AlongX + Ny * H.AlongY >= 0.0 ? 1.0 : -1.0;
			F.DirX = Nx * Way;
			F.DirY = Ny * Way;
			F.SlideX = 0.4 * H.AlongX;
			F.SlideY = 0.4 * H.AlongY;
			F.Push = std::clamp(0.4 / H.Pace, 0.1, 0.3);
			F.Down = std::clamp(1.0 / H.Pace, 0.3, 0.7);
			F.Still = F.Down + 0.25;
			const double Mid = 0.5 * (M.Along0 + M.Along1) * P.Scale;
			const double Fx = F.X + F.SlideX + std::cos(P.Yaw) * Mid, Fy = F.Y + F.SlideY + std::sin(P.Yaw) * Mid;
			F.ZDown = S.Under(Fx, Fy) + 0.05;
			const double Tip = S.Under(Fx + F.DirX * F.High, Fy + F.DirY * F.High) + 0.06;
			F.Rest = std::acos(std::clamp((Tip - F.ZDown) / F.High, -0.5, 0.6));
		}
		else if (bLeans)
		{
			F.bLeans = true;
			Toward(62.0 + 24.0 * Own(4));
			F.SlideX = RightX * Side * 0.2 + H.AlongX * 0.15;
			F.SlideY = RightY * Side * 0.2 + H.AlongY * 0.15;
			F.Push = std::clamp(0.8 / H.Pace, 0.15, 0.5);
			F.Down = F.Push + 0.2;
			F.Still = F.Down + 0.8;
			F.Rest = (20.0 + 22.0 * Own(5)) * Pi / 180.0;
			F.ZDown = std::min(F.Z, S.Under(F.X + F.SlideX, F.Y + F.SlideY) - 0.05);
		}
		else
		{
			// Down ahead of her and flattened under her: laid forward, a little out to its side, and pressed thin the way
			// that is up as it lies (its own x or y, whichever is nearer her way, turned to it as it goes).
			Toward(6.0 + 26.0 * std::min(1.0, std::fabs(Aside) / std::max(0.5, H.Half)) * (0.5 + Own(6)));
			const double On = 0.4 + 0.7 * Own(7);
			F.SlideX = F.DirX * On;
			F.SlideY = F.DirY * On;
			const double Rel = std::atan2(F.DirY, F.DirX) - P.Yaw, Quarter = std::round(Rel / (0.5 * Pi));
			F.Spin = Rel - Quarter * 0.5 * Pi;
			const bool bAlongX = std::abs(static_cast<int>(Quarter)) % 2 == 0;
			const double Thin = 0.2 + 0.1 * Own(8), Wide = 1.15 + 0.2 * Own(9);
			F.DownX = bAlongX ? Thin : Wide;
			F.DownY = bAlongX ? Wide : Thin;
			F.DownZ = 0.85 + 0.15 * Own(10);
			// (time for her bow to come to it, then to go over it)
			F.Push = std::clamp(std::max(0.5, Ahead - H.Fore) / H.Pace, 0.18, 0.6);
			F.Down = F.Push + std::clamp(0.7 / H.Pace, 0.24, 0.5);
			F.Still = F.Down + 0.3;
			const double Fx = F.X + F.SlideX, Fy = F.Y + F.SlideY, Long = F.High * F.DownZ;
			F.ZDown = S.Under(Fx, Fy) + 0.1;
			const double Tip = S.Under(Fx + F.DirX * 0.8 * Long, Fy + F.DirY * 0.8 * Long) + 0.12;
			F.Rest = std::acos(std::clamp((Tip - F.ZDown) / (0.8 * Long), -0.5, 0.6));
		}
		Falling.push_back(FallList.size());
		FallList.push_back(F);
	}

	void Field::Shown(size_t Of, double T)
	{
		if (Of < FallList.size() && T > FallList[Of].T0)
		{
			FallList[Of].T0 = T;
		}
	}

	void Field::TakeThuds(double T, std::vector<Thud>& Out)
	{
		for (size_t K = 0; K < Falling.size();)
		{
			Fall& F = FallList[Falling[K]];
			if ((T - F.T0) * LifeRate < F.Down)
			{
				++K;
				continue;
			}
			F.bThudded = true;
			Thud H;
			H.Fall = static_cast<int>(Falling[K]);
			const double Out0 = F.Goes == How::Tree || F.Goes == How::Pole ? 0.8 * F.CrownAt : 0.0;
			const Pose P = PoseAt(F, T, LifeRate);
			H.X = P.X + F.DirX * Out0;
			H.Y = P.Y + F.DirY * Out0;
			H.Z = P.Z + std::cos(P.Tilt) * Out0;
			H.Heavy = F.Goes == How::Tree ? std::clamp(F.High * F.Trunk / 6.0, 0.15, 1.0) : F.Goes == How::Pole ? 0.2 : 0.0;
			Out.push_back(H);
			Falling[K] = Falling.back();
			Falling.pop_back();
		}
	}
}
