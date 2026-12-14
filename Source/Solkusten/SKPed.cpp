#include "SKPed.h"
#include "SKCity.h"
#include "SKMat.h"
#include "SKGameMode.h"
#include "SKCrowd.h"
#include "SKAudio.h"
#include "SKCar.h"
#include "SKPlayer.h"
#include "Kismet/GameplayStatics.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"

using namespace SKGrid;

ASKPed::ASKPed()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	GetCapsuleComponent()->InitCapsuleSize(36.f, 94.f);
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bOrientRotationToMovement = true;
	M->RotationRate = FRotator(0.f, 300.f, 0.f);
	M->MaxWalkSpeed = 150.f;
	M->MaxAcceleration = 700.f;
	M->BrakingDecelerationWalking = 900.f;
	M->bRunPhysicsWithNoController = true;

	GetMesh()->SetRelativeLocation(MeshOffset);
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	if (UClass* Anim = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")))
	{
		GetMesh()->SetAnimInstanceClass(Anim);
	}
}

void ASKPed::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Gold = SKMat::Glow(this, FLinearColor(1.f, 0.85f, 0.2f), 8.f);
	for (int32 k = 0; k < 3; ++k)
	{
		UStaticMeshComponent* Star = NewObject<UStaticMeshComponent>(this);
		Star->SetStaticMesh(Cube);
		Star->SetupAttachment(GetCapsuleComponent());
		Star->SetRelativeScale3D(FVector(0.07f, 0.07f, 0.07f));
		Star->SetRelativeRotation(FRotator(45.f, 0.f, 45.f));
		Star->SetMaterial(0, Gold);
		Star->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Star->SetCastShadow(false);
		Star->SetVisibility(false);
		Star->RegisterComponent();
		Stars.Add(Star);
	}
	if (State == ESKPedState::Walk) PickWalkTarget();
}

void ASKPed::Randomize(int32 Seed)
{
	FRandomStream R(Seed);
	const bool bWoman = R.FRand() < 0.5f;
	USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, bWoman
		? TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple")
		: TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (SK) GetMesh()->SetSkeletalMeshAsset(SK);

	// Kläder i sommarfärger
	static const FLinearColor Tops[] = {
		FLinearColor(0.9f, 0.9f, 0.88f), FLinearColor(0.95f, 0.45f, 0.4f), FLinearColor(0.2f, 0.55f, 0.75f),
		FLinearColor(0.95f, 0.8f, 0.3f), FLinearColor(0.35f, 0.65f, 0.45f), FLinearColor(0.85f, 0.55f, 0.7f),
		FLinearColor(0.1f, 0.1f, 0.12f), FLinearColor(0.55f, 0.35f, 0.75f) };
	static const FLinearColor Bottoms[] = {
		FLinearColor(0.1f, 0.12f, 0.2f), FLinearColor(0.75f, 0.68f, 0.55f), FLinearColor(0.2f, 0.2f, 0.22f),
		FLinearColor(0.3f, 0.4f, 0.6f), FLinearColor(0.9f, 0.9f, 0.9f) };
	const int32 N = GetMesh()->GetNumMaterials();
	if (N >= 1) GetMesh()->SetMaterial(0, SKMat::Surface(this, Tops[R.RandRange(0, 7)], 0.f, 0.75f));
	if (N >= 2) GetMesh()->SetMaterial(1, SKMat::Surface(this, Bottoms[R.RandRange(0, 4)], 0.f, 0.8f));
	Look = SKCrowd::Dress(this, Seed * 7919 + 13);
	const float Sc = R.FRandRange(0.96f, 1.04f);
	SetActorScale3D(FVector(Sc));
	WalkSpeed = R.FRandRange(125.f, 175.f);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void ASKPed::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Look) Look->Destroy();
	Super::EndPlay(Reason);
}

void ASKPed::MakeClerk(float FacingYaw)
{
	State = ESKPedState::Clerk;
	bWasClerk = true;
	ClerkYaw = FacingYaw;
	SetActorRotation(FRotator(0, FacingYaw, 0));
	GetCharacterMovement()->bOrientRotationToMovement = false;
}

void ASKPed::Duck()
{
	if (State != ESKPedState::Clerk) return;
	State = ESKPedState::Duck;
	StateTime = 0.f;
}

void ASKPed::PickWalkTarget()
{
	// Gå en bit längs samma trottoar, ibland åt andra hållet
	const FVector P = GetActorLocation();
	const float LX = FMath::Fmod(FMath::Max(P.X, 0.f), S), LY = FMath::Fmod(FMath::Max(P.Y, 0.f), S);
	const bool bOnNSWalk = FMath::Min(LX, S - LX) < SW;   // nära en gata i Y-led
	const float Dist = FMath::FRandRange(1500.f, 4500.f) * (FMath::RandBool() ? 1.f : -1.f);
	if (bOnNSWalk) Target = FVector(P.X, FMath::Clamp(P.Y + Dist, RW + 200.f, YE - RW - 200.f), P.Z);
	else Target = FVector(FMath::Clamp(P.X + Dist, RW + 200.f, XE - RW - 200.f), P.Y, P.Z);
	(void)LY;
}

void ASKPed::Scare(const FVector& From)
{
	if (State == ESKPedState::Down || IsClerk()) return;
	if (bIsCop) { State = ESKPedState::Cop; StateTime = 0.f; return; }   // poliser flyr inte
	State = ESKPedState::Flee;
	StateTime = 0.f;
	FleeFrom = From;
	GetCharacterMovement()->MaxWalkSpeed = 520.f;
}

void ASKPed::TakeHit(float Damage)
{
	if (bDead || Damage <= 0.f) return;
	Health -= Damage;
	if (Health > 0.f) return;
	// Personen dör: blir liggande stilla, inga stjärnor, inget blod
	bDead = true;
	StateTime = 0.f;
	for (UStaticMeshComponent* Star : Stars) Star->SetVisibility(false);
	if (ASKGameMode* GM = SKGetGameMode(this))
	{
		GM->AddWanted(2, TEXT("Någon dog! Polisen letar efter dig."), true);
	}
}

void ASKPed::KnockDown(const FVector& Impulse, float Damage)
{
	if (State == ESKPedState::Down)
	{
		// Redan på marken: tar ändå skada och får en liten knuff
		TakeHit(Damage);
		GetMesh()->AddImpulse(Impulse * 0.3f, NAME_None, true);
		return;
	}
	TakeHit(Damage);
	State = ESKPedState::Down;
	StateTime = 0.f;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
	// Hela kroppen får samma fart så att personen flyger iväg i en båge
	// innan den landar, istället för att bara vika sig rakt ner.
	GetMesh()->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);   // fastnar inte i bilen som träffade
	GetMesh()->SetAllPhysicsLinearVelocity(Impulse);
	const FVector Side = FVector::CrossProduct(Impulse.GetSafeNormal2D(), FVector::UpVector);
	const float Spin = FMath::Clamp(Impulse.Size2D() / 120.f, 1.f, 9.f);
	GetMesh()->SetAllPhysicsAngularVelocityInRadians(Side * -Spin + FVector(0, 0, FMath::FRandRange(-2.f, 2.f)));
	GetCharacterMovement()->DisableMovement();
	if (ASKGameMode* GM = SKGetGameMode(this)) GM->ScarePedsNear(GetActorLocation(), 1500.f);
}

void ASKPed::GetUp()
{
	const FVector Pelvis = GetMesh()->GetSocketLocation(TEXT("pelvis"));
	GetMesh()->SetSimulatePhysics(false);
	GetMesh()->SetCollisionProfileName(TEXT("CharacterMesh"));
	GetMesh()->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	GetMesh()->SetRelativeLocationAndRotation(MeshOffset, FRotator(0, -90.f, 0));
	SetActorLocation(Pelvis + FVector(0, 0, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	State = ESKPedState::Dizzy;
	StateTime = 0.f;
	for (UStaticMeshComponent* Star : Stars) Star->SetVisibility(true);
}

void ASKPed::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StateTime += DeltaSeconds;
	const FVector P = GetActorLocation();

	switch (State)
	{
	case ESKPedState::Walk:
	{
		// Skadade haltar fram långsamt och stannar ofta
		if (IsInjured())
		{
			GetCharacterMovement()->MaxWalkSpeed = WalkSpeed * (0.35f + 0.2f * FMath::Abs(FMath::Sin(StateTime * 3.f)));
			MoanTimer -= DeltaSeconds;
			if (MoanTimer <= 0.f)
			{
				MoanTimer = FMath::FRandRange(4.f, 9.f);
				SKAudio::PlayAt(this, TEXT("SFX_Groan"), P, 0.6f, FMath::FRandRange(0.85f, 1.1f), 1500.f);
			}
		}
		FVector To = Target - P; To.Z = 0.f;
		if (To.Size() < 80.f)
		{
			if (FMath::FRand() < 0.35f) { State = ESKPedState::Idle; IdleFor = FMath::FRandRange(2.f, 6.f); StateTime = 0.f; }
			PickWalkTarget();
		}
		else
		{
			AddMovementInput(To.GetSafeNormal(), 1.f);
		}
		// Fastnat? Vänd.
		if (StateTime > 3.f && GetVelocity().Size2D() < 20.f) { PickWalkTarget(); StateTime = 0.f; }
		break;
	}
	case ESKPedState::Idle:
		if (StateTime > IdleFor) { State = ESKPedState::Walk; StateTime = 0.f; }
		break;
	case ESKPedState::Flee:
	{
		FVector Away = P - FleeFrom; Away.Z = 0.f;
		AddMovementInput(Away.GetSafeNormal(), 1.f);
		if (StateTime > 7.f)
		{
			State = ESKPedState::Walk;
			StateTime = 0.f;
			GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
			PickWalkTarget();
		}
		break;
	}
	case ESKPedState::Down:
		if (StateTime > 0.8f && StateTime - GetWorld()->GetDeltaSeconds() <= 0.8f)
		{
			GetMesh()->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Block);
		}
		if (bDead)
		{
			// Döda ligger kvar en stund och försvinner sen (kassören kommer tillbaka efter ett tag)
			if (bWasClerk && StateTime > 60.f) { bDead = false; Health = 100.f; GetUp(); }
			else if (!bWasClerk && StateTime > 30.f) Destroy();
		}
		else if (StateTime > (Health < 35.f ? 18.f : 5.5f))
		{
			GetUp();   // svårt skadade ligger kvar längre
		}
		else if (Health < 35.f)
		{
			MoanTimer -= GetWorld()->GetDeltaSeconds();
			if (MoanTimer <= 0.f)
			{
				MoanTimer = FMath::FRandRange(3.f, 6.f);
				SKAudio::PlayAt(this, TEXT("SFX_Groan"), P, 0.7f, FMath::FRandRange(0.8f, 1.0f), 1500.f);
			}
		}
		break;
	case ESKPedState::Dizzy:
	{
		// Snurrande stjärnor runt huvudet
		for (int32 k = 0; k < Stars.Num(); ++k)
		{
			const float A = StateTime * 5.f + k * 2.094f;
			Stars[k]->SetRelativeLocation(FVector(FMath::Cos(A) * 28.f, FMath::Sin(A) * 28.f, 108.f));
		}
		if (StateTime > 3.5f)
		{
			for (UStaticMeshComponent* Star : Stars) Star->SetVisibility(false);
			Scare(P - GetActorForwardVector() * 100.f);
		}
		break;
	}
	case ESKPedState::Clerk:
		SetActorRotation(FRotator(0, ClerkYaw, 0));
		break;
	case ESKPedState::Cop:
		TickCop(DeltaSeconds);
		break;
	case ESKPedState::Duck:
	{
		// Kassören hukar sig bakom disken
		const float A = FMath::Clamp(StateTime / 0.4f, 0.f, 1.f);
		GetMesh()->SetRelativeLocation(MeshOffset - FVector(0, 0, 75.f * A));
		if (StateTime > 25.f)
		{
			GetMesh()->SetRelativeLocation(MeshOffset);
			State = ESKPedState::Clerk;
		}
		break;
	}
	}
}

// ---------------------------------------------------------------- polis till fots

void ASKPed::MakeCop(ASKCar* FromCar)
{
	bIsCop = true;
	CopCar = FromCar;
	// Polisen är alltid en man i uniform med mössa
	if (Look)
	{
		TArray<USkeletalMeshComponent*> Comps;
		Look->GetComponents(Comps);
		bool bFemale = false;
		for (USkeletalMeshComponent* C : Comps)
		{
			if (C->GetSkinnedAsset() && C->GetSkinnedAsset()->GetName().StartsWith(TEXT("f_"))) bFemale = true;
		}
		if (bFemale)
		{
			Look->Destroy();
			Look = SKCrowd::Dress(this, FMath::Rand(), true);
		}
	}
	if (Look) SKCrowd::ApplyOutfit(Look, SKCrowd::PoliceUniform(), GetMesh());
	State = ESKPedState::Cop;
	StateTime = 0.f;
	GetCharacterMovement()->MaxWalkSpeed = 470.f;
	ShootTimer = FMath::FRandRange(1.5f, 2.5f);
}

void ASKPed::TickCop(float Dt)
{
	ASKGameMode* GM = SKGetGameMode(this);
	APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	ASKCar* Home = CopCar.Get();
	const FVector P = GetActorLocation();
	if (!GM || !Me) return;

	if (GM->GetWanted() <= 0 || (Home && Home->GetMode() == ESKCarMode::Police && !Home->CopsAreOut()))
	{
		// Tillbaka till bilen och åk iväg
		GetCharacterMovement()->MaxWalkSpeed = 220.f;
		if (!Home || FVector::Dist2D(P, Home->GetActorLocation()) < 260.f || StateTime > 25.f) { Destroy(); return; }
		AddMovementInput((Home->GetActorLocation() - P).GetSafeNormal2D(), 1.f);
		return;
	}

	FVector Goal = Me->GetActorLocation();
	const float Dist = FVector::Dist2D(Goal, P);
	FVector Dir = (Goal - P).GetSafeNormal2D();
	if (Dist > 140.f) AddMovementInput(Dir, 1.f);
	else SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
	GetCharacterMovement()->MaxWalkSpeed = Dist > 900.f ? 520.f : 400.f;

	// Vid tre stjärnor eller fler skjuter polisen
	ShootTimer -= Dt;
	if (GM->GetWanted() >= 3 && ShootTimer <= 0.f && Dist < 2500.f && Dist > 250.f)
	{
		ShootTimer = FMath::FRandRange(1.4f, 2.4f);
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(CopShot), false, this);
		const FVector Eye = P + FVector(0, 0, 60.f);
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(H, Eye, Goal, ECC_Visibility, Q) && H.GetActor() != Me;
		if (!bBlocked)
		{
			SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
			SKAudio::PlayAt(this, TEXT("SFX_Shot"), P, 0.9f, FMath::FRandRange(0.95f, 1.05f), 7000.f);
			if (FMath::FRand() < 0.35f)
			{
				if (ASKPlayer* Pl = Cast<ASKPlayer>(Me)) Pl->TakeShot(8.f);
				else if (ASKCar* C = Cast<ASKCar>(Me)) C->ApplyImpact(Goal, Dir, 60.f);
			}
		}
	}
}
