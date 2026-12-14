#include "SKCity.h"
#include "SKMat.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"

using namespace SKGrid;

static const FLinearColor Hex(uint32 RGB)
{
	return FLinearColor(FColor((RGB >> 16) & 255, (RGB >> 8) & 255, RGB & 255));
}

ASKCity::ASKCity()
{
	PrimaryActorTick.bCanEverTick = true;
	Rand.Initialize(1987);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	RootComponent = Root;

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(9.f);
	Sun->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
	Sun->SetAtmosphereSunLight(true);
	Sun->SetAtmosphereSunLightIndex(0);
	Sun->ForwardShadingPriority = 1;
	Sun->bEnableLightShaftBloom = true;
	Sun->BloomScale = 0.15f;
	Sun->BloomThreshold = 4.f;
	Sun->SetVolumetricScatteringIntensity(1.6f);
	Sun->SetDynamicShadowCascades(4);
	Sun->SetDynamicShadowDistanceMovableLight(25000.f);

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(Root);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetIntensity(0.f);
	Moon->SetLightColor(FLinearColor(0.55f, 0.65f, 1.f));
	Moon->SetAtmosphereSunLight(true);
	Moon->SetAtmosphereSunLightIndex(1);
	Moon->SetCastShadows(false);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.2f);

	Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(Root);
	Haze->SetFogDensity(0.012f);
	Haze->SetFogHeightFalloff(0.12f);
	Haze->SetVolumetricFog(true);

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(Root);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Look"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;
	FPostProcessSettings& P = PostProcess->Settings;
	// GTA6-känslan: varmt solljus, mättade färger, lite glöd och mjuk vinjett
	P.bOverride_BloomIntensity = true;          P.BloomIntensity = 0.9f;
	P.bOverride_WhiteTemp = true;               P.WhiteTemp = 5900.f;
	P.bOverride_ColorSaturation = true;         P.ColorSaturation = FVector4(1.14f, 1.1f, 1.04f, 1.08f);
	P.bOverride_ColorContrast = true;           P.ColorContrast = FVector4(1.06f, 1.06f, 1.06f, 1.06f);
	P.bOverride_ColorGain = true;               P.ColorGain = FVector4(1.04f, 1.f, 0.95f, 1.f);
	P.bOverride_VignetteIntensity = true;       P.VignetteIntensity = 0.35f;
	P.bOverride_SceneFringeIntensity = true;    P.SceneFringeIntensity = 0.25f;
	P.bOverride_AutoExposureBias = true;        P.AutoExposureBias = 0.6f;
	// Ögat anpassar sig inte för mycket: kvällar blir mörka istället för vitt överexponerade
	P.bOverride_AutoExposureMinBrightness = true; P.AutoExposureMinBrightness = 0.5f;
	P.bOverride_AutoExposureMaxBrightness = true; P.AutoExposureMaxBrightness = 14.f;
	P.bOverride_AmbientOcclusionIntensity = true; P.AmbientOcclusionIntensity = 0.6f;
	P.bOverride_MotionBlurAmount = true;        P.MotionBlurAmount = 0.35f;

	Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
}

// ---------------------------------------------------------------- hjälpare

UStaticMeshComponent* ASKCity::AddBox(const FVector& Center, const FVector& Size, UMaterialInterface* Mat, bool bCollide, const FRotator& Rot, UStaticMesh* Mesh)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	C->SetStaticMesh(Mesh ? Mesh : Cube.Get());
	C->SetMobility(EComponentMobility::Static);
	C->SetupAttachment(Root);
	C->SetRelativeLocation(Center);
	C->SetRelativeRotation(Rot);
	C->SetRelativeScale3D(Size / 100.f);
	if (Mat) C->SetMaterial(0, Mat);
	C->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (bCollide) C->SetCollisionProfileName(TEXT("BlockAll"));
	C->RegisterComponent();
	return C;
}

UHierarchicalInstancedStaticMeshComponent* ASKCity::MakeHISM(UStaticMesh* Mesh, UMaterialInterface* Mat, bool bCollide, bool bShadow)
{
	UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
	H->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	H->SetStaticMesh(Mesh);
	H->SetMobility(EComponentMobility::Static);
	H->SetupAttachment(Root);
	if (Mat) H->SetMaterial(0, Mat);
	H->SetCastShadow(bShadow);
	H->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (bCollide) H->SetCollisionProfileName(TEXT("BlockAll"));
	H->RegisterComponent();
	return H;
}

void ASKCity::AddInst(UHierarchicalInstancedStaticMeshComponent* H, const FVector& Center, const FVector& Size, const FRotator& Rot)
{
	if (H) H->AddInstance(FTransform(Rot, Center, Size / 100.f), true);
}

UPointLightComponent* ASKCity::AddLight(const FVector& At, const FLinearColor& Color, float Intensity, float Radius)
{
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	L->SetMobility(EComponentMobility::Movable);
	L->SetupAttachment(Root);
	L->SetRelativeLocation(At);
	L->SetLightColor(Color);
	L->SetIntensity(Intensity);
	L->SetAttenuationRadius(Radius);
	L->SetCastShadows(false);
	L->RegisterComponent();
	return L;
}

void ASKCity::BuildSign(const FVector& At, float Yaw, const FString& Text, const FLinearColor& Color, float Size)
{
	UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
	T->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	T->SetupAttachment(Root);
	T->SetRelativeLocation(At);
	T->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	T->SetText(FText::FromString(Text));
	T->SetHorizontalAlignment(EHTA_Center);
	T->SetVerticalAlignment(EVRTA_TextCenter);
	T->SetWorldSize(Size);
	T->SetTextRenderColor(Color.ToFColor(true));
	T->RegisterComponent();
}

// ---------------------------------------------------------------- bygget

void ASKCity::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* CloudMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Clouds->SetMaterial(CloudMat);
	}

	// Gemensamma instansgrupper
	Asphalt = MakeHISM(Cube, SKMat::Asphalt(this), true, false);
	Concrete = MakeHISM(Cube, SKMat::Paving(this, Hex(0xB4ADA2), 60.f), true);
	Curbs = MakeHISM(Cube, SKMat::Surface(this, Hex(0xD8D3C8), 0.f, 0.7f), true);
	Grass = MakeHISM(Cube, SKMat::Ground(this, Hex(0x4E7A2C), Hex(0x3B6420), 0.95f), true, false);
	YellowLines = MakeHISM(Cube, SKMat::Surface(this, Hex(0xE8B923), 0.f, 0.6f), false, false);
	WhiteLines = MakeHISM(Cube, SKMat::Surface(this, Hex(0xEDEDE8), 0.f, 0.6f), false, false);
	Roofs = MakeHISM(Cube, SKMat::Surface(this, Hex(0x77746E), 0.f, 0.9f), true);
	RoofStuff = MakeHISM(Cube, SKMat::Surface(this, Hex(0xA4A7AA), 0.6f, 0.45f), true);
	Trunks = MakeHISM(Cyl, SKMat::Surface(this, Hex(0x8A6E4E), 0.f, 0.95f), true);
	Leaves = MakeHISM(Plane, SKMat::LeafCard(this, TEXT("T_SK_PalmFrond"), FLinearColor(0.95f, 1.f, 0.85f)), false);
	Poles = MakeHISM(Cyl, SKMat::Surface(this, Hex(0x3A3D40), 0.7f, 0.4f), true);
	LampMat = SKMat::Glow(this, Hex(0xFFD9A0), 0.5f);
	LampHeads = MakeHISM(Cube, LampMat, false, false);
	SignalHousings = MakeHISM(Cube, SKMat::Surface(this, Hex(0x1E2124), 0.3f, 0.5f), false);

	// Storstadens detaljer
	Ledges = MakeHISM(Cube, SKMat::Surface(this, Hex(0xF4F1EA), 0.f, 0.6f), false);
	Balconies = MakeHISM(Cube, SKMat::Surface(this, Hex(0xB8B4AC), 0.f, 0.8f), false);
	Rails = MakeHISM(Cube, SKMat::Surface(this, Hex(0x2A2C2E), 0.8f, 0.4f), false, false);
	Tanks = MakeHISM(Cyl, SKMat::Surface(this, Hex(0x6B4F36), 0.f, 0.9f), true);
	CrownMat = SKMat::Glow(this, Hex(0xBFD8FF), 2.f);
	Crowns = MakeHISM(Cube, CrownMat, false, false);
	Hydrants = MakeHISM(Cyl, SKMat::Surface(this, Hex(0xC8281E), 0.3f, 0.5f), true);
	Bins = MakeHISM(Cyl, SKMat::Surface(this, Hex(0x1F3B2B), 0.4f, 0.6f), true);
	Benches = MakeHISM(Cube, SKMat::Surface(this, Hex(0x7A5234), 0.f, 0.8f), true);
	ShelterGlass = MakeHISM(Cube, SKMat::Surface(this, Hex(0x9EC4D0), 0.6f, 0.05f), true, false);
	TreeCrowns = MakeHISM(Plane, SKMat::LeafCard(this, TEXT("T_SK_LeafCluster"), FLinearColor(0.85f, 0.95f, 0.8f)), false);
	Manholes = MakeHISM(Cyl, SKMat::Surface(this, Hex(0x1A1A1C), 0.7f, 0.5f), false, false);
	{
		const FLinearColor AwnC[] = { Hex(0xC0392B), Hex(0x1F6F8B), Hex(0x2E8B57), Hex(0xF2C14E), Hex(0x2C2C2C), Hex(0xE67E9A) };
		for (const FLinearColor& Cc : AwnC) Awnings.Add(MakeHISM(Cube, SKMat::Surface(this, Cc, 0.f, 0.85f), false));
		const FLinearColor SignC[] = { Hex(0xFF3B7F), Hex(0x2FE6FF), Hex(0xFFD23F), Hex(0x7CFF6B), Hex(0xB07CFF), Hex(0xFFFFFF) };
		for (const FLinearColor& Cc : SignC)
		{
			UMaterialInstanceDynamic* G = SKMat::Glow(this, Cc, 4.f);
			NightGlowMats.Add(G);
			ShopSigns.Add(MakeHISM(Cube, G, false, false));
		}
	}

	const FLinearColor BulbColors[3] = { Hex(0xFF2A1A), Hex(0xFFB000), Hex(0x30FF60) };
	for (int32 k = 0; k < 6; ++k)
	{
		BulbMats.Add(SKMat::Glow(this, BulbColors[k % 3], 0.2f));
		Bulbs.Add(MakeHISM(Sphere, BulbMats[k], false, false));
	}

	const FLinearColor Walls[6] = { Hex(0xF3D9C9), Hex(0xBFE3D5), Hex(0xF5EEDC), Hex(0xFFFFFF), Hex(0xC9DCEB), Hex(0xE8C7A0) };
	const FLinearColor Glass[6] = { Hex(0x1C2A36), Hex(0x15303A), Hex(0x202A30), Hex(0x10202E), Hex(0x1A2630), Hex(0x24282C) };
	for (int32 k = 0; k < 6; ++k)
	{
		UMaterialInstanceDynamic* M = SKMat::Facade(this, Walls[k], Glass[k]);
		FacadeMats.Add(M);
		Facades.Add(MakeHISM(Cube, M, true));
	}

	BuildGround();
	BuildRoads();
	BuildBlocks();
	BuildBeach();
	BuildStreetLamps();
	BuildTrafficLights();
	BuildStreetProps();

	// En pool av riktiga lampor som flyttas till gatlyktorna närmast spelaren
	for (int32 k = 0; k < 24; ++k)
	{
		LampPool.Add(AddLight(FVector(0, 0, -10000), Hex(0xFFC98A), 0.f, 2600.f));
	}

	UpdateSky(0.f);
}

void ASKCity::BuildGround()
{
	// Gräs runt hela staden och asfalt under själva stadsrutnätet
	AddInst(Grass, FVector(XE * 0.5f - 20000.f, YE * 0.5f, -60.f), FVector(XE + 80000.f, YE + 80000.f, 100.f));
	AddInst(Asphalt, FVector(XE * 0.5f, YE * 0.5f, -48.f), FVector(XE + 2 * RW, YE + 2 * RW, 100.f));

	// Låga kullar vid horisonten
	UMaterialInterface* HillMat = SKMat::Ground(this, Hex(0x5D7F35), Hex(0x8A8A4A), 1.f);
	for (int32 k = 0; k < 14; ++k)
	{
		const float A = Rand.FRandRange(-1.1f, 1.6f) + PI;  // mest väster och norr – öster är havet
		const float R = Rand.FRandRange(60000.f, 80000.f);
		const FVector C(XE * 0.5f + FMath::Cos(A) * R, YE * 0.5f + FMath::Sin(A) * R, -1500.f);
		AddBox(C, FVector(Rand.FRandRange(25000, 45000), Rand.FRandRange(25000, 45000), Rand.FRandRange(5000, 11000)), HillMat, false, FRotator(0, Rand.FRandRange(0, 360), 0), Sphere);
	}
}

void ASKCity::BuildRoads()
{
	// Mittlinjer (streckade gula) och stopplinjer vid korsningar
	const float Dash = 450.f, Gap = 450.f;
	for (int32 i = 0; i < NX; ++i)
	{
		for (int32 j = 0; j < NY - 1; ++j)
		{
			const float Y0 = HY(j) + StopLine + 100.f, Y1 = HY(j + 1) - StopLine - 100.f;
			for (float y = Y0; y + Dash < Y1; y += Dash + Gap)
			{
				AddInst(YellowLines, FVector(VX(i), y + Dash * 0.5f, 1.f), FVector(14.f, Dash, 2.f));
			}
			AddInst(WhiteLines, FVector(VX(i) - Lane, HY(j) + StopLine, 1.f), FVector(700.f, 40.f, 2.f));
			AddInst(WhiteLines, FVector(VX(i) + Lane, HY(j + 1) - StopLine, 1.f), FVector(700.f, 40.f, 2.f));
			// Kantlinjer mot parkeringsfilen
			AddInst(WhiteLines, FVector(VX(i) - 700.f, (HY(j) + HY(j + 1)) * 0.5f, 1.f), FVector(12.f, S - 2 * StopLine, 2.f));
			AddInst(WhiteLines, FVector(VX(i) + 700.f, (HY(j) + HY(j + 1)) * 0.5f, 1.f), FVector(12.f, S - 2 * StopLine, 2.f));
		}
	}
	for (int32 j = 0; j < NY; ++j)
	{
		for (int32 i = 0; i < NX - 1; ++i)
		{
			const float X0 = VX(i) + StopLine + 100.f, X1 = VX(i + 1) - StopLine - 100.f;
			for (float x = X0; x + Dash < X1; x += Dash + Gap)
			{
				AddInst(YellowLines, FVector(x + Dash * 0.5f, HY(j), 1.f), FVector(Dash, 14.f, 2.f));
			}
			AddInst(WhiteLines, FVector(VX(i) + StopLine, HY(j) + Lane, 1.f), FVector(40.f, 700.f, 2.f));
			AddInst(WhiteLines, FVector(VX(i + 1) - StopLine, HY(j) - Lane, 1.f), FVector(40.f, 700.f, 2.f));
			AddInst(WhiteLines, FVector((VX(i) + VX(i + 1)) * 0.5f, HY(j) - 700.f, 1.f), FVector(S - 2 * StopLine, 12.f, 2.f));
			AddInst(WhiteLines, FVector((VX(i) + VX(i + 1)) * 0.5f, HY(j) + 700.f, 1.f), FVector(S - 2 * StopLine, 12.f, 2.f));
		}
	}

	// Övergångsställen (zebra) vid varje korsning
	for (int32 i = 0; i < NX; ++i)
	{
		for (int32 j = 0; j < NY; ++j)
		{
			for (int32 s = -1; s <= 1; s += 2)
			{
				for (float t = -RW + 60.f; t < RW - 60.f; t += 140.f)
				{
					AddInst(WhiteLines, FVector(VX(i) + t + 35.f, HY(j) + s * (RW + 200.f), 1.f), FVector(70.f, 300.f, 2.f));
					AddInst(WhiteLines, FVector(VX(i) + s * (RW + 200.f), HY(j) + t + 35.f, 1.f), FVector(300.f, 70.f, 2.f));
				}
			}
		}
	}
}

void ASKCity::BuildBlocks()
{
	const int32 BX = NX - 1, BY = NY - 1;
	for (int32 i = 0; i < BX; ++i)
	{
		for (int32 j = 0; j < BY; ++j)
		{
			const float X0 = VX(i) + RW, X1 = VX(i + 1) - RW;
			const float Y0 = HY(j) + RW, Y1 = HY(j + 1) - RW;
			// Trottoar = upphöjd platta för hela kvarteret + kantsten
			AddInst(Concrete, FVector((X0 + X1) * 0.5f, (Y0 + Y1) * 0.5f, Curb * 0.5f - 0.5f), FVector(X1 - X0, Y1 - Y0, Curb + 1.f));
			AddInst(Curbs, FVector((X0 + X1) * 0.5f, Y0 + 12.f, Curb * 0.5f + 1.f), FVector(X1 - X0, 24.f, Curb + 2.f));
			AddInst(Curbs, FVector((X0 + X1) * 0.5f, Y1 - 12.f, Curb * 0.5f + 1.f), FVector(X1 - X0, 24.f, Curb + 2.f));
			AddInst(Curbs, FVector(X0 + 12.f, (Y0 + Y1) * 0.5f, Curb * 0.5f + 1.f), FVector(24.f, Y1 - Y0, Curb + 2.f));
			AddInst(Curbs, FVector(X1 - 12.f, (Y0 + Y1) * 0.5f, Curb * 0.5f + 1.f), FVector(24.f, Y1 - Y0, Curb + 2.f));

			const float IX0 = VX(i) + SW, IY0 = HY(j) + SW;
			const float W = S - 2 * SW;  // 6000

			// Särskilda kvarter
			if (i == BX - 1 && j == BY - 1) { BuildVilla(); continue; }
			if ((i == 2 && j == 2) || (i == 4 && j == 5)) { BuildPark(IX0, IY0, W); continue; }
			if ((i == 1 && j == 4) || (i == 3 && j == 1)) { BuildLot(IX0, IY0, W); continue; }

			int32 ShopSlot = -1;
			ESKShopType Type = ESKShopType::Kiosk;
			FString Name;
			if (i == 2 && j == 3) { ShopSlot = 0; Type = ESKShopType::Bank; Name = TEXT("PALMVIKEN BANK"); }
			else if (i == 3 && j == 3) { ShopSlot = 0; Type = ESKShopType::Jeweler; Name = TEXT("GULDKUSTEN SMYCKEN"); }
			else if (i == 1 && j == 1) { ShopSlot = 0; Type = ESKShopType::Kiosk; Name = TEXT("SNABBKÖP 24/7"); }
			else if (i == 4 && j == 2) { ShopSlot = 0; Type = ESKShopType::Kiosk; Name = TEXT("SOLKIOSKEN"); }
			else if (i == 0 && j == 5) { ShopSlot = 0; Type = ESKShopType::Kiosk; Name = TEXT("NATTÖPPET"); }
			else if (i == 1 && j == 2) { ShopSlot = 0; Type = ESKShopType::Guns; Name = TEXT("KUSTENS VAPEN"); }

			float SkipNorth = 0.f;
			if (ShopSlot == 0)
			{
				const float ShopW = Type == ESKShopType::Bank ? 2600.f : 1800.f;
				BuildShop(IX0 + 300.f, IY0 + 150.f, ShopW, Type, Name);
				SkipNorth = 300.f + ShopW + 250.f;
			}
			if (i == 0 && j == 0)
			{
				// Polisstationen
				BuildLotBuilding(IX0 + 200.f, IY0, 3800.f, 2400.f, 1300.f, 3, 0, false);
				BuildSign(FVector(IX0 + 2100.f, IY0 - 15.f, Curb + 1000.f), -90.f, TEXT("POLIS"), Hex(0x3C7DFF), 300.f);
				PoliceStation = FVector(VX(0) + Lane, IY0 + 1500.f, 60.f);
				SkipNorth = 4100.f;
			}
			BuildDistrictBlock(i, j, IX0, IY0, W, SkipNorth);
		}
	}
}

void ASKCity::BuildBuilding(float X, float Y, float W, float D, float H, int32 Palette)
{
	UHierarchicalInstancedStaticMeshComponent* F = Facades[Palette % Facades.Num()];
	AddInst(F, FVector(X + W * 0.5f, Y + D * 0.5f, Curb + H * 0.5f), FVector(W, D, H));
	// Takkant, tak och lite grejer på taket
	AddInst(Roofs, FVector(X + W * 0.5f, Y + D * 0.5f, Curb + H + 40.f), FVector(W + 30.f, D + 30.f, 80.f));
	const int32 N = Rand.RandRange(1, 4);
	for (int32 k = 0; k < N; ++k)
	{
		const FVector Sz(Rand.FRandRange(200, 500), Rand.FRandRange(200, 500), Rand.FRandRange(120, 300));
		AddInst(RoofStuff, FVector(X + Rand.FRandRange(300.f, W - 300.f), Y + Rand.FRandRange(300.f, D - 300.f), Curb + H + 80.f + Sz.Z * 0.5f), Sz);
	}
	// Höga hus får en markis/entrébox i gatuplanet
	if (H > 3000.f)
	{
		AddInst(Roofs, FVector(X + W * 0.5f, Y - 120.f, Curb + 380.f), FVector(W * 0.6f, 240.f, 30.f));
	}
}

void ASKCity::BuildPark(float X0, float Y0, float W)
{
	AddInst(Grass, FVector(X0 + W * 0.5f, Y0 + W * 0.5f, Curb + 2.f), FVector(W, W, 6.f));
	// Gångvägar i kryss
	AddInst(Concrete, FVector(X0 + W * 0.5f, Y0 + W * 0.5f, Curb + 4.f), FVector(W, 300.f, 6.f));
	AddInst(Concrete, FVector(X0 + W * 0.5f, Y0 + W * 0.5f, Curb + 4.f), FVector(300.f, W, 6.f));
	// Fontän
	UMaterialInterface* Water = SKMat::Surface(this, Hex(0x2C8FB0), 0.f, 0.05f);
	AddBox(FVector(X0 + W * 0.5f, Y0 + W * 0.5f, Curb + 40.f), FVector(900.f, 900.f, 80.f), SKMat::Surface(this, Hex(0xD9D2C4), 0.f, 0.6f), true, FRotator::ZeroRotator, Cyl);
	AddBox(FVector(X0 + W * 0.5f, Y0 + W * 0.5f, Curb + 82.f), FVector(820.f, 820.f, 4.f), Water, false, FRotator::ZeroRotator, Cyl);
	for (int32 k = 0; k < 10; ++k)
	{
		BuildPalm(FVector(X0 + Rand.FRandRange(400.f, W - 400.f), Y0 + Rand.FRandRange(400.f, W - 400.f), Curb), Rand.FRandRange(0.9f, 1.3f));
	}
	// Bänkar
	UMaterialInterface* Wood = SKMat::Surface(this, Hex(0x8B5E3C), 0.f, 0.8f);
	for (int32 k = 0; k < 4; ++k)
	{
		const float Ang = k * 90.f;
		const FVector Dir = FRotator(0, Ang, 0).Vector();
		AddBox(FVector(X0 + W * 0.5f, Y0 + W * 0.5f, Curb + 25.f) + Dir * 800.f, FVector(60.f, 200.f, 50.f), Wood, true, FRotator(0, Ang, 0));
	}
}

void ASKCity::BuildLot(float X0, float Y0, float W)
{
	// Parkeringsplats: asfalt, vita rutor och bilar
	AddInst(Asphalt, FVector(X0 + W * 0.5f, Y0 + W * 0.5f, Curb + 1.f), FVector(W, W, 4.f));
	for (int32 r = 0; r < 3; ++r)
	{
		const float RY = Y0 + 800.f + r * 2200.f;
		for (int32 c = 0; c < 10; ++c)
		{
			const float CX = X0 + 400.f + c * 560.f;
			AddInst(WhiteLines, FVector(CX, RY, Curb + 4.f), FVector(14.f, 520.f, 2.f));
			if (c < 10 && Rand.FRand() < 0.6f)
			{
				LotSpots.Add(FVector(CX + 280.f, RY, Curb + 60.f));
				LotYaws.Add(Rand.FRand() < 0.5f ? 90.f : -90.f);
			}
		}
	}
}

void ASKCity::BuildShop(float X0, float Y0, float W, ESKShopType Type, const FString& Name)
{
	const float D = 1500.f, H = 460.f, T = 25.f, DoorW = 240.f, DoorH = 280.f;
	const float Z = Curb;
	FLinearColor WallC = Hex(0xEFE6D8), Accent = Hex(0xFF5A3C);
	switch (Type)
	{
	case ESKShopType::Bank: WallC = Hex(0xE9E4DA); Accent = Hex(0x2F6BFF); break;
	case ESKShopType::Jeweler: WallC = Hex(0x2C2A33); Accent = Hex(0xF2C14E); break;
	case ESKShopType::Guns: WallC = Hex(0x5E6156); Accent = Hex(0xE04040); break;
	default: break;
	}
	UMaterialInterface* WallM = SKMat::Surface(this, WallC, 0.f, 0.75f);
	UMaterialInterface* FloorM = SKMat::Surface(this, Type == ESKShopType::Jeweler ? Hex(0x1A1A1E) : Hex(0xD6D3CC), 0.f, 0.25f);
	UMaterialInterface* GlassM = SKMat::Surface(this, Hex(0x9FC6D6), 0.9f, 0.04f);
	UMaterialInterface* Dark = SKMat::Surface(this, Hex(0x2A2B2E), 0.3f, 0.5f);

	const float CX = X0 + W * 0.5f;
	// Golv, tak
	AddBox(FVector(CX, Y0 + D * 0.5f, Z + 2.f), FVector(W, D, 4.f), FloorM, true);
	AddBox(FVector(CX, Y0 + D * 0.5f, Z + H + T * 0.5f), FVector(W + 40.f, D + 40.f, T), WallM, true);
	// Bak- och sidoväggar
	AddBox(FVector(CX, Y0 + D, Z + H * 0.5f), FVector(W, T, H), WallM, true);
	AddBox(FVector(X0, Y0 + D * 0.5f, Z + H * 0.5f), FVector(T, D, H), WallM, true);
	AddBox(FVector(X0 + W, Y0 + D * 0.5f, Z + H * 0.5f), FVector(T, D, H), WallM, true);
	// Framvägg med dörröppning i mitten och stora skyltfönster
	const float SideW = (W - DoorW) * 0.5f;
	AddBox(FVector(X0 + SideW * 0.5f, Y0, Z + 50.f), FVector(SideW, T, 100.f), WallM, true);
	AddBox(FVector(X0 + W - SideW * 0.5f, Y0, Z + 50.f), FVector(SideW, T, 100.f), WallM, true);
	AddBox(FVector(X0 + SideW * 0.5f, Y0, Z + 100.f + (DoorH - 100.f) * 0.5f), FVector(SideW, 8.f, DoorH - 100.f), GlassM, true);
	AddBox(FVector(X0 + W - SideW * 0.5f, Y0, Z + 100.f + (DoorH - 100.f) * 0.5f), FVector(SideW, 8.f, DoorH - 100.f), GlassM, true);
	AddBox(FVector(CX, Y0, Z + DoorH + (H - DoorH) * 0.5f), FVector(W, T, H - DoorH), WallM, true);
	// Skylt med neonram
	UMaterialInstanceDynamic* SignGlow = SKMat::Glow(this, Accent, 6.f);
	NightGlowMats.Add(SignGlow);
	AddBox(FVector(CX, Y0 - 30.f, Z + H - 60.f), FVector(FMath::Min(W - 100.f, 1400.f), 20.f, 110.f), SignGlow, false);
	BuildSign(FVector(CX, Y0 - 45.f, Z + H - 60.f), -90.f, Name, FLinearColor::White, 70.f);

	FSKShop Shop;
	Shop.Name = Name;
	Shop.Type = Type;
	Shop.Door = FVector(CX, Y0, Z);

	// Disk och kassa
	const float CounterY = Y0 + D - 450.f;
	AddBox(FVector(CX, CounterY, Z + 55.f), FVector(W * 0.55f, 80.f, 110.f), Dark, true);
	AddBox(FVector(CX - 120.f, CounterY - 10.f, Z + 125.f), FVector(50.f, 40.f, 30.f), SKMat::Surface(this, Hex(0x111111), 0.4f, 0.3f), false);
	Shop.Target = FVector(CX - 120.f, CounterY - 120.f, Z);
	Shop.Clerk = FVector(CX - 120.f, CounterY + 160.f, Z + 96.f);
	Shop.ClerkYaw = -90.f;

	switch (Type)
	{
	case ESKShopType::Kiosk:
	{
		// Hyllor med färgglada varor
		UMaterialInterface* Shelf = SKMat::Surface(this, Hex(0xBFC3C7), 0.6f, 0.4f);
		const FLinearColor Goods[4] = { Hex(0xE53935), Hex(0xFDD835), Hex(0x1E88E5), Hex(0x43A047) };
		for (int32 r = 0; r < 2; ++r)
		{
			const float SX = X0 + 250.f + r * (W - 500.f);
			AddBox(FVector(SX, Y0 + D * 0.45f, Z + 90.f), FVector(80.f, D * 0.5f, 180.f), Shelf, true);
			for (int32 k = 0; k < 3; ++k)
			{
				AddBox(FVector(SX, Y0 + D * 0.45f, Z + 50.f + k * 55.f), FVector(90.f, D * 0.48f, 30.f), SKMat::Surface(this, Goods[(r + k) % 4], 0.f, 0.5f), false);
			}
		}
		// Kylar längs bakväggen
		AddBox(FVector(CX, Y0 + D - 60.f, Z + 110.f), FVector(W - 200.f, 90.f, 220.f), SKMat::Glow(this, Hex(0xCFE8FF), 1.2f), true);
		break;
	}
	case ESKShopType::Jeweler:
	{
		// Glasmontrar med glittrande smycken
		for (int32 k = 0; k < 3; ++k)
		{
			const FVector P(X0 + 300.f + k * (W - 600.f) * 0.5f, Y0 + 500.f, Z);
			AddBox(P + FVector(0, 0, 50.f), FVector(220.f, 120.f, 100.f), Dark, true);
			AddBox(P + FVector(0, 0, 125.f), FVector(220.f, 120.f, 50.f), GlassM, false);
			AddBox(P + FVector(0, 0, 108.f), FVector(160.f, 70.f, 8.f), SKMat::Glow(this, Hex(0xFFE7A0), 4.f), false);
		}
		Shop.Target = FVector(CX, Y0 + 500.f - 140.f, Z);
		break;
	}
	case ESKShopType::Bank:
	{
		// Valvdörr i bakväggen
		AddBox(FVector(CX + W * 0.25f, Y0 + D - 30.f, Z + 160.f), FVector(320.f, 320.f, 40.f), SKMat::Surface(this, Hex(0xB8BCC2), 1.f, 0.25f), true, FRotator(0, 0, 90.f), Cyl);
		AddBox(FVector(CX + W * 0.25f, Y0 + D - 60.f, Z + 160.f), FVector(60.f, 60.f, 40.f), SKMat::Surface(this, Hex(0xD4AF37), 1.f, 0.2f), false, FRotator(0, 0, 90.f), Cyl);
		Shop.Target = FVector(CX + W * 0.25f, Y0 + D - 230.f, Z);
		// Pelare
		for (int32 k = 0; k < 2; ++k)
		{
			AddBox(FVector(X0 + 300.f + k * (W - 600.f), Y0 + 300.f, Z + H * 0.5f), FVector(80.f, 80.f, H), SKMat::Surface(this, Hex(0xF4F1EA), 0.f, 0.3f), true, FRotator::ZeroRotator, Cyl);
		}
		break;
	}
	case ESKShopType::Guns:
	{
		// Vägg med vapenhållare (bara silhuetter)
		for (int32 k = 0; k < 5; ++k)
		{
			AddBox(FVector(X0 + 300.f + k * (W - 600.f) / 4.f, Y0 + D - 40.f, Z + 200.f), FVector(110.f, 10.f, 60.f), Dark, false);
		}
		Shop.Target = FVector(CX - 120.f, CounterY - 120.f, Z);
		break;
	}
	}

	Shop.Light = AddLight(FVector(CX, Y0 + D * 0.5f, Z + H - 60.f), Type == ESKShopType::Jeweler ? Hex(0xFFE1B0) : Hex(0xF4F6FF), 5000.f, 1800.f);
	Shops.Add(Shop);
}

void ASKCity::BuildVilla()
{
	// Bills villa: vit modern tvåplansvilla med pool, i sydöstra hörnet nära stranden
	const float IX0 = VX(NX - 2) + SW, IY0 = HY(NY - 2) + SW, W = S - 2 * SW;
	AddInst(Grass, FVector(IX0 + W * 0.5f, IY0 + W * 0.5f, Curb + 2.f), FVector(W, W, 6.f));

	const float Z = Curb + 5.f;
	const float HX0 = IX0 + VillaOffsetX, HY0 = IY0 + VillaOffsetY, HW = VillaWidth, HD = 1800.f, H1 = 380.f, T = 25.f;
	UMaterialInterface* White = SKMat::Surface(this, Hex(0xF7F5F0), 0.f, 0.45f);
	UMaterialInterface* Wood = SKMat::Surface(this, Hex(0x9A6B45), 0.f, 0.6f);
	UMaterialInterface* GlassM = SKMat::Surface(this, Hex(0x88AFC0), 0.9f, 0.03f);
	UMaterialInterface* Floor = SKMat::Surface(this, Hex(0xCDB89A), 0.f, 0.3f);
	const float CX = HX0 + HW * 0.5f;

	// Uppfart och plattor fram till dörren
	AddInst(Concrete, FVector(IX0 + 800.f, IY0 + 1000.f, Curb + 4.f), FVector(800.f, 2000.f, 6.f));
	AddInst(Concrete, FVector(CX, IY0 + 950.f, Curb + 4.f), FVector(260.f, 1900.f, 6.f));
	HomeCar = FVector(IX0 + 800.f, IY0 + 900.f, Curb + 70.f);
	// Håll uppfarten fri ut till gatan
	for (float d = 0.f; d <= RW + 600.f; d += 300.f) KeepClear.Add(FVector(IX0 + 800.f, IY0 - d, 0.f));

	// Bottenvåning (går att gå in i) – dörr mitt på framsidan
	AddBox(FVector(CX, HY0 + HD * 0.5f, Z + 2.f), FVector(HW, HD, 4.f), Floor, true);
	AddBox(FVector(CX, HY0 + HD, Z + H1 * 0.5f), FVector(HW, T, H1), GlassM, true);
	AddBox(FVector(HX0, HY0 + HD * 0.5f, Z + H1 * 0.5f), FVector(T, HD, H1), White, true);
	AddBox(FVector(HX0 + HW, HY0 + HD * 0.5f, Z + H1 * 0.5f), FVector(T, HD, H1), White, true);
	const float DoorW = 220.f, SideW = (HW - DoorW) * 0.5f;
	AddBox(FVector(HX0 + SideW * 0.5f, HY0, Z + H1 * 0.5f), FVector(SideW, T, H1), White, true);
	AddBox(FVector(HX0 + HW - SideW * 0.5f, HY0, Z + H1 * 0.5f), FVector(SideW, T, H1), White, true);
	AddBox(FVector(CX, HY0, Z + 300.f + (H1 - 300.f) * 0.5f), FVector(DoorW, T, H1 - 300.f), White, true);
	// Fönsterband i framväggen
	AddBox(FVector(HX0 + SideW * 0.5f, HY0 - 14.f, Z + 200.f), FVector(SideW - 300.f, 6.f, 160.f), GlassM, false);
	AddBox(FVector(HX0 + HW - SideW * 0.5f, HY0 - 14.f, Z + 200.f), FVector(SideW - 300.f, 6.f, 160.f), GlassM, false);
	// Bjälklag och övervåning (kragar ut lite)
	AddBox(FVector(CX + 300.f, HY0 + HD * 0.5f, Z + H1 + 20.f), FVector(HW + 800.f, HD + 300.f, 40.f), White, true);
	AddBox(FVector(CX + 500.f, HY0 + HD * 0.5f, Z + H1 + 40.f + 170.f), FVector(HW - 200.f, HD - 200.f, 340.f), Wood, true);
	AddBox(FVector(CX + 500.f, HY0 - 10.f + 100.f, Z + H1 + 210.f), FVector(HW - 600.f, 6.f, 220.f), GlassM, false);
	AddBox(FVector(CX + 300.f, HY0 + HD * 0.5f, Z + H1 + 400.f), FVector(HW + 600.f, HD + 200.f, 30.f), White, true);
	HomeDoor = FVector(CX, HY0, Curb);

	// Inredning: soffa, bord, matta och lampa
	AddBox(FVector(HX0 + 700.f, HY0 + HD - 300.f, Z + 45.f), FVector(600.f, 180.f, 90.f), SKMat::Surface(this, Hex(0x3F4E5E), 0.f, 0.9f), true);
	AddBox(FVector(HX0 + 700.f, HY0 + HD - 600.f, Z + 25.f), FVector(300.f, 160.f, 50.f), Wood, true);
	AddBox(FVector(HX0 + 700.f, HY0 + HD - 500.f, Z + 5.f), FVector(900.f, 700.f, 2.f), SKMat::Surface(this, Hex(0xC9B79C), 0.f, 1.f), false);
	AddBox(FVector(HX0 + HW - 600.f, HY0 + HD - 300.f, Z + 50.f), FVector(800.f, 120.f, 100.f), SKMat::Surface(this, Hex(0x2B2B2B), 0.2f, 0.3f), true);
	AddLight(FVector(CX, HY0 + HD * 0.5f, Z + H1 - 50.f), Hex(0xFFD8A8), 3500.f, 2000.f);

	// Pool bakom huset med trädäck och solstolar
	const FVector PoolC(CX, HY0 + HD + 1100.f, Curb);
	AddBox(PoolC + FVector(0, 0, 3.f), FVector(2600.f, 1400.f, 6.f), Wood, true);
	AddBox(PoolC + FVector(0, 0, 4.f), FVector(1800.f, 800.f, 4.f), SKMat::Surface(this, Hex(0x2BB6D6), 0.1f, 0.02f), false);
	AddLight(PoolC + FVector(0, 0, 30.f), Hex(0x50D0FF), 800.f, 900.f);
	for (int32 k = 0; k < 3; ++k)
	{
		AddBox(PoolC + FVector(-700.f + k * 350.f, 560.f, 25.f), FVector(80.f, 200.f, 20.f), White, true, FRotator(0, 0, 0));
	}
	for (int32 k = 0; k < 6; ++k)
	{
		BuildPalm(FVector(IX0 + 300.f + k * 1200.f, IY0 + W - 300.f, Curb), Rand.FRandRange(1.0f, 1.3f));
	}
	BuildPalm(FVector(IX0 + 300.f, IY0 + 2500.f, Curb), 1.2f);
	BuildPalm(FVector(IX0 + W - 300.f, IY0 + 2500.f, Curb), 1.1f);

	PlayerStart = ComputePlayerStart();
}

FVector ASKCity::ComputePlayerStart()
{
	const float IX0 = VX(NX - 2) + SW, IY0 = HY(NY - 2) + SW;
	return FVector(IX0 + VillaOffsetX + VillaWidth * 0.5f, IY0 + VillaOffsetY - 400.f, Curb + 100.f);
}

void ASKCity::BuildBeach()
{
	const float X0 = XE + RW, X1 = Sea;
	UMaterialInterface* Sand = SKMat::Ground(this, Hex(0xE9D7AE), Hex(0xD8C291), 0.95f);
	AddBox(FVector((X0 + X1) * 0.5f, YE * 0.5f, -30.f), FVector(X1 - X0, YE + 30000.f, 60.f), Sand, true);
	// Strandkant som sluttar ner i vattnet
	AddBox(FVector(X1 + 1500.f, YE * 0.5f, -120.f), FVector(4000.f, YE + 30000.f, 200.f), Sand, true, FRotator(-2.5f, 0, 0));
	// Havet
	AddBox(FVector(X1 + 60000.f, YE * 0.5f, -45.f), FVector(120000.f, YE + 200000.f, 10.f), SKMat::Ocean(this), false);
	// Strandpromenad
	AddInst(Concrete, FVector(X0 + 500.f, YE * 0.5f, Curb * 0.5f), FVector(1000.f, YE + 2 * RW, Curb));

	// Palmer, parasoll och livräddartorn
	for (float y = -2000.f; y < YE + 2000.f; y += 1800.f)
	{
		BuildPalm(FVector(X0 + 1300.f + Rand.FRandRange(-200, 400), y + Rand.FRandRange(-300, 300), 0.f), Rand.FRandRange(1.0f, 1.4f));
	}
	const FLinearColor Umb[4] = { Hex(0xFF5A5F), Hex(0xFFC145), Hex(0x2EC4B6), Hex(0xFFFFFF) };
	for (int32 k = 0; k < 26; ++k)
	{
		const FVector P(Rand.FRandRange(X0 + 2500.f, X1 - 800.f), Rand.FRandRange(0.f, YE), 0.f);
		AddBox(P + FVector(0, 0, 120.f), FVector(8.f, 8.f, 240.f), SKMat::Surface(this, Hex(0xEEEEEE), 0.f, 0.5f), true, FRotator::ZeroRotator, Cyl);
		AddBox(P + FVector(0, 0, 250.f), FVector(320.f, 320.f, 70.f), SKMat::Surface(this, Umb[k % 4], 0.f, 0.7f), false, FRotator::ZeroRotator, Cone);
		AddBox(P + FVector(140.f, 0, 8.f), FVector(90.f, 180.f, 2.f), SKMat::Surface(this, Umb[(k + 1) % 4], 0.f, 0.9f), false);
	}
	UMaterialInterface* Tower = SKMat::Surface(this, Hex(0xF2F2F2), 0.f, 0.6f);
	UMaterialInterface* Red = SKMat::Surface(this, Hex(0xE53935), 0.f, 0.6f);
	for (int32 k = 0; k < 3; ++k)
	{
		const FVector P(X1 - 1800.f, YE * (0.2f + 0.3f * k), 0.f);
		for (int32 l = 0; l < 4; ++l)
		{
			AddBox(P + FVector((l & 1) ? 120.f : -120.f, (l & 2) ? 120.f : -120.f, 150.f), FVector(15.f, 15.f, 300.f), Tower, true);
		}
		AddBox(P + FVector(0, 0, 400.f), FVector(320.f, 320.f, 200.f), Tower, true);
		AddBox(P + FVector(0, 0, 530.f), FVector(380.f, 380.f, 40.f), Red, false);
	}
}

void ASKCity::BuildPalm(const FVector& At, float Scale)
{
	// Stammen böjer sig lite i sex bitar som smalnar av
	const float H = 900.f * Scale * Rand.FRandRange(0.9f, 1.15f);
	const float Yaw = Rand.FRandRange(0.f, 360.f);
	const float Bend = Rand.FRandRange(2.f, 11.f);
	FVector P = At;
	FVector Up = FVector::UpVector;
	const int32 Seg = 6;
	for (int32 s = 0; s < Seg; ++s)
	{
		const float T = (s + 0.5f) / Seg;
		Up = FRotator(Bend * T, Yaw, 0.f).RotateVector(FVector::UpVector);
		const float Len = H / Seg;
		const float W = FMath::Lerp(42.f, 26.f, T) * Scale;
		AddInst(Trunks, P + Up * Len * 0.5f, FVector(W, W, Len + 8.f), FRotationMatrix::MakeFromZ(Up).Rotator());
		AddInst(Trunks, P + Up * Len, FVector(W * 1.12f, W * 1.12f, 6.f), FRotationMatrix::MakeFromZ(Up).Rotator());   // ringar på stammen
		P += Up * Len;
	}
	const FVector Top = P;
	AddInst(Trunks, Top + FVector(0, 0, 10.f), FVector(55.f, 55.f, 50.f) * Scale);

	// Palmblad: platta blad med en bild av småblad, i två varv. De inre pekar uppåt, de yttre hänger ner.
	const float Yaw0 = Rand.FRandRange(0.f, 360.f);
	const int32 NF = 14;
	for (int32 k = 0; k < NF; ++k)
	{
		const bool bInner = k >= 9;
		const float LeafYaw = Yaw0 + (bInner ? (k - 9) * 72.f + 20.f : k * 40.f) + Rand.FRandRange(-8.f, 8.f);
		const FVector Out = FRotator(0, LeafYaw, 0).Vector();
		const float Rise = bInner ? Rand.FRandRange(0.35f, 0.7f) : Rand.FRandRange(-0.45f, 0.05f);
		const FVector Dir = (Out + FVector(0, 0, Rise)).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Out).GetSafeNormal();
		const float L = (bInner ? 260.f : 380.f) * Scale * Rand.FRandRange(0.85f, 1.1f);
		const float W = (bInner ? 80.f : 115.f) * Scale;
		// Bladet vrids lite kring sin egen axel, som riktiga palmblad
		const FRotator R = FRotationMatrix::MakeFromXY(Dir, Side).Rotator() + FRotator(0, 0, Rand.FRandRange(-25.f, 25.f));
		AddInst(Leaves, Top + Dir * L * 0.5f, FVector(L, W, 100.f), R);
	}
}

void ASKCity::BuildStreetLamps()
{
	auto Lamp = [this](const FVector& Base, const FVector& Toward)
	{
		if (!IsClear(Base, 500.f)) return;
		AddInst(Poles, Base + FVector(0, 0, 450.f), FVector(16.f, 16.f, 900.f));
		const FVector Arm = Base + FVector(0, 0, 890.f) + Toward * 110.f;
		AddInst(Poles, Arm, FVector(10.f, 10.f, 220.f), FRotationMatrix::MakeFromZ(Toward).Rotator());
		AddInst(LampHeads, Base + FVector(0, 0, 875.f) + Toward * 220.f, FVector(70.f, 70.f, 14.f));
		LampSpots.Add(Base + FVector(0, 0, 860.f) + Toward * 220.f);
	};
	const float Off = RW + 90.f;
	for (int32 i = 0; i < NX; ++i)
	{
		for (int32 j = 0; j < NY - 1; ++j)
		{
			for (float y = HY(j) + SW + 1500.f; y < HY(j + 1) - SW - 500.f; y += 3000.f)
			{
				if (i > 0) Lamp(FVector(VX(i) - Off, y, Curb), FVector(1, 0, 0));
				if (i < NX - 1) Lamp(FVector(VX(i) + Off, y + 1500.f, Curb), FVector(-1, 0, 0));
			}
		}
	}
	for (int32 j = 0; j < NY; ++j)
	{
		for (int32 i = 0; i < NX - 1; ++i)
		{
			for (float x = VX(i) + SW + 1500.f; x < VX(i + 1) - SW - 500.f; x += 3000.f)
			{
				if (j > 0) Lamp(FVector(x, HY(j) - Off, Curb), FVector(0, 1, 0));
				if (j < NY - 1) Lamp(FVector(x + 1500.f, HY(j) + Off, Curb), FVector(0, -1, 0));
			}
		}
	}
}

void ASKCity::BuildTrafficLights()
{
	// En stolpe i varje hörn av korsningen. Lamporna pekar mot de bilar som kommer emot.
	auto Signal = [this](const FVector& Base, const FVector& Face, bool bNS)
	{
		AddInst(Poles, Base + FVector(0, 0, 230.f), FVector(14.f, 14.f, 460.f));
		const FVector Box = Base + FVector(0, 0, 470.f);
		AddInst(SignalHousings, Box, FVector(Face.X != 0 ? 30.f : 45.f, Face.Y != 0 ? 30.f : 45.f, 130.f));
		for (int32 k = 0; k < 3; ++k)
		{
			// k: 0 röd (överst), 1 gul, 2 grön
			const FVector P = Box + Face * 18.f + FVector(0, 0, 40.f - k * 40.f);
			AddInst(Bulbs[(bNS ? 0 : 3) + k], P, FVector(26.f, 26.f, 26.f));
		}
	};
	const float C = RW + 150.f;
	for (int32 i = 0; i < NX; ++i)
	{
		for (int32 j = 0; j < NY; ++j)
		{
			const FVector O(VX(i), HY(j), Curb);
			// Trafik i +Y (söderut) möter lampa på norra sidan, höger om dem
			Signal(O + FVector(-C, -C, 0), FVector(0, -1, 0), true);
			Signal(O + FVector(C, C, 0), FVector(0, 1, 0), true);
			// Trafik i +X kör på södra sidan och möter lampan i sydvästra hörnet, och tvärtom
			Signal(O + FVector(-C, C, 0), FVector(-1, 0, 0), false);
			Signal(O + FVector(C, -C, 0), FVector(1, 0, 0), false);
		}
	}
}

// ---------------------------------------------------------------- frågor

bool ASKCity::IsClear(const FVector& P, float R) const
{
	for (const FVector& K : KeepClear)
	{
		if (FVector::Dist2D(K, P) < R) return false;
	}
	return true;
}

bool ASKCity::IsOnRoad(float X, float Y) const
{
	const bool bInX = X > -RW && X < XE + RW, bInY = Y > -RW && Y < YE + RW;
	if (!bInX || !bInY) return false;
	const float DX = FMath::Abs(X - FMath::RoundToFloat(X / S) * S);
	const float DY = FMath::Abs(Y - FMath::RoundToFloat(Y / S) * S);
	return DX < RW || DY < RW;
}

bool ASKCity::RandomSidewalkPoint(const FVector& Near, float MinDist, float MaxDist, FVector& Out) const
{
	for (int32 Try = 0; Try < 30; ++Try)
	{
		const float Ang = FMath::FRandRange(0.f, 2 * PI);
		const float Dist = FMath::FRandRange(MinDist, MaxDist);
		float X = Near.X + FMath::Cos(Ang) * Dist, Y = Near.Y + FMath::Sin(Ang) * Dist;
		X = FMath::Clamp(X, 0.f, XE);
		Y = FMath::Clamp(Y, 0.f, YE);
		const float Side = FMath::RandBool() ? 1.f : -1.f;
		const float Walk = FMath::FRandRange(RW + 330.f, SW - 110.f) * Side;
		if (FMath::RandBool())
		{
			X = FMath::RoundToFloat(X / S) * S + Walk;
			const float LY = FMath::Fmod(Y, S);
			if (LY < SW || LY > S - SW) continue;
		}
		else
		{
			Y = FMath::RoundToFloat(Y / S) * S + Walk;
			const float LX = FMath::Fmod(X, S);
			if (LX < SW || LX > S - SW) continue;
		}
		if (X < RW || X > XE - RW || Y < RW || Y > YE - RW) continue;
		Out = FVector(X, Y, Curb + 96.f);
		return true;
	}
	return false;
}

int32 ASKCity::LightState(bool bNorthSouth) const
{
	const float Period = 26.f;
	const float T = FMath::Fmod(Time, Period);
	if (bNorthSouth)
	{
		if (T < 10.f) return 0;
		if (T < 13.f) return 1;
		return 2;
	}
	if (T < 13.f) return 2;
	if (T < 23.f) return 0;
	return 1;
}

FString ASKCity::GetClockText() const
{
	const int32 M = FMath::FloorToInt(Clock);
	return FString::Printf(TEXT("%02d:%02d"), (M / 60) % 24, M % 60);
}

// ---------------------------------------------------------------- tick

void ASKCity::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	Clock = FMath::Fmod(Clock + DeltaSeconds * MinutesPerSecond, 1440.f);

	UpdateSky(DeltaSeconds);

	// Trafikljusen
	const int32 NS = LightState(true), EW = LightState(false);
	const int32 Phase = NS * 3 + EW;
	if (Phase != LastLightPhase)
	{
		LastLightPhase = Phase;
		for (int32 k = 0; k < 3; ++k)
		{
			const bool bNSOn = (k == 0 && NS == 2) || (k == 1 && NS == 1) || (k == 2 && NS == 0);
			const bool bEWOn = (k == 0 && EW == 2) || (k == 1 && EW == 1) || (k == 2 && EW == 0);
			BulbMats[k]->SetScalarParameterValue(TEXT("Intensity"), bNSOn ? 40.f : 0.15f);
			BulbMats[3 + k]->SetScalarParameterValue(TEXT("Intensity"), bEWOn ? 40.f : 0.15f);
		}
	}

	LampTimer -= DeltaSeconds;
	if (LampTimer <= 0.f)
	{
		LampTimer = 0.4f;
		UpdateLampLights();
	}
}

void ASKCity::UpdateSky(float DeltaSeconds)
{
	// Solen går upp 06:00 och ner 20:30
	const float Hour = Clock / 60.f;
	const float DayFrac = (Hour - 6.f) / 14.5f;
	const float Elev = FMath::Sin(DayFrac * PI) * 62.f;    // negativ på natten
	const float SunYaw = 110.f + DayFrac * 150.f;
	Sun->SetWorldRotation(FRotator(-Elev, SunYaw, 0.f));
	Moon->SetWorldRotation(FRotator(-35.f, SunYaw + 160.f, 0.f));

	Night = FMath::Clamp((4.f - Elev) / 10.f, 0.f, 1.f);
	const float Golden = FMath::Clamp(1.f - FMath::Abs(Elev - 8.f) / 18.f, 0.f, 1.f);
	Sun->SetIntensity(FMath::Lerp(10.f, 0.f, Night));
	Sun->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor(1.f, 0.95f, 0.88f), FLinearColor(1.f, 0.62f, 0.35f), Golden));
	Moon->SetIntensity(Night * 0.35f);
	SkyLight->SetIntensity(FMath::Lerp(1.2f, 0.6f, Night));

	for (UMaterialInstanceDynamic* M : FacadeMats)
	{
		M->SetScalarParameterValue(TEXT("NightGlow"), Night);
	}
	for (UMaterialInstanceDynamic* M : BuildingMats)
	{
		M->SetScalarParameterValue(TEXT("NightGlow"), Night * 0.3f);
		// Skyltfönstren: svagt på dagen, lagom på kvällen (DX12 + Lumen förstärker ljuset)
		M->SetScalarParameterValue(TEXT("StoreGlow"), FMath::Lerp(0.12f, 0.06f, Night));
	}
	if (CrownMat) CrownMat->SetScalarParameterValue(TEXT("Intensity"), FMath::Lerp(1.f, 6.f, Night));
	for (UMaterialInstanceDynamic* M : NightGlowMats)
	{
		M->SetScalarParameterValue(TEXT("Intensity"), FMath::Lerp(2.f, 6.f, Night));
	}
	LampMat->SetScalarParameterValue(TEXT("Intensity"), Night > 0.3f ? 12.f * Night : 0.3f);
	PostProcess->Settings.AutoExposureBias = FMath::Lerp(0.6f, 0.4f, Night);
}

void ASKCity::UpdateLampLights()
{
	APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!P) return;
	const FVector Me = P->GetActorLocation();
	const bool bOn = Night > 0.3f;

	TArray<int32> Best;
	if (bOn)
	{
		TArray<TPair<float, int32>> D;
		D.Reserve(LampSpots.Num());
		for (int32 k = 0; k < LampSpots.Num(); ++k)
		{
			const float Dist = FVector::DistSquared2D(LampSpots[k], Me);
			if (Dist < FMath::Square(9000.f)) D.Add(TPair<float, int32>(Dist, k));
		}
		D.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
		for (int32 k = 0; k < D.Num() && k < LampPool.Num(); ++k) Best.Add(D[k].Value);
	}
	for (int32 k = 0; k < LampPool.Num(); ++k)
	{
		if (k < Best.Num())
		{
			LampPool[k]->SetWorldLocation(LampSpots[Best[k]] - FVector(0, 0, 30.f));
			LampPool[k]->SetIntensity(9000.f * Night);
		}
		else
		{
			LampPool[k]->SetIntensity(0.f);
		}
	}
}
