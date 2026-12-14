#include "SKGrenade.h"
#include "SKFx.h"
#include "SKAudio.h"
#include "SKMat.h"
#include "SKPed.h"
#include "SKCar.h"
#include "SKPlayer.h"
#include "SKGameMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

ASKGrenade::ASKGrenade()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"))) Body->SetStaticMesh(S);
	Body->SetWorldScale3D(FVector(0.065f, 0.065f, 0.085f));
	Lever = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lever"));
	Lever->SetupAttachment(Body);
	Lever->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (UStaticMesh* C = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))) Lever->SetStaticMesh(C);
	Lever->SetRelativeLocation(FVector(0, 30.f, 50.f));
	Lever->SetRelativeScale3D(FVector(0.25f, 0.2f, 0.6f));
}

void ASKGrenade::Throw(const FVector& Velocity, AActor* Thrower)
{
	V = Velocity;
	By = Thrower;
	Body->SetMaterial(0, SKMat::Surface(this, FLinearColor(0.12f, 0.15f, 0.07f), 0.2f, 0.6f));
	Lever->SetMaterial(0, SKMat::Surface(this, FLinearColor(0.3f, 0.3f, 0.3f), 0.9f, 0.3f));
}

void ASKGrenade::Tick(float Dt)
{
	Super::Tick(Dt);
	Fuse -= Dt;
	if (Fuse <= 0.f) { Explode(); return; }
	V.Z -= 980.f * Dt;
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Grenade), false, this);
	if (By.IsValid()) Q.AddIgnoredActor(By.Get());
	const FVector From = GetActorLocation();
	const FVector To = From + V * Dt;
	if (GetWorld()->SweepSingleByChannel(H, From, To, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(5.f), Q))
	{
		SetActorLocation(H.Location + H.ImpactNormal * 1.f);
		const float Spd = V.Size();
		V = FMath::GetReflectionVector(V, H.ImpactNormal) * 0.38f;
		if (H.ImpactNormal.Z > 0.7f && V.Size() < 120.f) V = FVector::ZeroVector;
		if (Spd > 200.f) SKAudio::PlayAt(this, TEXT("SFX_Clink"), H.Location, 0.6f, FMath::FRandRange(0.9f, 1.1f), 2000.f);
	}
	else
	{
		SetActorLocation(To);
	}
	AddActorLocalRotation(FRotator(V.Size() * Dt * 1.5f, 0.f, V.Size() * Dt));
}

void ASKGrenade::Explode()
{
	UWorld* W = GetWorld();
	const FVector P = GetActorLocation();
	SKFX::Burst(W, ESKFx::Explosion, P, FVector::UpVector, 1.f);
	SKAudio::PlayAt(this, TEXT("SFX_Explosion"), P, 1.f, FMath::FRandRange(0.92f, 1.05f), 12000.f);
	FHitResult G;
	if (W->LineTraceSingleByChannel(G, P + FVector(0, 0, 50.f), P - FVector(0, 0, 300.f), ECC_WorldStatic))
	{
		SKFX::Mark(W, 2, G.ImpactPoint, G.ImpactNormal, FVector2D(260.f, 260.f), 180.f);
	}
	// Tryckvågen: människor flyger, bilar får skador, fönster går sönder
	for (TActorIterator<ASKPed> It(W); It; ++It)
	{
		const FVector To = It->GetActorLocation() - P;
		const float D = To.Size();
		if (D > 850.f) continue;
		const float K = 1.f - D / 850.f;
		It->KnockDown(To.GetSafeNormal2D() * 1100.f * K + FVector(0, 0, 450.f + 400.f * K), 170.f * K);
	}
	for (TActorIterator<ASKCar> It(W); It; ++It)
	{
		const FVector To = It->GetActorLocation() - P;
		const float D = To.Size();
		if (D > 950.f) continue;
		It->ApplyImpact(It->GetActorLocation() - To.GetSafeNormal() * 150.f, To.GetSafeNormal(), 2600.f * (1.f - D / 950.f));
	}
	if (ASKPlayer* Pl = Cast<ASKPlayer>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		const float D = FVector::Dist(Pl->GetActorLocation(), P);
		if (D < 650.f) Pl->TakeShot(80.f * (1.f - D / 650.f));
	}
	for (int32 k = 0; k < 16; ++k)
	{
		const FVector Dir = FRotator(FMath::FRandRange(-5.f, 35.f), k * 22.5f, 0.f).Vector();
		FHitResult H;
		if (W->LineTraceSingleByChannel(H, P + FVector(0, 0, 80.f), P + FVector(0, 0, 80.f) + Dir * 1100.f, ECC_WorldStatic)) SKFX::HitBuilding(W, H, false);
	}
	if (ASKGameMode* GM = SKGetGameMode(this)) GM->AddWanted(2, TEXT("En explosion! Polisen är på väg."), true);
	Destroy();
}
