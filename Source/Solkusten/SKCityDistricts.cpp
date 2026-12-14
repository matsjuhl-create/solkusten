// Storstaden: olika stadsdelar med skyskrapor i centrum, kontor och tegelhus runt om,
// art deco-hotell vid stranden, butiker med markiser i gatuplan och gatumöbler längs trottoarerna.
#include "SKCity.h"
#include "SKMat.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"

using namespace SKGrid;

namespace
{
	struct FSKStyle
	{
		FLinearColor Wall, Glass;
		float Bay, Floor, WinW, WinH, GlassMetal, GlassRough, WallRough;
	};

	FLinearColor C(float R, float G, float B) { return FLinearColor(R, G, B); }

	// 0-2 glastorn, 3-4 kontor, 5-6 tegel, 7-12 art deco i pastell, 13 betonghus
	const FSKStyle Styles[] = {
		{ C(0.06f, 0.09f, 0.12f), C(0.04f, 0.10f, 0.16f), 150.f, 380.f, 0.94f, 0.88f, 0.95f, 0.03f, 0.3f },
		{ C(0.08f, 0.12f, 0.11f), C(0.03f, 0.13f, 0.12f), 160.f, 380.f, 0.92f, 0.86f, 0.95f, 0.03f, 0.3f },
		{ C(0.14f, 0.11f, 0.08f), C(0.10f, 0.07f, 0.04f), 170.f, 400.f, 0.9f, 0.84f, 0.95f, 0.04f, 0.3f },
		{ C(0.70f, 0.67f, 0.62f), C(0.05f, 0.07f, 0.09f), 300.f, 380.f, 0.62f, 0.62f, 0.75f, 0.05f, 0.75f },
		{ C(0.20f, 0.20f, 0.22f), C(0.06f, 0.08f, 0.10f), 240.f, 380.f, 0.72f, 0.7f, 0.85f, 0.04f, 0.5f },
		{ C(0.40f, 0.16f, 0.10f), C(0.04f, 0.05f, 0.06f), 260.f, 320.f, 0.42f, 0.55f, 0.35f, 0.1f, 0.9f },
		{ C(0.60f, 0.46f, 0.32f), C(0.04f, 0.05f, 0.06f), 270.f, 320.f, 0.45f, 0.55f, 0.35f, 0.1f, 0.9f },
		{ C(0.95f, 0.70f, 0.68f), C(0.05f, 0.09f, 0.11f), 280.f, 330.f, 0.5f, 0.5f, 0.5f, 0.06f, 0.7f },
		{ C(0.68f, 0.90f, 0.80f), C(0.05f, 0.09f, 0.11f), 280.f, 330.f, 0.5f, 0.5f, 0.5f, 0.06f, 0.7f },
		{ C(0.98f, 0.88f, 0.60f), C(0.05f, 0.09f, 0.11f), 280.f, 330.f, 0.5f, 0.5f, 0.5f, 0.06f, 0.7f },
		{ C(0.80f, 0.72f, 0.92f), C(0.05f, 0.09f, 0.11f), 280.f, 330.f, 0.5f, 0.5f, 0.5f, 0.06f, 0.7f },
		{ C(0.66f, 0.84f, 0.96f), C(0.05f, 0.09f, 0.11f), 280.f, 330.f, 0.5f, 0.5f, 0.5f, 0.06f, 0.7f },
		{ C(0.96f, 0.95f, 0.91f), C(0.05f, 0.09f, 0.11f), 280.f, 330.f, 0.5f, 0.5f, 0.5f, 0.06f, 0.7f },
		{ C(0.62f, 0.61f, 0.59f), C(0.05f, 0.06f, 0.07f), 260.f, 300.f, 0.5f, 0.5f, 0.5f, 0.08f, 0.9f },
	};
	const int32 NumStyles = UE_ARRAY_COUNT(Styles);

	bool IsDeco(int32 St) { return St >= 7 && St <= 12; }
	bool IsBrick(int32 St) { return St == 5 || St == 6 || St == 13; }
	bool IsGlass(int32 St) { return St <= 2; }

	// Gatuplanets höjd för skyltfönster
	constexpr float StoreTop = Curb + 430.f;
}

UHierarchicalInstancedStaticMeshComponent* ASKCity::StyleHISM(int32 Style)
{
	Style = FMath::Clamp(Style, 0, NumStyles - 1);
	if (StyleHISMs.Num() == 0)
	{
		for (int32 k = 0; k < NumStyles; ++k)
		{
			const FSKStyle& S0 = Styles[k];
			UMaterialInstanceDynamic* M = SKMat::Building(this, S0.Wall, S0.Glass, S0.Bay, S0.Floor, S0.WinW, S0.WinH, S0.GlassMetal, S0.GlassRough, S0.WallRough, StoreTop);
			BuildingMats.Add(M);
			StyleHISMs.Add(MakeHISM(Cube, M, true));
		}
	}
	return StyleHISMs[Style];
}

int32 ASKCity::PickStyle(int32 i, int32 j, float& OutHeight)
{
	const float D = FMath::Abs(i - 2.5f) + FMath::Abs(j - 3.5f) * 0.9f;
	if (i == NX - 2)
	{
		OutHeight = Rand.FRandRange(1100.f, 2600.f);              // strandhotell
		return Rand.RandRange(7, 12);
	}
	if (D < 1.6f)
	{
		OutHeight = Rand.FRandRange(7000.f, 26000.f);             // centrum
		const int32 Opt[] = { 0, 1, 2, 3, 4, 0, 1 };
		return Opt[Rand.RandRange(0, 6)];
	}
	if (D < 3.2f)
	{
		OutHeight = Rand.FRandRange(2200.f, 8500.f);              // innerstad
		const int32 Opt[] = { 3, 4, 5, 6, 13, 2 };
		return Opt[Rand.RandRange(0, 5)];
	}
	OutHeight = Rand.FRandRange(900.f, 3400.f);                   // ytterkvarter
	const int32 Opt[] = { 5, 6, 13, 7, 8, 9, 10, 11, 12 };
	return Opt[Rand.RandRange(0, 8)];
}

void ASKCity::BuildDistrictBlock(int32 i, int32 j, float IX0, float IY0, float W, float SkipNorth)
{
	const float D0 = FMath::Abs(i - 2.5f) + FMath::Abs(j - 3.5f) * 0.9f;
	if (D0 < 1.6f && i != NX - 2)
	{
		// Centrum: fyra torn på var sin tomt med ett torg och träd emellan
		const float Half = W * 0.5f;
		for (int32 a = 0; a < 2; ++a)
		{
			for (int32 b = 0; b < 2; ++b)
			{
				const float LX = IX0 + a * Half, LY = IY0 + b * Half;
				if (b == 0 && LX < IX0 + SkipNorth) continue;
				float H; const int32 St = PickStyle(i, j, H);
				const float Size = Half - Rand.FRandRange(250.f, 600.f);
				const float OX = a == 0 ? 0.f : Half - Size;
				const float OY = b == 0 ? 0.f : Half - Size;
				BuildLotBuilding(LX + OX, LY + OY, Size, Size, H, St, b == 0 ? 0 : 1, true);
			}
		}
		for (int32 k = 0; k < 4; ++k)
		{
			BuildTree(FVector(IX0 + W * 0.5f + Rand.FRandRange(-250.f, 250.f), IY0 + W * (0.2f + 0.2f * k), Curb), Rand.FRandRange(0.9f, 1.2f));
		}
		return;
	}

	// Övriga kvarter: sluten gatufasad av hus i olika höjd och stil runt hela kvarteret
	const float Dn = Rand.FRandRange(1700.f, 2600.f), Ds = Rand.FRandRange(1700.f, 2600.f);
	const float Dw = Rand.FRandRange(1700.f, 2500.f), De = Rand.FRandRange(1700.f, 2500.f);
	auto Row = [&](float From, float To, int32 Face)
	{
		float P = From;
		while (P < To - 500.f)
		{
			float L = Rand.FRandRange(1300.f, 2700.f);
			if (To - (P + L) < 900.f) L = To - P;
			float H; const int32 St = PickStyle(i, j, H);
			const bool bShop = Rand.FRand() < 0.75f;
			switch (Face)
			{
			case 0: BuildLotBuilding(P, IY0, L, Dn, H, St, 0, bShop); break;
			case 1: BuildLotBuilding(P, IY0 + W - Ds, L, Ds, H, St, 1, bShop); break;
			case 2: BuildLotBuilding(IX0, P, Dw, L, H, St, 2, bShop); break;
			default: BuildLotBuilding(IX0 + W - De, P, De, L, H, St, 3, bShop); break;
			}
			P += L + 10.f;
		}
	};
	Row(IX0 + SkipNorth, IX0 + W, 0);
	Row(IX0, IX0 + W, 1);
	Row(IY0 + Dn + 10.f, IY0 + W - Ds - 10.f, 2);
	Row(IY0 + Dn + 10.f, IY0 + W - Ds - 10.f, 3);
}

void ASKCity::BuildLotBuilding(float X, float Y, float W, float D, float H, int32 Style, int32 Face, bool bShop)
{
	UHierarchicalInstancedStaticMeshComponent* Main = StyleHISM(Style);
	const float Z0 = Curb;

	// Gatufasaden: mitt, utåtriktning och riktning längs fasaden
	FVector FaceC, Out, Along;
	float FaceLen;
	switch (Face)
	{
	case 0: FaceC = FVector(X + W * 0.5f, Y, 0); Out = FVector(0, -1, 0); Along = FVector(1, 0, 0); FaceLen = W; break;
	case 1: FaceC = FVector(X + W * 0.5f, Y + D, 0); Out = FVector(0, 1, 0); Along = FVector(1, 0, 0); FaceLen = W; break;
	case 2: FaceC = FVector(X, Y + D * 0.5f, 0); Out = FVector(-1, 0, 0); Along = FVector(0, 1, 0); FaceLen = D; break;
	default: FaceC = FVector(X + W, Y + D * 0.5f, 0); Out = FVector(1, 0, 0); Along = FVector(0, 1, 0); FaceLen = D; break;
	}
	auto FaceSize = [&](float AlongLen, float Depth, float Hgt)
	{
		return Along.X != 0.f ? FVector(AlongLen, Depth, Hgt) : FVector(Depth, AlongLen, Hgt);
	};

	float TopZ = Z0 + H;
	if (H > 9000.f)
	{
		// Skyskrapa: bred sockel, smalare schakt och en indragen topp
		const float Pod = Rand.FRandRange(900.f, 1500.f);
		AddInst(StyleHISM(3), FVector(X + W * 0.5f, Y + D * 0.5f, Z0 + Pod * 0.5f), FVector(W, D, Pod));
		const float In1 = Rand.FRandRange(150.f, 350.f);
		const float H1 = (H - Pod) * Rand.FRandRange(0.6f, 0.8f);
		AddInst(Main, FVector(X + W * 0.5f, Y + D * 0.5f, Z0 + Pod + H1 * 0.5f), FVector(W - 2 * In1, D - 2 * In1, H1));
		const float In2 = In1 + Rand.FRandRange(150.f, 400.f);
		const float H2 = H - Pod - H1;
		AddInst(Main, FVector(X + W * 0.5f, Y + D * 0.5f, Z0 + Pod + H1 + H2 * 0.5f), FVector(W - 2 * In2, D - 2 * In2, H2));
		AddInst(Roofs, FVector(X + W * 0.5f, Y + D * 0.5f, Z0 + Pod + H1 + 20.f), FVector(W - 2 * In1 + 20.f, D - 2 * In1 + 20.f, 40.f));
		// Ljuskrona högst upp och en antenn
		AddInst(Crowns, FVector(X + W * 0.5f, Y + D * 0.5f, TopZ + 60.f), FVector(W - 2 * In2 + 10.f, D - 2 * In2 + 10.f, 60.f));
		AddInst(Roofs, FVector(X + W * 0.5f, Y + D * 0.5f, TopZ + 110.f), FVector(W - 2 * In2 - 100.f, D - 2 * In2 - 100.f, 40.f));
		if (Rand.FRand() < 0.6f)
		{
			const float AH = Rand.FRandRange(800.f, 2200.f);
			AddInst(Poles, FVector(X + W * 0.5f, Y + D * 0.5f, TopZ + 130.f + AH * 0.5f), FVector(30.f, 30.f, AH));
		}
		TopZ += 130.f;
	}
	else
	{
		AddInst(Main, FVector(X + W * 0.5f, Y + D * 0.5f, Z0 + H * 0.5f), FVector(W, D, H));
		AddInst(Roofs, FVector(X + W * 0.5f, Y + D * 0.5f, TopZ + 35.f), FVector(W + 20.f, D + 20.f, 70.f));
		const int32 N = Rand.RandRange(1, 4);
		for (int32 k = 0; k < N; ++k)
		{
			const FVector Sz(Rand.FRandRange(180, 420), Rand.FRandRange(180, 420), Rand.FRandRange(100, 260));
			AddInst(RoofStuff, FVector(X + Rand.FRandRange(250.f, W - 250.f), Y + Rand.FRandRange(250.f, D - 250.f), TopZ + 70.f + Sz.Z * 0.5f), Sz);
		}
	}

	const float Flr = 330.f;
	if (IsDeco(Style))
	{
		// Art deco: vita listor vid varje våning och en neonkant högst upp
		for (float Z = StoreTop; Z < TopZ - 150.f; Z += Flr)
		{
			AddInst(Ledges, FVector(X + W * 0.5f, Y + D * 0.5f, Z), FVector(W + 50.f, D + 50.f, 14.f));
		}
		AddInst(ShopSigns[Rand.RandRange(0, ShopSigns.Num() - 1)], FVector(X + W * 0.5f, Y + D * 0.5f, TopZ - 40.f), FVector(W + 30.f, D + 30.f, 22.f));
		// Lodrät skyltfena på gatsidan
		if (H > 1400.f && Rand.FRand() < 0.6f)
		{
			const FVector P = FaceC + Out * 70.f + Along * FaceLen * 0.3f;
			AddInst(ShopSigns[Rand.RandRange(0, ShopSigns.Num() - 1)], FVector(P.X, P.Y, Z0 + H * 0.65f), FaceSize(14.f, 120.f, H * 0.45f));
		}
	}
	else if (IsBrick(Style) && H < 9000.f)
	{
		// Balkonger med räcken på gatsidan
		for (float Z = StoreTop + Flr * 0.95f; Z < TopZ - 250.f; Z += Flr)
		{
			for (float A : { -0.25f, 0.25f })
			{
				if (FaceLen < 1500.f && A > 0.f) continue;
				const FVector P = FaceC + Along * FaceLen * A + Out * 55.f;
				AddInst(Balconies, FVector(P.X, P.Y, Z), FaceSize(260.f, 110.f, 12.f));
				const FVector R = FaceC + Along * FaceLen * A + Out * 108.f;
				AddInst(Rails, FVector(R.X, R.Y, Z + 50.f), FaceSize(260.f, 5.f, 90.f));
			}
		}
		// Vattentank på taket
		if (Rand.FRand() < 0.5f)
		{
			const FVector T(X + Rand.FRandRange(300.f, W - 300.f), Y + Rand.FRandRange(300.f, D - 300.f), TopZ + 70.f);
			AddInst(Tanks, T + FVector(0, 0, 260.f), FVector(240.f, 240.f, 260.f));
			AddInst(Poles, T + FVector(0, 0, 65.f), FVector(200.f, 200.f, 130.f));
		}
	}
	else if (IsGlass(Style) && H <= 9000.f)
	{
		AddInst(Crowns, FVector(X + W * 0.5f, Y + D * 0.5f, TopZ + 20.f), FVector(W + 10.f, D + 10.f, 30.f));
	}

	// Butik i gatuplan: markis och skylt
	if (bShop)
	{
		const int32 Col = Rand.RandRange(0, Awnings.Num() - 1);
		const FVector A = FaceC + Out * 85.f;
		AddInst(Awnings[Col], FVector(A.X, A.Y, StoreTop - 50.f), FaceSize(FaceLen * 0.82f, 170.f, 14.f));
		const FVector Sg = FaceC + Out * 9.f;
		AddInst(ShopSigns[Rand.RandRange(0, ShopSigns.Num() - 1)], FVector(Sg.X, Sg.Y, StoreTop + 40.f), FaceSize(FMath::Min(FaceLen * 0.5f, 900.f), 12.f, 60.f));
	}
}

void ASKCity::BuildTree(const FVector& At, float Scale)
{
	// Stam som delar sig, och en krona av många olika stora lövklumpar
	const float H = 330.f * Scale;
	AddInst(Trunks, At + FVector(0, 0, H * 0.5f), FVector(24.f, 24.f, H) * FVector(Scale, Scale, 1.f));
	for (int32 b = 0; b < 3; ++b)
	{
		const FVector Dir = FRotator(Rand.FRandRange(25.f, 40.f), b * 120.f + Rand.FRandRange(-20.f, 20.f), 0.f).RotateVector(FVector::UpVector);
		AddInst(Trunks, At + FVector(0, 0, H) + Dir * 80.f * Scale, FVector(12.f, 12.f, 170.f) * Scale, FRotationMatrix::MakeFromZ(Dir).Rotator());
	}
	// Kronan: många lövkort i olika vinklar i en rundad form, som riktiga lövträd i spel
	const int32 N = Rand.RandRange(26, 34);
	const FVector Ctr = At + FVector(0, 0, H + 170.f * Scale);
	const FVector Rad = FVector(230.f, 230.f, 180.f) * Scale * Rand.FRandRange(0.85f, 1.15f);
	for (int32 k = 0; k < N; ++k)
	{
		// Punkt i en ellipsoid, mest mot ytan så kronan ser tät ut utifrån
		const FVector U = Rand.VRand();
		const float D = FMath::Pow(Rand.FRandRange(0.35f, 1.f), 0.5f);
		const FVector P = Ctr + U * Rad * D;
		const float Sz = Rand.FRandRange(140.f, 200.f) * Scale;
		const FRotator R(Rand.FRandRange(-75.f, 75.f), Rand.FRandRange(0.f, 360.f), Rand.FRandRange(-40.f, 40.f));
		AddInst(TreeCrowns, P, FVector(Sz, Sz, 100.f), R);
	}
}

void ASKCity::BuildStreetProps()
{
	// Ett trottoarstråk: lägger ut träd, brandposter, papperskorgar, bänkar, busskur och p-platser
	auto Side = [this](bool bNS, int32 Road, int32 Seg, int32 Sd)
	{
		const float A0 = Seg * S + SW + 400.f, A1 = (Seg + 1) * S - SW - 400.f;
		auto Pos = [&](float Along, float Off) { return bNS ? FVector(VX(Road) + Sd * Off, Along, Curb) : FVector(Along, HY(Road) + Sd * Off, Curb); };
		const float YawToRoad = bNS ? (Sd < 0 ? 0.f : 180.f) : (Sd < 0 ? 90.f : -90.f);

		int32 k = 0;
		for (float A = A0 + 350.f; A < A1; A += 1500.f, ++k)
		{
			if (!IsClear(Pos(A, RW + 150.f), 650.f)) continue;
			if ((k + Road + Seg) % 2 == 0) BuildTree(Pos(A, RW + 150.f), Rand.FRandRange(0.85f, 1.15f));
			else BuildPalm(Pos(A, RW + 150.f), Rand.FRandRange(0.85f, 1.1f));
		}
		// Brandpost och papperskorg
		const FVector Hy = Pos(A0 + 150.f, RW + 90.f);
		if (IsClear(Hy, 650.f))
		{
			AddInst(Hydrants, Hy + FVector(0, 0, 40.f), FVector(28.f, 28.f, 80.f));
			AddInst(Hydrants, Hy + FVector(0, 0, 85.f), FVector(34.f, 34.f, 20.f));
		}
		const FVector Bn = Pos(A1 - 200.f, RW + 110.f);
		if (IsClear(Bn, 650.f)) AddInst(Bins, Bn + FVector(0, 0, 50.f), FVector(55.f, 55.f, 100.f));

		// Busskur på vissa sträckor, annars en bänk
		const float Mid = (A0 + A1) * 0.5f;
		if ((Road * 7 + Seg * 3 + Sd) % 4 == 0)
		{
			const FVector Sh = Pos(Mid, SW - 160.f);
			const FRotator R(0, YawToRoad, 0);
			AddInst(ShelterGlass, Sh + FVector(0, 0, 130.f) + R.RotateVector(FVector(-55.f, 0, 0)), R.RotateVector(FVector(6.f, 380.f, 230.f)).GetAbs());
			AddInst(Roofs, Sh + FVector(0, 0, 255.f), R.RotateVector(FVector(150.f, 420.f, 12.f)).GetAbs());
			AddInst(Poles, Sh + FVector(0, 0, 125.f) + R.RotateVector(FVector(50.f, 200.f, 0)), FVector(8.f, 8.f, 250.f));
			AddInst(Poles, Sh + FVector(0, 0, 125.f) + R.RotateVector(FVector(50.f, -200.f, 0)), FVector(8.f, 8.f, 250.f));
			AddInst(Benches, Sh + FVector(0, 0, 45.f) + R.RotateVector(FVector(-20.f, 0, 0)), R.RotateVector(FVector(50.f, 280.f, 10.f)).GetAbs());
			AddInst(ShopSigns[0], Sh + FVector(0, 0, 200.f) + R.RotateVector(FVector(-50.f, 150.f, 0)), R.RotateVector(FVector(8.f, 80.f, 60.f)).GetAbs());
		}
		else
		{
			const FVector Bc = Pos(Mid + 400.f, RW + 260.f);
			const FRotator R(0, YawToRoad, 0);
			AddInst(Benches, Bc + FVector(0, 0, 45.f), R.RotateVector(FVector(55.f, 200.f, 10.f)).GetAbs());
			AddInst(Benches, Bc + FVector(0, 0, 70.f) + R.RotateVector(FVector(-26.f, 0, 0)), R.RotateVector(FVector(8.f, 200.f, 45.f)).GetAbs());
		}

		// Parkeringsplatser längs trottoarkanten (bilen står åt trafikens håll)
		const float CarYaw = bNS ? (Sd < 0 ? 90.f : -90.f) : (Sd < 0 ? 180.f : 0.f);
		for (float A = A0 + 300.f; A < A1 - 300.f; A += 650.f)
		{
			if (FMath::Abs(A - Mid) < 500.f) continue;
			if (Rand.FRand() < 0.5f && IsClear(Pos(A, Park), 650.f))
			{
				CurbSpots.Add(bNS ? FVector(VX(Road) + Sd * Park, A, 0.f) : FVector(A, HY(Road) + Sd * Park, 0.f));
				CurbYaws.Add(CarYaw);
			}
		}
		// Brunnslock i gatan
		const FVector Mh = bNS ? FVector(VX(Road) + Sd * Lane, Rand.FRandRange(A0, A1), 1.5f) : FVector(Rand.FRandRange(A0, A1), HY(Road) + Sd * Lane, 1.5f);
		AddInst(Manholes, Mh, FVector(70.f, 70.f, 2.f));
	};

	for (int32 i = 0; i < NX; ++i)
	{
		for (int32 j = 0; j < NY - 1; ++j)
		{
			if (i > 0) Side(true, i, j, -1);
			if (i < NX - 1) Side(true, i, j, 1);
		}
	}
	for (int32 j = 0; j < NY; ++j)
	{
		for (int32 i = 0; i < NX - 1; ++i)
		{
			if (j > 0) Side(false, j, i, -1);
			if (j < NY - 1) Side(false, j, i, 1);
		}
	}
}
