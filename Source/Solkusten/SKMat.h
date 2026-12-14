// Solkustens material. Använder M_SK_* som skapas av Content/Python/init_unreal.py.
// Saknas de används Unreals enkla grundmaterial istället.
#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;

namespace SKMat
{
	SOLKUSTEN_API UMaterialInstanceDynamic* Surface(UObject* Outer, const FLinearColor& Color, float Metallic = 0.f, float Roughness = 0.5f);
	SOLKUSTEN_API UMaterialInstanceDynamic* Glow(UObject* Outer, const FLinearColor& Color, float Intensity = 10.f);
	SOLKUSTEN_API UMaterialInstanceDynamic* Ground(UObject* Outer, const FLinearColor& A, const FLinearColor& B, float Roughness = 0.9f);
	SOLKUSTEN_API UMaterialInstanceDynamic* Facade(UObject* Outer, const FLinearColor& Wall, const FLinearColor& Glass);
	SOLKUSTEN_API UMaterialInstanceDynamic* Building(UObject* Outer, const FLinearColor& Wall, const FLinearColor& Glass, float Bay, float Floor,
		float WinW, float WinH, float GlassMetal, float GlassRough, float WallRough, float StoreTop);
	SOLKUSTEN_API UMaterialInstanceDynamic* Paving(UObject* Outer, const FLinearColor& Color, float Tile = 60.f);
	SOLKUSTEN_API UMaterialInstanceDynamic* Asphalt(UObject* Outer);
	SOLKUSTEN_API UMaterialInstanceDynamic* Ocean(UObject* Outer);
	// Lövkort med en bild av blad (T_SK_LeafCluster eller T_SK_PalmFrond)
	SOLKUSTEN_API UMaterialInstanceDynamic* LeafCard(UObject* Outer, const TCHAR* Texture, const FLinearColor& Tint);
	SOLKUSTEN_API UMaterialInstanceDynamic* Leaf(UObject* Outer, const FLinearColor& A, const FLinearColor& B);
}
