#include "SKPlayer.h"
#include "SKCar.h"
#include "SKPed.h"
#include "SKMat.h"
#include "SKGameMode.h"
#include "SKPlayerController.h"
#include "SKAudio.h"
#include "SKCrowd.h"
#include "SKPoseMesh.h"
#include "ProceduralMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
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
		UMaterialInterface* Black = SKMat::Surface(this, FLinearColor(0.025f, 0.025f, 0.03f), 0.6f, 0.4f);
		UMaterialInterface* Polymer = SKMat::Surface(this, FLinearColor(0.04f, 0.04f, 0.045f), 0.f, 0.75f);
		Pistol->SetMaterial(0, Black);
		// Vapnet sitter inte fast i handen: det placeras framför Bill och händerna tar tag i det
		GunRoot = NewObject<USceneComponent>(this, TEXT("GunRoot"));
		GunRoot->SetupAttachment(GetCapsuleComponent());
		GunRoot->RegisterComponent();
		Pistol->AttachToComponent(GunRoot, FAttachmentTransformRules::KeepRelativeTransform);
		// Tre riktiga pistolmodeller: Pistol 19, Standard och Tung
		for (int32 Kind = 1; Kind <= 3; ++Kind)
		{
			UProceduralMeshComponent* Fr = NewObject<UProceduralMeshComponent>(this);
			UProceduralMeshComponent* Sl = NewObject<UProceduralMeshComponent>(this);
			for (UProceduralMeshComponent* C : { Fr, Sl })
			{
				C->SetupAttachment(GunRoot);
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->bUseAsyncCooking = true;
				C->RegisterComponent();
				C->SetVisibility(false);
			}
			PistolInfos.Add(SKGun::BuildPistol(Fr, Sl, Kind));
			PistolFrames.Add(Fr);
			PistolSlides.Add(Sl);
		}
		// Vapnets övriga delar byggs av små lådor som sitter i höger hand
		for (int32 k = 0; k < 7; ++k)
		{
			UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
			Part->SetupAttachment(GunRoot);
			Part->SetStaticMesh(Cube);
			Part->SetMaterial(0, k % 2 ? Polymer : Black);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCastShadow(false);
			Part->SetVisibility(false);
			Part->RegisterComponent();
			GunParts.Add(Part);
		}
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
	Look = SKCrowd::Dress(this, 24072, true);

	// Ett eget skelett som följer animationen men där spelet kan vrida armar och ben
	PoseMesh = NewObject<USKPoseMesh>(this, TEXT("PoseMesh"));
	PoseMesh->SetupAttachment(GetMesh());
	PoseMesh->RegisterComponent();
	PoseMesh->Init(GetMesh());
	PoseMesh->SetHiddenInGame(true);
	PoseMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	PoseMesh->Override = [this](USKPoseMesh* M) { DrivePose(M); };
	if (Look)
	{
		TArray<USkeletalMeshComponent*> Comps;
		Look->GetComponents(Comps);
		for (USkeletalMeshComponent* C : Comps)
		{
			C->SetLeaderPoseComponent(PoseMesh);
			PoseMesh->AddFollower(C);
		}
	}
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
	EIC->BindAction(PC->Fire, ETriggerEvent::Triggered, this, &ASKPlayer::OnFireHeld);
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
	if (!GM) return;
	// Bläddra mellan vapnen man äger: händer -> pistol -> kulsprutepistol -> hagelgevär -> händer
	const bool Owned[5] = { true, GM->GetPistolLevel() > 0, GM->HasSMG(), GM->HasShotgun(), GM->HasRifle() };
	if (!Owned[1] && !Owned[2] && !Owned[3] && !Owned[4])
	{
		GM->Toast(TEXT("Du har inga vapen. Köp i Kustens Vapen – eller slåss med vänster musknapp."));
		return;
	}
	for (int32 k = 1; k <= 5; ++k)
	{
		const int32 Next = (Weapon + k) % 5;
		if (Owned[Next]) { Weapon = Next; break; }
	}
	bWeaponOut = Weapon != 0;
	ShowWeapon();
	static const TCHAR* Names[] = { TEXT("Händerna"), TEXT("Pistol"), TEXT("Kulsprutepistol"), TEXT("Hagelgevär"), TEXT("Automatkarbin") };
	static const TCHAR* PistolNames[] = { TEXT("Pistol 19"), TEXT("Standard-pistol"), TEXT("Tung pistol") };
	GM->Toast(Weapon == 1 ? PistolNames[FMath::Clamp(GM->GetPistolLevel(), 1, 3) - 1] : Names[Weapon], 1.2f);
}

void ASKPlayer::ShowWeapon()
{
	// Varje del: mitt (cm) och storlek (cm) i handens riktning: X = framåt längs pipan, Z = upp
	struct FPart { FVector C; FVector S; float Pitch; };
	TArray<FPart> Parts;
	switch (Weapon)
	{
	case 1:   // Pistol 19: kompakt 9 mm-pistol med plastram
		Parts = {
			{ FVector(3.f, 4.f, 3.2f),   FVector(18.5f, 2.6f, 3.0f), 0.f },    // slide
			{ FVector(2.f, 4.f, 0.8f),   FVector(16.f, 2.5f, 1.8f), 0.f },     // ram
			{ FVector(-4.5f, 4.f, -4.5f), FVector(3.6f, 2.8f, 9.5f), -18.f },  // grepp
			{ FVector(-6.f, 4.f, -9.6f),  FVector(4.2f, 3.0f, 1.2f), -18.f },  // magasinbotten
			{ FVector(1.5f, 4.f, -1.4f), FVector(4.5f, 0.8f, 0.6f), 0.f },     // varbygel
			{ FVector(11.8f, 4.f, 3.4f), FVector(0.6f, 1.0f, 1.0f), 0.f },     // pipmynning
		};
		break;
	case 2:   // kulsprutepistol
		Parts = {
			{ FVector(4.f, 4.f, 2.f),   FVector(22.f, 4.f, 6.f), 0.f },
			{ FVector(19.f, 4.f, 3.f),  FVector(10.f, 1.8f, 1.8f), 0.f },
			{ FVector(-2.f, 4.f, -5.f), FVector(3.5f, 3.f, 9.f), -15.f },
			{ FVector(7.f, 4.f, -8.f),  FVector(3.f, 2.5f, 13.f), 5.f },
			{ FVector(-13.f, 4.f, 1.f), FVector(12.f, 2.f, 4.f), 0.f },
		};
		break;
	case 3:   // hagelgevär
		Parts = {
			{ FVector(2.f, 4.f, 2.f),    FVector(16.f, 4.f, 6.f), 0.f },
			{ FVector(31.f, 4.f, 4.f),   FVector(44.f, 2.4f, 2.4f), 0.f },
			{ FVector(24.f, 4.f, 0.8f),  FVector(16.f, 3.8f, 3.6f), 0.f },
			{ FVector(-19.f, 4.f, -1.f), FVector(26.f, 4.f, 7.f), -6.f },
			{ FVector(-3.f, 4.f, -5.f),  FVector(3.5f, 3.f, 8.f), -15.f },
		};
		break;
	case 4:   // automatkarbin
		Parts = {
			{ FVector(6.f, 4.f, 2.f),    FVector(28.f, 4.5f, 7.f), 0.f },     // stomme
			{ FVector(38.f, 4.f, 3.f),   FVector(30.f, 1.6f, 1.6f), 0.f },    // pipa
			{ FVector(26.f, 4.f, 2.5f),  FVector(18.f, 5.f, 5.5f), 0.f },     // handskydd
			{ FVector(-19.f, 4.f, 0.5f), FVector(22.f, 4.f, 8.f), -4.f },     // kolv
			{ FVector(-2.f, 4.f, -6.f),  FVector(3.5f, 3.f, 9.f), -15.f },    // pistolgrepp
			{ FVector(9.f, 4.f, -9.f),   FVector(4.f, 2.8f, 14.f), 12.f },    // böjt magasin
			{ FVector(6.f, 4.f, 7.f),    FVector(10.f, 1.6f, 2.2f), 0.f },    // sikte
		};
		break;
	default:
		break;
	}
	// Pistolerna är riktiga 3D-modeller; lådorna används bara för de andra vapnen
	ASKGameMode* GMode = SKGetGameMode(this);
	const int32 PL = FMath::Clamp(GMode ? GMode->GetPistolLevel() : 1, 1, 3) - 1;
	for (int32 k = 0; k < PistolFrames.Num(); ++k)
	{
		const bool bShow = bWeaponOut && Weapon == 1 && k == PL;
		PistolFrames[k]->SetVisibility(bShow);
		PistolSlides[k]->SetVisibility(bShow);
	}
	if (Weapon == 1 && PistolInfos.IsValidIndex(PL))
	{
		Parts = { { FVector(PistolInfos[PL].MuzzleX + 1.f, 4.f, PistolInfos[PL].BoreZ), FVector(1.f, 1.f, 1.f), 0.f } };
	}
	// Pistol-komponenten är själva vapenkroppen; resten är extradelar
	Pistol->SetVisibility(bWeaponOut && Parts.Num() > 0 && Weapon != 1);
	if (Parts.Num() > 0)
	{
		Pistol->SetRelativeLocation(Parts[0].C - FVector(0, 4.f, 0));
		Pistol->SetRelativeRotation(FRotator(Parts[0].Pitch, 0, 0));
		Pistol->SetRelativeScale3D(Parts[0].S / 100.f);
	}
	for (int32 k = 0; k < GunParts.Num(); ++k)
	{
		const bool bUse = bWeaponOut && Parts.IsValidIndex(k + 1);
		GunParts[k]->SetVisibility(bUse);
		if (!bUse) continue;
		const FPart& P = Parts[k + 1];
		GunParts[k]->SetRelativeLocation(P.C - FVector(0, 4.f, 0));
		GunParts[k]->SetRelativeRotation(FRotator(P.Pitch, 0, 0));
		GunParts[k]->SetRelativeScale3D(P.S / 100.f);
	}
}

void ASKPlayer::HolsterWeapon()
{
	bWeaponOut = false;
	Weapon = 0;
	ShowWeapon();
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
	if (!CanAct() || !Controller) return;
	if (Weapon == 0) Punch();
	else Shoot();
}

void ASKPlayer::OnFireHeld(const FInputActionValue& V)
{
	// Kulsprutepistolen skjuter så länge man håller in knappen
	if ((Weapon == 2 || Weapon == 4) && CanAct() && Controller) Shoot();
}

void ASKPlayer::Shoot()
{
	if (!bWeaponOut || FireCooldown > 0.f) return;
	ASKGameMode* GM = SKGetGameMode(this);
	const int32 Level = GM ? GM->GetPistolLevel() : 1;
	int32 Pellets = 1;
	float Spread = 0.4f, Strength = 350.f;
	const TCHAR* Sound = TEXT("SFX_Shot");
	switch (Weapon)
	{
	case 2: FireCooldown = 0.09f; Spread = 1.8f; Strength = 260.f; Sound = TEXT("SFX_SMG"); break;
	case 3: FireCooldown = 0.95f; Pellets = 7; Spread = 4.5f; Strength = 500.f; Sound = TEXT("SFX_Shotgun"); break;
	case 4: FireCooldown = 0.11f; Spread = 1.0f; Strength = 450.f; Sound = TEXT("SFX_Rifle"); break;
	default: FireCooldown = Level >= 3 ? 0.45f : (Level == 2 ? 0.3f : 0.22f); Strength = Level >= 3 ? 700.f : 350.f; break;
	}
	Flash->SetIntensity(30000.f);
	if (Weapon == 1) SlideKick = 1.f;   // manteln slår bakåt
	SKAudio::PlayAt(this, Sound, GetActorLocation(), 1.f, FMath::FRandRange(0.95f, 1.05f), 9000.f);
	// Lite rekyl i kameran
	AddControllerPitchInput(-(Weapon == 3 ? 1.2f : (Weapon == 4 ? 0.35f : 0.25f)));

	const FVector Start = Camera->GetComponentLocation();
	const FRotator Aim = Controller->GetControlRotation();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Shot), true, this);
	for (int32 p = 0; p < Pellets; ++p)
	{
		const FVector Dir = FMath::VRandCone(Aim.Vector(), FMath::DegreesToRadians(bAiming ? Spread * 0.5f : Spread));
		FHitResult H;
		if (GetWorld()->LineTraceSingleByChannel(H, Start, Start + Dir * 15000.f, ECC_Visibility, Q))
		{
			if (ASKPed* Ped = Cast<ASKPed>(H.GetActor()))
			{
				const float Dmg = Weapon == 4 ? 45.f : (Weapon == 3 ? 35.f : (Weapon == 2 ? 30.f : (Level >= 3 ? 100.f : (Level == 2 ? 60.f : 50.f))));
				Ped->KnockDown(Dir * (Weapon == 3 ? 500.f : 300.f) + FVector(0, 0, 120.f), Dmg);
			}
			else if (ASKCar* C = Cast<ASKCar>(H.GetActor()))
			{
				C->ApplyImpact(H.ImpactPoint, Dir, Strength);
			}
		}
	}
	if (GM)
	{
		GM->ScarePedsNear(GetActorLocation(), 2500.f);
		GM->AddWanted(1, TEXT("Skottlossning! Polisen är på väg."), true);
	}
}

void ASKPlayer::Punch()
{
	if (FireCooldown > 0.f || KickTime >= 0.f) return;
	FireCooldown = 0.55f;
	// Kombination: slag, slag, spark. Väntar man för länge börjar den om.
	const double Now = GetWorld()->GetTimeSeconds();
	PunchCombo = (Now - LastPunchAt > 1.3) ? 0 : (PunchCombo + 1) % 3;
	LastPunchAt = Now;
	if (PunchCombo == 2)
	{
		if (Controller) SetActorRotation(FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f));
		KickTime = 0.f;
		bKickHit = true;
		FireCooldown = 0.7f;
		SKAudio::PlayAt(this, TEXT("SFX_Whoosh"), GetActorLocation(), 0.8f, 0.8f, 1500.f);
		PunchHitIn = 0.24f;
		return;
	}
	bKickHit = false;
	static const TCHAR* Anims[] = {
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"),
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"),
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03") };
	if (UAnimSequenceBase* Seq = LoadObject<UAnimSequenceBase>(nullptr, Anims[PunchCombo], nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		if (UAnimInstance* AI = GetMesh()->GetAnimInstance())
		{
			AI->PlaySlotAnimationAsDynamicMontage(Seq, TEXT("DefaultSlot"), 0.08f, 0.15f, 1.25f);
		}
	}
	// Vänd dig dit kameran tittar
	if (Controller) SetActorRotation(FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f));
	SKAudio::PlayAt(this, TEXT("SFX_Whoosh"), GetActorLocation(), 0.6f, FMath::FRandRange(0.9f, 1.1f), 1500.f);
	PunchHitIn = 0.22f;
}

void ASKPlayer::DoPunchHit()
{
	const FVector Me = GetActorLocation();
	const FVector Fwd = GetActorForwardVector();
	bool bHit = false;
	for (TActorIterator<ASKPed> It(GetWorld()); It; ++It)
	{
		ASKPed* Ped = *It;
		if (Ped->IsDown()) continue;
		const FVector To = Ped->GetActorLocation() - Me;
		if (To.Size2D() < (bKickHit ? 200.f : 170.f) && FVector::DotProduct(To.GetSafeNormal2D(), Fwd) > 0.3f)
		{
			// Sparken är hårdare än slagen
			if (bKickHit) Ped->KnockDown(Fwd * 650.f + FVector(0, 0, 260.f), 50.f);
			else Ped->KnockDown(Fwd * 380.f + FVector(0, 0, 220.f), 35.f);
			bHit = true;
		}
	}
	for (TActorIterator<ASKCar> It(GetWorld()); It; ++It)
	{
		ASKCar* C = *It;
		const FVector To = C->GetActorLocation() - Me;
		if (To.Size2D() < 300.f && FVector::DotProduct(To.GetSafeNormal2D(), Fwd) > 0.5f)
		{
			C->ApplyImpact(Me + Fwd * 80.f + FVector(0, 0, 0.f), Fwd, 120.f);
			bHit = true;
		}
	}
	if (bHit)
	{
		SKAudio::PlayAt(this, TEXT("SFX_Punch"), Me + Fwd * 100.f, 0.9f, FMath::FRandRange(0.9f, 1.1f), 2500.f);
		if (ASKGameMode* GM = SKGetGameMode(this)) GM->AddWanted(1, TEXT("Slagsmål! Någon ringde polisen."), true);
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
	if (PunchHitIn > 0.f)
	{
		PunchHitIn -= DeltaSeconds;
		if (PunchHitIn <= 0.f) DoPunchHit();
	}
	Flash->SetIntensity(FMath::FInterpTo(Flash->Intensity, 0.f, DeltaSeconds, 30.f));
	SlideKick = FMath::FInterpTo(SlideKick, 0.f, DeltaSeconds, 16.f);
	for (UProceduralMeshComponent* Sl : PistolSlides)
	{
		Sl->SetRelativeLocation(FVector(-1.8f * SlideKick, 0.f, 0.f));
	}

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
	// Med vapnet framme vänder sig Bill dit kameran tittar (som i verkligheten håller han vapnet framför sig)
	const bool bFaceCam = (bAiming || bWeaponOut) && State == ESKPlayerState::OnFoot;
	M->bOrientRotationToMovement = !bFaceCam;
	bUseControllerRotationYaw = bFaceCam;
	AimAlpha = FMath::FInterpTo(AimAlpha, bAiming ? 1.f : 0.f, DeltaSeconds, 10.f);
	if (KickTime >= 0.f)
	{
		KickTime += DeltaSeconds;
		if (KickTime > 0.6f) KickTime = -1.f;
	}
	const float WantLen = bAiming ? 160.f : CamDist;
	Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, WantLen, DeltaSeconds, 8.f);
	Boom->SocketOffset = FMath::VInterpTo(Boom->SocketOffset, bAiming ? FVector(0, 70.f, 65.f) : FVector(0, 45.f, 55.f), DeltaSeconds, 8.f);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, bAiming ? 62.f : (bSprint && GetVelocity().Size2D() > 500.f ? 84.f : 78.f), DeltaSeconds, 6.f));
}

// ---------------------------------------------------------------- kroppshållning

void ASKPlayer::DrivePose(USKPoseMesh* M)
{
	if (State != ESKPlayerState::OnFoot || !GetMesh() || GetMesh()->IsSimulatingPhysics()) return;
	const FVector Up = FVector::UpVector;
	const FVector Right = GetActorRightVector();
	const FVector Fwd = GetActorForwardVector();
	const FVector Chest = GetActorLocation() + Up * 32.f;   // bröstbenet (kapselns mitt är vid höften)

	// --- Vapnet med båda händerna
	if (bWeaponOut && Weapon > 0 && GunRoot)
	{
		const bool bLong = Weapon >= 2;   // kulsprutepistol, hagelgevär och automatkarbin har kolv
		FRotator Aim = Controller ? Controller->GetControlRotation() : GetActorRotation();
		Aim.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Aim.Pitch), -55.f, 55.f);
		Aim.Yaw = GetActorRotation().Yaw + FMath::Clamp(FRotator::NormalizeAxis(Aim.Yaw - GetActorRotation().Yaw), -30.f, 30.f);
		// Sänkt läge: pipan pekar snett ner framför kroppen
		FRotator Low = FRotator(bLong ? -28.f : -40.f, GetActorRotation().Yaw + (bLong ? -12.f : 0.f), 0.f);
		const FQuat Q = FQuat::Slerp(Low.Quaternion(), Aim.Quaternion(), AimAlpha);
		const FRotator R = Q.Rotator();

		// Var på vapnet händerna och axeln sitter (vapnets egna koordinater: X framåt, Z upp)
		FVector Grip, Fore, Stock;
		switch (Weapon)
		{
		case 2:  Grip = FVector(-2.f, 0, -5.f); Fore = FVector(10.f, 0, -1.f); Stock = FVector(-19.f, 0, 1.f); break;
		case 3:  Grip = FVector(-3.f, 0, -5.f); Fore = FVector(24.f, 0, -1.f); Stock = FVector(-31.f, 0, -1.f); break;
		case 4:  Grip = FVector(-2.f, 0, -6.f); Fore = FVector(24.f, 0, -1.5f); Stock = FVector(-30.f, 0, 0.f); break;
		default:
		{
			ASKGameMode* GMode = SKGetGameMode(this);
			const int32 PL = FMath::Clamp(GMode ? GMode->GetPistolLevel() : 1, 1, 3) - 1;
			Grip = PistolInfos.IsValidIndex(PL) ? PistolInfos[PL].Grip : FVector(-4.5f, 0, -4.f);
			Fore = Grip; Stock = Grip;
			break;
		}
		}

		FVector Root;
		if (bLong)
		{
			// Kolven mot höger axel
			const FVector Shoulder = Chest + Right * 15.f + Up * FMath::Lerp(8.f, 14.f, AimAlpha) + Fwd * 4.f;
			Root = Shoulder - Q.RotateVector(Stock);
		}
		else
		{
			// Pistolen hålls framför bröstet, armarna sträcks ut när man siktar
			const FVector GripAt = Chest + Right * 4.f + Up * FMath::Lerp(-4.f, 12.f, AimAlpha) + Q.GetForwardVector() * FMath::Lerp(30.f, 48.f, AimAlpha);
			Root = GripAt - Q.RotateVector(Grip);
		}
		GunRoot->SetWorldLocationAndRotation(Root, R);

		// Handlederna sitter en bit bakom greppet
		const FVector RightWrist = Root + Q.RotateVector(Grip + FVector(-7.f, 1.5f, 2.f));
		const FVector LeftWrist = bLong
			? Root + Q.RotateVector(Fore + FVector(-6.f, -3.f, -3.f))
			: Root + Q.RotateVector(Grip + FVector(-6.f, -5.f, 0.f));
		M->TwoBoneIK(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), RightWrist, Chest + Right * 45.f - Up * 40.f - Fwd * 10.f);
		M->TwoBoneIK(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), LeftWrist, Chest - Right * 45.f - Up * 45.f - Fwd * 5.f);
	}

	// --- Sparken: höger ben svingar fram och upp och tillbaka
	if (KickTime >= 0.f)
	{
		const float T = FMath::Clamp(KickTime / 0.6f, 0.f, 1.f);
		const float F = FMath::Sin(T * PI);                       // 0 -> 1 -> 0
		const float Snap = FMath::Pow(F, 0.6f);                   // snabb ut, lugnare tillbaka
		const FVector Hip = M->GetBoneLocationByName(TEXT("thigh_r"), EBoneSpaces::WorldSpace);
		const FVector Foot = Hip + Fwd * (10.f + 85.f * Snap) + Up * (-88.f + 72.f * Snap) + Right * 3.f;
		M->TwoBoneIK(TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), Foot, Hip + Fwd * 80.f + Up * 10.f);
	}
}
