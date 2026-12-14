// SKGrenade: handgranat som kastas i en båge, studsar och smäller efter ett par sekunder.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SKGrenade.generated.h"

class UStaticMeshComponent;

UCLASS()
class SOLKUSTEN_API ASKGrenade : public AActor
{
	GENERATED_BODY()
public:
	ASKGrenade();
	virtual void Tick(float Dt) override;
	void Throw(const FVector& Velocity, AActor* Thrower);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Lever;

private:
	void Explode();
	FVector V = FVector::ZeroVector;
	float Fuse = 2.4f;
	TWeakObjectPtr<AActor> By;
};
