// Kontrollerna: alla knappar byggs med kod (Enhanced Input), så inga extra filer behövs.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SKPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;

UCLASS()
class SOLKUSTEN_API ASKPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASKPlayerController();
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;

	UPROPERTY() TObjectPtr<UInputMappingContext> Context;
	UPROPERTY() TObjectPtr<UInputAction> Move;      // WASD / vänster spak  (X = höger, Y = framåt)
	UPROPERTY() TObjectPtr<UInputAction> Look;      // mus / höger spak
	UPROPERTY() TObjectPtr<UInputAction> Jump;      // mellanslag
	UPROPERTY() TObjectPtr<UInputAction> Sprint;    // vänster shift
	UPROPERTY() TObjectPtr<UInputAction> Walk;      // vänster alt (gå lugnt)
	UPROPERTY() TObjectPtr<UInputAction> Interact;  // E – bil, dörrar, köpa
	UPROPERTY() TObjectPtr<UInputAction> Rob;       // R (håll)
	UPROPERTY() TObjectPtr<UInputAction> Handbrake; // mellanslag i bil
	UPROPERTY() TObjectPtr<UInputAction> Horn;      // H
	UPROPERTY() TObjectPtr<UInputAction> Phone;     // J – rånjobb
	UPROPERTY() TObjectPtr<UInputAction> Fire;      // vänster musknapp
	UPROPERTY() TObjectPtr<UInputAction> Aim;       // höger musknapp
	UPROPERTY() TObjectPtr<UInputAction> Weapon;    // Q – plocka fram/stoppa undan pistolen
	UPROPERTY() TObjectPtr<UInputAction> CameraView;// V – byt kameraavstånd
	UPROPERTY() TObjectPtr<UInputAction> Outfit;    // K – byt kläder
	UPROPERTY() TObjectPtr<UInputAction> Grenade;   // G – kasta handgranat
	UPROPERTY() TObjectPtr<UInputAction> Wheel;     // Tab (håll) – vapenhjul

private:
	void BuildInput();
	void AddContext();
};
