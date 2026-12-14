// SKGameMode: själva spelet – pengar, efterlyst-stjärnor, polisjakt, rån, rånjobb via telefonen,
// pistolaffären, trafik och folk som läggs ut runt spelaren.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SKGameMode.generated.h"

class ASKCity;
class ASKCar;
class ASKPed;
class ASKPlayer;
class ASKGameMode;
class UAudioComponent;

SOLKUSTEN_API ASKCity* SKGetCity(UWorld* World);
SOLKUSTEN_API ASKGameMode* SKGetGameMode(const UObject* Context);

struct FSKGunOffer { const TCHAR* Name; int32 Price; int32 Kind; };

UCLASS()
class SOLKUSTEN_API ASKGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASKGameMode();
	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void Tick(float DeltaSeconds) override;

	// Anrop från spelaren och bilarna
	void Toast(const FString& Msg, float Seconds = 4.f);
	void AddWanted(int32 Stars, const FString& Msg, bool bAtLeast = false);
	void ScarePedsNear(const FVector& Where, float Radius);
	void OnPlayerTakesCar(ASKCar* Car);
	bool TryShopInteract(ASKPlayer* Player);
	void PhoneJob();
	class ASKPed* SpawnCop(ASKCar* FromCar, int32 Side);
	void NextRadio();
	bool HasSMG() const { return bHasSMG; }
	bool HasShotgun() const { return bHasShotgun; }
	bool HasRifle() const { return bHasRifle; }
	int32 GetGrenades() const { return Grenades; }
	bool UseGrenade() { if (Grenades <= 0) return false; --Grenades; return true; }
	// Storkuppen: 0 = inget, 1 = stjäl flyktbilen, 2 = kör till banken, 3 = töm valvet, 4 = fly hem till villan
	int32 GetHeistStage() const { return HeistStage; }
	bool GetObjective(FString& Text, FVector& Where) const;
	void PlayerKnockedOut();

	// För HUD:en
	int32 GetMoney() const { return Money; }
	int32 GetLoot() const { return Loot; }
	int32 GetWanted() const { return Wanted; }
	int32 GetPistolLevel() const { return PistolLevel; }
	float GetRobProgress() const { return RobShop >= 0 ? RobProgress : -1.f; }
	const FString& GetToast() const { return ToastMsg; }
	float GetToastAlpha() const { return FMath::Clamp(ToastTime, 0.f, 1.f); }
	const FString& GetHint() const { return Hint; }
	int32 GetJobShop() const { return JobShop; }
	float GetPlayTime() const { return PlayTime; }
	const TArray<TObjectPtr<ASKCar>>& GetPoliceCars() const { return Police; }
	float GetWantedFlash() const { return WantedCool; }

private:
	void SpawnWorld();
	ASKCar* SpawnCar(int32 Model, const FLinearColor& Color, int32 Mode, const FVector& At, float Yaw);
	ASKPed* SpawnPed(const FVector& At, bool bClerk, float Yaw);
	bool RandomRoadSpot(const FVector& Near, float MinD, float MaxD, bool& bNS, int32& Index, int32& Dir, float& Along) const;
	void PlaceTraffic(ASKCar* Car, const FVector& Near, float MinD, float MaxD);
	void TickRecycle(float Dt);
	void TickWanted(float Dt);
	void TickHeist(float Dt);
	void UpdateHint();
	FLinearColor RandomPaint();
	ASKPlayer* GetPlayer() const;

	UPROPERTY() TObjectPtr<ASKCity> City;
	UPROPERTY() TArray<TObjectPtr<ASKCar>> Traffic;
	UPROPERTY() TArray<TObjectPtr<ASKCar>> Police;
	UPROPERTY() TArray<TObjectPtr<ASKPed>> Peds;
	UPROPERTY() TArray<TObjectPtr<class ASKDriver>> Drivers;
	float DriverTimer = 0.f;
	void TickDrivers();
	UPROPERTY() TArray<TObjectPtr<ASKPed>> Clerks;
	UPROPERTY() TObjectPtr<UAudioComponent> Music;
	UPROPERTY() TObjectPtr<UAudioComponent> CityAmb;
	UPROPERTY() TObjectPtr<UAudioComponent> WavesAmb;
	UPROPERTY() TObjectPtr<UAudioComponent> Alarm;
	float AlarmTime = 0.f;
	void TickAudio(float Dt);

	bool bSpawned = false;
	int32 Money = 2500;
	int32 Loot = 0;
	int32 Wanted = 0;
	float WantedCool = 0.f;
	float BustedTime = 0.f;
	int32 PistolLevel = 2;   // Standard-pistolen har Bill från start
	int32 RobShop = -1;
	float RobProgress = 0.f;
	int32 JobShop = -1;
	bool bHasSMG = false, bHasShotgun = false, bHasRifle = true;
	int32 Grenades = 5;   // Kaj börjar med fem handgranater   // automatkarbinen har Bill från start
	int32 Radio = 0;            // 0 Palmviken FM, 1 Kustradion, 2 Natt-FM, 3 av
	bool bWasInCar = false;
	int32 HeistStage = 0, HeistBank = -1, PhoneCalls = 0;
	UPROPERTY() TObjectPtr<ASKCar> HeistCar;
	UPROPERTY() TObjectPtr<UAudioComponent> RadioAudio;
	void TickBigHeist(float Dt);
	void StartBigHeist();
	void UpdateRadio(bool bInCar);
	bool NextGunOffer(FSKGunOffer& Out) const;
	int32 JobBonus = 0;
	int32 PendingBonus = 0;
	FString ToastMsg;
	float ToastTime = 0.f;
	FString Hint;
	float PlayTime = 0.f;
	float RecycleTimer = 0.f;
	int32 PedSeed = 100;
};
