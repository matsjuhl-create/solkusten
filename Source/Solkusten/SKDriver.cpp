#include "SKDriver.h"
#include "SKCar.h"
#include "SKCrowd.h"
#include "SKPoseMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Engine/SkeletalMesh.h"

ASKDriver::ASKDriver()
{
	PrimaryActorTick.bCanEverTick = false;
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Body->SetSkeletalMeshAsset(SK);
	}
	else if (USkeletalMesh* SK2 = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Body->SetSkeletalMeshAsset(SK2);
	}
}

void ASKDriver::Init(int32 Seed, bool bPoliceUniform)
{
	bPolice = bPoliceUniform;
	if (UAnimSequenceBase* Idle = LoadObject<UAnimSequenceBase>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Body->PlayAnimation(Idle, true);
	}
	PoseMesh = NewObject<USKPoseMesh>(this, TEXT("PoseMesh"));
	PoseMesh->SetupAttachment(Body);
	PoseMesh->RegisterComponent();
	PoseMesh->Init(Body);
	PoseMesh->SetHiddenInGame(true);
	PoseMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	PoseMesh->Override = [this](USKPoseMesh* M)
	{
		if (ASKCar* C = Car.Get())
		{
			SitPose(M, C, C->GetSeatHip());
		}
	};
	Look = SKCrowd::DressMesh(Body, this, Seed);
	if (Look && bPolice)
	{
		SKCrowd::ApplyOutfit(Look, SKCrowd::PoliceUniform(), PoseMesh);
	}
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
	Release();
}

void ASKDriver::SeatIn(ASKCar* InCar)
{
	Car = InCar;
	if (!InCar) { Release(); return; }
	// Figuren står med fötterna i roten och höften ca 96 cm upp; ställ höften i förarsätet
	const FVector Hip = InCar->GetSeatHip();
	AttachToActor(InCar, FAttachmentTransformRules::KeepWorldTransform);
	SetActorLocationAndRotation(Hip - FVector(0, 0, 96.f), FRotator(0.f, InCar->GetActorRotation().Yaw - 90.f, 0.f));
	SetActorHiddenInGame(false);
	if (Look) Look->SetActorHiddenInGame(false);
}

void ASKDriver::Release()
{
	Car = nullptr;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorHiddenInGame(true);
	if (Look) Look->SetActorHiddenInGame(true);
}

void ASKDriver::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Look) Look->Destroy();
	Super::EndPlay(Reason);
}

void ASKDriver::SitPose(USKPoseMesh* M, ASKCar* InCar, const FVector& Hip)
{
	if (!M || !InCar) return;
	const FVector Fwd = InCar->GetActorForwardVector();
	const FVector Right = InCar->GetActorRightVector();
	const FVector Up = InCar->GetActorUpVector();
	// Ben: låren framåt, knäna böjda, fötterna på pedalerna
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const TCHAR* Th = Side ? TEXT("thigh_r") : TEXT("thigh_l");
		const TCHAR* Ca = Side ? TEXT("calf_r") : TEXT("calf_l");
		const TCHAR* Fo = Side ? TEXT("foot_r") : TEXT("foot_l");
		const FVector HipJ = M->GetBoneLocationByName(Th, EBoneSpaces::WorldSpace);
		const FVector Foot = Hip + Fwd * 62.f + Up * -40.f + Right * (Side ? 12.f : -12.f);
		M->TwoBoneIK(Th, Ca, Fo, Foot, HipJ + Fwd * 60.f + Up * 35.f);
	}
	// Händer på ratten; ratten vrids med styrningen
	const FVector Wheel = Hip + Fwd * 42.f + Up * 38.f;
	const float A = FMath::DegreesToRadians(InCar->GetSteerInput() * 80.f);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Base = Side ? 0.f : PI;                 // höger hand klockan 3, vänster klockan 9
		const float Ang = Base - A;
		const FVector OnWheel = Wheel + (Right * FMath::Cos(Ang) + Up * FMath::Sin(Ang)) * 18.f - Fwd * 4.f;
		const TCHAR* U = Side ? TEXT("upperarm_r") : TEXT("upperarm_l");
		const TCHAR* L = Side ? TEXT("lowerarm_r") : TEXT("lowerarm_l");
		const TCHAR* H = Side ? TEXT("hand_r") : TEXT("hand_l");
		M->TwoBoneIK(U, L, H, OnWheel - Fwd * 6.f, Hip + Up * 20.f + Right * (Side ? 45.f : -45.f) - Fwd * 10.f);
	}
}
