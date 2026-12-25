#include "Battle/LandCrewPicture.h"

#include "Battle/LandHands.h"
#include "Battle/LandTeamGun.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace LandCrewPicture
{
	namespace CrewParts
	{
		using LandMen::Vec3;

		/** She stands at the field's root and fires north, so her own forward is the field's north and her right its east. */
		Vec3 ToField(const LandKit::V3& Own) { return Vec3 { static_cast<float>(Own.Y), static_cast<float>(Own.X), static_cast<float>(Own.Z) }; }

		void Point(Picture& Out, const Vec3& FieldAt, const Vec3& FieldFacing, uint8_t R, uint8_t G, uint8_t B, uint8_t A)
		{
			Out.Points.insert(Out.Points.end(), { FieldAt.Y, FieldAt.X, FieldAt.Z });
			Out.Facings.insert(Out.Facings.end(), { FieldFacing.Y, FieldFacing.X, FieldFacing.Z });
			Out.Colours.insert(Out.Colours.end(), { R, G, B, A });
		}

		uint32_t Count(const Picture& Out) { return static_cast<uint32_t>(Out.Points.size() / 3); }

		/** The weapon as her file has her at rest: set up, her trails spread, her barrel level. */
		void AddWeapon(Picture& Out, const LandKit::Model& Gun)
		{
			for (const LandKit::Body& Each : Gun.Bodies)
			{
				const bool bShares = Each.Near.Points.empty() && Each.SameAs >= 0 && static_cast<size_t>(Each.SameAs) < Gun.Bodies.size();
				const LandKit::Mesh& M = bShares ? Gun.Bodies[static_cast<size_t>(Each.SameAs)].Near : Each.Near;
				const size_t Points = M.Points.size() / 3;
				if (Points == 0 || M.Normals.size() != M.Points.size() || M.Colours.size() < Points * 4)
				{
					continue;
				}
				const uint32_t First = Count(Out);
				for (size_t K = 0; K < Points; ++K)
				{
					Out.Points.insert(Out.Points.end(), { M.Points[K * 3] + static_cast<float>(Each.Pivot.X), M.Points[K * 3 + 1] + static_cast<float>(Each.Pivot.Y), M.Points[K * 3 + 2] + static_cast<float>(Each.Pivot.Z) });
					Out.Facings.insert(Out.Facings.end(), { M.Normals[K * 3], M.Normals[K * 3 + 1], M.Normals[K * 3 + 2] });
					Out.Colours.insert(Out.Colours.end(), { M.Colours[K * 4], M.Colours[K * 4 + 1], M.Colours[K * 4 + 2], 255 });
				}
				// (each triangle's last two corners swapped, as the land battle lays the kit's meshes)
				for (size_t K = 0; K + 2 < M.Triangles.size(); K += 3)
				{
					if (M.Triangles[K] < Points && M.Triangles[K + 1] < Points && M.Triangles[K + 2] < Points)
					{
						Out.Triangles.insert(Out.Triangles.end(), { First + M.Triangles[K], First + M.Triangles[K + 2], First + M.Triangles[K + 1] });
					}
				}
			}
		}

		/** The rounds in the crew's hands and lying ready: a gun's shells, a mortar's bombs. */
		void AddRounds(Picture& Out, const std::vector<LandHands::RoundNow>& Rounds, bool bBombs, float Long, float Thick)
		{
			std::vector<float> At, Facing;
			std::vector<uint8_t> Rgb;
			std::vector<uint32_t> Triangles;
			if (bBombs) LandHands::BombMesh(Long, Thick, At, Facing, Rgb, Triangles);
			else LandHands::ShellMesh(Long, Thick, At, Facing, Rgb, Triangles);
			const size_t Points = At.size() / 3;
			if (Points == 0 || Facing.size() != At.size() || Rgb.size() < At.size())
			{
				return;
			}
			for (const LandHands::RoundNow& Each : Rounds)
			{
				const LandMen::Xform Frame = LandHands::RoundFrame(Each);
				const uint32_t First = Count(Out);
				for (size_t K = 0; K < Points; ++K)
				{
					Point(Out, Frame.Point({ At[K * 3], At[K * 3 + 1], At[K * 3 + 2] }), Frame.Turn({ Facing[K * 3], Facing[K * 3 + 1], Facing[K * 3 + 2] }), Rgb[K * 3], Rgb[K * 3 + 1], Rgb[K * 3 + 2], 255);
				}
				// (their triangles are wound as the kit's are)
				for (size_t K = 0; K + 2 < Triangles.size(); K += 3)
				{
					Out.Triangles.insert(Out.Triangles.end(), { First + Triangles[K], First + Triangles[K + 2], First + Triangles[K + 1] });
				}
			}
		}

		/** One of the crew: where he is at his work, and how he is down at it. */
		struct Mate
		{
			LandHands::GunPlan::Post Post;
			bool bLies = false;
		};
	}

	void Picture::Settle(float TurnDegrees, float Reach)
	{
		const float Angle = TurnDegrees * 3.14159265f / 180.f, Cos = std::cos(Angle), Sin = std::sin(Angle);
		float Least[2] = { 1e9f, 1e9f }, Most[2] = { -1e9f, -1e9f };
		// (x forward and y right, seen from above: clockwise carries forward toward the right)
		for (std::vector<float>* Each : { &Points, &Facings })
		{
			for (size_t K = 0; K + 2 < Each->size(); K += 3)
			{
				const float X = (*Each)[K], Y = (*Each)[K + 1];
				(*Each)[K] = X * Cos - Y * Sin;
				(*Each)[K + 1] = X * Sin + Y * Cos;
			}
		}
		for (size_t K = 0; K + 2 < Points.size(); K += 3)
		{
			for (size_t Way = 0; Way < 2; ++Way)
			{
				Least[Way] = std::min(Least[Way], Points[K + Way]);
				Most[Way] = std::max(Most[Way], Points[K + Way]);
			}
		}
		const float Middle[2] = { (Least[0] + Most[0]) * 0.5f, (Least[1] + Most[1]) * 0.5f };
		float Far = 0.f;
		for (size_t K = 0; K + 2 < Points.size(); K += 3)
		{
			Points[K] -= Middle[0];
			Points[K + 1] -= Middle[1];
			Far = std::max(Far, std::hypot(Points[K], Points[K + 1]));
		}
		if (Far > Reach && Reach > 0.f)
		{
			for (float& Each : Points)
			{
				Each *= Reach / Far;
			}
		}
	}

	bool Make(LandMen::Crowd& Crowd, const LandMen::Soldier& Men, const std::string& FileArmy, const std::string& Row, uint64_t Seed, const std::string& WeaponText,
		const LandKit::Dress& Dress, Picture& Out, std::string& OutWhy)
	{
		using namespace CrewParts;
		Out = Picture();
		LandKit::Model Gun;
		if (!Gun.Load(WeaponText, Dress, OutWhy))
		{
			return false;
		}
		Out.Title = Gun.Title;

		// Who serves her and where, as in the battle: a machine gun's or a mortar's gunner and number two; a field gun's
		// layer, loader, commander and ammunition man.
		LandTeamGun::Kind Kind;
		LandHands::TeamPlan Team;
		LandHands::GunPlan Field;
		std::vector<Mate> Mates;
		std::string Other;
		const bool bTeam = Kind.Read(Gun, Other);
		if (bTeam)
		{
			if (!Team.Read(Kind, Gun))
			{
				OutWhy = "no grips, sight or feed for her crew's hands";
				return false;
			}
			const bool bLies = !Team.bMortar && !Team.bKneels;
			Mates = { { Team.Gunner, bLies }, { Team.Two, bLies } };
		}
		else
		{
			if (!Field.Read(Gun))
			{
				OutWhy = "no handwheels or breech for her crew's hands";
				return false;
			}
			Mates = { { Field.Layer, false }, { Field.Loader, false }, { Field.Chief, false }, { Field.Bearer, false } };
		}

		const LandHands::HeightFn Flat = [](double, double) { return 0.0; };
		std::vector<LandHands::CrewNow> Crew;
		for (size_t I = 0; I < Mates.size(); ++I)
		{
			LandHands::CrewNow Each;
			Each.Man = Crowd.AddRider(FileArmy, Row, Seed + static_cast<uint64_t>(I) * 0x9E3779B97F4A7C15ull, Row);
			if (Each.Man < 0)
			{
				OutWhy = "the crowd would not take her crew";
				return false;
			}
			Each.X = static_cast<double>(Mates[I].Post.Y);
			Each.Y = static_cast<double>(Mates[I].Post.X);
			Each.Facing = static_cast<double>(Mates[I].Post.Turn);
			Each.bAble = Each.bWorks = Each.bFree = true;
			Crew.push_back(Each);
		}

		// Their work: put straight to it, then a few of life's seconds on, so that a round is in hand.
		std::vector<LandHands::Doing> Works;
		std::vector<LandHands::RoundNow> Rounds;
		if (bTeam)
		{
			LandTeamGun::Gun Stands;
			Stands.Is = LandTeamGun::Gun::State::SetUp;
			LandHands::TeamNow Now;
			LandHands::ReadTeam(Kind, Stands, Now);
			LandHands::TeamCrew Hands;
			Hands.Step(Team, Now, Crew, -1.0, Flat);
			// (a mortar's next bomb goes in within the second: her number two holds it over her muzzle)
			Now.Till = Team.bMortar ? 1.0 : -1.0;
			for (int Second = 0; Second < 4; ++Second)
			{
				Hands.Step(Team, Now, Crew, 0.9, Flat);
			}
			Works = Hands.Works();
			Rounds = Hands.Rounds();
		}
		else
		{
			const auto At = [&Gun](const char* Name) { return Gun.Sockets[static_cast<size_t>(Gun.SocketIndex(Name))]; };
			LandHands::GunNow Now;
			Now.WheelL = ToField(At("grip.layer.l").At);
			Now.WheelR = ToField(At("grip.layer.r").At);
			Now.Breech = ToField(At("breech").At);
			const int Muzzle = Gun.SocketIndex("muzzle");
			Now.Bore = Muzzle >= 0 ? ToField(Gun.Sockets[static_cast<size_t>(Muzzle)].Facing) : Vec3 { 0.f, 1.f, 0.f };
			Now.bWorked = true;
			LandHands::GunCrew Hands;
			Hands.Step(Field, Now, Crew, -1.0, Flat);
			for (int Second = 0; Second < 6; ++Second)
			{
				Hands.Step(Field, Now, Crew, 0.9, Flat);
			}
			Works = Hands.Works();
			Rounds = Hands.Rounds();
		}

		const LandMen::GroundFn Ground = [](double, double) { return LandMen::Ground(); };
		Crowd.SetHands(LandHands::Put);
		for (size_t I = 0; I < Crew.size(); ++I)
		{
			const LandMen::Work* Do = I < Works.size() && Works[I].bHas ? &Works[I].Do : nullptr;
			LandMen::Placing Stand;
			Stand.X = Crew[I].X + (Do ? Do->OffX : 0.0);
			Stand.Y = Crew[I].Y + (Do ? Do->OffY : 0.0);
			Stand.Facing = static_cast<float>(Crew[I].Facing) + (Do ? Do->Turn : 0.f);
			LandMen::Crowd::Ride Ride;
			Ride.bShown = true;
			Ride.Seat = LandMen::WorldOf(Stand, Ground);
			Ride.Clip = Men.ClipIndex(Mates[I].bLies ? "fire_prone" : "fire_kneel");
			// (a man whose hands are on her has no rifle in them: it is on his back, and put away where he has no work)
			Ride.bUnarmed = Do == nullptr;
			if (Ride.Clip < 0)
			{
				OutWhy = "her crew's file has no clip to kneel or lie by";
				return false;
			}
			Crowd.SetRide(Crew[I].Man, Ride);
			if (Do) Crowd.SetWork(Crew[I].Man, *Do);
		}
		Crowd.SetEye(0.0, 4.0, 1.6);
		Crowd.Update(0.0);

		AddWeapon(Out, Gun);
		AddRounds(Out, Rounds, bTeam, bTeam ? Team.Long : Field.Long, bTeam ? Team.Thick : Field.Thick);
		for (const LandHands::CrewNow& Each : Crew)
		{
			const int Points = Crowd.PointsOf(Each.Man, LandMen::Near);
			std::vector<float> At(static_cast<size_t>(std::max(Points, 0)) * 3), Facing(At.size());
			const int Skinned = Points > 0 ? Crowd.Skin(Each.Man, LandMen::Near, At.data(), Facing.data()) : 0;
			const LandMen::Look& Paint = Crowd.LookOf(Each.Man, LandMen::Near);
			if (Points <= 0 || Skinned != Points || Paint.Points != Points || Paint.Rgb.size() < static_cast<size_t>(Points) * 3)
			{
				OutWhy = "one of her crew did not come whole";
				return false;
			}
			const uint32_t First = Count(Out);
			for (size_t K = 0; K < static_cast<size_t>(Points); ++K)
			{
				Point(Out, { At[K * 3], At[K * 3 + 1], At[K * 3 + 2] }, { Facing[K * 3], Facing[K * 3 + 1], Facing[K * 3 + 2] }, Paint.Rgb[K * 3], Paint.Rgb[K * 3 + 1], Paint.Rgb[K * 3 + 2], Paint.Alpha(K));
			}
			for (const uint32_t Corner : Paint.Triangles)
			{
				if (Corner >= static_cast<uint32_t>(Points))
				{
					OutWhy = "a triangle past one of her crew's points";
					return false;
				}
				Out.Triangles.push_back(First + Corner);
			}
			++Out.Men;
		}
		return true;
	}
}
