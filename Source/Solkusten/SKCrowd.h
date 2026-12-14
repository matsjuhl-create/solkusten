// Riktiga människor: klär en figur i en slumpad person från Epics City Sample Crowd (MetaHuman-baserad).
// Den osynliga UE5-figuren under sköter animationerna, och personen följer dess skelett.
#pragma once

#include "CoreMinimal.h"

class ACharacter;
class AActor;
class USkinnedMeshComponent;
class USkeletalMeshComponent;

// En klädsel: tröja och byxor som läggs ovanpå kroppen
struct FSKOutfit
{
	FString Name;
	FLinearColor Shirt = FLinearColor::White;
	FLinearColor Shirt2 = FLinearColor::Black;   // ränder eller tryck
	FLinearColor Pants = FLinearColor::Blue;
	float Sleeve = 0.5f;      // 0 = linne, 0.5 = t-shirt, 2 = långärmat
	float PantsLen = 0.f;     // 0 = shorts, 1 = långbyxor
	int32 Pattern = 0;        // 0 enfärgad, 1 ränder, 2 tryck på bröstet
	bool bPoliceCap = false;
};

namespace SKCrowd
{
	SOLKUSTEN_API AActor* Dress(ACharacter* Character, int32 Seed, bool bWantMale = false);

	// Samma sak för en lös kropp (t.ex. en förare som sitter i en bil)
	SOLKUSTEN_API AActor* DressMesh(USkeletalMeshComponent* Body, AActor* Owner, int32 Seed);

	// Kaj: alltid samma utseende (man, samma ansikte och frisyr)
	SOLKUSTEN_API AActor* DressKaj(ACharacter* Character);

	// Byter personens kläder. Leader är skelettet personen följer.
	SOLKUSTEN_API void ApplyOutfit(AActor* Look, const FSKOutfit& Outfit, USkinnedMeshComponent* Leader, const FLinearColor& Skin = FLinearColor(0.42f, 0.27f, 0.19f));

	SOLKUSTEN_API const TArray<FSKOutfit>& Wardrobe();   // Kajs garderob
	SOLKUSTEN_API FSKOutfit PoliceUniform();
}
