// SKFx: effekter utan blod – damm, gnistor, glassplitter, betongbitar, eldklot och rök,
// märken på ytor (kulhål, krossade fönster, brännmärken, sprickor) och fönster som går sönder.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SKFx.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;

UENUM()
enum class ESKFx : uint8 { Dust, Sparks, Glass, Debris, Explosion, Smoke };

USTRUCT()
struct FSKParticle
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<UStaticMeshComponent> C;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> M;
	FVector V = FVector::ZeroVector;
	FVector Spin = FVector::ZeroVector;
	FVector S0 = FVector::OneVector, S1 = FVector::OneVector;
	float Life = 1.f, Age = 0.f, Gravity = 980.f, Op0 = 0.f, Glow0 = 0.f;
	bool bLanded = false;
};

UCLASS()
class SOLKUSTEN_API ASKFx : public AActor
{
	GENERATED_BODY()
public:
	ASKFx();
	virtual void Tick(float Dt) override;
	void Make(ESKFx Kind, const FVector& At, const FVector& Normal, float Scale);

	UPROPERTY() TArray<FSKParticle> Parts;
	UPROPERTY() TObjectPtr<UPointLightComponent> Flash;

private:
	void Add(UStaticMesh* Mesh, UMaterialInstanceDynamic* M, const FVector& At, const FVector& V, const FVector& S0, const FVector& S1, float Life, float Gravity, float Op0, float Glow0);
	float GroundZ = -1e9f;
	float FlashLife = 0.f;
};

namespace SKFX
{
	SOLKUSTEN_API void Burst(UWorld* World, ESKFx Kind, const FVector& At, const FVector& Normal, float Scale = 1.f);
	// Kind: 0 kulhål, 1 krossat fönster, 2 brännmärke, 3 sprickor efter krock
	SOLKUSTEN_API void Mark(UWorld* World, int32 Kind, const FVector& At, const FVector& Normal, const FVector2D& HalfSize, float Life = 90.f);
	// En kula eller tryckvåg träffar ett hus: krossar fönstret om det fanns ett där. Sant om ett fönster gick sönder.
	SOLKUSTEN_API bool HitBuilding(UWorld* World, const FHitResult& Hit, bool bBullet);
}
