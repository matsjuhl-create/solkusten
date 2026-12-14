#include "SKFx.h"
#include "SKMat.h"
#include "SKAudio.h"
#include "SKCity.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	UStaticMesh* Mesh(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
	}
	UMaterialInstanceDynamic* Fade(UObject* Outer, const FLinearColor& Col, float Opacity, float Glow)
	{
		static TWeakObjectPtr<UMaterialInterface> Base;
		if (!Base.IsValid()) Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Solkusten/Materials/M_SK_Fade.M_SK_Fade"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Base.IsValid()) return SKMat::Surface(Outer, Col, 0.f, 0.9f);
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base.Get(), Outer);
		D->SetVectorParameterValue(TEXT("Color"), Col);
		D->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		D->SetScalarParameterValue(TEXT("Glow"), Glow);
		return D;
	}
	TSet<FIntVector>& BrokenWindows()
	{
		static TSet<FIntVector> S;
		return S;
	}
}

ASKFx::ASKFx()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ASKFx::Add(UStaticMesh* M, UMaterialInstanceDynamic* Mat, const FVector& At, const FVector& V, const FVector& S0, const FVector& S1, float Life, float Gravity, float Op0, float Glow0)
{
	if (!M) return;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(M);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->SetupAttachment(RootComponent);
	C->RegisterComponent();
	if (Mat) C->SetMaterial(0, Mat);
	C->SetWorldLocationAndRotation(At, FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f));
	C->SetWorldScale3D(S0);
	FSKParticle P;
	P.C = C; P.M = Mat; P.V = V; P.S0 = S0; P.S1 = S1; P.Life = Life; P.Gravity = Gravity; P.Op0 = Op0; P.Glow0 = Glow0;
	P.Spin = FVector(FMath::FRandRange(-400.f, 400.f), FMath::FRandRange(-400.f, 400.f), FMath::FRandRange(-400.f, 400.f));
	Parts.Add(P);
}

void ASKFx::Make(ESKFx Kind, const FVector& At, const FVector& N, float Sc)
{
	// Marken under effekten, så att bitar landar och ligger kvar en stund
	FHitResult H;
	if (GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 50.f), At - FVector(0, 0, 1500.f), ECC_WorldStatic)) GroundZ = H.ImpactPoint.Z;
	UStaticMesh* Sphere = Mesh(TEXT("Sphere"));
	UStaticMesh* Cube = Mesh(TEXT("Cube"));
	auto R = [](float A) { return FVector(FMath::FRandRange(-A, A), FMath::FRandRange(-A, A), FMath::FRandRange(-A, A)); };
	switch (Kind)
	{
	case ESKFx::Dust:
		for (int32 k = 0; k < 6; ++k)
			Add(Sphere, Fade(this, FLinearColor(0.45f, 0.42f, 0.38f), 0.45f, 0.f), At + R(5.f), N * 110.f * Sc + R(70.f) * Sc + FVector(0, 0, 30.f),
				FVector(0.12f) * Sc, FVector(0.6f) * Sc, FMath::FRandRange(0.8f, 1.4f), -20.f, 0.45f, 0.f);
		break;
	case ESKFx::Sparks:
		for (int32 k = 0; k < 9; ++k)
			Add(Cube, SKMat::Glow(this, FLinearColor(1.f, 0.6f, 0.2f), 30.f), At, N * 450.f + R(320.f), FVector(0.012f, 0.012f, 0.03f), FVector(0.005f), 0.28f, 980.f, 0.f, 0.f);
		break;
	case ESKFx::Glass:
	{
		UMaterialInstanceDynamic* G = SKMat::Surface(this, FLinearColor(0.7f, 0.85f, 0.95f), 0.4f, 0.05f);
		for (int32 k = 0; k < 18; ++k)
			Add(Cube, G, At + R(30.f), N * FMath::FRandRange(120.f, 320.f) + R(160.f) - FVector(0, 0, 100.f),
				FVector(FMath::FRandRange(0.03f, 0.08f), FMath::FRandRange(0.02f, 0.06f), 0.004f), FVector(0.03f, 0.03f, 0.004f), 2.5f, 980.f, 0.f, 0.f);
		break;
	}
	case ESKFx::Debris:
	{
		UMaterialInstanceDynamic* G = SKMat::Surface(this, FLinearColor(0.55f, 0.52f, 0.48f), 0.f, 0.9f);
		for (int32 k = 0; k < 12; ++k)
		{
			const float S = FMath::FRandRange(0.04f, 0.12f) * Sc;
			Add(Cube, G, At + R(20.f), N * FMath::FRandRange(200.f, 450.f) * Sc + R(220.f) * Sc + FVector(0, 0, 150.f), FVector(S), FVector(S), 3.f, 980.f, 0.f, 0.f);
		}
		Make(ESKFx::Dust, At, N, Sc * 1.5f);
		break;
	}
	case ESKFx::Explosion:
	{
		for (int32 k = 0; k < 7; ++k)
			Add(Sphere, Fade(this, FLinearColor(1.f, 0.45f + 0.15f * FMath::FRand(), 0.1f), 0.9f, 12.f), At + R(60.f) * Sc + FVector(0, 0, 40.f), R(250.f) * Sc + FVector(0, 0, 200.f),
				FVector(0.6f) * Sc, FVector(3.6f) * Sc, FMath::FRandRange(0.45f, 0.7f), -60.f, 0.9f, 12.f);
		for (int32 k = 0; k < 9; ++k)
			Add(Sphere, Fade(this, FLinearColor(0.08f, 0.075f, 0.07f), 0.65f, 0.f), At + R(80.f) * Sc + FVector(0, 0, 60.f), R(120.f) * Sc + FVector(0, 0, 160.f),
				FVector(1.2f) * Sc, FVector(6.f) * Sc, FMath::FRandRange(2.5f, 4.f), -40.f, 0.65f, 0.f);
		Make(ESKFx::Debris, At, FVector::UpVector, Sc);
		Make(ESKFx::Sparks, At, FVector::UpVector, Sc);
		Flash = NewObject<UPointLightComponent>(this);
		Flash->SetupAttachment(RootComponent);
		Flash->RegisterComponent();
		Flash->SetWorldLocation(At + FVector(0, 0, 120.f));
		Flash->SetLightColor(FLinearColor(1.f, 0.6f, 0.25f));
		Flash->SetAttenuationRadius(2500.f * Sc);
		Flash->SetIntensity(400000.f * Sc);
		Flash->SetCastShadows(false);
		FlashLife = 0.5f;
		break;
	}
	case ESKFx::Smoke:
		for (int32 k = 0; k < 3; ++k)
			Add(Sphere, Fade(this, FLinearColor(0.12f, 0.12f, 0.12f), 0.4f, 0.f), At + R(20.f), FVector(0, 0, 120.f) + R(30.f), FVector(0.4f) * Sc, FVector(2.f) * Sc, 2.5f, -30.f, 0.4f, 0.f);
		break;
	}
}

void ASKFx::Tick(float Dt)
{
	Super::Tick(Dt);
	bool bAlive = false;
	for (FSKParticle& P : Parts)
	{
		if (!P.C) continue;
		P.Age += Dt;
		const float T = FMath::Clamp(P.Age / P.Life, 0.f, 1.f);
		if (T >= 1.f) { P.C->DestroyComponent(); P.C = nullptr; continue; }
		bAlive = true;
		if (!P.bLanded)
		{
			P.V.Z -= P.Gravity * Dt;
			P.V *= (P.Gravity < 0.f ? 0.97f : 0.995f);
			FVector L = P.C->GetComponentLocation() + P.V * Dt;
			if (P.Gravity > 0.f && L.Z < GroundZ + 2.f)
			{
				L.Z = GroundZ + 2.f;
				if (FMath::Abs(P.V.Z) < 150.f) P.bLanded = true;
				P.V = FVector(P.V.X * 0.5f, P.V.Y * 0.5f, -P.V.Z * 0.3f);
			}
			P.C->SetWorldLocation(L);
			P.C->AddLocalRotation(FRotator(P.Spin.X, P.Spin.Y, P.Spin.Z) * Dt);
		}
		P.C->SetWorldScale3D(FMath::Lerp(P.S0, P.S1, FMath::Sqrt(T)));
		if (P.M && P.Op0 > 0.f)
		{
			P.M->SetScalarParameterValue(TEXT("Opacity"), P.Op0 * (1.f - T) * (1.f - T));
			if (P.Glow0 > 0.f) P.M->SetScalarParameterValue(TEXT("Glow"), P.Glow0 * FMath::Max(0.f, 1.f - T * 1.6f));
		}
	}
	if (Flash)
	{
		FlashLife -= Dt;
		Flash->SetIntensity(FMath::Max(0.f, Flash->Intensity * 0.85f));
		if (FlashLife <= 0.f) { Flash->DestroyComponent(); Flash = nullptr; }
	}
	if (!bAlive && !Flash) Destroy();
}

void SKFX::Burst(UWorld* World, ESKFx Kind, const FVector& At, const FVector& Normal, float Scale)
{
	if (!World) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ASKFx* F = World->SpawnActor<ASKFx>(ASKFx::StaticClass(), At, FRotator::ZeroRotator, SP)) F->Make(Kind, At, Normal, Scale);
}

void SKFX::Mark(UWorld* World, int32 Kind, const FVector& At, const FVector& Normal, const FVector2D& HalfSize, float Life)
{
	if (!World) return;
	static TWeakObjectPtr<UMaterialInterface> Base;
	if (!Base.IsValid()) Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Solkusten/Materials/M_SK_Decal.M_SK_Decal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base.IsValid()) return;
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base.Get(), World);
	M->SetScalarParameterValue(TEXT("Kind"), (float)Kind);
	M->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.f, 50.f));
	// Märket projiceras in i ytan längs normalen
	FRotator Rot = (-Normal).Rotation();
	if (Kind != 1) Rot.Roll = FMath::FRandRange(0.f, 360.f);
	UGameplayStatics::SpawnDecalAtLocation(World, M, FVector(12.f, HalfSize.X, HalfSize.Y), At, Rot, Life);
}

bool SKFX::HitBuilding(UWorld* World, const FHitResult& Hit, bool bBullet)
{
	UPrimitiveComponent* Comp = Hit.GetComponent();
	if (!World || !Comp) return false;
	const FVector P = Hit.ImpactPoint;
	const FVector N = Hit.ImpactNormal;
	UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Comp->GetMaterial(0));
	float Bay = 0.f, Flr = 0.f, WinW = 0.f, WinH = 0.f, StoreTop = 0.f;
	if (MID)
	{
		Bay = MID->K2_GetScalarParameterValue(TEXT("Bay"));
		Flr = MID->K2_GetScalarParameterValue(TEXT("Floor"));
		WinW = MID->K2_GetScalarParameterValue(TEXT("WinW"));
		WinH = MID->K2_GetScalarParameterValue(TEXT("WinH"));
		StoreTop = MID->K2_GetScalarParameterValue(TEXT("StoreTop"));
	}
	const bool bFacade = MID && FMath::Abs(N.Z) < 0.4f && Bay > 1.f && Flr > 1.f && WinW > 0.f;
	if (bFacade)
	{
		// Samma fönsterrutnät som husmaterialet ritar
		const FVector T = FVector::CrossProduct(FVector::UpVector, N).GetSafeNormal();
		const float Along = T.X + T.Y;
		if (FMath::Abs(Along) > 0.3f)
		{
			const float H = (P.X + P.Y) / Bay;
			const float V = P.Z / Flr;
			const bool bStore = StoreTop >= 1.f && P.Z < StoreTop;
			bool bWin = false;
			FVector Ctr = P;
			FVector2D Half;
			if (!bStore)
			{
				const float FX = FMath::Abs(FMath::Frac(H) - 0.5f), FY = FMath::Abs(FMath::Frac(V) - 0.5f);
				bWin = FX < WinW * 0.5f && FY < WinH * 0.5f;
				const float HC = FMath::FloorToFloat(H) + 0.5f, VC = FMath::FloorToFloat(V) + 0.5f;
				Ctr = P + T * ((HC - H) * Bay / Along);
				Ctr.Z = VC * Flr;
				Half = FVector2D(WinW * Bay / FMath::Abs(Along) * 0.5f, WinH * Flr * 0.5f);
			}
			else
			{
				const float H2 = H * 0.5f;
				bWin = FMath::Abs(FMath::Frac(H2) - 0.5f) < 0.47f && P.Z > 45.f && P.Z < StoreTop - 45.f;
				const float HC = (FMath::FloorToFloat(H2) + 0.5f) * 2.f;
				Ctr = P + T * ((HC - H) * Bay / Along);
				Ctr.Z = (45.f + StoreTop - 45.f) * 0.5f;
				Half = FVector2D(0.94f * 2.f * Bay / FMath::Abs(Along) * 0.5f, (StoreTop - 90.f) * 0.5f);
			}
			if (bWin)
			{
				const FIntVector Key(FMath::RoundToInt(Ctr.X / 10.f), FMath::RoundToInt(Ctr.Y / 10.f), FMath::RoundToInt(Ctr.Z / 10.f));
				if (BrokenWindows().Contains(Key)) return true;   // redan trasigt: kulan går igenom
				BrokenWindows().Add(Key);
				Mark(World, 1, Ctr, N, Half, 600.f);
				Burst(World, ESKFx::Glass, P + N * 5.f, N, 1.f);
				SKAudio::PlayAt(World, TEXT("SFX_Glass"), P, 1.f, FMath::FRandRange(0.9f, 1.1f), 5000.f);
				return true;
			}
		}
	}
	if (bBullet)
	{
		Mark(World, 0, P, N, FVector2D(7.f, 7.f), 60.f);
		Burst(World, ESKFx::Dust, P + N * 3.f, N, 0.5f);
		Burst(World, ESKFx::Sparks, P + N * 3.f, N, 1.f);
		SKAudio::PlayAt(World, TEXT("SFX_Impact"), P, 0.5f, FMath::FRandRange(0.85f, 1.2f), 2500.f);
	}
	return false;
}
