#include "SKPlayer.h"
#include "SKCar.h"
#include "SKPed.h"
#include "SKMat.h"
#include "SKGameMode.h"
#include "SKPlayerController.h"
#include "SKAudio.h"
#include "SKCrowd.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimInstance.h"
#include "EnhancedInputComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

ASKPlayer::ASKPlayer()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(38.f, 94.f);

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bOrientRotationToMovement = true;
	M->RotationRate = FRotator(0.f, 480.f, 0.f);
	M->MaxWalkSpeed = 370.f;
	M->MaxAcceleration = 1150.f;            // man kommer upp i fart lite mjukt
	M->BrakingDecelerationWalking = 1250.f; // och glider av ett par steg när man släpper
	M->GroundFriction = 7.f;
	M->JumpZVelocity = 430.f;
	M->AirControl = 0.25f;
	M->MaxStepHeight = 40.f;
	M->bCanWalkOffLedgesWhenCrouching = true;

	GetMesh()->SetRelativeLocation(MeshOffset);
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	if (USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")))
	{
		GetMesh()->SetSkeletalMeshAsset(SK);
	}
	if (UClass* Anim = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")))
	{
		GetMesh()->SetAnimInstanceClass(Anim);
	}

	// GTA-kamera: lite över axeln, mjukt efterhängande
	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(RootComponent);
	Boom->TargetArmLength = 330.f;
	Boom->SocketOffset = FVector(0.f, 45.f, 55.f);
	Boom->bUsePawnControlRotation = true;
	Boom->bEnableCameraLag = true;
	Boom->CameraLagSpeed = 12.f;
	Boom->ProbeSize = 14.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Boom, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(78.f);

	Pistol = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pistol"));
	Pistol->SetupAttachment(GetMesh(), TEXT("hand_r"));
	Pistol->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pistol->SetRelativeLocation(FVector(-6.f, 4.f, 0.f));
	Pistol->SetRelativeScale3D(FVector(0.2f, 0.04f, 0.1f));
	Pistol->SetVisibility(false);

	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(Pistol);
	Flash->SetIntensity(0.f);
	Flash->SetAttenuationRadius(600.f);
	Flash->SetLightColor(FLinearColor(1.f, 0.8f, 0.4f));
	Flash->SetCastShadows(false);
}

void ASKPlayer::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		Pistol->SetStaticMesh(Cube);
		Pistol->SetMaterial(0, SKMat::Surface(this, FLinearColor(0.03f, 0.03f, 0.035f), 0.7f, 0.35f));
	}
	// Bills kläder: vit linneskjorta-känsla och mörka byxor
	if (GetMesh()->GetNumMaterials() >= 2)
	{
		GetMesh()->SetMaterial(0, SKMat::Surface(this, FLinearColor(0.85f, 0.83f, 0.78f), 0.f, 0.7f));
		GetMesh()->SetMaterial(1, SKMat::Surface(this, FLinearColor(0.12f, 0.13f, 0.16f), 0.f, 0.8f));
	}
	if (Controller)
	{
		Controller->SetControlRotation(GetActorRotation());
	}
	// Bill blir en riktig person (samma utseende varje gång)
	Look = SKCrowd::Dress(this, 24072);
}

void ASKPlayer::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Look) Look->Destroy();
	Super::EndPlay(Reason);
}

void ASKPlayer::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	ASKPlayerController* PC = Cast<ASKPlayerController>(GetController());
	if (!EIC || !PC || !PC->Move) return;
	EIC->BindAction(PC->Move, ETriggerEvent::Triggered, this, &ASKPlayer::OnMove);
	EIC->BindAction(PC->Look, ETriggerEvent::Triggered, this, &ASKPlayer::OnLook);
	EIC->BindAction(PC->Jump, ETriggerEvent::Started, this, &ASKPlayer::OnJump);
	EIC->BindAction(PC->Sprint, ETriggerEvent::Started, this, &ASKPlayer::OnSprint);
	EIC->BindAction(PC->Sprint, ETriggerEvent::Completed, this, &ASKPlayer::OnSprintDone);
	EIC->BindAction(PC->Walk, ETriggerEvent::Started, this, &ASKPlayer::OnWalk);
	EIC->BindAction(PC->Walk, ETriggerEvent::Completed, this, &ASKPlayer::OnWalkDone);
	EIC->BindAction(PC->Interact, ETriggerEvent::Started, this, &ASKPlayer::OnInteract);
	EIC->BindAction(PC->Rob, ETriggerEvent::Started, this, &ASKPlayer::OnRob);
	EIC->BindAction(PC->Rob, ETriggerEvent::Completed, this, &ASKPlayer::OnRobDone);
	EIC->BindAction(PC->Phone, ETriggerEvent::Started, this, &ASKPlayer::OnPhone);
	EIC->BindAction(PC->Fire, ETriggerEvent::Started, this, &ASKPlayer::OnFire);
	EIC->BindAction(PC->Aim, ETriggerEvent::Started, this, &ASKPlayer::OnAim);
	EIC->BindAction(PC->Aim, ETriggerEvent::Completed, this, &ASKPlayer::OnAimDone);
	EIC->BindAction(PC->Weapon, ETriggerEvent::Started, this, &ASKPlayer::OnWeapon);
	EIC->BindAction(PC->CameraView, ETriggerEvent::Started, this, &ASKPlayer::OnCamera);
}

// ---------------------------------------------------------------- gå

void ASKPlayer::OnMove(const FInputActionValue& V)
{
	if (!CanAct() || !Controller) return;
	const FVector2D A = V.Get<FVector2D>();
	const FRotator YawRot(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::X), A.Y);
	AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y), A.X);
}

void ASKPlayer::OnLook(const FInputActionValue& V)
{
	const FVector2D A = V.Get<FVector2D>();
	AddControllerYawInput(A.X);
	AddControllerPitchInput(A.Y);
}

void ASKPlayer::OnJump(const FInputActionValue& V) { if (CanAct()) Jump(); }
void ASKPlayer::OnSprint(const FInputActionValue& V) { bSprint = true; UpdateSpeed(); }
void ASKPlayer::OnSprintDone(const FInputActionValue& V) { bSprint = false; UpdateSpeed(); }
void ASKPlayer::OnWalk(const FInputActionValue& V) { bWalk = true; UpdateSpeed(); }
void ASKPlayer::OnWalkDone(const FInputActionValue& V) { bWalk = false; UpdateSpeed(); }

void ASKPlayer::UpdateSpeed()
{
	float S = 370.f;                 // jogg
	if (bWalk) S = 165.f;            // lugn promenad
	else if (bSprint) S = 640.f;     // spring
	if (bAiming) S = FMath::Min(S, 260.f);
	GetCharacterMovement()->MaxWalkSpeed = S;
}

void ASKPlayer::OnCamera(const FInputActionValue& V)
{
	CamStep = (CamStep + 1) % 3;
	CamDist = CamStep == 0 ? 220.f : (CamStep == 1 ? 330.f : 520.f);
}

// ---------------------------------------------------------------- knappar

void ASKPlayer::OnInteract(const FInputActionValue& V)
{
	if (!CanAct()) return;
	ASKGameMode* GM = SKGetGameMode(this);
	if (GM && GM->TryShopInteract(this)) return;
	if (ASKCar* Near = FindNearbyCar(420.f))
	{
		BeginEnterCar(Near);
	}
}

void ASKPlayer::OnRob(const FInputActionValue& V) { bRobHeld = true; }
void ASKPlayer::OnRobDone(const FInputActionValue& V) { bRobHeld = false; }

void ASKPlayer::OnPhone(const FInputActionValue& V)
{
	if (ASKGameMode* GM = SKGetGameMode(this)) GM->PhoneJob();
}

void ASKPlayer::OnWeapon(const FInputActionValue& V)
{
	ASKGameMode* GM = SKGetGameMode(this);
	if (!GM || GM->GetPistolLevel() <= 0)
	{
		if (GM) GM->Toast(TEXT("Du har ingen pistol. Köp en i Kustens Vapen."));
		return;
	}
	bWeaponOut = !bWeaponOut;
	Pistol->SetVisibility(bWeaponOut);
}

void ASKPlayer::HolsterWeapon()
{
	bWeaponOut = false;
	bAiming = false;
	Pistol->SetVisibility(false);
	UpdateSpeed();
}

void ASKPlayer::OnAim(const FInputActionValue& V)
{
	if (!bWeaponOut || !CanAct()) return;
	bAiming = true;
	UpdateSpeed();
}

void ASKPlayer::OnAimDone(const FInputActionValue& V)
{
	bAiming = false;
	UpdateSpeed();
}

void ASKPlayer::OnFire(const FInputActionValue& V)
{
	if (!bWeaponOut || !CanAct() || FireCooldown > 0.f || !Controller) return;
	ASKGameMode* GM = SKGetGameMode(this);
	const int32 Level = GM ? GM->GetPistolLevel() : 1;
	FireCooldown = Level >= 3 ? 0.45f : (Level == 2 ? 0.3f : 0.22f);
	Flash->SetIntensity(30000.f);
	SKAudio::PlayAt(this, TEXT("SFX_Shot"), GetActorLocation(), 1.f, FMath::FRandRange(0.95f, 1.05f) * (Level >= 3 ? 0.85f : 1.f), 9000.f);

	// Skottet går dit kameran siktar
	const FVector Start = Camera->GetComponentLocation();
	const FVector Dir = Controller->GetControlRotation().Vector();
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Shot), true, this);
	if (GetWorld()->LineTraceSingleByChannel(H, Start, Start + Dir * 15000.f, ECC_Visibility, Q))
	{
		if (ASKPed* Ped = Cast<ASKPed>(H.GetActor()))
		{
			Ped->KnockDown(Dir * 300.f + FVector(0, 0, 120.f));
		}
		else if (ASKCar* C = Cast<ASKCar>(H.GetActor()))
		{
			C->ApplyImpact(H.ImpactPoint, Dir, Level >= 3 ? 700.f : 350.f);
		}
	}
	if (GM)
	{
		GM->ScarePedsNear(GetActorLocation(), 2500.f);
		GM->AddWanted(1, TEXT("Skottlossning! Polisen är på väg."), true);
	}
}

// ---------------------------------------------------------------- bilar

ASKCar* ASKPlayer::FindNearbyCar(float Range) const
{
	ASKCar* Best = nullptr;
	float BestD = Range;
	for (TActorIterator<ASKCar> It(GetWorld()); It; ++It)
	{
		ASKCar* C = *It;
		if (C->IsWrecked()) continue;
		const float D = FMath::Min(FVector::Dist2D(C->GetDoorStandPoint(-1), GetActorLocation()), FVector::Dist2D(C->GetActorLocation(), GetActorLocation()) - 150.f);
		if (D < BestD) { BestD = D; Best = C; }
	}
	return Best;
}

void ASKPlayer::BeginEnterCar(ASKCar* InCar)
{
	if (!InCar) return;
	Car = InCar;
	HolsterWeapon();
	if (ASKGameMode* GM = SKGetGameMode(this)) GM->OnPlayerTakesCar(Car);
	State = ESKPlayerState::WalkToDoor;
	StateTime = 0.f;
	GetCharacterMovement()->MaxWalkSpeed = 260.f;
}

void ASKPlayer::FinishGetIn()
{
	State = ESKPlayerState::InCar;
	StateTime = 0.f;
	SetActorHiddenInGame(true);
	if (Look) Look->SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	GetCharacterMovement()->DisableMovement();
	AttachToActor(Car, FAttachmentTransformRules::KeepWorldTransform);
	Car->PlayerEntered(this);
	if (AController* C = Controller)
	{
		const FRotator Keep = C->GetControlRotation();
		C->Possess(Car);
		C->SetControlRotation(FRotator(-10.f, Car->GetActorRotation().Yaw, 0.f));
		(void)Keep;
	}
	if (ASKGameMode* GM = SKGetGameMode(this)) GM->Toast(TEXT("W/S gas och broms, A/D styr, mellanslag handbroms, E kliv ur"));
}

void ASKPlayer::BeginExitCar(ASKCar* InCar)
{
	if (!InCar) return;
	Car = InCar;
	AController* C = InCar->GetController();
	Car->SetDoorOpen(-1, true);
	Car->DriverLeft();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	const FVector Stand = Car->GetDoorStandPoint(-1) + FVector(0, 0, 97.f);
	SetActorLocation(Car->GetSeatPoint() + FVector(0, 0, 40.f));
	SetActorRotation(FRotator(0, Car->GetActorRotation().Yaw - 90.f, 0));
	EnterFrom = Stand;
	if (C)
	{
		const FRotator CR = C->GetControlRotation();
		C->Possess(this);
		C->SetControlRotation(CR);
	}
	State = ESKPlayerState::GetOut;
	StateTime = 0.f;
}

void ASKPlayer::GetHitByCar(const FVector& Impulse)
{
	if (State != ESKPlayerState::OnFoot && State != ESKPlayerState::WalkToDoor) return;
	State = ESKPlayerState::Down;
	StateTime = 0.f;
	Health -= FMath::Clamp(Impulse.Size() * 0.02f, 8.f, 45.f);
	HolsterWeapon();
	// Ramla omkull (ragdoll) och resa sig igen
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
	GetMesh()->AddImpulse(Impulse, NAME_None, true);
	GetCharacterMovement()->DisableMovement();
}

void ASKPlayer::Recover()
{
	const FVector Pelvis = GetMesh()->GetSocketLocation(TEXT("pelvis"));
	GetMesh()->SetSimulatePhysics(false);
	GetMesh()->SetCollisionProfileName(TEXT("CharacterMesh"));
	GetMesh()->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	GetMesh()->SetRelativeLocationAndRotation(MeshOffset, FRotator(0, -90.f, 0));
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	SetActorLocation(Pelvis + FVector(0, 0, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	State = ESKPlayerState::OnFoot;
	if (Health <= 0.f)
	{
		if (ASKGameMode* GM = SKGetGameMode(this)) GM->PlayerKnockedOut();
	}
}

void ASKPlayer::PlaceAt(const FVector& Where, float NewYaw)
{
	if (State == ESKPlayerState::Down) Recover();
	if (Car && State == ESKPlayerState::InCar)
	{
		if (AController* C = Car->GetController()) C->Possess(this);
		Car->DriverLeft();
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	State = ESKPlayerState::OnFoot;
	SetActorHiddenInGame(false);
	if (Look) Look->SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetActorLocationAndRotation(Where, FRotator(0, NewYaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
	if (Controller) Controller->SetControlRotation(FRotator(-10.f, NewYaw, 0));
	Car = nullptr;
}

// ---------------------------------------------------------------- tick

void ASKPlayer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StateTime += DeltaSeconds;
	FireCooldown -= DeltaSeconds;
	Flash->SetIntensity(FMath::FInterpTo(Flash->Intensity, 0.f, DeltaSeconds, 30.f));

	switch (State)
	{
	case ESKPlayerState::WalkToDoor:
	{
		if (!Car) { State = ESKPlayerState::OnFoot; break; }
		const FVector Door = Car->GetDoorStandPoint(-1);
		FVector To = Door - GetActorLocation(); To.Z = 0.f;
		if (To.Size() < 45.f || StateTime > 3.f)
		{
			// Ställ dig vid dörren, vänd dig mot bilen och öppna
			SetActorRotation(FRotator(0, Car->GetActorRotation().Yaw + 90.f, 0));
			Car->SetDoorOpen(-1, true);
			State = ESKPlayerState::OpenDoor;
			StateTime = 0.f;
		}
		else
		{
			AddMovementInput(To.GetSafeNormal(), 1.f);
		}
		break;
	}
	case ESKPlayerState::OpenDoor:
		if (StateTime > 0.55f)
		{
			State = ESKPlayerState::GetIn;
			StateTime = 0.f;
			EnterFrom = GetActorLocation();
			SetActorEnableCollision(false);
			GetCharacterMovement()->DisableMovement();
		}
		break;
	case ESKPlayerState::GetIn:
	{
		// Kliv in: glid in i förarsätet
		const float A = FMath::Clamp(StateTime / 0.6f, 0.f, 1.f);
		const FVector Seat = Car->GetSeatPoint() + FVector(0, 0, 30.f);
		SetActorLocation(FMath::Lerp(EnterFrom, Seat, A * A * (3.f - 2.f * A)));
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Car->GetActorRotation(), DeltaSeconds, 8.f));
		if (A >= 1.f) FinishGetIn();
		break;
	}
	case ESKPlayerState::InCar:
		if (Car && StateTime > 0.5f && StateTime < 0.6f) Car->SetDoorOpen(-1, false);
		break;
	case ESKPlayerState::GetOut:
	{
		const float A = FMath::Clamp((StateTime - 0.25f) / 0.55f, 0.f, 1.f);
		if (StateTime > 0.25f)
		{
			if (IsHidden()) { SetActorHiddenInGame(false); if (Look) Look->SetActorHiddenInGame(false); }
			const FVector From = Car->GetSeatPoint() + FVector(0, 0, 40.f);
			SetActorLocation(FMath::Lerp(From, EnterFrom, A * A * (3.f - 2.f * A)));
		}
		if (A >= 1.f)
		{
			SetActorEnableCollision(true);
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			Car->SetDoorOpen(-1, false);
			State = ESKPlayerState::OnFoot;
			Car = nullptr;
			UpdateSpeed();
		}
		break;
	}
	case ESKPlayerState::Down:
		if (StateTime > 2.4f) Recover();
		break;
	default:
		break;
	}

	// Fotsteg i takt med farten
	const float GroundSpeed = GetVelocity().Size2D();
	if (State == ESKPlayerState::OnFoot || State == ESKPlayerState::WalkToDoor)
	{
		if (GroundSpeed > 60.f && GetCharacterMovement()->IsMovingOnGround())
		{
			StepTimer -= DeltaSeconds;
			if (StepTimer <= 0.f)
			{
				StepTimer = FMath::Clamp(0.62f - GroundSpeed * 0.0005f, 0.27f, 0.6f);
				static const TCHAR* Steps[] = { TEXT("SFX_Step1"), TEXT("SFX_Step2"), TEXT("SFX_Step3"), TEXT("SFX_Step4") };
				SKAudio::PlayAt(this, Steps[FMath::RandRange(0, 3)], GetActorLocation() - FVector(0, 0, 90.f),
					FMath::Clamp(0.25f + GroundSpeed / 1400.f, 0.25f, 0.7f), FMath::FRandRange(0.92f, 1.08f), 1500.f);
			}
		}
		else
		{
			StepTimer = 0.05f;
		}
	}

	// Sikte: vrid kroppen mot kameran och dra in kameran över axeln
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bOrientRotationToMovement = !bAiming;
	bUseControllerRotationYaw = bAiming;
	const float WantLen = bAiming ? 160.f : CamDist;
	Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, WantLen, DeltaSeconds, 8.f);
	Boom->SocketOffset = FMath::VInterpTo(Boom->SocketOffset, bAiming ? FVector(0, 70.f, 65.f) : FVector(0, 45.f, 55.f), DeltaSeconds, 8.f);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, bAiming ? 62.f : (bSprint && GetVelocity().Size2D() > 500.f ? 84.f : 78.f), DeltaSeconds, 6.f));
}
