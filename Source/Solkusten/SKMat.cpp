#include "SKMat.h"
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

	TWeakObjectPtr<UMaterialInterface> SurfaceMat, GlowMat, GroundMat, FacadeMat, FallbackMat;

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
