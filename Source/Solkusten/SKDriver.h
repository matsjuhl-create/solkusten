// SKDriver: en person som sitter och kör en bil (syns genom rutorna). Spelläget flyttar några förare
// mellan bilarna närmast spelaren, så att alla bilar man ser har någon bakom ratten.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SKDriver.generated.h"

class ASKCar;
class USKPoseMesh;
class USkeletalMeshComponent;

UCLASS()
class SOLKUSTEN_API ASKDriver : public AActor
{
	GENERATED_BODY()

public:
	ASKDriver();
	void Init(int32 Seed, bool bPoliceUniform);
	void SeatIn(ASKCar* Car);
	void Release();
	ASKCar* GetCar() const { return Car.Get(); }
	bool IsPolice() const { return bPolice; }
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// Gemensam sittställning: ben mot pedalerna och händer på ratten (används även av spelaren)
	static void SitPose(USKPoseMesh* M, ASKCar* InCar, const FVector& Hip);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY() TObjectPtr<USKPoseMesh> PoseMesh;
	UPROPERTY() TObjectPtr<AActor> Look;

private:
	TWeakObjectPtr<ASKCar> Car;
	bool bPolice = false;
};
