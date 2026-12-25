#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignMiniatureParts.h"
#include "Campaign/CampaignUnitTable.h"
#include "TheaterCommand.h"

/**
 * The infantryman of each nation, built in code to the measure of a real man: 1.75 m to the top of his head,
 * standing with his rifle held across his body.
 *
 * As with the vehicles, a figure is set out in metres (so far forward, so far to his right, so far up) and
 * built once for each nation, then copied wherever a soldier is wanted. What changes from army to army is
 * what changed in life: the shape of the helmet, the colour of the cloth, boots or puttees or gaiters, the
 * leather or webbing, what is carried on the back, and the length of the rifle.
 */
namespace SoldierParts
{
	static FLinearColor Hex(const TCHAR* Code)
	{
		return FLinearColor(FColor::FromHex(Code));
	}

	static FVector At(double F, double R, double U)
	{
		return FVector(-F, -R, U);
	}

	enum class EHelmet : uint8
	{
		Pot,      // a plain deep bowl: the American M1, and the default
		Stahl,    // the German helmet: flared down over the ears and neck
		Brodie,   // the British tin hat: a shallow bowl with a wide brim
		Soviet,   // the Soviet helmet: a bowl with a slight flare
		Adrian,   // the French helmet: a brim all round and a crest along the top
		Round,    // the Italian and Polish helmets: a smooth round bowl
		Eastern,  // the Japanese helmet: a round bowl with a small brim
		Cap,      // the Japanese field cap: soft, with a short peak and a sun flap to the collar
		Dome,     // (rulings 78 and 79) the plain helmet, our own: a low dome with a level rim all round and no crest
		Peaked,   // the peaked helmet, our own: a taller egg with a peak in front only, close to the head behind
		Sun,      // the sun helmet, our own: a tall cloth-covered dome with a sloping brim, longest over the neck
		FieldCap, // the field cap, our own: the soft cap's crown with a short peak and no sun flap
	};

	/** What one army's rifleman wears and carries. */
	struct FKit
	{
		FLinearColor Tunic, Trousers, Boots, Lower, Straps, HelmetPaint, Pack;
		// (Rulings 78 and 79: a country with no head of its own, and none shared by the record, wears the plain helmet.
		// The American helmet is America's alone.)
		EHelmet Helmet = EHelmet::Dome;
		/** Tall boots to the knee; otherwise the lower leg is wrapped or gaitered in Lower. */
		bool bTallBoots = false;
		/** A pack on the back; a blanket roll worn across the body; the fluted canister of a gas mask at the back of the belt. */
		bool bPack = true, bRoll = false, bCanister = false;
		/** Two big pouches on the chest (British) rather than small ones on the belt. */
		bool bChestPouches = false;
		double Rifle = 1.11;
		bool bBayonet = false;
	};

	static FKit KitFor(const FString& Tag)
	{
		FKit K;
		K.Tunic = FMiniatureMesh::UniformColour(Tag);
		K.Trousers = K.Tunic * 0.94f;
		K.Boots = Hex(TEXT("2A2420"));
		K.Lower = K.Tunic * 0.9f;
		K.Straps = Hex(TEXT("5A4630"));
		K.HelmetPaint = K.Tunic * 0.72f;
		K.Pack = Hex(TEXT("8A8261"));

		if (Tag == TEXT("GER"))
		{
			K.Trousers = Hex(TEXT("666B66"));
			K.Boots = Hex(TEXT("1E1E1E"));
			K.Straps = Hex(TEXT("222222"));
			K.HelmetPaint = Hex(TEXT("4A5048"));
			K.Helmet = EHelmet::Stahl;
			K.bTallBoots = true;
			K.bPack = false;
			K.bCanister = true;
		}
		else if (Tag == TEXT("SOV"))
		{
			K.Trousers = Hex(TEXT("6A6846"));
			K.Boots = Hex(TEXT("2A2622"));
			K.HelmetPaint = Hex(TEXT("4A5238"));
			K.Helmet = EHelmet::Soviet;
			K.bTallBoots = true;
			K.bPack = false;
			K.bRoll = true;
			K.Pack = Hex(TEXT("7A705E"));
			K.Rifle = 1.23;
			K.bBayonet = true;
		}
		else if (Tag == TEXT("USA"))
		{
			// (The art director's sheet: olive cloth (120, 114, 76), pot helmets, pale leggings.)
			K.Tunic = Hex(TEXT("78724C"));
			K.Trousers = Hex(TEXT("6C6644"));
			K.Boots = Hex(TEXT("4A3626"));
			K.Lower = Hex(TEXT("B0A47E"));
			K.Straps = Hex(TEXT("9C9468"));
			K.HelmetPaint = Hex(TEXT("4F5234"));
			K.Helmet = EHelmet::Pot;
			K.Pack = Hex(TEXT("9C9468"));
			K.Rifle = 1.1;
		}
		else if (Tag == TEXT("UK") || Tag == TEXT("CAN") || Tag == TEXT("AUS") || Tag == TEXT("NZL") || Tag == TEXT("SAF") || Tag == TEXT("IND"))
		{
			K.Boots = Hex(TEXT("1E1E1E"));
			K.Lower = Hex(TEXT("A39A6E"));
			K.Straps = Hex(TEXT("A39A6E"));
			K.HelmetPaint = Hex(TEXT("5E6442"));
			K.Helmet = EHelmet::Brodie;
			K.Pack = Hex(TEXT("A39A6E"));
			K.bChestPouches = true;
			K.Rifle = 1.13;
		}
		// (the French helmet by the record: Belgium, Mexico and Peru. Romania, Yugoslavia and Greece come off the list:
		// their record is mixed, or their helmet was a pattern of their own.)
		else if (Tag == TEXT("FRA") || Tag == TEXT("VIC") || Tag == TEXT("FFR") || Tag == TEXT("BEL") || Tag == TEXT("MEX") || Tag == TEXT("PER"))
		{
			K.Boots = Hex(TEXT("3A2C22"));
			K.HelmetPaint = K.Tunic * 0.78f;
			K.Helmet = EHelmet::Adrian;
			K.Rifle = 1.08;
		}
		else if (Tag == TEXT("ITA"))
		{
			K.Boots = Hex(TEXT("1E1E1E"));
			K.Straps = Hex(TEXT("5E6A58"));
			K.HelmetPaint = Hex(TEXT("66705C"));
			K.Helmet = EHelmet::Round;
			K.Pack = Hex(TEXT("6E7864"));
			K.Rifle = 1.02;
		}
		else if (Tag == TEXT("JAP") || Tag == TEXT("JPN"))
		{
			// (The art director's sheet for the Pacific: khaki cloth, a soft field cap with a sun flap, and puttees.)
			K.Boots = Hex(TEXT("4A3626"));
			K.HelmetPaint = K.Tunic * 0.94f;
			K.Lower = K.Tunic * 0.86f;
			K.Helmet = EHelmet::Cap;
			K.Rifle = 1.27;
			K.bBayonet = true;
		}
		else if (Tag == TEXT("POL"))
		{
			K.Boots = Hex(TEXT("1E1E1E"));
			K.HelmetPaint = Hex(TEXT("5E5E44"));
			K.Helmet = EHelmet::Round;
		}
		else if (Tag == TEXT("HUN") || Tag == TEXT("FIN") || Tag == TEXT("CHL"))
		{
			// (the German helmet by the record: Hungary, Finland and Chile. Slovakia, Bulgaria, Spain and China come off
			// the list, and no country wears the British one but Britain and the Commonwealth.)
			K.Helmet = EHelmet::Stahl;
		}
		// (The head is the one the art director's table gives the country: its own, one shared by the record, or
		// one of the four plain heads.)
		const FString Head = UnitTable::Head(Tag);
		if (!Head.IsEmpty())
		{
			K.Helmet = Head == TEXT("stahl") ? EHelmet::Stahl : Head == TEXT("brodie") ? EHelmet::Brodie : Head == TEXT("soviet") ? EHelmet::Soviet
				: Head == TEXT("adrian") ? EHelmet::Adrian : Head == TEXT("round") ? EHelmet::Round : Head == TEXT("cap") ? EHelmet::Cap
				: Head == TEXT("pot") ? EHelmet::Pot : Head == TEXT("peaked") ? EHelmet::Peaked : Head == TEXT("sun") ? EHelmet::Sun
				: Head == TEXT("fieldcap") ? EHelmet::FieldCap : EHelmet::Dome;
			// (the sun helmet is covered in cloth a little paler than the tunic, and the field cap is the cloth itself)
			if (K.Helmet == EHelmet::Sun)
			{
				K.HelmetPaint = K.Tunic * 1.1f;
			}
			else if (K.Helmet == EHelmet::FieldCap)
			{
				K.HelmetPaint = K.Tunic * 0.96f;
			}
		}
		return K;
	}

	/**
	 * A steel helmet: a bowl over the head, then a skirt below it that drops and flares by different amounts
	 * round the head. Base is where the bowl sits (brow level); the direction round the head runs from the
	 * front (0) by the right ear (a quarter turn) to the back (half a turn).
	 */
	static void Helmet(FMiniatureMesh& M, const FVector& Base, double Front, double Back, double Half, double High,
		TFunctionRef<double(double Forward, double Sideways)> Drop, TFunctionRef<double(double Forward, double Sideways)> Flare, const FLinearColor& Colour, bool bFine)
	{
		const int32 Sides = bFine ? 14 : 8, Bowl = bFine ? 5 : 2, Skirt = bFine ? 2 : 1;
		const int32 Rings = Bowl + Skirt + 1;
		const FColor Paint = Colour.ToFColor(true);
		TArray<FVector> Points;
		for (int32 J = 0; J < Rings; ++J)
		{
			for (int32 K = 0; K <= Sides; ++K)
			{
				const double Angle = UE_DOUBLE_TWO_PI * K / Sides, C = FMath::Cos(Angle), S = FMath::Sin(Angle);
				const double Reach = C >= 0.0 ? Front : Back;
				double Out, Up;
				if (J <= Bowl)
				{
					const double Polar = UE_DOUBLE_HALF_PI * J / Bowl;
					Out = FMath::Sin(Polar);
					Up = High * FMath::Cos(Polar);
				}
				else
				{
					const double T = static_cast<double>(J - Bowl) / Skirt;
					Out = 1.0 + Flare(C, S) * T;
					Up = -Drop(C, S) * T;
				}
				Points.Add(Base + At(C * Reach * Out, S * Half * Out, Up));
			}
		}
		const int32 First = M.Vertices.Num();
		const FVector Heart = Base + FVector(0.0, 0.0, High * 0.3);
		for (int32 J = 0; J < Rings; ++J)
		{
			for (int32 K = 0; K <= Sides; ++K)
			{
				// Which way the shell faces here, from its neighbours round the head and up and down it.
				const FVector Round = Points[J * (Sides + 1) + (K + 1) % Sides] - Points[J * (Sides + 1) + (K + Sides - 1) % Sides];
				const FVector Down = Points[FMath::Min(J + 1, Rings - 1) * (Sides + 1) + K] - Points[FMath::Max(J - 1, 0) * (Sides + 1) + K];
				FVector Normal = (Round ^ Down).GetSafeNormal();
				if (J == 0 || Normal.IsNearlyZero())
				{
					Normal = FVector::UpVector;
				}
				else if ((Normal | (Points[J * (Sides + 1) + K] - Heart)) < 0.0)
				{
					Normal = -Normal;
				}
				M.Add(Points[J * (Sides + 1) + K], Normal, Paint);
			}
		}
		for (int32 J = 0; J + 1 < Rings; ++J)
		{
			for (int32 K = 0; K < Sides; ++K)
			{
				const int32 A = First + J * (Sides + 1) + K, B = A + 1, C = A + Sides + 1, D = C + 1;
				const FVector Out = M.Normals[C] + M.Normals[D];
				if (J > 0)
				{
					M.Face(A, B, C, Out);
				}
				M.Face(B, D, C, Out);
				// The underside of the brim, so it is not seen through from below.
				if (J >= Bowl && bFine)
				{
					M.Face(A, B, C, -Out);
					M.Face(B, D, C, -Out);
				}
			}
		}
	}

	static int32 OvalSides = 12;

	static TArray<FVector2D> Oval(double X, double Front, double Back, double Half, int32 Sides = OvalSides)
	{
		TArray<FVector2D> Plan;
		for (int32 K = 0; K < Sides; ++K)
		{
			const double C = FMath::Cos(K * UE_DOUBLE_TWO_PI / Sides), S = FMath::Sin(K * UE_DOUBLE_TWO_PI / Sides);
			Plan.Add(FVector2D(X + C * (C >= 0.0 ? Front : Back), S * Half));
		}
		return Plan;
	}

	/** A cavalry horse, about fifteen hands at the shoulder, saddled, standing with its head up. */
	static void Horse(FMiniatureMesh& M, const FLinearColor& Coat, const FLinearColor& Leather)
	{
		const FLinearColor Dark = Coat * 0.35f, Hoof = Hex(TEXT("2A2420"));
		// The barrel, from rump to the base of the neck.
		MiniatureParts::Skin(M, MiniatureParts::Body({ { -0.98, 1.2, 0.05, 0.08 }, { -0.82, 1.25, 0.24, 0.26 }, { -0.45, 1.25, 0.3, 0.33 }, { 0.0, 1.2, 0.29, 0.32 }, { 0.45, 1.22, 0.27, 0.34 }, { 0.75, 1.3, 0.2, 0.3 }, { 0.92, 1.38, 0.12, 0.2 } }, 2.0, 12),
			[&Coat](const FVector&, const FVector&, int32) { return Coat; });
		// Neck, head, ears, mane and tail.
		M.Limb(At(0.68, 0.0, 1.4), At(1.16, 0.0, 1.9), 0.2, 0.12, Coat, 8);
		M.Limb(At(1.12, 0.0, 1.95), At(1.6, 0.0, 1.66), 0.135, 0.075, Coat, 8);
		M.Ball(At(1.6, 0.0, 1.66), FVector(0.17, 0.15, 0.15), Coat * 0.8f, 3, 6);
		for (const double Hand : { -1.0, 1.0 })
		{
			M.Limb(At(1.14, Hand * 0.07, 2.02), At(1.1, Hand * 0.09, 2.14), 0.035, 0.012, Coat, 4);
		}
		M.Limb(At(0.74, 0.0, 1.6), At(1.1, 0.0, 2.02), 0.05, 0.04, Dark, 5);
		M.Limb(At(-0.96, 0.0, 1.3), At(-1.2, 0.0, 0.7), 0.065, 0.03, Dark, 6);
		// Four legs, each to a hoof.
		struct FShank
		{
			FVector Top, Joint, Foot;
			double Thick;
		};
		for (const double Hand : { -1.0, 1.0 })
		{
			const FShank Shanks[2] = {
				{ At(0.55, Hand * 0.14, 1.05), At(0.58, Hand * 0.14, 0.56), At(0.56, Hand * 0.14, 0.1), 0.08 },
				{ At(-0.6, Hand * 0.16, 1.08), At(-0.78, Hand * 0.16, 0.6), At(-0.7, Hand * 0.16, 0.1), 0.1 } };
			for (const FShank& Shank : Shanks)
			{
				M.Limb(Shank.Top, Shank.Joint, Shank.Thick, 0.052, Coat, 7);
				M.Limb(Shank.Joint, Shank.Foot, 0.05, 0.036, Coat * 0.85f, 6);
				M.Pillar(Shank.Foot - FVector(0.0, 0.0, 0.1), 0.06, 0.05, 0.1, Hoof, 6);
			}
		}
		// The saddle on its blanket, and a rolled cloak behind it.
		M.Box(At(-0.02, 0.0, 1.535), FVector(0.72, 0.62, 0.04), Hex(TEXT("5C5A48")));
		M.Box(At(0.0, 0.0, 1.57), FVector(0.5, 0.4, 0.07), Leather);
		M.Rod(At(-0.3, -0.26, 1.6), At(-0.3, 0.26, 1.6), 0.07, Hex(TEXT("6E6A52")), 6);
	}

	/**
	 * bFine is the figure for looking at closely; without it he is made of fewer pieces, for standing in ranks
	 * on an army's base. Pose is 0 for a rifleman on foot, 1 for a trooper on his horse, 2 for a pioneer with
	 * a shovel in place of his rifle.
	 */
	static void Build(FMiniatureMesh& M, const FKit& K, bool bFine, int32 Pose)
	{
		const int32 Round = bFine ? 8 : 5;
		OvalSides = bFine ? 12 : 7;
		const FLinearColor Flesh = Hex(TEXT("C49A78")), Steel = Hex(TEXT("2E2F31")), Walnut = Hex(TEXT("5E4128"));

		// ---- Legs, the left a little forward. Tall boots come to the knee; otherwise the calf is wrapped or gaitered.
		struct FLeg
		{
			FVector Hip, Knee, Ankle;
		};
		const FLeg Standing[2] = {
			{ At(0.0, -0.09, 0.9), At(0.1, -0.1, 0.5), At(0.12, -0.1, 0.09) },
			{ At(0.0, 0.09, 0.9), At(-0.02, 0.1, 0.49), At(-0.1, 0.11, 0.09) } };
		// Astride: knees forward and out round the horse's barrel, heels down.
		const FLeg Riding[2] = {
			{ At(0.0, -0.11, 0.9), At(0.3, -0.33, 0.66), At(0.14, -0.37, 0.2) },
			{ At(0.0, 0.11, 0.9), At(0.3, 0.33, 0.66), At(0.14, 0.37, 0.2) } };
		const FLeg* Legs = Pose == 1 ? Riding : Standing;
		for (int32 Which = 0; Which < 2; ++Which)
		{
			const FLeg& Leg = Legs[Which];
			M.Limb(Leg.Hip, Leg.Knee, 0.096, 0.07, K.Trousers, Round, bFine);
			if (bFine)
			{
				M.Ball(Leg.Knee, FVector(0.14, 0.14, 0.14), K.Trousers, 4, 8);
			}
			if (K.bTallBoots)
			{
				const FVector Top = FMath::Lerp(Leg.Knee, Leg.Ankle, 0.12);
				M.Limb(Leg.Knee, Top, 0.07, 0.066, K.Trousers, Round, bFine);
				M.Limb(Top, Leg.Ankle, 0.07, 0.054, K.Boots, Round, bFine);
			}
			else
			{
				const FVector Calf = FMath::Lerp(Leg.Knee, Leg.Ankle, 0.5);
				M.Limb(Leg.Knee, Calf, 0.07, 0.06, K.Trousers, Round, bFine);
				M.Limb(Calf, Leg.Ankle, 0.062, 0.05, K.Lower, Round, bFine);
			}
			// The boot: heel under the ankle, toe forward.
			if (bFine)
			{
				M.Ball(Leg.Ankle + FVector(-0.075, 0.0, -0.04), FVector(0.285, 0.105, 0.105), K.Boots, 5, 10);
				M.Box(Leg.Ankle + FVector(0.035, 0.0, -0.07), FVector(0.07, 0.085, 0.04), K.Boots * 0.8f);
			}
			else
			{
				M.Box(Leg.Ankle + FVector(-0.07, 0.0, -0.04), FVector(0.27, 0.1, 0.1), K.Boots);
			}
		}

		// ---- The body: the skirt of the tunic, hips, waist, chest, shoulders.
		M.Stack(FVector::ZeroVector, 1.0, 0.0,
			{ Oval(0.0, 0.115, 0.125, 0.18), Oval(0.0, 0.118, 0.128, 0.178), Oval(0.005, 0.1, 0.105, 0.155), Oval(0.01, 0.128, 0.115, 0.188), Oval(0.0, 0.11, 0.112, 0.205), Oval(0.0, 0.07, 0.08, 0.12) },
			{ 0.84, 0.98, 1.08, 1.28, 1.41, 1.47 }, K.Tunic, true);
		// The belt.
		if (bFine)
		{
			M.Stack(FVector::ZeroVector, 1.0, 0.0, { Oval(0.005, 0.108, 0.113, 0.163), Oval(0.005, 0.108, 0.113, 0.163) }, { 1.05, 1.1 }, K.Straps, true);
		}
		if (!bFine)
		{
			// (in the ranks his pouches are not drawn)
		}
		else if (K.bChestPouches)
		{
			for (const double Hand : { -1.0, 1.0 })
			{
				M.Box(At(0.125, Hand * 0.085, 1.2), FVector(0.07, 0.1, 0.19), K.Straps);
			}
		}
		else
		{
			for (const double Hand : { -1.0, 1.0 })
			{
				M.Box(At(0.115, Hand * 0.08, 1.06), FVector(0.05, 0.1, 0.09), K.Straps);
			}
		}

		// ---- Neck and head.
		M.Limb(At(0.0, 0.0, 1.45), At(0.012, 0.0, 1.54), 0.055, 0.05, Flesh, Round, bFine);
		M.Ball(At(0.015, 0.0, 1.635), FVector(0.195, 0.158, 0.23), Flesh, bFine ? 6 : 4, bFine ? 10 : 6);
		if (bFine)
		{
			// A face: the nose, the eyes under the brow, the mouth, the jaw; and the ears.
			const FLinearColor Shadow = Hex(TEXT("5A4030")), Lip = Hex(TEXT("9A6A58"));
			M.Limb(At(0.105, 0.0, 1.655), At(0.125, 0.0, 1.615), 0.01, 0.017, Flesh, 5);
			M.Box(At(0.1, 0.0, 1.572), FVector(0.012, 0.046, 0.007), Lip);
			M.Ball(At(0.07, 0.0, 1.555), FVector(0.09, 0.1, 0.07), Flesh, 4, 8);
			for (const double Hand : { -1.0, 1.0 })
			{
				M.Box(At(0.1, Hand * 0.033, 1.642), FVector(0.01, 0.02, 0.009), Shadow);
				M.Ball(At(0.01, Hand * 0.082, 1.63), FVector(0.03, 0.02, 0.055), Flesh, 3, 6);
				// The chin strap, from the helmet by each ear to the chin.
				M.Limb(At(0.03, Hand * 0.083, 1.66), At(0.07, Hand * 0.04, 1.535), 0.006, 0.006, K.Straps, 4);
				// Pockets on the chest and the skirt of the tunic, each with its flap.
				M.Box(At(0.124, Hand * 0.095, 1.3), FVector(0.012, 0.085, 0.095), K.Tunic * 0.94f);
				M.Box(At(0.13, Hand * 0.095, 1.335), FVector(0.012, 0.09, 0.03), K.Tunic * 0.86f);
				M.Box(At(0.112, Hand * 0.1, 0.94), FVector(0.012, 0.1, 0.11), K.Tunic * 0.94f);
				M.Box(At(0.118, Hand * 0.1, 0.985), FVector(0.012, 0.105, 0.03), K.Tunic * 0.86f);
			}
			// The collar, and the buttons down the front.
			M.Stack(FVector::ZeroVector, 1.0, 0.0, { Oval(0.005, 0.078, 0.082, 0.09), Oval(0.008, 0.066, 0.07, 0.07) }, { 1.44, 1.5 }, K.Tunic * 0.8f, true);
			const double ButtonOut[5] = { 0.116, 0.129, 0.139, 0.134, 0.121 };
			for (int32 Button = 0; Button < 5; ++Button)
			{
				M.Disc(At(ButtonOut[Button], 0.0, 1.12 + Button * 0.065), At(1.0, 0.0, 0.0), 0.009, Hex(TEXT("8A8A80")), 6);
			}
		}

		// ---- Arms, holding the rifle across the body: the right hand at the small of the stock by the hip,
		// the left under the fore-end in front of the left shoulder.
		const FVector RightHand = At(0.15, 0.1, 1.05), LeftHand = At(0.2, -0.13, 1.32);
		const FVector RightShoulder = At(0.0, 0.2, 1.385), LeftShoulder = At(0.0, -0.2, 1.385);
		const FVector RightElbow = At(-0.04, 0.27, 1.12), LeftElbow = At(0.1, -0.275, 1.14);
		if (bFine)
		{
			M.Ball(RightShoulder, FVector(0.118, 0.118, 0.118), K.Tunic, 4, 8);
			M.Ball(LeftShoulder, FVector(0.118, 0.118, 0.118), K.Tunic, 4, 8);
		}
		if (bFine)
		{
			M.Ball(RightElbow, FVector(0.098, 0.098, 0.098), K.Tunic, 4, 8);
			M.Ball(LeftElbow, FVector(0.098, 0.098, 0.098), K.Tunic, 4, 8);
		}
		M.Limb(RightShoulder, RightElbow, 0.058, 0.048, K.Tunic, Round, bFine);
		M.Limb(RightElbow, RightHand, 0.048, 0.036, K.Tunic, Round, bFine);
		M.Limb(LeftShoulder, LeftElbow, 0.058, 0.048, K.Tunic, Round, bFine);
		M.Limb(LeftElbow, LeftHand, 0.048, 0.036, K.Tunic, Round, bFine);
		M.Ball(RightHand, FVector(0.085, 0.085, 0.085), Flesh, bFine ? 4 : 2, bFine ? 8 : 5);
		M.Ball(LeftHand, FVector(0.085, 0.085, 0.085), Flesh, bFine ? 4 : 2, bFine ? 8 : 5);

		// ---- The rifle, through both hands: butt low on the right, muzzle up past the left shoulder.
		const FVector Along = (LeftHand - RightHand).GetSafeNormal();
		const FVector Butt = RightHand - Along * 0.3, Muzzle = RightHand + Along * (K.Rifle - 0.3);
		if (Pose == 2)
		{
			// A pioneer's shovel, carried the same way.
			M.Rod(Butt, RightHand + Along * 0.72, 0.018, Walnut, 5);
			M.Box(RightHand + Along * 0.84, FVector(0.03, 0.2, 0.26), Steel, 0.0, 0.0);
		}
		else
		{
			M.Limb(Butt, RightHand, 0.045, 0.028, Walnut, bFine ? 6 : 4, bFine);
			M.Limb(RightHand, RightHand + Along * (K.Rifle * 0.5), 0.028, 0.02, Walnut, bFine ? 6 : 4, bFine);
			M.Limb(RightHand + Along * 0.05, Muzzle, 0.011, 0.011, Steel, bFine ? 5 : 3, bFine);
			if (K.bBayonet)
			{
				M.Rod(Muzzle, Muzzle + Along * 0.4, 0.006, Hex(TEXT("9A9A98")), 4);
			}
		}

		// ---- What he carries.
		if (K.bPack)
		{
			M.Box(At(-0.175, 0.0, 1.25), FVector(0.12, 0.3, 0.32), K.Pack);
			if (bFine)
			{
				M.Rod(At(-0.175, -0.16, 1.43), At(-0.175, 0.16, 1.43), 0.045, K.Pack * 0.9f, 8);
			}
		}
		if (K.bCanister)
		{
			// The gas-mask canister slung across the small of the back, the bread bag and the water bottle on the right hip.
			M.Limb(At(-0.15, -0.15, 1.0), At(-0.17, 0.12, 1.03), 0.06, 0.06, K.HelmetPaint, bFine ? 8 : 5, true);
			if (bFine)
			{
				M.Box(At(-0.09, 0.16, 0.97), FVector(0.14, 0.07, 0.17), Hex(TEXT("6E6A52")));
				M.Ball(At(-0.13, 0.2, 0.96), FVector(0.1, 0.07, 0.15), Hex(TEXT("4A3A2A")), 4, 8);
				// The entrenching tool on the left hip.
				M.Box(At(-0.05, -0.19, 0.9), FVector(0.03, 0.02, 0.3), K.Straps);
			}
		}
		if (K.bRoll)
		{
			// The rolled greatcoat, worn over the left shoulder and across to the right hip.
			const FVector Middle = At(0.0, 0.0, 1.21);
			const FVector Slant = (At(0.0, -0.2, 1.46) - At(0.0, 0.2, 0.96)).GetSafeNormal(), Fore = At(1.0, 0.0, 0.0);
			FVector Previous = FVector::ZeroVector;
			const int32 Turns = bFine ? 10 : 6;
			for (int32 Step = 0; Step <= Turns; ++Step)
			{
				const double Angle = UE_DOUBLE_TWO_PI * Step / Turns;
				const FVector Here = Middle + Slant * (FMath::Cos(Angle) * 0.33) + Fore * (FMath::Sin(Angle) * 0.165);
				if (Step > 0)
				{
					M.Limb(Previous, Here, 0.048, 0.048, K.Pack, bFine ? 6 : 4, bFine);
				}
				Previous = Here;
			}
		}

		// ---- The helmet.
		const FVector Brow = At(0.015, 0.0, 1.675);
		switch (K.Helmet)
		{
		case EHelmet::Stahl:
			Helmet(M, Brow, 0.128, 0.14, 0.118, 0.115,
				[](double C, double) { return C > 0.35 ? 0.022 : FMath::Lerp(0.085, 0.022, FMath::Clamp((C + 0.1) / 0.45, 0.0, 1.0)); },
				[](double C, double) { return C > 0.35 ? 0.16 : 0.15; }, K.HelmetPaint, bFine);
			break;
		case EHelmet::Brodie:
			Helmet(M, Brow + FVector(0.0, 0.0, 0.035), 0.12, 0.12, 0.112, 0.075,
				[](double, double) { return 0.016; }, [](double, double) { return 0.42; }, K.HelmetPaint, bFine);
			break;
		case EHelmet::Soviet:
			Helmet(M, Brow, 0.126, 0.136, 0.118, 0.118,
				[](double C, double) { return C > 0.3 ? 0.03 : 0.055; }, [](double C, double) { return C > 0.3 ? 0.13 : 0.09; }, K.HelmetPaint, bFine);
			break;
		case EHelmet::Adrian:
			Helmet(M, Brow + FVector(0.0, 0.0, 0.01), 0.122, 0.128, 0.114, 0.1,
				[](double, double) { return 0.025; }, [](double C, double) { return FMath::Abs(C) > 0.4 ? 0.26 : 0.14; }, K.HelmetPaint, bFine);
			M.Limb(Brow + At(0.09, 0.0, 0.075), Brow + At(-0.09, 0.0, 0.085), 0.012, 0.014, K.HelmetPaint, 5);
			M.Limb(Brow + At(-0.03, 0.0, 0.105), Brow + At(0.05, 0.0, 0.1), 0.014, 0.012, K.HelmetPaint, 5);
			break;
		case EHelmet::Round:
			Helmet(M, Brow, 0.125, 0.132, 0.118, 0.118,
				[](double, double) { return 0.04; }, [](double, double) { return 0.035; }, K.HelmetPaint, bFine);
			break;
		case EHelmet::Dome:
			// (The art director's numbers: a low dome with a level rim all round and no crest. Wider in the rim than
			// Japan's and with no crest, so it is neither that nor the French one.)
			Helmet(M, Brow + FVector(0.0, 0.0, 0.015), 0.122, 0.126, 0.114, 0.1,
				[](double, double) { return 0.018; }, [](double, double) { return 0.22; }, K.HelmetPaint, bFine);
			break;
		case EHelmet::Peaked:
			// (The art director's numbers: a taller egg, a peak in front only, close to the head behind. No flare at the
			// sides or the neck, so it is not the German one.)
			Helmet(M, Brow, 0.126, 0.134, 0.117, 0.132,
				[](double C, double) { return C > 0.3 ? 0.02 : 0.05; },
				[](double C, double) { return C > 0.45 ? 0.30 : C > 0.2 ? FMath::Lerp(0.03, 0.30, (C - 0.2) / 0.25) : 0.03; }, K.HelmetPaint, bFine);
			break;
		case EHelmet::Sun:
			// (A tall cloth-covered dome with a sloping brim, longest over the neck.)
			Helmet(M, Brow + FVector(0.0, 0.0, 0.015), 0.126, 0.134, 0.12, 0.138,
				[](double C, double) { return FMath::Lerp(0.075, 0.045, (C + 1.0) * 0.5); },
				[](double C, double) { return C > 0.0 ? FMath::Lerp(0.28, 0.34, C) : FMath::Lerp(0.28, 0.50, -C); }, K.HelmetPaint, bFine);
			break;
		case EHelmet::FieldCap: // (as the cap: the figure built in code wears the small helmet in the cloth's colour)
		case EHelmet::Cap: // (the figure built in code wears the small helmet in the cap's cloth colour: the cap itself is on the sculpted one)
		case EHelmet::Eastern:
			Helmet(M, Brow, 0.124, 0.13, 0.117, 0.112,
				[](double, double) { return 0.032; }, [](double, double) { return 0.085; }, K.HelmetPaint, bFine);
			break;
		default:
			Helmet(M, Brow, 0.127, 0.137, 0.12, 0.12,
				[](double C, double) { return C > 0.3 ? 0.03 : 0.05; }, [](double C, double) { return C > 0.3 ? 0.12 : 0.04; }, K.HelmetPaint, bFine);
			break;
		}
	
		if (Pose == 1)
		{
			// Lift the man into the saddle, and put the horse under him.
			for (FVector& Vertex : M.Vertices)
			{
				Vertex.Z += 0.72;
			}
			const FLinearColor Coats[3] = { Hex(TEXT("5B3A26")), Hex(TEXT("3A2A20")), Hex(TEXT("7A5636")) };
			Horse(M, Coats[GetTypeHash(K.Tunic.ToFColor(true).ToHex()) % 3], K.Straps * 0.9f);
		}
	}
}

FString FMiniatureMesh::FigureKit(const FString& Tag, TArray<FLinearColor>* OutPaints)
{
	const SoldierParts::FKit K = SoldierParts::KitFor(Tag);
	if (OutPaints)
	{
		// (in the soldier files' paint order, as Figure hands the sculpted figure its kit)
		*OutPaints = { K.Tunic, K.Trousers, K.Boots, K.bTallBoots ? K.Boots : K.Lower, K.Straps, K.HelmetPaint, K.Pack };
	}
	static const TCHAR* const Heads[] = { TEXT("pot"), TEXT("stahl"), TEXT("brodie"), TEXT("soviet"), TEXT("adrian"), TEXT("round"), TEXT("eastern"), TEXT("cap"), TEXT("dome"),
		TEXT("peaked"), TEXT("sun"), TEXT("fieldcap") };
	return Heads[FMath::Clamp(static_cast<int32>(K.Helmet), 0, 11)];
}

/** The file of a figure in one of the three poses (a rifleman, a rider, a pioneer) under one of the twelve helmets. */
static FString FigureNamed(int32 Pose, SoldierParts::EHelmet Helmet)
{
	static const TCHAR* const Poses[] = { TEXT("Rifleman_"), TEXT("Rider_"), TEXT("Pioneer_") };
	static const TCHAR* const Helmets[] = { TEXT("Pot"), TEXT("Stahl"), TEXT("Brodie"), TEXT("Soviet"), TEXT("Adrian"), TEXT("Round"), TEXT("Eastern"), TEXT("Cap"), TEXT("Dome"),
		TEXT("Peaked"), TEXT("Sun"), TEXT("Fieldcap") };
	return FString(Poses[FMath::Clamp(Pose, 0, 2)]) + Helmets[FMath::Clamp(static_cast<int32>(Helmet), 0, 11)];
}

FString FMiniatureMesh::FigureFile(const FString& Tag, int32 Pose)
{
	return FigureNamed(Pose, SoldierParts::KitFor(Tag).Helmet);
}

void FMiniatureMesh::Soldier(const FString& Tag, const FVector& Where, double Metre, double Turn, bool bFine)
{
	Figure(Tag, 0, Where, Metre, Turn, bFine);
}

void FMiniatureMesh::Rider(const FString& Tag, const FVector& Where, double Metre, double Turn, bool bFine)
{
	Figure(Tag, 1, Where, Metre, Turn, bFine);
}

void FMiniatureMesh::Pioneer(const FString& Tag, const FVector& Where, double Metre, double Turn, bool bFine)
{
	Figure(Tag, 2, Where, Metre, Turn, bFine);
}

void FMiniatureMesh::Figure(const FString& Tag, int32 Pose, const FVector& Where, double Metre, double Turn, bool bFine)
{
	if (Pose >= 0 && Pose <= 2 && !bOldPieces && !bCodeBuilt)
	{
		// (Art fix 12, the set.) The figure sculpted outside the game stands in for the one built here: a rifleman,
		// a rider on his horse and a pioneer with his shovel for each helmet, painted in the nation's own kit. On
		// the table the plainer of its two meshes is used, since a base carries several of them.
		const SoldierParts::FKit K = SoldierParts::KitFor(Tag);
		// (the horse's coat is one of three, by the nation, as on the figure built in code)
		const FLinearColor Coats[3] = { SoldierParts::Hex(TEXT("5B3A26")), SoldierParts::Hex(TEXT("3A2A20")), SoldierParts::Hex(TEXT("7A5636")) };
		const FLinearColor Coat = Coats[GetTypeHash(K.Tunic.ToFColor(true).ToHex()) % 3];
		const TArray<FLinearColor> Kit = { K.Tunic, K.Trousers, K.Boots, K.bTallBoots ? K.Boots : K.Lower, K.Straps, K.HelmetPaint, K.Pack,
			SoldierParts::Hex(TEXT("C49A78")), SoldierParts::Hex(TEXT("5E4128")), SoldierParts::Hex(TEXT("2E2F31")),
			Coat, Coat * 0.35f, K.Straps * 0.9f, SoldierParts::Hex(TEXT("5C5A48")), SoldierParts::Hex(TEXT("2A2420")) };
		if (Sculpted(FigureNamed(Pose, K.Helmet), Tag, Where, Metre, Turn, !bFine, &Kit))
		{
			return;
		}
	}
	static TMap<FString, FMiniatureMesh> Built;
	const FString Key = FString::Printf(TEXT("%s/%d/%d"), *Tag, Pose, bFine ? 1 : 0);
	FMiniatureMesh* Model = Built.Find(Key);
	if (!Model)
	{
		FMiniatureMesh Fresh;
		// A little dust on his boots (and on his horse's legs).
		Fresh.DustFoot = 0.0;
		Fresh.DustTop = 0.5;
		Fresh.DustAmount = 0.4f;
		SoldierParts::Build(Fresh, SoldierParts::KitFor(Tag), bFine, Pose);
		UE_LOG(LogTheater, Log, TEXT("Figure %s built: %d points, %d triangles"), *Key, Fresh.Vertices.Num(), Fresh.Triangles.Num() / 3);
		Model = &Built.Add(Key, MoveTemp(Fresh));
	}
	Stamp(*Model, Where, Metre, Turn);
}
