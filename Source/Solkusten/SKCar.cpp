#include "SKCar.h"
#include "SKFx.h"
#include "SKCity.h"
#include "SKMat.h"
#include "SKPlayer.h"
#include "SKPed.h"
#include "SKGameMode.h"
#include "SKPlayerController.h"
#include "SKAudio.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EnhancedInputComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

using namespace SKGrid;

namespace
{
	const int32 RingN = 12;   // punkter runt karossen i varje tvärsnitt
	const int32 SecN = 46;    // tvärsnitt längs bilen

	float Smooth01(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }

	struct FProfile { TArray<FVector2D> Keys; };

	float EvalKeys(const TArray<FVector2D>& K, float T)
	{
		if (T <= K[0].X) return K[0].Y;
		for (int32 i = 1; i < K.Num(); ++i)
		{
			if (T <= K[i].X)
			{
				const float A = (T - K[i - 1].X) / FMath::Max(K[i].X - K[i - 1].X, 1e-4f);
				return FMath::Lerp(K[i - 1].Y, K[i].Y, Smooth01(A));
			}
		}
		return K.Last().Y;
	}

	TArray<FVector2D> KeysFor(ESKCarModel M)
	{
		switch (M)
		{
		case ESKCarModel::Sports:
			return { {0.f, 62.f}, {0.05f, 88.f}, {0.2f, 92.f}, {0.44f, 120.f}, {0.6f, 119.f}, {0.77f, 84.f}, {0.96f, 74.f}, {1.f, 58.f} };
		case ESKCarModel::SUV:
			return { {0.f, 86.f}, {0.04f, 114.f}, {0.09f, 172.f}, {0.72f, 178.f}, {0.84f, 124.f}, {0.97f, 114.f}, {1.f, 88.f} };
		case ESKCarModel::Pickup:
			return { {0.f, 92.f}, {0.02f, 112.f}, {0.42f, 113.f}, {0.45f, 172.f}, {0.7f, 175.f}, {0.8f, 124.f}, {0.97f, 116.f}, {1.f, 92.f} };
		default:
			return { {0.f, 70.f}, {0.04f, 95.f}, {0.19f, 100.f}, {0.36f, 141.f}, {0.6f, 143.f}, {0.78f, 100.f}, {0.96f, 88.f}, {1.f, 68.f} };
		}
	}

	// Ytnormal för en triangel så som Unreal räknar den
	FVector TriNormal(const FVector& A, const FVector& B, const FVector& C)
	{
		return FVector::CrossProduct(B - C, A - C);
	}
}

ASKCar::ASKCar()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Disabled;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(FVector(230.f, 92.f, 60.f));
	Box->SetCollisionObjectType(ECC_Vehicle);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetCanEverAffectNavigation(false);

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Box);

	Body = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Visual);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->bUseAsyncCooking = true;

	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(Box);
	Boom->SetRelativeLocation(FVector(0, 0, 80.f));
	Boom->TargetArmLength = 620.f;
	Boom->SocketOffset = FVector(0, 0, 90.f);
	Boom->bUsePawnControlRotation = true;
	Boom->bEnableCameraLag = true;
	Boom->CameraLagSpeed = 9.f;
	Boom->bEnableCameraRotationLag = true;
	Boom->CameraRotationLagSpeed = 10.f;
	Boom->ProbeSize = 16.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Boom, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(80.f);
	Camera->SetRelativeRotation(FRotator(-6.f, 0, 0));

	HeadLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadLight"));
	HeadLight->SetupAttachment(Visual);
	HeadLight->SetIntensity(0.f);
	HeadLight->SetAttenuationRadius(4500.f);
	HeadLight->SetOuterConeAngle(38.f);
	HeadLight->SetInnerConeAngle(18.f);
	HeadLight->SetLightColor(FLinearColor(1.f, 0.95f, 0.85f));
	HeadLight->SetCastShadows(false);

	SirenLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Siren"));
	SirenLight->SetupAttachment(Visual);
	SirenLight->SetIntensity(0.f);
	SirenLight->SetAttenuationRadius(1600.f);
	SirenLight->SetCastShadows(false);

	FireLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Fire"));
	FireLight->SetupAttachment(Visual);
	FireLight->SetIntensity(0.f);
	FireLight->SetAttenuationRadius(900.f);
	FireLight->SetLightColor(FLinearColor(1.f, 0.45f, 0.1f));
	FireLight->SetCastShadows(false);
}

ASKCity* ASKCar::City() const
{
	return SKGetCity(GetWorld());
}

void ASKCar::Setup(ESKCarModel InModel, const FLinearColor& Paint, ESKCarMode InMode)
{
	Model = InModel;
	PaintColor = Paint;
	switch (Model)
	{
	case ESKCarModel::Sports: Len = 450.f; Wid = 196.f; Height = 120.f; Belt = 82.f; Ride = 13.f; WheelR = 34.f; WheelBase = 265.f; break;
	case ESKCarModel::SUV:    Len = 480.f; Wid = 198.f; Height = 178.f; Belt = 112.f; Ride = 26.f; WheelR = 40.f; WheelBase = 285.f; break;
	case ESKCarModel::Pickup: Len = 530.f; Wid = 200.f; Height = 175.f; Belt = 112.f; Ride = 28.f; WheelR = 41.f; WheelBase = 320.f; break;
	default:                  Len = 470.f; Wid = 186.f; Height = 143.f; Belt = 92.f; Ride = 17.f; WheelR = 34.f; WheelBase = 280.f; break;
	}
	PaintMat = SKMat::Surface(this, PaintColor, 0.45f, 0.3f);
	GlassMat = SKMat::Surface(this, FLinearColor(0.01f, 0.012f, 0.016f), 0.15f, 0.06f);
	// Riktiga bilar från Epics City Sample Vehicles om de finns, annars kroppen vi bygger själva
	bReal = SetupRealMesh();
	const float HalfZ = (Height - Ride) * 0.5f;
	Box->SetBoxExtent(FVector(Len * 0.5f, Wid * 0.5f, HalfZ));
	Visual->SetRelativeLocation(FVector(0, 0, -(Ride + HalfZ)));
	if (!bReal)
	{
		BuildBody();
		AddWheels();
		AddDetails();
	}
	EngineAudio = SKAudio::MakeLoop(this, Box, TEXT("SFX_Engine"), 3500.f);
	SkidAudio = SKAudio::MakeLoop(this, Box, TEXT("SFX_Skid"), 3000.f);
	SetMode(InMode);
	Yaw = GetActorRotation().Yaw;
}

void ASKCar::BeginPlay()
{
	Super::BeginPlay();
}

// ---------------------------------------------------------------- karossen

float ASKCar::ProfileTop(float T) const
{
	return EvalKeys(KeysFor(Model), T);
}

float ASKCar::CabinFactor(float T) const
{
	return FMath::Clamp((ProfileTop(T) - Belt - 12.f) / 28.f, 0.f, 1.f);
}

void ASKCar::BuildBody()
{
	NSec = SecN;
	NRing = RingN;
	Grid.SetNum(NSec * NRing);
	GridGlass.Init(0, NSec * NRing);
	const float W2 = Wid * 0.5f;
	const float FrontAxle = WheelBase * 0.5f, RearAxle = -WheelBase * 0.5f;
	const float Arch = WheelR + 9.f;

	for (int32 s = 0; s < NSec; ++s)
	{
		const float T = float(s) / float(NSec - 1);
		const float X = (T - 0.5f) * Len;
		const float Top = ProfileTop(T);
		const float C = CabinFactor(T);
		// Rundade hörn sett uppifrån
		const float E = FMath::Abs(2.f * T - 1.f);
		const float Plan = 0.84f + 0.16f * FMath::Sqrt(FMath::Max(0.f, 1.f - FMath::Pow(E, 9.f)));
		const float HW = W2 * Plan;
		// Hjulhus
		float Z0 = Ride + 6.f;
		for (float Ax : { FrontAxle, RearAxle })
		{
			const float DX = X - Ax;
			if (FMath::Abs(DX) < Arch) Z0 = FMath::Max(Z0, WheelR + FMath::Sqrt(Arch * Arch - DX * DX) - 4.f);
		}
		Z0 = FMath::Min(Z0, Belt - 22.f);
		const float ZSide = FMath::Min(FMath::Max(Z0 + 12.f, Ride + 40.f), Belt - 8.f);
		const float ZUp = Belt + (Top - Belt) * 0.55f;
		const float WU = HW * FMath::Lerp(0.97f, 0.83f, C);
		const float WT = HW * FMath::Lerp(0.9f, 0.7f, C);

		// Höger sida nerifrån och upp (y positiv)
		const FVector Right[6] = {
			FVector(X, HW * 0.80f, Ride + 2.f),
			FVector(X, HW * 0.97f, Z0),
			FVector(X, HW, ZSide),
			FVector(X, HW * 0.995f, Belt),
			FVector(X, WU, ZUp),
			FVector(X, WT, Top),
		};
		for (int32 r = 0; r < 6; ++r)
		{
			Grid[s * NRing + r] = Right[r];
			Grid[s * NRing + (NRing - 1 - r)] = FVector(Right[r].X, -Right[r].Y, Right[r].Z);
		}
		// Fönster: banden ovanför gördellinjen där taket är högt
		if (C > 0.55f)
		{
			GridGlass[s * NRing + 3] = 1;
			GridGlass[s * NRing + 4] = 1;
		}
	}
	RebuildMesh();
}

void ASKCar::RebuildMesh()
{
	// Mjuka normaler: medelvärde av närliggande ytor
	TArray<FVector> N;
	N.Init(FVector::ZeroVector, Grid.Num());
	const FVector Mid(0, 0, Height * 0.5f);
	auto At = [this](int32 s, int32 r) { return Grid[s * NRing + ((r + NRing) % NRing)]; };
	for (int32 s = 0; s < NSec - 1; ++s)
	{
		for (int32 r = 0; r < NRing; ++r)
		{
			const FVector A = At(s, r), B = At(s + 1, r), Cc = At(s + 1, r + 1), D = At(s, r + 1);
			FVector Fn = FVector::CrossProduct(Cc - A, D - B).GetSafeNormal();
			if (FVector::DotProduct(Fn, (A + Cc) * 0.5f - Mid) < 0.f) Fn = -Fn;
			N[s * NRing + r] += Fn; N[(s + 1) * NRing + r] += Fn;
			N[(s + 1) * NRing + (r + 1) % NRing] += Fn; N[s * NRing + (r + 1) % NRing] += Fn;
		}
	}
	for (FVector& V : N) V = V.GetSafeNormal();

	TArray<FVector> V[2], Nn[2];
	TArray<int32> Tri[2];
	TArray<FVector2D> UV[2];

	auto Quad = [&](int32 Sec, const FVector& A, const FVector& B, const FVector& C, const FVector& D,
		const FVector& NA, const FVector& NB, const FVector& NC, const FVector& ND)
	{
		TArray<FVector>& Vs = V[Sec];
		const int32 Base = Vs.Num();
		Vs.Add(A); Vs.Add(B); Vs.Add(C); Vs.Add(D);
		Nn[Sec].Add(NA); Nn[Sec].Add(NB); Nn[Sec].Add(NC); Nn[Sec].Add(ND);
		UV[Sec].Add(FVector2D(0, 0)); UV[Sec].Add(FVector2D(1, 0)); UV[Sec].Add(FVector2D(1, 1)); UV[Sec].Add(FVector2D(0, 1));
		const FVector Want = NA + NB + NC + ND;
		if (FVector::DotProduct(TriNormal(A, B, C), Want) >= 0.f)
		{
			Tri[Sec].Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 });
		}
		else
		{
			Tri[Sec].Append({ Base, Base + 2, Base + 1, Base, Base + 3, Base + 2 });
		}
	};

	for (int32 s = 0; s < NSec - 1; ++s)
	{
		for (int32 r = 0; r < NRing; ++r)
		{
			const int32 r1 = (r + 1) % NRing;
			const int32 iA = s * NRing + r, iB = (s + 1) * NRing + r, iC = (s + 1) * NRing + r1, iD = s * NRing + r1;
			// Fönsterband: mellan punkt 3→5 på höger sida (index 3,4) och vänster (index 7,8)
			const bool bGlassRow = (r == 3 || r == 4 || r == NRing - 5 || r == NRing - 6);
			bool bGlass = bGlassRow && GridGlass[s * NRing + 3] && GridGlass[(s + 1) * NRing + 3];
			// Vindruta och bakruta: den lutande delen av taket
			if (r == 5 && GridGlass[s * NRing + 3] && GridGlass[(s + 1) * NRing + 3])
			{
				const FVector& P0 = Grid[s * NRing + 5];
				const FVector& P1 = Grid[(s + 1) * NRing + 5];
				const float Slope = FMath::Abs(P1.Z - P0.Z) / FMath::Max(FMath::Abs(P1.X - P0.X), 1.f);
				bGlass = Slope > 0.18f;
			}
			Quad(bGlass ? 1 : 0, Grid[iA], Grid[iB], Grid[iC], Grid[iD], N[iA], N[iB], N[iC], N[iD]);
		}
	}
	// Ändar (fram och bak) som solfjädrar
	for (int32 End = 0; End < 2; ++End)
	{
		const int32 s = End == 0 ? 0 : NSec - 1;
		FVector Center(0, 0, 0);
		for (int32 r = 0; r < NRing; ++r) Center += Grid[s * NRing + r];
		Center /= NRing;
		const FVector EndN(End == 0 ? -1.f : 1.f, 0, 0);
		for (int32 r = 0; r < NRing; ++r)
		{
			const FVector A = Grid[s * NRing + r], B = Grid[s * NRing + (r + 1) % NRing];
			Quad(0, Center, A, B, Center, EndN, EndN, EndN, EndN);
		}
	}

	const TArray<FLinearColor> NoColors;
	const TArray<FProcMeshTangent> NoTangents;
	Body->CreateMeshSection_LinearColor(0, V[0], Tri[0], Nn[0], UV[0], NoColors, NoTangents, false);
	Body->CreateMeshSection_LinearColor(1, V[1], Tri[1], Nn[1], UV[1], NoColors, NoTangents, false);
	Body->SetMaterial(0, PaintMat);
	Body->SetMaterial(1, GlassMat);
}

void ASKCar::AddWheels()
{
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* Tire = SKMat::Surface(this, FLinearColor(0.02f, 0.02f, 0.022f), 0.f, 0.9f);
	UMaterialInterface* Rim = SKMat::Surface(this, FLinearColor(0.75f, 0.76f, 0.78f), 1.f, 0.25f);
	const float TrackY = Wid * 0.5f - 16.f;
	for (int32 k = 0; k < 4; ++k)
	{
		const bool bFront = k < 2;
		const float Side = (k % 2 == 0) ? -1.f : 1.f;
		USceneComponent* SteerC = NewObject<USceneComponent>(this);
		SteerC->SetupAttachment(Visual);
		SteerC->SetRelativeLocation(FVector(bFront ? WheelBase * 0.5f : -WheelBase * 0.5f, Side * TrackY, WheelR));
		SteerC->RegisterComponent();
		USceneComponent* SpinC = NewObject<USceneComponent>(this);
		SpinC->SetupAttachment(SteerC);
		SpinC->RegisterComponent();

		UStaticMeshComponent* T = NewObject<UStaticMeshComponent>(this);
		T->SetStaticMesh(Cyl);
		T->SetupAttachment(SpinC);
		T->SetRelativeRotation(FRotator(0, 0, 90.f));
		T->SetRelativeScale3D(FVector(WheelR * 2.f, WheelR * 2.f, 25.f) / 100.f);
		T->SetMaterial(0, Tire);
		T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		T->RegisterComponent();

		UStaticMeshComponent* R = NewObject<UStaticMeshComponent>(this);
		R->SetStaticMesh(Cyl);
		R->SetupAttachment(SpinC);
		R->SetRelativeLocation(FVector(0, Side * 4.f, 0));
		R->SetRelativeRotation(FRotator(0, 0, 90.f));
		R->SetRelativeScale3D(FVector(WheelR * 1.3f, WheelR * 1.3f, 26.f) / 100.f);
		R->SetMaterial(0, Rim);
		R->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		R->RegisterComponent();

		// Ekrar så att man ser att hjulet snurrar
		for (int32 e = 0; e < 3; ++e)
		{
			UStaticMeshComponent* Sp = NewObject<UStaticMeshComponent>(this);
			Sp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			Sp->SetupAttachment(SpinC);
			Sp->SetRelativeLocation(FVector(0, Side * 14.f, 0));
			Sp->SetRelativeRotation(FRotator(e * 60.f, 0, 0));
			Sp->SetRelativeScale3D(FVector(WheelR * 1.25f, 2.f, 5.f) / 100.f);
			Sp->SetMaterial(0, Tire);
			Sp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Sp->RegisterComponent();
		}
		WheelSteer.Add(SteerC);
		WheelSpin.Add(SpinC);
	}
}

void ASKCar::AddDetails()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	auto Part = [this, Cube](USceneComponent* Parent, const FVector& At, const FVector& Size, UMaterialInterface* M, const FRotator& R = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(Cube);
		C->SetupAttachment(Parent);
		C->SetRelativeLocation(At);
		C->SetRelativeRotation(R);
		C->SetRelativeScale3D(Size / 100.f);
		C->SetMaterial(0, M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(Size.Z > 6.f);
		C->RegisterComponent();
		return C;
	};
	const float FX = Len * 0.5f, W2 = Wid * 0.5f;
	const float FrontTop = ProfileTop(0.985f), RearTop = ProfileTop(0.015f);
	HeadMat = SKMat::Glow(this, FLinearColor(1.f, 0.96f, 0.88f), 2.f);
	TailMat = SKMat::Glow(this, FLinearColor(1.f, 0.05f, 0.03f), 2.f);
	UMaterialInterface* Dark = SKMat::Surface(this, FLinearColor(0.03f, 0.03f, 0.035f), 0.4f, 0.4f);
	UMaterialInterface* Chrome = SKMat::Surface(this, FLinearColor(0.8f, 0.8f, 0.82f), 1.f, 0.15f);
	UMaterialInterface* Plate = SKMat::Surface(this, FLinearColor(0.95f, 0.95f, 0.9f), 0.f, 0.5f);

	const float LZ = FrontTop - 16.f, TZ = RearTop - 14.f;
	for (float Sd : { -1.f, 1.f })
	{
		Part(Visual, FVector(FX * 0.985f - 4.f, Sd * W2 * 0.68f, LZ), FVector(10.f, 42.f, 14.f), HeadMat);
		Part(Visual, FVector(-FX * 0.985f + 4.f, Sd * W2 * 0.7f, TZ), FVector(10.f, 46.f, 13.f), TailMat);
		// Backspeglar
		Part(Visual, FVector(FX * 0.2f, Sd * (W2 + 8.f), Belt + 14.f), FVector(16.f, 18.f, 12.f), PaintMat);
	}
	Part(Visual, FVector(FX * 0.99f - 2.f, 0, LZ - 4.f), FVector(8.f, W2 * 0.7f, 18.f), Dark);       // grill
	Part(Visual, FVector(FX * 0.99f, 0, Ride + 22.f), FVector(14.f, Wid * 0.86f, 16.f), Dark);       // stötfångare fram
	Part(Visual, FVector(-FX * 0.99f, 0, Ride + 22.f), FVector(14.f, Wid * 0.86f, 16.f), Dark);      // stötfångare bak
	Part(Visual, FVector(-FX * 0.99f - 6.f, 0, Ride + 42.f), FVector(2.f, 52.f, 12.f), Plate);       // registreringsskylt
	Part(Visual, FVector(-FX * 0.99f + 10.f, W2 * 0.4f, Ride + 8.f), FVector(20.f, 8.f, 8.f), Chrome); // avgasrör

	HeadLight->SetRelativeLocation(FVector(FX + 10.f, 0, LZ));
	HeadLight->SetRelativeRotation(FRotator(-6.f, 0, 0));

	// Dörrar (syns när de öppnas)
	const float HingeX = WheelBase * 0.5f - WheelR - 25.f;
	const float DoorLen = 115.f;
	for (int32 k = 0; k < 2; ++k)
	{
		const float Sd = k == 0 ? -1.f : 1.f;
		USceneComponent* Hinge = NewObject<USceneComponent>(this);
		Hinge->SetupAttachment(Visual);
		Hinge->SetRelativeLocation(FVector(HingeX, Sd * (W2 - 3.f), 0));
		Hinge->RegisterComponent();
		Part(Hinge, FVector(-DoorLen * 0.5f, Sd * 2.f, (Ride + 14.f + Belt) * 0.5f), FVector(DoorLen, 7.f, Belt - Ride - 14.f), PaintMat);
		Part(Hinge, FVector(-DoorLen * 0.5f, Sd * 7.f, Belt * 0.75f), FVector(26.f, 4.f, 4.f), Chrome);
		const float WinTop = FMath::Max(Belt + 10.f, ProfileTop(0.5f + (HingeX - DoorLen * 0.5f) / Len) - 12.f);
		Part(Hinge, FVector(-DoorLen * 0.5f, Sd * -1.f, (Belt + WinTop) * 0.5f), FVector(DoorLen - 14.f, 4.f, WinTop - Belt), GlassMat);
		Part(Hinge, FVector(-DoorLen * 0.5f, 0.f, Belt), FVector(DoorLen, 8.f, 6.f), PaintMat);
		Hinge->SetVisibility(false, true);
		Doors.Add(Hinge);
	}

	// Eld (syns bara när bilen är svårt skadad)
	UMaterialInterface* FireM = SKMat::Glow(this, FLinearColor(1.f, 0.35f, 0.05f), 12.f);
	for (int32 k = 0; k < 4; ++k)
	{
		UStaticMeshComponent* F = NewObject<UStaticMeshComponent>(this);
		F->SetStaticMesh(Cone);
		F->SetupAttachment(Visual);
		F->SetRelativeLocation(FVector(FX * 0.6f + (k - 1.5f) * 18.f, (k % 2 ? 20.f : -20.f), ProfileTop(0.85f) + 20.f));
		F->SetRelativeScale3D(FVector(0.35f, 0.35f, 0.6f));
		F->SetMaterial(0, FireM);
		F->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		F->SetCastShadow(false);
		F->SetVisibility(false);
		F->RegisterComponent();
		SmokePuffs.Add(F);
	}
	FireLight->SetRelativeLocation(FVector(FX * 0.6f, 0, ProfileTop(0.85f) + 60.f));
}

// ---------------------------------------------------------------- läge

void ASKCar::SetMode(ESKCarMode InMode)
{
	Mode = InMode;
	if (Mode == ESKCarMode::Police && !bPolice)
	{
		bPolice = true;
		if (BodyMesh) BodyMesh->SetCustomPrimitiveDataFloat(0, 7.f);
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		SirenRed = SKMat::Glow(this, FLinearColor(1.f, 0.05f, 0.05f), 2.f);
		SirenBlue = SKMat::Glow(this, FLinearColor(0.05f, 0.2f, 1.f), 2.f);
		const float RoofZ = bReal ? Height + 4.f : ProfileTop(0.5f) + 6.f;
		for (int32 k = 0; k < 2; ++k)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(Cube);
			C->SetupAttachment(Visual);
			C->SetRelativeLocation(FVector(-10.f, k == 0 ? -28.f : 28.f, RoofZ));
			C->SetRelativeScale3D(FVector(0.22f, 0.5f, 0.12f));
			C->SetMaterial(0, k == 0 ? SirenRed : SirenBlue);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->RegisterComponent();
		}
		// Blå rand längs sidorna
		UMaterialInterface* Stripe = SKMat::Surface(this, FLinearColor(0.02f, 0.12f, 0.6f), 0.3f, 0.3f);
		for (float Sd : { -1.f, 1.f })
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(Cube);
			C->SetupAttachment(Visual);
			C->SetRelativeLocation(FVector(0, Sd * (Wid * 0.5f + 0.5f), bReal ? Height * 0.42f : Belt - 22.f));
			C->SetRelativeScale3D(FVector(Len * 0.8f, 2.f, 16.f) / 100.f);
			C->SetMaterial(0, Stripe);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->RegisterComponent();
		}
		SirenLight->SetRelativeLocation(FVector(0, 0, RoofZ + 30.f));
		SirenAudio = SKAudio::MakeLoop(this, Box, TEXT("SFX_Siren"), 9000.f);
	}
	if (Mode == ESKCarMode::Traffic || Mode == ESKCarMode::Police) bHasDriver = true;
}

void ASKCar::PlaceOnRoad(bool bNS, int32 Index, int32 Dir, float Along)
{
	bNSRoad = bNS;
	RoadIndex = Index;
	RoadDir = Dir;
	const FVector P = LanePoint(bNS, Index, Dir, Along);
	Yaw = bNS ? (Dir > 0 ? 90.f : -90.f) : (Dir > 0 ? 0.f : 180.f);
	SetActorLocationAndRotation(P + FVector(0, 0, Ride + (Height - Ride) * 0.5f + 2.f), FRotator(0, Yaw, 0));
	NextNode = FMath::RoundToInt(Along / S) + Dir;
	if (Dir > 0 && Along > NextNode * S) NextNode++;
	if (Dir < 0 && Along < NextNode * S) NextNode--;
	ChooseNextTurn();
}

FVector ASKCar::LanePoint(bool bNS, int32 Index, int32 Dir, float Along) const
{
	return bNS ? FVector(VX(Index) - Dir * Lane, Along, 0.f) : FVector(Along, HY(Index) + Dir * Lane, 0.f);
}

float ASKCar::AlongOf(const FVector& P) const
{
	return bNSRoad ? P.Y : P.X;
}

void ASKCar::ChooseNextTurn()
{
	const int32 Count = bNSRoad ? NY : NX;          // noder längs vägen
	const int32 OtherCount = bNSRoad ? NX : NY;     // vägar på andra ledden
	NextNode = FMath::Clamp(NextNode, 0, Count - 1);
	TArray<TTuple<bool, int32, int32, float>> Opt; // NS?, index, riktning, vikt
	if (NextNode + RoadDir >= 0 && NextNode + RoadDir < Count) Opt.Add(MakeTuple(bNSRoad, RoadIndex, RoadDir, 0.55f));
	for (int32 D2 : { -1, 1 })
	{
		if (RoadIndex + D2 >= 0 && RoadIndex + D2 < OtherCount) Opt.Add(MakeTuple(!bNSRoad, NextNode, D2, 0.25f));
	}
	if (Opt.Num() == 0) { bNextNS = bNSRoad; NextIndex = RoadIndex; NextDir = -RoadDir; return; }
	float Sum = 0.f;
	for (auto& O : Opt) Sum += O.Get<3>();
	float Pick = FMath::FRand() * Sum;
	for (auto& O : Opt)
	{
		Pick -= O.Get<3>();
		if (Pick <= 0.f) { bNextNS = O.Get<0>(); NextIndex = O.Get<1>(); NextDir = O.Get<2>(); return; }
	}
	bNextNS = Opt.Last().Get<0>(); NextIndex = Opt.Last().Get<1>(); NextDir = Opt.Last().Get<2>();
}

// ---------------------------------------------------------------- inmatning

void ASKCar::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	ASKPlayerController* PC = Cast<ASKPlayerController>(GetController());
	if (!EIC || !PC || !PC->Move) return;
	EIC->BindAction(PC->Move, ETriggerEvent::Triggered, this, &ASKCar::OnMove);
	EIC->BindAction(PC->Move, ETriggerEvent::Completed, this, &ASKCar::OnMoveDone);
	EIC->BindAction(PC->Look, ETriggerEvent::Triggered, this, &ASKCar::OnLook);
	EIC->BindAction(PC->Handbrake, ETriggerEvent::Started, this, &ASKCar::OnHandbrake);
	EIC->BindAction(PC->Handbrake, ETriggerEvent::Completed, this, &ASKCar::OnHandbrakeDone);
	EIC->BindAction(PC->Interact, ETriggerEvent::Started, this, &ASKCar::OnExit);
	EIC->BindAction(PC->Horn, ETriggerEvent::Started, this, &ASKCar::OnHorn);
	EIC->BindAction(PC->Phone, ETriggerEvent::Started, this, &ASKCar::OnRadio);
	EIC->BindAction(PC->CameraView, ETriggerEvent::Started, this, &ASKCar::OnCamera);
}

void ASKCar::OnMove(const FInputActionValue& V)
{
	const FVector2D A = V.Get<FVector2D>();
	Throttle = FMath::Clamp(A.Y, -1.f, 1.f);
	Steer = FMath::Clamp(A.X, -1.f, 1.f);
}

void ASKCar::OnMoveDone(const FInputActionValue& V) { Throttle = 0.f; Steer = 0.f; }

void ASKCar::OnLook(const FInputActionValue& V)
{
	const FVector2D A = V.Get<FVector2D>();
	AddControllerYawInput(A.X);
	AddControllerPitchInput(A.Y);
	if (!A.IsNearlyZero()) LastLook = Time;
}

void ASKCar::OnHandbrake(const FInputActionValue& V) { bHandbrake = true; }
void ASKCar::OnHandbrakeDone(const FInputActionValue& V) { bHandbrake = false; }

void ASKCar::OnExit(const FInputActionValue& V)
{
	if (Driver && FMath::Abs(Speed) < 350.f)
	{
		Driver->BeginExitCar(this);
	}
}

void ASKCar::OnRadio(const FInputActionValue& V)
{
	if (ASKGameMode* GM = SKGetGameMode(this)) GM->NextRadio();
}

void ASKCar::OnHorn(const FInputActionValue& V)
{
	HornTime = 0.6f;
	SKAudio::PlayAt(this, TEXT("SFX_Horn"), GetActorLocation(), 0.8f, 1.f, 5000.f);
	if (ASKGameMode* GM = SKGetGameMode(this)) GM->ScarePedsNear(GetActorLocation() + GetActorForwardVector() * 600.f, 1200.f);
}

void ASKCar::OnCamera(const FInputActionValue& V)
{
	CamStep = (CamStep + 1) % 3;
	CamDist = CamStep == 0 ? 460.f : (CamStep == 1 ? 620.f : 900.f);
}

// ---------------------------------------------------------------- förare

void ASKCar::PlayerEntered(ASKPlayer* Player)
{
	Driver = Player;
	Mode = ESKCarMode::Player;
	bHasDriver = false;
	Throttle = Steer = 0.f;
	bHandbrake = false;
	LastLook = -100.f;
}

void ASKCar::DriverLeft()
{
	Driver = nullptr;
	Mode = ESKCarMode::Parked;
	Throttle = Steer = 0.f;
	bHandbrake = false;
}

void ASKCar::SnapToRoad()
{
	// Hitta närmaste väg och körriktning utifrån hur bilen står
	const FVector P = GetActorLocation();
	const float Y = FRotator::NormalizeAxis(Yaw);
	const bool bNS = FMath::Abs(FMath::Abs(Y) - 90.f) < 45.f;
	const int32 Dir = bNS ? (Y > 0.f ? 1 : -1) : (FMath::Abs(Y) < 90.f ? 1 : -1);
	const int32 Index = bNS ? FMath::Clamp(FMath::RoundToInt(P.X / S), 0, NX - 1) : FMath::Clamp(FMath::RoundToInt(P.Y / S), 0, NY - 1);
	const float Along = bNS ? FMath::Clamp(P.Y, 0.f, YE) : FMath::Clamp(P.X, 0.f, XE);
	PlaceOnRoad(bNS, Index, Dir, Along);
}

void ASKCar::SetDoorOpen(int32 Side, bool bOpen)
{
	const int32 K = Side < 0 ? 0 : 1;
	const float Want = bOpen ? 68.f : 0.f;
	if (DoorTarget[K] != Want)
	{
		SKAudio::PlayAt(this, bOpen ? TEXT("SFX_DoorOpen") : TEXT("SFX_DoorClose"), GetActorLocation(), 0.8f, FMath::FRandRange(0.95f, 1.05f), 1500.f);
	}
	DoorTarget[K] = Want;
}

FVector ASKCar::GetDoorStandPoint(int32 Side) const
{
	const float HingeX = WheelBase * 0.5f - WheelR - 25.f;
	const FVector Local(HingeX - 95.f, Side * (Wid * 0.5f + 85.f), 0.f);
	const FVector P = GetActorTransform().TransformPosition(Local);
	return FVector(P.X, P.Y, GetActorLocation().Z - (Height - Ride) * 0.5f - Ride);
}

FVector ASKCar::GetSeatHip() const
{
	// Bilens mitt ligger halvvägs upp i karossen; sätet sitter en bit ovanför golvet, till vänster
	const float HalfZ = (Height - Ride) * 0.5f;
	const float GroundZ = -(Ride + HalfZ + 1.f);
	return GetActorTransform().TransformPosition(FVector(-Len * 0.05f, -Wid * 0.2f, GroundZ + Height * 0.36f));
}

FVector ASKCar::GetSeatPoint() const
{
	return GetActorTransform().TransformPosition(FVector(-20.f, -36.f, 0.f));
}

// ---------------------------------------------------------------- tick

void ASKCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	Time += Dt;
	LastImpact -= Dt;
	CrashCooldown -= Dt;
	HornTime -= Dt;

	if (IsWrecked())
	{
		Throttle = 0.f; Steer = 0.f;
	}
	else if (Mode == ESKCarMode::Traffic && bHasDriver)
	{
		TickAI(Dt);
	}
	else if (Mode == ESKCarMode::Police)
	{
		TickPolice(Dt);
	}
	else if (Mode == ESKCarMode::Parked)
	{
		Throttle = 0.f; Steer = 0.f;
		// Parkerade bilar ska stå med hjulen på marken, inte sväva
		if (GroundSnaps < 3 && FollowGround(10.f)) ++GroundSnaps;
	}

	if (Mode != ESKCarMode::Parked || FMath::Abs(Speed) > 1.f)
	{
		TickDrive(Dt);
	}
	TickVisuals(Dt);
}

void ASKCar::TickDrive(float Dt)
{
	float Max = 4400.f, Accel = 950.f;
	switch (Model)
	{
	case ESKCarModel::Sports: Max = 5600.f; Accel = 1350.f; break;
	case ESKCarModel::SUV: Max = 4000.f; Accel = 820.f; break;
	case ESKCarModel::Pickup: Max = 3900.f; Accel = 800.f; break;
	default: break;
	}
	if (bPolice) { Max = 5200.f; Accel = 1200.f; }
	const float Health01 = FMath::Clamp(Health / 100.f, 0.3f, 1.f);
	Max *= Health01;

	const float OldSpeed = Speed;
	if (Throttle > 0.05f)
	{
		if (Speed < -60.f) Speed += 3000.f * Throttle * Dt;
		else Speed += Accel * Throttle * FMath::Max(0.f, 1.f - FMath::Square(Speed / Max)) * Dt;
	}
	else if (Throttle < -0.05f)
	{
		if (Speed > 60.f) Speed += 3000.f * Throttle * Dt;
		else Speed = FMath::Max(Speed + 750.f * Throttle * Dt, -1000.f);
	}
	else
	{
		const float Coast = (170.f + 0.12f * FMath::Abs(Speed)) * Dt;
		Speed = FMath::Abs(Speed) < Coast ? 0.f : Speed - FMath::Sign(Speed) * Coast;
	}
	if (bHandbrake)
	{
		const float B = 950.f * Dt;
		Speed = FMath::Abs(Speed) < B ? 0.f : Speed - FMath::Sign(Speed) * B;
	}

	// Styrning: mindre styrutslag i hög fart
	const float SpeedFrac = FMath::Clamp(FMath::Abs(Speed) / Max, 0.f, 1.f);
	const float MaxSteer = FMath::Lerp(36.f, 9.f, FMath::Clamp(SpeedFrac * 1.3f, 0.f, 1.f));
	SteerAngle = FMath::FInterpTo(SteerAngle, Steer * MaxSteer, Dt, 7.f);
	float YawRate = FMath::RadiansToDegrees(Speed * FMath::Tan(FMath::DegreesToRadians(SteerAngle)) / WheelBase);
	if (bHandbrake && FMath::Abs(Speed) > 600.f) YawRate *= 1.7f;
	Yaw += YawRate * Dt;

	// Sladd: bilen glider utåt i kurvor, mycket mer med handbromsen
	const float Slip = bHandbrake ? 0.55f : 0.07f;
	SideVel -= FMath::DegreesToRadians(YawRate) * Speed * Slip * Dt;
	SideVel = FMath::FInterpTo(SideVel, 0.f, Dt, bHandbrake ? 0.9f : 5.5f);
	SideVel = FMath::Clamp(SideVel, -1800.f, 1800.f);

	const FRotator R(0, Yaw, 0);
	const FVector Fwd = R.Vector();
	const FVector Right = FRotationMatrix(R).GetUnitAxis(EAxis::Y);
	SetActorRotation(R);
	MoveWithCollision((Fwd * Speed + Right * SideVel) * Dt, Dt);
	FollowGround(Dt);

	// Karossen gungar vid gas, broms och kurvor
	const float AccelNow = (Speed - OldSpeed) / FMath::Max(Dt, 1e-3f);
	BodyPitch = FMath::FInterpTo(BodyPitch, FMath::Clamp(AccelNow * 0.0011f, -2.5f, 2.5f), Dt, 5.f);
	BodyRoll = FMath::FInterpTo(BodyRoll, FMath::Clamp(-FMath::DegreesToRadians(YawRate) * Speed * 0.0009f, -4.f, 4.f), Dt, 5.f);
	WheelRoll = FMath::Fmod(WheelRoll - FMath::RadiansToDegrees(Speed * Dt / WheelR), 360.f);
}

void ASKCar::MoveWithCollision(const FVector& Delta, float Dt)
{
	if (Delta.IsNearlyZero()) return;
	FHitResult Hit;
	SetActorLocation(GetActorLocation() + Delta, true, &Hit);
	if (!Hit.bBlockingHit) return;

	const FVector Vel = Delta / Dt;
	FVector Nrm = Hit.Normal; Nrm.Z = 0.f; Nrm = Nrm.GetSafeNormal();
	if (Nrm.IsNearlyZero()) Nrm = -Delta.GetSafeNormal();
	const float Into = -FVector::DotProduct(Vel, Nrm);

	AActor* Other = Hit.GetActor();
	if (ASKPed* Ped = Cast<ASKPed>(Other))
	{
		// Personen flyger lite framåt och uppåt (mer ju fortare bilen kör) och landar sen på marken
		const float Kmh = Vel.Size2D() * 0.036f;
		const float Up = FMath::Clamp(180.f + Kmh * 9.f, 220.f, 650.f);
		const FVector Away = (Vel.GetSafeNormal2D() * 0.8f + (Ped->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() * 0.2f).GetSafeNormal();
		// Skadan beror på farten: runt 45 km/h eller mer och personen dör
		Ped->KnockDown(Away * FMath::Max(Vel.Size2D() * 1.1f, 350.f) + FVector(0, 0, Up), Kmh * 2.2f);
		Speed *= 0.88f;
		return;
	}
	if (ASKPlayer* P = Cast<ASKPlayer>(Other))
	{
		P->GetHitByCar(Vel * 0.6f + FVector(0, 0, 300.f));
		Speed *= 0.9f;
		return;
	}

	if (Into > 120.f)
	{
		ApplyImpact(Hit.ImpactPoint, -Nrm, Into);
		if (ASKCar* OtherCar = Cast<ASKCar>(Other))
		{
			OtherCar->ApplyImpact(Hit.ImpactPoint, Nrm, Into);
			OtherCar->Speed += FVector::DotProduct(Vel, OtherCar->GetActorForwardVector()) * 0.45f;
			if (ASKGameMode* GM = SKGetGameMode(this))
			{
				if (Mode == ESKCarMode::Player && OtherCar->IsPolice()) GM->AddWanted(1, TEXT("Du krockade med polisen!"));
			}
		}
		else if (Into > 450.f && FMath::Abs(Hit.ImpactNormal.Z) < 0.5f)
		{
			// Krock med ett hus: sprickor i väggen, betongbitar, damm – och skyltfönster som går sönder
			const float K = FMath::Clamp(Into / 1500.f, 0.3f, 1.5f);
			SKFX::Burst(GetWorld(), ESKFx::Debris, Hit.ImpactPoint, Hit.ImpactNormal, K);
			SKFX::Mark(GetWorld(), 3, Hit.ImpactPoint, Hit.ImpactNormal, FVector2D(90.f, 90.f) * K, 300.f);
			FHitResult Wall = Hit;
			SKFX::HitBuilding(GetWorld(), Wall, false);
		}
	}
	// Studsa lite och glid längs väggen
	const FVector NewVel = Vel + Nrm * Into * (Into > 600.f ? 1.25f : 1.05f);
	const FVector Fwd = GetActorForwardVector(), Right = GetActorRightVector();
	Speed = FVector::DotProduct(NewVel, Fwd);
	SideVel = FVector::DotProduct(NewVel, Right) * 0.5f;
	const FVector Slide = FVector::VectorPlaneProject(Delta * (1.f - Hit.Time), Nrm);
	if (!Slide.IsNearlyZero()) SetActorLocation(GetActorLocation() + Slide + Nrm * 2.f, true);
}

bool ASKCar::FollowGround(float Dt)
{
	const FVector Loc = GetActorLocation();
	const float HalfZ = (Height - Ride) * 0.5f;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CarGround), false, this);
	auto GroundAt = [&](const FVector& P, float& OutZ) -> bool
	{
		FHitResult H;
		if (GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 120.f), P - FVector(0, 0, 400.f), ECC_WorldStatic, Q))
		{
			if (!Cast<APawn>(H.GetActor())) { OutZ = H.ImpactPoint.Z; return true; }
		}
		return false;
	};
	const FVector Fwd = GetActorForwardVector(), Right = GetActorRightVector();
	float ZF = 0, ZB = 0, ZL = 0, ZR = 0, ZC = 0;
	const bool bC = GroundAt(Loc, ZC);
	const bool bF = GroundAt(Loc + Fwd * WheelBase * 0.5f, ZF);
	const bool bB = GroundAt(Loc - Fwd * WheelBase * 0.5f, ZB);
	const bool bL = GroundAt(Loc - Right * Wid * 0.4f, ZL);
	const bool bR = GroundAt(Loc + Right * Wid * 0.4f, ZR);
	if (!bC && !(bF && bB)) return false;
	const float Ground = (bF && bB) ? FMath::Max((ZF + ZB) * 0.5f, bC ? ZC : -1e6f) : ZC;
	const float WantZ = Ground + Ride + HalfZ + 1.f;
	FVector NewLoc = Loc;
	NewLoc.Z = FMath::FInterpTo(Loc.Z, WantZ, Dt, WantZ > Loc.Z ? 18.f : 10.f);
	SetActorLocation(NewLoc, false);
	const float GroundPitch = (bF && bB) ? FMath::RadiansToDegrees(FMath::Atan2(ZF - ZB, WheelBase)) : 0.f;
	const float GroundRoll = (bL && bR) ? FMath::RadiansToDegrees(FMath::Atan2(ZR - ZL, Wid * 0.8f)) : 0.f;
	const FRotator VisRot(GroundPitch + BodyPitch * -1.f, 0.f, -GroundRoll + BodyRoll);
	Visual->SetRelativeRotation(FMath::RInterpTo(Visual->GetRelativeRotation(), VisRot, Dt, 10.f));
	return true;
}

float ASKCar::ObstacleAhead(float Range) const
{
	const FVector Fwd = FRotator(0, Yaw, 0).Vector();
	const FVector Start = GetActorLocation() + Fwd * (Len * 0.5f + 20.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CarAhead), false, this);
	FCollisionObjectQueryParams O;
	O.AddObjectTypesToQuery(ECC_Vehicle);
	O.AddObjectTypesToQuery(ECC_Pawn);
	FHitResult H;
	const FCollisionShape Shape = FCollisionShape::MakeSphere(70.f);
	if (GetWorld()->SweepSingleByObjectType(H, Start, Start + Fwd * Range, FQuat::Identity, O, Shape, Q))
	{
		return H.Distance;
	}
	return Range;
}

void ASKCar::TickAI(float Dt)
{
	ASKCity* C = City();
	const FVector Pos = GetActorLocation();
	const FVector D1 = bNSRoad ? FVector(0, RoadDir, 0) : FVector(RoadDir, 0, 0);
	const FVector D2 = bNextNS ? FVector(0, NextDir, 0) : FVector(NextDir, 0, 0);
	const float NodeAlong = NextNode * S;

	// Svängpunkten där nuvarande körfält möter nästa
	FVector P;
	if (bNextNS == bNSRoad) P = LanePoint(bNSRoad, RoadIndex, RoadDir, NodeAlong);
	else
	{
		const float LX = bNSRoad ? VX(RoadIndex) - RoadDir * Lane : VX(NextIndex) - NextDir * Lane;
		const float LY = bNSRoad ? HY(NextIndex) + NextDir * Lane : HY(RoadIndex) + RoadDir * Lane;
		P = FVector(LX, LY, 0.f);
	}
	FVector Flat(Pos.X, Pos.Y, 0.f);
	const float DAlong = FVector::DotProduct(P - Flat, D1);

	if (DAlong < 40.f)
	{
		bNSRoad = bNextNS; RoadIndex = NextIndex; RoadDir = NextDir;
		NextNode = FMath::RoundToInt((bNSRoad ? P.Y : P.X) / S) + RoadDir;
		ChooseNextTurn();
		return;
	}

	const float Look = 450.f + FMath::Abs(Speed) * 0.35f;
	const FVector OnLane = bNSRoad ? FVector(VX(RoadIndex) - RoadDir * Lane, Pos.Y, 0) : FVector(Pos.X, HY(RoadIndex) + RoadDir * Lane, 0);
	const FVector Target = DAlong > Look ? OnLane + D1 * Look : P + D2 * (Look - DAlong);
	const float WantYaw = (Target - Flat).Rotation().Yaw;
	const float DeltaYaw = FMath::FindDeltaAngleDegrees(Yaw, WantYaw);
	Steer = FMath::Clamp(DeltaYaw / 30.f, -1.f, 1.f);

	float Desired = 1300.f;
	const bool bTurning = bNextNS != bNSRoad;
	if (bTurning && DAlong < 2200.f) Desired = 650.f;
	if (FMath::Abs(DeltaYaw) > 25.f) Desired = FMath::Min(Desired, 500.f);

	// Trafikljus
	if (C)
	{
		const float StopAlong = NodeAlong - RoadDir * (StopLine + 30.f);
		const float DStop = (StopAlong - AlongOf(Pos)) * RoadDir - Len * 0.5f;
		const int32 Light = C->LightState(bNSRoad);
		if (Light != 0 && DStop > -40.f && DStop < 3500.f)
		{
			if (!(Light == 1 && DStop < 500.f))
			{
				Desired = FMath::Min(Desired, FMath::Max(0.f, DStop) * 0.9f);
			}
		}
	}
	// Bil eller människa framför
	const float Free = ObstacleAhead(1700.f);
	if (Free < 1700.f) Desired = FMath::Min(Desired, FMath::Max(0.f, Free - 280.f) * 1.3f);

	Throttle = FMath::Clamp((Desired - Speed) / 350.f, -1.f, 1.f);
	if (Desired < 5.f && Speed < 30.f) { Throttle = 0.f; Speed = 0.f; }
	bHandbrake = false;
}

void ASKCar::TickPolice(float Dt)
{
	APawn* Target = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Target) { Throttle = 0.f; return; }
	const FVector Pos = GetActorLocation();
	const FVector To = Target->GetActorLocation() - Pos;
	const float Dist = To.Size2D();

	// Poliserna kliver ur när de är nära och spelaren står still eller går
	ASKCar* TargetCar = Cast<ASKCar>(Target);
	const float TargetSpeed = TargetCar ? FMath::Abs(TargetCar->GetSpeed()) : Target->GetVelocity().Size2D();
	if (bCopsOut)
	{
		CopsOutTime += Dt;
		Throttle = FMath::Clamp(-Speed / 300.f, -1.f, 1.f);
		Steer = 0.f;
		int32 Alive = 0;
		for (const TWeakObjectPtr<ASKPed>& C : Cops) if (C.IsValid() && !C->IsDown()) ++Alive;
		// Spelaren kör iväg: poliserna hoppar in igen och jakten fortsätter
		if ((Dist > 2600.f && CopsOutTime > 3.f) || Alive == 0)
		{
			for (const TWeakObjectPtr<ASKPed>& C : Cops)
			{
				if (C.IsValid() && !C->IsDown() && FVector::Dist2D(C->GetActorLocation(), Pos) < 2500.f) C->Destroy();
			}
			Cops.Reset();
			bCopsOut = false;
			if (Alive == 0 && CopsOutTime > 1.f) SetMode(ESKCarMode::Parked);   // båda poliserna är utslagna
		}
		return;
	}
	if (Dist < 1500.f && TargetSpeed < (TargetCar ? 250.f : 700.f))
	{
		if (FMath::Abs(Speed) > 60.f)
		{
			Throttle = FMath::Clamp(-Speed / 300.f, -1.f, 1.f);   // bromsa in
			Steer = 0.f;
			return;
		}
		if (ASKGameMode* GM = SKGetGameMode(this))
		{
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				if (ASKPed* Cop = GM->SpawnCop(this, Side)) Cops.Add(Cop);
			}
			SetDoorOpen(-1, true);
			SetDoorOpen(1, true);
			bCopsOut = Cops.Num() > 0;
			CopsOutTime = 0.f;
		}
		Throttle = 0.f;
		return;
	}
	const float WantYaw = To.Rotation().Yaw;
	float DeltaYaw = FMath::FindDeltaAngleDegrees(Yaw, WantYaw);

	// Undvik husväggar: titta snett framåt åt båda hållen
	FCollisionQueryParams Q(SCENE_QUERY_STAT(PoliceLook), false, this);
	auto Free = [&](float Off) -> float
	{
		FHitResult H;
		const FVector Dir = FRotator(0, Yaw + Off, 0).Vector();
		if (GetWorld()->LineTraceSingleByChannel(H, Pos, Pos + Dir * 1400.f, ECC_WorldStatic, Q)) return H.Distance;
		return 1400.f;
	};
	const float Ahead = Free(0.f);
	if (Ahead < 900.f)
	{
		DeltaYaw = Free(-35.f) > Free(35.f) ? -60.f : 60.f;
	}
	Steer = FMath::Clamp(DeltaYaw / 25.f, -1.f, 1.f);

	float Desired = Dist > 2500.f ? 3400.f : FMath::Max(0.f, Dist - 450.f) * 1.4f;
	if (FMath::Abs(DeltaYaw) > 70.f) Desired = FMath::Min(Desired, 900.f);
	if (Ahead < 500.f && FMath::Abs(Speed) < 100.f) { StuckTime += Dt; }
	else StuckTime = FMath::Max(0.f, StuckTime - Dt);
	if (StuckTime > 1.5f) { Throttle = -1.f; Steer = -Steer; if (StuckTime > 3.f) StuckTime = 0.f; return; }
	Throttle = FMath::Clamp((Desired - Speed) / 400.f, -1.f, 1.f);
}

void ASKCar::TickVisuals(float Dt)
{
	for (int32 k = 0; k < WheelSteer.Num(); ++k)
	{
		WheelSteer[k]->SetRelativeRotation(FRotator(0, k < 2 ? SteerAngle : 0.f, 0));
		WheelSpin[k]->SetRelativeRotation(FRotator(WheelRoll, 0, 0));
	}
	for (int32 k = 0; k < 2; ++k)
	{
		DoorAngle[k] = FMath::FInterpTo(DoorAngle[k], DoorTarget[k], Dt, 7.f);
		const bool bShow = DoorAngle[k] > 1.f;
		if (Doors.IsValidIndex(k))
		{
			if (Doors[k]->IsVisible() != bShow) Doors[k]->SetVisibility(bShow, true);
			Doors[k]->SetRelativeRotation(FRotator(0, (k == 0 ? 1.f : -1.f) * DoorAngle[k], 0));
		}
	}

	const ASKCity* C = City();
	const float Night = C ? C->GetNight() : 0.f;
	const bool bLightsOn = Night > 0.25f && (Mode != ESKCarMode::Parked);
	if (HeadMat) HeadMat->SetScalarParameterValue(TEXT("Intensity"), bLightsOn ? 30.f : 1.5f);
	const bool bBraking = (Throttle < -0.05f && Speed > 50.f) || bHandbrake;
	if (TailMat) TailMat->SetScalarParameterValue(TEXT("Intensity"), bBraking ? 40.f : (bLightsOn ? 10.f : 1.f));

	APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
	const float DistToPlayer = P ? FVector::Dist2D(P->GetActorLocation(), GetActorLocation()) : 0.f;
	const bool bSpot = bLightsOn && (Mode == ESKCarMode::Player || DistToPlayer < 5000.f);
	TickAudio(Dt, DistToPlayer);
	HeadLight->SetIntensity(bSpot ? 22000.f : 0.f);

	if (bPolice)
	{
		const bool bChasing = Mode == ESKCarMode::Police;
		const bool bRed = FMath::Fmod(Time, 0.5f) < 0.25f;
		SirenRed->SetScalarParameterValue(TEXT("Intensity"), bChasing && bRed ? 60.f : 1.f);
		SirenBlue->SetScalarParameterValue(TEXT("Intensity"), bChasing && !bRed ? 60.f : 1.f);
		SirenLight->SetIntensity(bChasing ? 9000.f : 0.f);
		SirenLight->SetLightColor(bRed ? FLinearColor(1, 0.05f, 0.05f) : FLinearColor(0.1f, 0.25f, 1.f));
	}

	// Eld när bilen är nästan förstörd
	const bool bFire = Health < 18.f && Health > -60.f;
	for (int32 k = 0; k < SmokePuffs.Num(); ++k)
	{
		UStaticMeshComponent* F = SmokePuffs[k];
		if (F->IsVisible() != bFire) F->SetVisibility(bFire);
		if (bFire)
		{
			const float Fl = 0.5f + 0.25f * FMath::Sin(Time * 14.f + k * 1.7f);
			F->SetRelativeScale3D(FVector(0.3f, 0.3f, Fl));
		}
	}
	FireLight->SetIntensity(bFire ? 5000.f + 2500.f * FMath::Sin(Time * 23.f) : 0.f);
	if (IsWrecked()) Health -= Dt * 4.f;  // elden brinner ut efter en stund

	// Spelarens kamera följer bilen bakifrån när man inte rör musen
	if (Mode == ESKCarMode::Player && Controller)
	{
		Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, CamDist + FMath::Abs(Speed) * 0.04f, Dt, 3.f);
		Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, 80.f + FMath::Clamp(FMath::Abs(Speed) / 5000.f, 0.f, 1.f) * 14.f, Dt, 3.f));
		if (Time - LastLook > 1.4f)
		{
			FRotator CR = Controller->GetControlRotation();
			const float Behind = Speed < -300.f ? Yaw + 180.f : Yaw;
			CR.Yaw = FMath::FInterpTo(CR.Yaw, CR.Yaw + FMath::FindDeltaAngleDegrees(CR.Yaw, Behind), Dt, 2.5f);
			CR.Pitch = FMath::FInterpTo(FRotator::NormalizeAxis(CR.Pitch), -10.f, Dt, 2.f);
			Controller->SetControlRotation(CR);
		}
	}
}

void ASKCar::ApplyImpact(const FVector& WorldPoint, const FVector& WorldDir, float Strength)
{
	if (LastImpact > 0.f && Strength < 900.f) return;
	if (Strength > 250.f && CrashCooldown <= 0.f)
	{
		CrashCooldown = 0.5f;
		SKAudio::PlayAt(this, TEXT("SFX_Crash"), WorldPoint, FMath::Clamp(Strength / 1500.f, 0.3f, 1.f), FMath::FRandRange(0.9f, 1.1f), 4500.f);
	}
	LastImpact = 0.25f;
	Health -= Strength * 0.018f;

	// Bucklor: tryck in karossen runt träffpunkten
	const FTransform VT = Visual->GetComponentTransform();
	const FVector LP = VT.InverseTransformPosition(WorldPoint);
	const FVector LD = VT.InverseTransformVectorNoScale(WorldDir).GetSafeNormal();
	const float Radius = 70.f + FMath::Min(Strength * 0.05f, 90.f);
	const float Depth = FMath::Clamp(Strength * 0.014f, 2.f, 22.f);
	bool bChanged = false;
	for (FVector& G : Grid)
	{
		const float D = FVector::Dist(G, FVector(LP.X, LP.Y, FMath::Clamp(LP.Z, G.Z - 40.f, G.Z + 40.f)));
		if (D < Radius)
		{
			const float F = FMath::Square(1.f - D / Radius);
			G += LD * Depth * F + FVector(0, 0, -Depth * 0.2f * F);
			bChanged = true;
		}
	}
	if (bChanged) RebuildMesh();

	if (Strength > 900.f && !bGlassCracked)
	{
		bGlassCracked = true;
		GlassMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.32f, 0.35f, 0.37f));
		GlassMat->SetScalarParameterValue(TEXT("Roughness"), 0.55f);
	}
	if (IsWrecked())
	{
		PaintMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.035f, 0.032f, 0.03f));
		PaintMat->SetScalarParameterValue(TEXT("Roughness"), 0.9f);
		PaintMat->SetScalarParameterValue(TEXT("Metallic"), 0.1f);
	}
}

void ASKCar::TickAudio(float Dt, float DistToPlayer)
{
	const bool bPlayer = Mode == ESKCarMode::Player;
	const bool bRunning = !IsWrecked() && (bPlayer || Mode == ESKCarMode::Police || (Mode == ESKCarMode::Traffic && bHasDriver));
	const bool bNear = bPlayer || DistToPlayer < 3500.f;
	if (EngineAudio)
	{
		if (bRunning && bNear && !EngineAudio->IsPlaying()) EngineAudio->Play(FMath::FRand());
		if ((!bRunning || !bNear) && EngineAudio->IsPlaying()) EngineAudio->Stop();
		if (EngineAudio->IsPlaying())
		{
			// Växlar: varvtalet stiger och faller när bilen växlar upp
			const float G = FMath::Abs(Speed) / 1150.f;
			const float Gear = FMath::Min(FMath::FloorToFloat(G), 4.f);
			const float Rpm = Gear >= 4.f ? FMath::Min(G - 4.f, 1.5f) : G - Gear;
			const float Pitch = 0.75f + Rpm * 0.75f + Gear * 0.08f + FMath::Abs(Throttle) * 0.1f;
			EngineAudio->SetPitchMultiplier(FMath::Clamp(Pitch, 0.5f, 2.4f));
			EngineAudio->SetVolumeMultiplier((bPlayer ? 0.55f : 0.3f) * (0.55f + 0.45f * FMath::Abs(Throttle)));
		}
	}
	if (SkidAudio)
	{
		const bool bSkid = bNear && FMath::Abs(SideVel) > 350.f && FMath::Abs(Speed) > 500.f;
		if (bSkid && !SkidAudio->IsPlaying()) SkidAudio->Play();
		if (!bSkid && SkidAudio->IsPlaying()) SkidAudio->Stop();
		if (bSkid) SkidAudio->SetVolumeMultiplier(FMath::Clamp(FMath::Abs(SideVel) / 1400.f, 0.2f, 0.8f));
	}
	if (SirenAudio)
	{
		const bool bSiren = Mode == ESKCarMode::Police && !IsWrecked();
		if (bSiren && !SirenAudio->IsPlaying()) SirenAudio->Play(FMath::FRand() * 3.f);
		if (!bSiren && SirenAudio->IsPlaying()) SirenAudio->Stop();
	}
}

bool ASKCar::SetupRealMesh()
{
	struct FPack { const TCHAR* Folder; const TCHAR* Tag; };
	static const FPack Cars[] = {
		{ TEXT("vehicle02_Car"), TEXT("vehCar_vehicle02") }, { TEXT("vehicle03_Car"), TEXT("vehCar_vehicle03") },
		{ TEXT("vehicle06_Car"), TEXT("vehCar_vehicle06") }, { TEXT("vehicle13_Car"), TEXT("vehCar_vehicle13") } };
	static const FPack Sports[] = { { TEXT("vehicle05_Car"), TEXT("vehCar_vehicle05") }, { TEXT("vehicle03_Car"), TEXT("vehCar_vehicle03") } };
	static const FPack Vans[] = { { TEXT("vehicle01_Van"), TEXT("vehVan_vehicle01") } };
	static const FPack Trucks[] = { { TEXT("vehicle04_Truck"), TEXT("vehTruck_vehicle04") } };

	const FPack* P = nullptr;
	switch (Model)
	{
	case ESKCarModel::Sports: P = &Sports[FMath::RandRange(0, 1)]; break;
	case ESKCarModel::SUV: P = &Vans[0]; break;
	case ESKCarModel::Pickup: P = &Trucks[0]; break;
	default: P = &Cars[FMath::RandRange(0, 3)]; break;
	}
	auto LoadSM = [P](const FString& Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/CitySampleVehicles/%s/Mesh/%s.%s"), P->Folder, *Name, *Name);
		return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	UStaticMesh* BodySM = LoadSM(FString::Printf(TEXT("SM_%s_No_Wheel"), P->Tag));
	static const TCHAR* WheelNames[] = { TEXT("Front_L"), TEXT("Front_R"), TEXT("Rear_L"), TEXT("Rear_R") };
	UStaticMesh* WheelSM[4];
	for (int32 k = 0; k < 4; ++k)
	{
		WheelSM[k] = LoadSM(FString::Printf(TEXT("SM_Wheel_%s_%s"), WheelNames[k], P->Tag));
		if (!WheelSM[k]) return false;
	}
	if (!BodySM) return false;

	// Mått från modellerna
	const FBox B = BodySM->GetBoundingBox();
	FBox W[4];
	float GroundZ = 1e9f;
	bool bPivotsAtOrigin = true;
	for (int32 k = 0; k < 4; ++k)
	{
		W[k] = WheelSM[k]->GetBoundingBox();
		GroundZ = FMath::Min(GroundZ, W[k].Min.Z);
		if (W[k].GetCenter().Size2D() < 20.f) bPivotsAtOrigin = false;
	}
	if (!bPivotsAtOrigin) GroundZ = B.Min.Z - 15.f;
	const FVector BC = B.GetCenter();
	Len = B.GetSize().X;
	Wid = B.GetSize().Y;
	Height = B.Max.Z - GroundZ;
	WheelR = W[0].GetSize().Z * 0.5f;
	Ride = FMath::Clamp(B.Min.Z - GroundZ, 8.f, 45.f);
	const FVector Shift(-BC.X, -BC.Y, -GroundZ);

	BodyMesh = NewObject<UStaticMeshComponent>(this);
	BodyMesh->SetStaticMesh(BodySM);
	BodyMesh->SetupAttachment(Visual);
	BodyMesh->SetRelativeLocation(Shift);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->RegisterComponent();
	ColorIndex = bPolice ? 7 : FMath::RandRange(0, 7);
	BodyMesh->SetCustomPrimitiveDataFloat(0, (float)ColorIndex);

	float FrontX = Len * 0.32f, RearX = -Len * 0.3f;
	for (int32 k = 0; k < 4; ++k)
	{
		const bool bFront = k < 2;
		const float Side = (k % 2 == 0) ? -1.f : 1.f;
		FVector Ctr = W[k].GetCenter();
		USceneComponent* SteerC = NewObject<USceneComponent>(this);
		SteerC->SetupAttachment(Visual);
		if (bPivotsAtOrigin)
		{
			SteerC->SetRelativeLocation(Ctr + Shift);
			if (bFront) FrontX = Ctr.X - BC.X; else RearX = Ctr.X - BC.X;
		}
		else
		{
			SteerC->SetRelativeLocation(FVector(bFront ? FrontX : RearX, Side * (Wid * 0.5f - W[k].GetSize().Y * 0.5f), WheelR));
			Ctr = FVector::ZeroVector;
		}
		SteerC->RegisterComponent();
		USceneComponent* SpinC = NewObject<USceneComponent>(this);
		SpinC->SetupAttachment(SteerC);
		SpinC->RegisterComponent();
		UStaticMeshComponent* WM = NewObject<UStaticMeshComponent>(this);
		WM->SetStaticMesh(WheelSM[k]);
		WM->SetupAttachment(SpinC);
		WM->SetRelativeLocation(-Ctr);
		WM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		WM->RegisterComponent();
		WheelSteer.Add(SteerC);
		WheelSpin.Add(SpinC);
	}
	WheelBase = FMath::Max(FrontX - RearX, 150.f);

	HeadLight->SetRelativeLocation(FVector(Len * 0.5f + 10.f, 0, Height * 0.45f));
	HeadLight->SetRelativeRotation(FRotator(-6.f, 0, 0));

	// Eld när bilen är nästan förstörd
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	UMaterialInterface* FireM = SKMat::Glow(this, FLinearColor(1.f, 0.35f, 0.05f), 12.f);
	for (int32 k = 0; k < 4; ++k)
	{
		UStaticMeshComponent* F = NewObject<UStaticMeshComponent>(this);
		F->SetStaticMesh(Cone);
		F->SetupAttachment(Visual);
		F->SetRelativeLocation(FVector(Len * 0.3f + (k - 1.5f) * 18.f, (k % 2 ? 20.f : -20.f), Height * 0.75f + 20.f));
		F->SetRelativeScale3D(FVector(0.35f, 0.35f, 0.6f));
		F->SetMaterial(0, FireM);
		F->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		F->SetCastShadow(false);
		F->SetVisibility(false);
		F->RegisterComponent();
		SmokePuffs.Add(F);
	}
	FireLight->SetRelativeLocation(FVector(Len * 0.3f, 0, Height + 40.f));
	Body->SetVisibility(false);
	return true;
}
