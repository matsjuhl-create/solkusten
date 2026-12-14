// SKPlayer: Bill. Går, joggar och springer med tröghet som i GTA, öppnar bildörren och sätter sig,
// kliver ur, rånar butiker (håll R), köper och använder pistol.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "SKGunMesh.h"
#include "SKPlayer.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class ASKCar;
class USKPoseMesh;
class UProceduralMeshComponent;

UENUM()
enum class ESKPlayerState : uint8 { OnFoot, WalkToDoor, OpenDoor, GetIn, InCar, GetOut, Down };

UCLASS()
class SOLKUSTEN_API ASKPlayer : public ACharacter
{
	GENERATED_BODY()

public:
	ASKPlayer();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	void BeginEnterCar(ASKCar* Car);
	void BeginExitCar(ASKCar* Car);
	void GetHitByCar(const FVector& Impulse);
	void TakeShot(float Damage);   // träffad av polisens skott
	void PlaceAt(const FVector& Where, float NewYaw);

	ESKPlayerState GetState() const { return State; }
	ASKCar* GetCar() const { return Car; }
	ASKCar* FindNearbyCar(float Range) const;
	bool IsWeaponOut() const { return bWeaponOut; }
	int32 GetWeapon() const { return Weapon; }
	// Vapenhjulet (håll Tab): 0 händer, 1 pistol, 2 kulsprutepistol, 3 hagelgevär, 4 automatkarbin, 5 handgranat
	bool IsWheelOpen() const { return bWheelOpen; }
	int32 GetWheelSelection() const { return WheelSel; }
	bool HasSlot(int32 Slot) const { return OwnsSlot(Slot); }
	bool IsAiming() const { return bAiming; }
	bool IsRobbing() const { return bRobHeld; }
	float GetHealth() const { return Health; }
	void SetHealth(float H) { Health = H; }
	void HolsterWeapon();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> Boom;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Pistol;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Flash;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> GunParts;   // vapnets delar: pipa, kolv, magasin ...
	UPROPERTY() TObjectPtr<USceneComponent> GunRoot;                  // vapnet placeras här, händerna tar tag i det
	UPROPERTY() TObjectPtr<USKPoseMesh> PoseMesh;                     // skelettet som armar och ben vrids på
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> PistolFrames;   // riktiga pistolmodeller: ram ...
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> PistolSlides;   // ... och mantel som rör sig vid skott
	TArray<SKGun::FPistolInfo> PistolInfos;
	float SlideKick = 0.f;
	float FaceCamTime = 0.f;
	int32 OutfitIndex = 0;
	bool bWheelOpen = false;
	FVector2D WheelDir = FVector2D::ZeroVector;
	int32 WheelSel = 0;
	float ThrowTime = -1.f;
	bool bThrown = false;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HandGrenade;   // vänd kroppen mot kameran en kort stund efter ett skott

private:
	void OnMove(const FInputActionValue& V);
	void OnLook(const FInputActionValue& V);
	void OnJump(const FInputActionValue& V);
	void OnSprint(const FInputActionValue& V);
	void OnSprintDone(const FInputActionValue& V);
	void OnWalk(const FInputActionValue& V);
	void OnWalkDone(const FInputActionValue& V);
	void OnInteract(const FInputActionValue& V);
	void OnRob(const FInputActionValue& V);
	void OnRobDone(const FInputActionValue& V);
	void OnPhone(const FInputActionValue& V);
	void OnFire(const FInputActionValue& V);
	void OnOutfit(const FInputActionValue& V);
	void OnGrenade(const FInputActionValue& V);
	void OnWheelOpen(const FInputActionValue& V);
	void OnWheelClose(const FInputActionValue& V);
	void StartThrow();
	void ReleaseGrenade();
	bool OwnsSlot(int32 Slot) const;
	void OnFireHeld(const FInputActionValue& V);
	void Shoot();
	void Punch();
	void DoPunchHit();
	void ShowWeapon();
	void DrivePose(USKPoseMesh* M);
	void OnAim(const FInputActionValue& V);
	void OnAimDone(const FInputActionValue& V);
	void OnWeapon(const FInputActionValue& V);
	void OnCamera(const FInputActionValue& V);

	void UpdateSpeed();
	void FinishGetIn();
	void Recover();
	bool CanAct() const { return State == ESKPlayerState::OnFoot; }

	UPROPERTY() TObjectPtr<ASKCar> Car;
	UPROPERTY() TObjectPtr<AActor> Look;
	ESKPlayerState State = ESKPlayerState::OnFoot;
	float StateTime = 0.f;
	FVector EnterFrom = FVector::ZeroVector;
	bool bSprint = false, bWalk = false, bAiming = false, bWeaponOut = false, bRobHeld = false;
	float Health = 100.f;
	float FireCooldown = 0.f;
	float StepTimer = 0.f;
	int32 Weapon = 0;          // 0 inget, 1 pistol, 2 kulsprutepistol, 3 hagelgevär, 4 automatkarbin
	int32 PunchCombo = 0;
	float PunchHitIn = -1.f;
	float KickTime = -1.f;          // >= 0 medan Kaj sparkar
	float PunchTime = -1.f;         // >= 0 medan ett slag pågår
	int32 PunchSide = 0;            // 0 vänster rak, 1 höger kraftslag
	float GuardTime = 0.f;          // händerna uppe i garden efter slag
	void GripHand(USKPoseMesh* M, bool bRight, const FVector& FingerDir, const FVector& PalmDir, float Curl, float IndexCurl);
	void TwistBone(USKPoseMesh* M, const TCHAR* Bone, const FVector& Axis, float Degrees);
	bool bKickHit = false;
	double LastPunchAt = -10.0;
	float AimAlpha = 0.f;           // 0 = vapnet sänkt framför kroppen, 1 = siktar
	float CamDist = 330.f;
	int32 CamStep = 1;
	FVector MeshOffset = FVector(0, 0, -96.f);
};
