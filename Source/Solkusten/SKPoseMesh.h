// SKPoseMesh: en osynlig kopia av Bills skelett. Varje bildruta kopieras den vanliga animationen hit,
// och sedan kan spelet själv vrida armar och ben: hålla vapnet med båda händerna, sikta och sparka.
// Bills riktiga utseende (City Sample-personen) följer det här skelettet.
#pragma once

#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "SKPoseMesh.generated.h"

class USkeletalMeshComponent;

UCLASS()
class SOLKUSTEN_API USKPoseMesh : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	USKPoseMesh();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void Init(USkeletalMeshComponent* InSource);
	void AddFollower(USkinnedMeshComponent* F) { Followers.Add(F); }

	// Vrider tre ben i rad (t.ex. överarm, underarm, hand) så att det sista hamnar på Target.
	// Pole visar åt vilket håll armbågen/knät ska peka. Alla punkter i världskoordinater.
	void TwoBoneIK(FName A, FName B, FName C, const FVector& TargetWorld, const FVector& PoleWorld);

	TFunction<void(USKPoseMesh*)> Override;

private:
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Source;
	UPROPERTY() TArray<TObjectPtr<USkinnedMeshComponent>> Followers;
};
