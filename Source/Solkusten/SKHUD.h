// SKHUD: pengar, stjärnor, klocka, karta, hastighet, tips och meddelanden.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SKHUD.generated.h"

UCLASS()
class SOLKUSTEN_API ASKHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawShadowText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, bool bCenter = false, bool bRight = false);
	void DrawStar(float CX, float CY, float R, const FLinearColor& Color);
	void DrawMinimap(float X, float Y, float Size);
	bool ClipLine(FVector2D& A, FVector2D& B, float MinX, float MinY, float MaxX, float MaxY) const;
};
