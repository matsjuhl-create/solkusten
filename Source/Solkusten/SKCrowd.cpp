#include "SKCrowd.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"

namespace
{
	// Sätter alla "slumpa"-flaggor och frön som personens blueprint har, även inne i strukturer
	void RandomizeProps(UStruct* Type, void* Data, FRandomStream& R, int32 Depth)
	{
		if (!Type || !Data || Depth > 3) return;
		for (TFieldIterator<FProperty> It(Type); It; ++It)
		{
			FProperty* P = *It;
			const FString Name = P->GetName();
			void* V = P->ContainerPtrToValuePtr<void>(Data);
			if (FBoolProperty* B = CastField<FBoolProperty>(P))
			{
				if (Name.Contains(TEXT("Random"))) B->SetPropertyValue(V, true);
			}
			else if (FIntProperty* I = CastField<FIntProperty>(P))
			{
				if (Name.Contains(TEXT("Seed"))) I->SetPropertyValue(V, R.RandRange(1, 1000000));
			}
			else if (FStructProperty* S = CastField<FStructProperty>(P))
			{
				RandomizeProps(S->Struct, V, R, Depth + 1);
			}
		}
	}
}

AActor* SKCrowd::Dress(ACharacter* Character, int32 Seed)
{
	if (!Character || !Character->GetWorld()) return nullptr;
	static TWeakObjectPtr<UClass> Cached;
	if (!Cached.IsValid())
	{
		Cached = LoadClass<AActor>(nullptr, TEXT("/Game/CitySampleCrowd/Blueprints/BP_CrowdCharacter.BP_CrowdCharacter_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	UClass* Cls = Cached.Get();
	if (!Cls) return nullptr;

	USkeletalMeshComponent* Body = Character->GetMesh();
	AActor* A = Character->GetWorld()->SpawnActorDeferred<AActor>(Cls, Body->GetComponentTransform(), Character, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!A) return nullptr;
	FRandomStream R(Seed);
	RandomizeProps(Cls, A, R, 0);
	A->FinishSpawning(Body->GetComponentTransform());

	A->SetActorEnableCollision(false);
	A->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	TArray<USkeletalMeshComponent*> Comps;
	A->GetComponents(Comps);
	for (USkeletalMeshComponent* S : Comps)
	{
		S->SetLeaderPoseComponent(Body);
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	// Den gamla figuren syns inte men fortsätter att animeras
	Body->SetVisibility(false, false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	return A;
}
