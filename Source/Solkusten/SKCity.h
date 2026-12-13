// SKCity: bygger hela staden Palmviken med kod när spelet startar – gator, hus, palmer,
// strand, hav, gatlampor, trafikljus, butiker, Bills villa – och sköter himmel, sol och dag/natt.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SKCity.generated.h"

class UDirectionalLightComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UVolumetricCloudComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTextRenderComponent;

// Rutnätet: gator var 90:e meter. X = öster, Y = söder (centimeter).
namespace SKGrid
{
	constexpr float S = 9000.f;     // avstånd mellan gator
	constexpr float RW = 1000.f;    // halva gatans bredd (två körfält + parkering)
	constexpr float SW = 1500.f;    // trottoarens yttre kant (från gatans mitt)
	constexpr float Park = 840.f;   // parkerade bilar (från gatans mitt)
	constexpr float StopLine = RW + 420.f; // stopplinjen räknat från korsningens mitt
	constexpr float Curb = 15.f;    // trottoarens höjd
	constexpr int32 NX = 7;         // gator i X-led
	constexpr int32 NY = 8;         // gator i Y-led
	constexpr float XE = (NX - 1) * S;
	constexpr float YE = (NY - 1) * S;
	constexpr float Sea = XE + 8200.f;  // där havet börjar
	constexpr float Lane = 350.f;   // körfältets mitt från gatans mitt
	inline float VX(int32 i) { return i * S; }
	inline float HY(int32 j) { return j * S; }
}

UENUM()
enum class ESKShopType : uint8 { Kiosk, Jeweler, Bank, Guns };

USTRUCT()
struct FSKShop
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	UPROPERTY() ESKShopType Type = ESKShopType::Kiosk;
	UPROPERTY() FVector Door = FVector::ZeroVector;      // mitt i dörröppningen (marknivå)
	UPROPERTY() FVector Target = FVector::ZeroVector;    // kassan / valvet / montern där man rånar
	UPROPERTY() FVector Clerk = FVector::ZeroVector;
	UPROPERTY() float ClerkYaw = 0.f;
	UPROPERTY() float RobbedAt = -10000.f;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light = nullptr;
};

UCLASS()
class SOLKUSTEN_API ASKCity : public AActor
{
	GENERATED_BODY()

public:
	ASKCity();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// --- Frågor från resten av spelet ---
	static FVector ComputePlayerStart();
	static constexpr float VillaOffsetX = 1600.f;
	static constexpr float VillaOffsetY = 1900.f;
	static constexpr float VillaWidth = 3200.f;
	FVector GetPlayerStart() const { return PlayerStart; }
	float GetPlayerStartYaw() const { return 0.f; }
	FVector GetHomeCarSpot() const { return HomeCar; }
	FVector GetHomeDoor() const { return HomeDoor; }
	bool IsOnRoad(float X, float Y) const;
	bool RandomSidewalkPoint(const FVector& Near, float MinDist, float MaxDist, FVector& Out) const;
	const TArray<FVector>& GetLotSpots() const { return LotSpots; }
	const TArray<float>& GetLotYaws() const { return LotYaws; }
	TArray<FSKShop>& GetShops() { return Shops; }
	FVector GetPoliceStation() const { return PoliceStation; }
	const TArray<FVector>& GetCurbSpots() const { return CurbSpots; }
	const TArray<float>& GetCurbYaws() const { return CurbYaws; }

	// Trafikljus: 0 = grönt, 1 = gult, 2 = rött. bNorthSouth = gator i Y-led.
	int32 LightState(bool bNorthSouth) const;

	// Klockan i minuter (0–1440) och hur mörkt det är (0 dag – 1 natt)
	float GetClock() const { return Clock; }
	float GetNight() const { return Night; }
	FString GetClockText() const;
	void SkipTo(float Minutes) { Clock = Minutes; }

	UPROPERTY(EditAnywhere, Category = "Solkusten") float MinutesPerSecond = 2.f;

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UExponentialHeightFogComponent> Haze;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPostProcessComponent> PostProcess;

private:
	void BuildGround();
	void BuildRoads();
	void BuildBlocks();
	void BuildBuilding(float X, float Y, float W, float D, float H, int32 Palette);
	void BuildPark(float X0, float Y0, float W);
	void BuildLot(float X0, float Y0, float W);
	void BuildShop(float X0, float Y0, float W, ESKShopType Type, const FString& Name);
	void BuildVilla();
	void BuildBeach();
	void BuildStreetLamps();
	void BuildTrafficLights();
	void BuildPalm(const FVector& At, float Scale);
	void BuildSign(const FVector& At, float Yaw, const FString& Text, const FLinearColor& Color, float Size);
	void UpdateSky(float DeltaSeconds);

	// Storstaden (SKCityDistricts.cpp)
	void BuildDistrictBlock(int32 i, int32 j, float IX0, float IY0, float W, float SkipNorth);
	void BuildLotBuilding(float X, float Y, float W, float D, float H, int32 Style, int32 Face, bool bShop);
	void BuildStreetProps();
	void BuildTree(const FVector& At, float Scale);
	UHierarchicalInstancedStaticMeshComponent* StyleHISM(int32 Style);
	int32 PickStyle(int32 i, int32 j, float& OutHeight);
	void UpdateLampLights();

	// Hjälpare
	UStaticMeshComponent* AddBox(const FVector& Center, const FVector& Size, UMaterialInterface* Mat, bool bCollide = true, const FRotator& Rot = FRotator::ZeroRotator, UStaticMesh* Mesh = nullptr);
	UHierarchicalInstancedStaticMeshComponent* MakeHISM(UStaticMesh* Mesh, UMaterialInterface* Mat, bool bCollide, bool bShadow = true);
	void AddInst(UHierarchicalInstancedStaticMeshComponent* H, const FVector& Center, const FVector& Size, const FRotator& Rot = FRotator::ZeroRotator);
	UPointLightComponent* AddLight(const FVector& At, const FLinearColor& Color, float Intensity, float Radius);

	UPROPERTY() TObjectPtr<UStaticMesh> Cube;
	UPROPERTY() TObjectPtr<UStaticMesh> Cyl;
	UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
	UPROPERTY() TObjectPtr<UStaticMesh> Plane;
	UPROPERTY() TObjectPtr<UStaticMesh> Cone;

	// Instansgrupper
	UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Facades;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> FacadeMats;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Roofs;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> RoofStuff;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Slabs;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Curbs;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Asphalt;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Grass;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Concrete;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> YellowLines;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> WhiteLines;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Trunks;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Leaves;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Poles;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> LampHeads;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> SignalHousings;
	UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Bulbs;   // NS röd/gul/grön, EW röd/gul/grön
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> BulbMats;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LampMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> PaintFallback;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> LampPool;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> NightGlowMats;   // skyltar som lyser mer på kvällen
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> BuildingMats;
	UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> StyleHISMs;
	UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Awnings;
	UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> ShopSigns;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Ledges;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Balconies;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Rails;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Tanks;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Crowns;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Hydrants;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Bins;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Benches;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> ShelterGlass;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> TreeCrowns;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Manholes;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Mullions;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CrownMat;
	TArray<FVector> CurbSpots;
	TArray<FVector> KeepClear;   // uppfarter m.m. där inga gatumöbler får stå
	bool IsClear(const FVector& P, float R) const;
	TArray<float> CurbYaws;

	TArray<FVector> LampSpots;
	TArray<FVector> LotSpots;
	TArray<float> LotYaws;
	UPROPERTY() TArray<FSKShop> Shops;
	FVector PlayerStart = FVector::ZeroVector;
	FVector HomeCar = FVector::ZeroVector;
	FVector HomeDoor = FVector::ZeroVector;
	FVector PoliceStation = FVector::ZeroVector;
	FRandomStream Rand;

	float Clock = 17.f * 60.f;
	float Night = 0.f;
	float Time = 0.f;
	float LampTimer = 0.f;
	int32 LastLightPhase = -1;
};
