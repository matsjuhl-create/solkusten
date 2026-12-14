#include "SKMat.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	UMaterialInterface* Load(const TCHAR* Path)
	{
		return LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UMaterialInterface* Get(TWeakObjectPtr<UMaterialInterface>& Cache, const TCHAR* Path)
	{
		if (!Cache.IsValid()) Cache = Load(Path);
		return Cache.Get();
	}

	TWeakObjectPtr<UMaterialInterface> SurfaceMat, GlowMat, GroundMat, FacadeMat, FallbackMat, BuildingMat, PavingMat, AsphaltMat, OceanMat, LeafMat, LeafCardMat;

	UMaterialInstanceDynamic* FromFallback(UObject* Outer, const FLinearColor& Color)
	{
		if (UMaterialInterface* F = Get(FallbackMat, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(F, Outer);
			D->SetVectorParameterValue(TEXT("Color"), Color);
			return D;
		}
		return nullptr;
	}
}

UMaterialInstanceDynamic* SKMat::Surface(UObject* Outer, const FLinearColor& Color, float Metallic, float Roughness)
{
	if (UMaterialInterface* M = Get(SurfaceMat, TEXT("/Game/Solkusten/Materials/M_SK_Surface.M_SK_Surface")))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Outer);
		D->SetVectorParameterValue(TEXT("Color"), Color);
		D->SetScalarParameterValue(TEXT("Metallic"), Metallic);
		D->SetScalarParameterValue(TEXT("Roughness"), Roughness);
		return D;
	}
	return FromFallback(Outer, Color);
}

UMaterialInstanceDynamic* SKMat::Glow(UObject* Outer, const FLinearColor& Color, float Intensity)
{
	if (UMaterialInterface* M = Get(GlowMat, TEXT("/Game/Solkusten/Materials/M_SK_Glow.M_SK_Glow")))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Outer);
		D->SetVectorParameterValue(TEXT("Color"), Color);
		D->SetScalarParameterValue(TEXT("Intensity"), Intensity);
		return D;
	}
	return FromFallback(Outer, Color);
}

UMaterialInstanceDynamic* SKMat::Ground(UObject* Outer, const FLinearColor& A, const FLinearColor& B, float Roughness)
{
	if (UMaterialInterface* M = Get(GroundMat, TEXT("/Game/Solkusten/Materials/M_SK_Ground.M_SK_Ground")))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Outer);
		D->SetVectorParameterValue(TEXT("ColorA"), A);
		D->SetVectorParameterValue(TEXT("ColorB"), B);
		D->SetScalarParameterValue(TEXT("Roughness"), Roughness);
		return D;
	}
	return Surface(Outer, A, 0.f, Roughness);
}

UMaterialInstanceDynamic* SKMat::Facade(UObject* Outer, const FLinearColor& Wall, const FLinearColor& Glass)
{
	if (UMaterialInterface* M = Get(FacadeMat, TEXT("/Game/Solkusten/Materials/M_SK_Facade.M_SK_Facade")))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Outer);
		D->SetVectorParameterValue(TEXT("WallColor"), Wall);
		D->SetVectorParameterValue(TEXT("GlassColor"), Glass);
		D->SetScalarParameterValue(TEXT("NightGlow"), 0.f);
		return D;
	}
	return Surface(Outer, Wall, 0.f, 0.7f);
}

UMaterialInstanceDynamic* SKMat::Building(UObject* Outer, const FLinearColor& Wall, const FLinearColor& Glass, float Bay, float Floor,
	float WinW, float WinH, float GlassMetal, float GlassRough, float WallRough, float StoreTop)
{
	if (UMaterialInterface* M = Get(BuildingMat, TEXT("/Game/Solkusten/Materials/M_SK_Bldg.M_SK_Bldg")))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Outer);
		D->SetVectorParameterValue(TEXT("WallColor"), Wall);
		D->SetVectorParameterValue(TEXT("GlassColor"), Glass);
		D->SetScalarParameterValue(TEXT("Bay"), Bay);
		D->SetScalarParameterValue(TEXT("Floor"), Floor);
		D->SetScalarParameterValue(TEXT("WinW"), WinW);
		D->SetScalarParameterValue(TEXT("WinH"), WinH);
		D->SetScalarParameterValue(TEXT("GlassMetal"), GlassMetal);
		D->SetScalarParameterValue(TEXT("GlassRough"), GlassRough);
		D->SetScalarParameterValue(TEXT("WallRough"), WallRough);
		D->SetScalarParameterValue(TEXT("StoreTop"), StoreTop);
		D->SetScalarParameterValue(TEXT("NightGlow"), 0.f);
		D->SetScalarParameterValue(TEXT("StoreGlow"), 0.12f);
		return D;
	}
	return Facade(Outer, Wall, Glass);
}

UMaterialInstanceDynamic* SKMat::Paving(UObject* Outer, const FLinearColor& Color, float Tile)
{
	if (UMaterialInterface* M = Get(PavingMat, TEXT("/Game/Solkusten/Materials/M_SK_Pave.M_SK_Pave")))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Outer);
		D->SetVectorParameterValue(TEXT("Color"), Color);
		D->SetScalarParameterValue(TEXT("Tile"), Tile);
		return D;
	}
	return Ground(Outer, Color, Color * 0.9f, 0.85f);
}

UMaterialInstanceDynamic* SKMat::Asphalt(UObject* Outer)
{
	if (UMaterialInterface* M = Get(AsphaltMat, TEXT("/Game/Solkusten/Materials/M_SK_Road.M_SK_Road")))
	{
		return UMaterialInstanceDynamic::Create(M, Outer);
	}
	return Ground(Outer, FLinearColor(0.025f, 0.026f, 0.03f), FLinearColor(0.018f, 0.019f, 0.021f), 0.78f);
}

UMaterialInstanceDynamic* SKMat::Ocean(UObject* Outer)
{
	if (UMaterialInterface* M = Get(OceanMat, TEXT("/Game/Solkusten/Materials/M_SK_Ocean.M_SK_Ocean")))
	{
		return UMaterialInstanceDynamic::Create(M, Outer);
	}
	return Surface(Outer, FLinearColor(0.01f, 0.1f, 0.18f), 0.2f, 0.04f);
}

UMaterialInstanceDynamic* SKMat::Leaf(UObject* Outer, const FLinearColor& A, const FLinearColor& B)
{
	if (UMaterialInterface* M = Get(LeafMat, TEXT("/Game/Solkusten/Materials/M_SK_Leaf.M_SK_Leaf")))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Outer);
		D->SetVectorParameterValue(TEXT("ColorA"), A);
		D->SetVectorParameterValue(TEXT("ColorB"), B);
		return D;
	}
	return Ground(Outer, A, B, 0.7f);
}

UMaterialInstanceDynamic* SKMat::LeafCard(UObject* Outer, const TCHAR* Texture, const FLinearColor& Tint)
{
	UMaterialInterface* M = Get(LeafCardMat, TEXT("/Game/Solkusten/Materials/M_SK_LeafCard.M_SK_LeafCard"));
	UTexture* T = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Solkusten/Textures/%s.%s"), Texture, Texture), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (M && T)
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Outer);
		D->SetTextureParameterValue(TEXT("Tex"), T);
		D->SetVectorParameterValue(TEXT("Tint"), Tint);
		return D;
	}
	return Leaf(Outer, Tint * 0.25f, Tint * 0.4f);
}
