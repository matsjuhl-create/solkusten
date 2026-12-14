// SKPed: människor i staden. Går på trottoaren, springer undan vid fara, ramlar omkull (utan blod)
// när de blir påkörda och reser sig sedan med snurrande stjärnor. Kassapersonal står bakom disken.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SKPed.generated.h"

class UStaticMeshComponent;

UENUM()
enum class ESKPedState : uint8 { Walk, Idle, Flee, Down, Dizzy, Clerk, Duck, Cop };

class ASKCar;

UCLASS()
class SOLKUSTEN_API ASKPed : public ACharacter
{
	GENERATED_BODY()

public:
	ASKPed();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void Randomize(int32 Seed);
	void MakeClerk(float FacingYaw);
	void Duck();
	// Damage: hur mycket det skadar (100 = dör). 0 = bara en knuff som man reser sig från.
	void KnockDown(const FVector& Impulse, float Damage = 0.f);
	bool IsDead() const { return bDead; }
	void Scare(const FVector& From);
	bool IsDown() const { return State == ESKPedState::Down; }
	bool IsClerk() const { return State == ESKPedState::Clerk || State == ESKPedState::Duck; }
	// Polis till fots: kliver ur polisbilen och springer efter spelaren
	void MakeCop(ASKCar* FromCar);
	bool IsCop() const { return bIsCop; }
	bool IsInjured() const { return !bDead && Health < 60.f; }
	float GetDownTime() const { return State == ESKPedState::Down ? StateTime : 0.f; }

private:
	void PickWalkTarget();
	void GetUp();

	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Stars;
	UPROPERTY() TObjectPtr<AActor> Look;
	ESKPedState State = ESKPedState::Walk;
	float StateTime = 0.f;
	FVector Target = FVector::ZeroVector;
	FVector FleeFrom = FVector::ZeroVector;
	float WalkSpeed = 150.f;
	float IdleFor = 0.f;
	float ClerkYaw = 0.f;
	FVector MeshOffset = FVector(0, 0, -96.f);
	float Health = 100.f;
	bool bIsCop = false;
	TWeakObjectPtr<ASKCar> CopCar;
	float ShootTimer = 2.f;
	float MoanTimer = 0.f;
	void TickCop(float Dt);
	bool bDead = false;
	bool bWasClerk = false;
	void TakeHit(float Damage);
};
