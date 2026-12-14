// SKCar: en bil med egen kaross (byggd med kod), snurrande och svängande hjul, dörrar som öppnas,
// körkänsla med sladd och handbroms, buckliga skador, AI-trafik som stannar vid rött, och polisbilar.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "InputActionValue.h"
#include "SKCar.generated.h"

class UBoxComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class USpotLightComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;
class UAudioComponent;
class ASKCity;
class ASKPlayer;

UENUM()
enum class ESKCarMode : uint8 { Parked, Traffic, Player, Police };

UENUM()
enum class ESKCarModel : uint8 { Sedan, Sports, SUV, Pickup };

UCLASS()
class SOLKUSTEN_API ASKCar : public APawn
{
	GENERATED_BODY()

public:
	ASKCar();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// Sätts direkt efter att bilen skapats
	void Setup(ESKCarModel InModel, const FLinearColor& Paint, ESKCarMode InMode);
	void SetMode(ESKCarMode InMode);
	ESKCarMode GetMode() const { return Mode; }
	bool IsPolice() const { return bPolice; }
	bool IsWrecked() const { return Health <= 0.f; }
	float GetSpeedKmh() const { return FMath::Abs(Speed) * 0.036f; }
	float GetSpeed() const { return Speed; }
	float GetHealth() const { return Health; }

	// Dörrar: Side = -1 vänster (förarsidan), +1 höger
	void SetDoorOpen(int32 Side, bool bOpen);
	FVector GetDoorStandPoint(int32 Side) const;   // där man står när man öppnar dörren
	FVector GetSeatPoint() const;
	FVector GetSeatHip() const;           // där förarens höft sitter
	float GetSteerInput() const { return Steer; }

	// Förare
	void PlayerEntered(ASKPlayer* Player);
	void DriverLeft();
	ASKPlayer* GetDriver() const { return Driver; }
	void SnapToRoad();
	bool HasAIDriver() const { return bHasDriver; }
	void SetHasDriver(bool b) { bHasDriver = b; }
	bool CopsAreOut() const { return bCopsOut; }

	// AI-väg (används av spelläget när bilen läggs ut)
	void PlaceOnRoad(bool bNS, int32 Index, int32 Dir, float Along);

	// Krockar
	void ApplyImpact(const FVector& WorldPoint, const FVector& WorldDir, float Strength);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Box;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Visual;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> Boom;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpotLightComponent> HeadLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> SirenLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> FireLight;
	UPROPERTY() TObjectPtr<UAudioComponent> EngineAudio;
	UPROPERTY() TObjectPtr<UAudioComponent> SirenAudio;
	UPROPERTY() TObjectPtr<UAudioComponent> SkidAudio;

private:
	// Kaross
	void BuildBody();
	void RebuildMesh();
	float ProfileTop(float T) const;
	float CabinFactor(float T) const;
	void AddWheels();
	void AddDetails();
	bool SetupRealMesh();
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BodyMesh;
	bool bReal = false;
	int32 ColorIndex = 0;

	// Körning
	void TickDrive(float Dt);
	void TickAI(float Dt);
	void TickPolice(float Dt);
	void TickVisuals(float Dt);
	bool FollowGround(float Dt);
	int32 GroundSnaps = 0;   // parkerade bilar ställs ner på marken de första bildrutorna
	void MoveWithCollision(const FVector& Delta, float Dt);

	// Inmatning
	void OnMove(const FInputActionValue& V);
	void OnMoveDone(const FInputActionValue& V);
	void OnLook(const FInputActionValue& V);
	void OnHandbrake(const FInputActionValue& V);
	void OnHandbrakeDone(const FInputActionValue& V);
	void OnExit(const FInputActionValue& V);
	void OnHorn(const FInputActionValue& V);
	void OnRadio(const FInputActionValue& V);
	void OnCamera(const FInputActionValue& V);

	// AI-hjälp
	FVector LanePoint(bool bNS, int32 Index, int32 Dir, float Along) const;
	float AlongOf(const FVector& P) const;
	void ChooseNextTurn();
	float ObstacleAhead(float Range) const;

	ASKCity* City() const;

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> PaintMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GlassMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> TailMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HeadMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SirenRed;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SirenBlue;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> WheelSteer;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> WheelSpin;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Doors;   // 0 vänster, 1 höger (gångjärn)
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> SmokePuffs;
	UPROPERTY() TObjectPtr<ASKPlayer> Driver;

	// Karossnätet: Sections x Ring punkter
	TArray<FVector> Grid;
	TArray<uint8> GridGlass;
	int32 NSec = 0, NRing = 0;
	float Len = 460.f, Wid = 186.f, Height = 145.f, Belt = 95.f, Ride = 18.f;
	float WheelR = 34.f, WheelBase = 275.f;

	ESKCarModel Model = ESKCarModel::Sedan;
	ESKCarMode Mode = ESKCarMode::Parked;
	FLinearColor PaintColor = FLinearColor::White;
	bool bPolice = false;
	bool bHasDriver = false;
	bool bCopsOut = false;
	float CopsOutTime = 0.f;
	TArray<TWeakObjectPtr<class ASKPed>> Cops;

	// Fysik
	float Speed = 0.f;          // cm/s framåt
	float SideVel = 0.f;        // sladd i sidled
	float Yaw = 0.f;
	float SteerAngle = 0.f;
	float WheelRoll = 0.f;
	float Throttle = 0.f, Steer = 0.f;
	bool bHandbrake = false;
	float BodyPitch = 0.f, BodyRoll = 0.f;
	float Health = 100.f;
	float LastImpact = 0.f;
	bool bGlassCracked = false;
	float DoorAngle[2] = { 0, 0 };
	float DoorTarget[2] = { 0, 0 };
	float CamDist = 620.f;
	int32 CamStep = 1;
	float HornTime = 0.f;
	float Time = 0.f;
	float LastLook = -100.f;
	float CrashCooldown = 0.f;
	void TickAudio(float Dt, float DistToPlayer);

	// AI
	bool bNSRoad = true;
	int32 RoadIndex = 0;
	int32 RoadDir = 1;
	int32 NextNode = 0;
	bool bNextNS = true;
	int32 NextIndex = 0;
	int32 NextDir = 1;
	float StuckTime = 0.f;
	float Cruise = 1300.f;
};
