#include "SKGameMode.h"
#include "SKDriver.h"
#include "SKCity.h"
#include "SKCar.h"
#include "SKPed.h"
#include "SKPlayer.h"
#include "SKPlayerController.h"
#include "SKHUD.h"
#include "SKAudio.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

using namespace SKGrid;

ASKCity* SKGetCity(UWorld* World)
{
	static TWeakObjectPtr<ASKCity> Cached;
	if (!World) return nullptr;
	if (Cached.IsValid() && Cached->GetWorld() == World) return Cached.Get();
	for (TActorIterator<ASKCity> It(World); It; ++It)
	{
		Cached = *It;
		return *It;
	}
	return nullptr;
}

ASKGameMode* SKGetGameMode(const UObject* Context)
{
	return Context ? Cast<ASKGameMode>(UGameplayStatics::GetGameMode(Context)) : nullptr;
}

ASKGameMode::ASKGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ASKPlayer::StaticClass();
	PlayerControllerClass = ASKPlayerController::StaticClass();
	HUDClass = ASKHUD::StaticClass();
}

void ASKGameMode::StartPlay()
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	City = GetWorld()->SpawnActor<ASKCity>(ASKCity::StaticClass(), FTransform::Identity, P);
	Super::StartPlay();
}

void ASKGameMode::RestartPlayer(AController* NewPlayer)
{
	RestartPlayerAtTransform(NewPlayer, FTransform(FRotator(0.f, -90.f, 0.f), ASKCity::ComputePlayerStart()));
}

ASKPlayer* ASKGameMode::GetPlayer() const
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return nullptr;
	if (ASKPlayer* P = Cast<ASKPlayer>(PC->GetPawn())) return P;
	if (ASKCar* C = Cast<ASKCar>(PC->GetPawn())) return C->GetDriver();
	return nullptr;
}

FLinearColor ASKGameMode::RandomPaint()
{
	static const FLinearColor Paints[] = {
		FLinearColor(0.9f, 0.9f, 0.9f), FLinearColor(0.02f, 0.02f, 0.025f), FLinearColor(0.55f, 0.57f, 0.6f),
		FLinearColor(0.6f, 0.03f, 0.03f), FLinearColor(0.0f, 0.45f, 0.5f), FLinearColor(0.85f, 0.25f, 0.5f),
		FLinearColor(0.9f, 0.7f, 0.05f), FLinearColor(0.03f, 0.08f, 0.35f), FLinearColor(0.25f, 0.22f, 0.18f),
		FLinearColor(0.75f, 0.72f, 0.65f) };
	return Paints[FMath::RandRange(0, UE_ARRAY_COUNT(Paints) - 1)];
}

// ---------------------------------------------------------------- utplacering

ASKCar* ASKGameMode::SpawnCar(int32 Model, const FLinearColor& Color, int32 Mode, const FVector& At, float Yaw)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASKCar* Car = GetWorld()->SpawnActor<ASKCar>(ASKCar::StaticClass(), At + FVector(0, 0, 70.f), FRotator(0, Yaw, 0), P);
	if (Car) Car->Setup(static_cast<ESKCarModel>(Model), Color, static_cast<ESKCarMode>(Mode));
	return Car;
}

ASKPed* ASKGameMode::SpawnPed(const FVector& At, bool bClerk, float Yaw)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ASKPed* Ped = GetWorld()->SpawnActor<ASKPed>(ASKPed::StaticClass(), At, FRotator(0, Yaw, 0), P);
	if (Ped)
	{
		Ped->Randomize(PedSeed++);
		if (bClerk) Ped->MakeClerk(Yaw);
	}
	return Ped;
}

bool ASKGameMode::RandomRoadSpot(const FVector& Near, float MinD, float MaxD, bool& bNS, int32& Index, int32& Dir, float& Along) const
{
	for (int32 Try = 0; Try < 40; ++Try)
	{
		bNS = FMath::RandBool();
		Index = bNS ? FMath::RandRange(0, NX - 1) : FMath::RandRange(0, NY - 1);
		Dir = FMath::RandBool() ? 1 : -1;
		const int32 Seg = FMath::RandRange(0, (bNS ? NY : NX) - 2);
		Along = Seg * S + FMath::FRandRange(SW + 900.f, S - SW - 900.f);
		const FVector P = bNS ? FVector(VX(Index), Along, 0) : FVector(Along, HY(Index), 0);
		const float D = FVector::Dist2D(P, Near);
		if (D < MinD || D > MaxD) continue;
		// Inte ovanpå en annan bil
		bool bFree = true;
		for (ASKCar* C : Traffic) if (C && FVector::Dist2D(C->GetActorLocation(), P) < 1200.f) { bFree = false; break; }
		if (bFree) return true;
	}
	return false;
}

void ASKGameMode::PlaceTraffic(ASKCar* Car, const FVector& Near, float MinD, float MaxD)
{
	bool bNS; int32 Index, Dir; float Along;
	if (RandomRoadSpot(Near, MinD, MaxD, bNS, Index, Dir, Along))
	{
		Car->PlaceOnRoad(bNS, Index, Dir, Along);
	}
}

void ASKGameMode::SpawnWorld()
{
	bSpawned = true;
	const FVector Start = ASKCity::ComputePlayerStart();

	// Bills egen bil på uppfarten
	if (ASKCar* Home = SpawnCar((int32)ESKCarModel::Sports, FLinearColor(0.0f, 0.55f, 0.6f), (int32)ESKCarMode::Parked, City->GetHomeCarSpot(), -90.f))
	{
		Home->SetActorLocation(City->GetHomeCarSpot() + FVector(0, 0, 60.f));
	}

	// Parkerade bilar på parkeringarna
	const TArray<FVector>& Spots = City->GetLotSpots();
	const TArray<float>& Yaws = City->GetLotYaws();
	for (int32 k = 0; k < Spots.Num(); ++k)
	{
		SpawnCar(FMath::RandRange(0, 3), RandomPaint(), (int32)ESKCarMode::Parked, Spots[k], Yaws[k]);
	}

	// Trafik – inte för mycket, det ska kännas levande men lugnt
	for (int32 k = 0; k < 16; ++k)
	{
		const int32 Model = FMath::RandRange(0, 9) < 5 ? 0 : FMath::RandRange(1, 3);
		if (ASKCar* C = SpawnCar(Model, RandomPaint(), (int32)ESKCarMode::Traffic, FVector(0, 0, -5000.f), 0.f))
		{
			PlaceTraffic(C, Start, 2500.f, 22000.f);
			Traffic.Add(C);
		}
	}

	// Folk på trottoarerna
	for (int32 k = 0; k < 18; ++k)
	{
		FVector P;
		if (City->RandomSidewalkPoint(Start, 800.f, 11000.f, P))
		{
			if (ASKPed* Ped = SpawnPed(P, false, FMath::FRandRange(0.f, 360.f))) Peds.Add(Ped);
		}
	}

	// Personal i butikerna
	for (const FSKShop& Shop : City->GetShops())
	{
		if (ASKPed* Clerk = SpawnPed(Shop.Clerk, true, Shop.ClerkYaw)) Clerks.Add(Clerk);
		else Clerks.Add(nullptr);
	}

	Toast(TEXT("Välkommen till Palmviken, Kaj! Du har Standard-pistolen, en automatkarbin och 5 handgranater. Håll Tab för vapenhjulet, G kastar granat, K byter kläder."), 8.f);

	// Bakgrundsmusik och stadsljud
	if (USoundBase* M = SKAudio::Get(TEXT("MUS_Palmviken"))) Music = UGameplayStatics::SpawnSound2D(this, M, 0.22f);
	if (USoundBase* Cy = SKAudio::Get(TEXT("SFX_City"))) CityAmb = UGameplayStatics::SpawnSound2D(this, Cy, 0.35f);
	if (USoundBase* Wv = SKAudio::Get(TEXT("SFX_Waves"))) WavesAmb = UGameplayStatics::SpawnSound2D(this, Wv, 0.01f);
}

// ---------------------------------------------------------------- tick

void ASKGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PlayTime += DeltaSeconds;
	ToastTime -= DeltaSeconds;
	if (!City) City = SKGetCity(GetWorld());
	if (!City) return;
	if (!bSpawned && PlayTime > 0.2f) SpawnWorld();
	if (!bSpawned) return;

	TickHeist(DeltaSeconds);
	TickBigHeist(DeltaSeconds);
	TickWanted(DeltaSeconds);
	TickAudio(DeltaSeconds);
	DriverTimer -= DeltaSeconds;
	if (DriverTimer <= 0.f)
	{
		DriverTimer = 0.5f;
		TickDrivers();
	}
	RecycleTimer -= DeltaSeconds;
	if (RecycleTimer <= 0.f)
	{
		RecycleTimer = 1.f;
		TickRecycle(1.f);
	}
	UpdateHint();
}

void ASKGameMode::TickRecycle(float Dt)
{
	APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Me) return;
	const FVector P = Me->GetActorLocation();
	const FVector Look = Me->GetActorForwardVector();

	// Bilar som hamnat långt bort flyttas till en gata närmare spelaren (utom synhåll)
	for (int32 k = Traffic.Num() - 1; k >= 0; --k)
	{
		ASKCar* C = Traffic[k];
		if (!C || C->IsPendingKillPending()) { Traffic.RemoveAt(k); continue; }
		if (C->GetMode() == ESKCarMode::Player || C->GetDriver()) { Traffic.RemoveAt(k); continue; }
		const float D = FVector::Dist2D(C->GetActorLocation(), P);
		const bool bBehind = FVector::DotProduct((C->GetActorLocation() - P).GetSafeNormal2D(), Look) < 0.2f;
		if (D > 24000.f || (C->IsWrecked() && D > 6000.f) || (!C->HasAIDriver() && D > 8000.f && bBehind))
		{
			if (C->IsWrecked() || !C->HasAIDriver())
			{
				C->Destroy();
				Traffic.RemoveAt(k);
				continue;
			}
			PlaceTraffic(C, P, 9000.f, 18000.f);
		}
	}
	while (Traffic.Num() < 16)
	{
		const int32 Model = FMath::RandRange(0, 9) < 5 ? 0 : FMath::RandRange(1, 3);
		ASKCar* C = SpawnCar(Model, RandomPaint(), (int32)ESKCarMode::Traffic, FVector(0, 0, -5000.f), 0.f);
		if (!C) break;
		PlaceTraffic(C, P, 9000.f, 18000.f);
		Traffic.Add(C);
	}

	// Folk
	for (int32 k = Peds.Num() - 1; k >= 0; --k)
	{
		ASKPed* Ped = Peds[k];
		if (!Ped || Ped->IsPendingKillPending()) { Peds.RemoveAt(k); continue; }
		const float D = FVector::Dist2D(Ped->GetActorLocation(), P);
		if (D > 13000.f || Ped->GetActorLocation().Z < -2000.f)
		{
			Ped->Destroy();
			Peds.RemoveAt(k);
		}
	}
	while (Peds.Num() < 18)
	{
		FVector At;
		if (!City->RandomSidewalkPoint(P, 4000.f, 11000.f, At)) break;
		if (ASKPed* Ped = SpawnPed(At, false, FMath::FRandRange(0.f, 360.f))) Peds.Add(Ped); else break;
	}
}

void ASKGameMode::TickWanted(float Dt)
{
	APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Me) return;
	const FVector P = Me->GetActorLocation();

	for (int32 k = Police.Num() - 1; k >= 0; --k)
	{
		if (!Police[k] || Police[k]->IsPendingKillPending()) Police.RemoveAt(k);
	}

	if (Wanted <= 0)
	{
		// Polisen åker hem
		for (int32 k = Police.Num() - 1; k >= 0; --k)
		{
			ASKCar* C = Police[k];
			if (C->GetMode() == ESKCarMode::Police) C->SetMode(ESKCarMode::Parked);
			if (FVector::Dist2D(C->GetActorLocation(), P) > 5000.f && C->GetMode() != ESKCarMode::Player)
			{
				C->Destroy();
				Police.RemoveAt(k);
			}
		}
		BustedTime = 0.f;
		return;
	}

	// Fler polisbilar ju fler stjärnor
	const int32 Want = FMath::Min(1 + Wanted, 5);
	int32 Chasing = 0;
	for (ASKCar* C : Police) if (C->GetMode() == ESKCarMode::Police && !C->IsWrecked()) ++Chasing;
	if (Chasing < Want)
	{
		bool bNS; int32 Index, Dir; float Along;
		if (RandomRoadSpot(P, 5000.f, 9000.f, bNS, Index, Dir, Along))
		{
			const FVector At = bNS ? FVector(VX(Index), Along, 0) : FVector(Along, HY(Index), 0);
			if (ASKCar* C = SpawnCar((int32)ESKCarModel::Sedan, FLinearColor(0.92f, 0.92f, 0.92f), (int32)ESKCarMode::Police, At, 0.f))
			{
				C->PlaceOnRoad(bNS, Index, Dir, Along);
				C->SetMode(ESKCarMode::Police);
				Police.Add(C);
			}
		}
	}

	// Ser polisen dig? Annars svalnar jakten.
	float Nearest = 1e9f;
	for (ASKCar* C : Police)
	{
		if (C->GetMode() != ESKCarMode::Police || C->IsWrecked()) continue;
		Nearest = FMath::Min(Nearest, FVector::Dist2D(C->GetActorLocation(), P));
	}
	if (Nearest < 3200.f) WantedCool = 0.f;
	else WantedCool += Dt;

	const float LoseAfter = 12.f + Wanted * 4.f;
	if (WantedCool > LoseAfter)
	{
		Wanted = 0;
		WantedCool = 0.f;
		if (Loot > 0)
		{
			const int32 Total = Loot + PendingBonus;
			Money += Total;
			Toast(FString::Printf(TEXT("Du kom undan! Bytet är säkrat: +%d kr"), Total), 6.f);
			Loot = 0;
			PendingBonus = 0;
		}
		else
		{
			Toast(TEXT("Du skakade av dig polisen."));
		}
		return;
	}

	// Gripen: polisen står intill och du står still eller går
	const ASKCar* MyCar = Cast<ASKCar>(Me);
	const float MySpeed = MyCar ? FMath::Abs(MyCar->GetSpeed()) : Me->GetVelocity().Size2D();
	// Poliser till fots som står bredvid dig griper dig
	float NearestCop = 1e9f;
	for (TActorIterator<ASKPed> It(GetWorld()); It; ++It)
	{
		if (It->IsCop() && !It->IsDown()) NearestCop = FMath::Min(NearestCop, FVector::Dist2D(It->GetActorLocation(), P));
	}
	if (!MyCar && NearestCop < 190.f) BustedTime += Dt * 1.4f;
	else if (Nearest < 650.f && MySpeed < (MyCar ? 250.f : 700.f)) BustedTime += Dt;
	else BustedTime = FMath::Max(0.f, BustedTime - Dt);
	if (BustedTime > 2.5f)
	{
		BustedTime = 0.f;
		const int32 Fine = FMath::Max(0, Money / 10);
		Money -= Fine;
		Toast(FString::Printf(TEXT("GRIPEN! Bytet togs i beslag och du fick böter på %d kr."), Fine), 7.f);
		Loot = 0;
		PendingBonus = 0;
		Wanted = 0;
		RobShop = -1;
		if (ASKPlayer* Pl = GetPlayer())
		{
			FVector Station = City->GetPoliceStation();
			Pl->PlaceAt(FVector(Station.X + 900.f, Station.Y, Curb + 100.f), 90.f);
		}
		for (ASKCar* C : Police) if (C && C->GetMode() != ESKCarMode::Player) C->Destroy();
		Police.Reset();
		for (TActorIterator<ASKPed> It(GetWorld()); It; ++It) if (It->IsCop()) It->Destroy();
	}
}

void ASKGameMode::TickHeist(float Dt)
{
	ASKPlayer* Pl = Cast<ASKPlayer>(UGameplayStatics::GetPlayerPawn(this, 0));
	TArray<FSKShop>& Shops = City->GetShops();
	if (!Pl || Pl->GetState() != ESKPlayerState::OnFoot)
	{
		if (RobShop >= 0) RobProgress = FMath::Max(0.f, RobProgress - Dt * 0.1f);
		return;
	}
	const FVector P = Pl->GetActorLocation();

	int32 Here = -1;
	for (int32 k = 0; k < Shops.Num(); ++k)
	{
		if (Shops[k].Type == ESKShopType::Guns) continue;
		if (FVector::Dist2D(Shops[k].Target, P) < 230.f) { Here = k; break; }
	}

	if (Here >= 0 && Pl->IsRobbing())
	{
		FSKShop& Shop = Shops[Here];
		if (PlayTime - Shop.RobbedAt < 240.f)
		{
			Toast(TEXT("Den här butiken är redan rånad. Kom tillbaka senare."), 1.5f);
			return;
		}
		if (RobShop != Here)
		{
			// Rånet börjar: kassören hukar sig och larmet går
			RobShop = Here;
			RobProgress = 0.f;
			if (Clerks.IsValidIndex(Here) && Clerks[Here]) Clerks[Here]->Duck();
			if (Alarm) Alarm->Stop();
			Alarm = UGameplayStatics::SpawnSoundAtLocation(this, SKAudio::Get(TEXT("SFX_Alarm")), Shop.Door + FVector(0, 0, 350.f),
				FRotator::ZeroRotator, 0.55f, 1.f, 0.f, SKAudio::Falloff(7000.f));
			AlarmTime = 35.f;
			const int32 Stars = Shop.Type == ESKShopType::Bank ? 3 : (Shop.Type == ESKShopType::Jeweler ? 2 : 1);
			AddWanted(Stars, TEXT("LARMET GÅR! Håll R tills väskan är full."), true);
			ScarePedsNear(P, 2500.f);
		}
		const float Duration = Shop.Type == ESKShopType::Bank ? 9.f : (Shop.Type == ESKShopType::Jeweler ? 6.f : 3.5f);
		RobProgress += Dt / Duration;
		WantedCool = 0.f;
		if (RobProgress >= 1.f)
		{
			int32 Amount = 0;
			switch (Shop.Type)
			{
			case ESKShopType::Bank: Amount = FMath::RandRange(15000, 25000); break;
			case ESKShopType::Jeweler: Amount = FMath::RandRange(6000, 9500); break;
			default: Amount = FMath::RandRange(700, 1600); break;
			}
			Loot += Amount;
			SKAudio::Play2D(this, TEXT("SFX_Cash"), 0.8f);
			Shop.RobbedAt = PlayTime;
			if (HeistStage == 3 && Here == HeistBank)
			{
				HeistStage = 4;
				Loot += 15000;
				Toast(FString::Printf(TEXT("VALVET ÄR TOMT! %d kr i väskan. Spring till flyktbilen och kör hem till villan!"), Amount + 15000), 7.f);
			}
			else if (JobShop == Here)
			{
				PendingBonus += JobBonus;
				Toast(FString::Printf(TEXT("Jobbet klart! %d kr + bonus %d kr i väskan. Skaka av dig polisen!"), Amount, JobBonus), 6.f);
				JobShop = -1;
				JobBonus = 0;
			}
			else
			{
				Toast(FString::Printf(TEXT("%d kr i väskan! Skaka av dig polisen för att få behålla bytet."), Amount), 6.f);
			}
			AddWanted(1, TEXT(""));
			RobShop = -1;
			RobProgress = 0.f;
		}
	}
	else if (RobShop >= 0)
	{
		RobProgress = FMath::Max(0.f, RobProgress - Dt * 0.05f);
		if (Here != RobShop && FVector::Dist2D(Shops[RobShop].Target, P) > 1200.f)
		{
			RobShop = -1;
			RobProgress = 0.f;
		}
	}
}

void ASKGameMode::UpdateHint()
{
	Hint.Reset();
	APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (ASKCar* Car = Cast<ASKCar>(Me))
	{
		if (FMath::Abs(Car->GetSpeed()) < 350.f) Hint = TEXT("E: Kliv ur bilen");
		return;
	}
	ASKPlayer* Pl = Cast<ASKPlayer>(Me);
	if (!Pl || Pl->GetState() != ESKPlayerState::OnFoot) return;
	const FVector P = Pl->GetActorLocation();
	for (int32 k = 0; k < City->GetShops().Num(); ++k)
	{
		const FSKShop& Shop = City->GetShops()[k];
		if (FVector::Dist2D(Shop.Target, P) > 230.f) continue;
		if (Shop.Type == ESKShopType::Guns)
		{
			FSKGunOffer O;
			if (NextGunOffer(O)) Hint = FString::Printf(TEXT("E: Köp %s (%d kr)"), O.Name, O.Price);
			else Hint = TEXT("Du har alla vapen. Q byter vapen.");
		}
		else if (PlayTime - Shop.RobbedAt < 240.f) Hint = TEXT("Redan rånad – kom tillbaka senare");
		else Hint = TEXT("Håll R: Råna");
		return;
	}
	if (Pl->FindNearbyCar(420.f)) Hint = TEXT("E: Öppna dörren och kliv in");
}

// ---------------------------------------------------------------- händelser

void ASKGameMode::Toast(const FString& Msg, float Seconds)
{
	if (Msg.IsEmpty()) return;
	ToastMsg = Msg;
	ToastTime = Seconds;
}

void ASKGameMode::AddWanted(int32 Stars, const FString& Msg, bool bAtLeast)
{
	const int32 Old = Wanted;
	Wanted = bAtLeast ? FMath::Max(Wanted, Stars) : FMath::Min(5, Wanted + Stars);
	Wanted = FMath::Clamp(Wanted, 0, 5);
	WantedCool = 0.f;
	if (Wanted != Old) Toast(Msg);
}

void ASKGameMode::ScarePedsNear(const FVector& Where, float Radius)
{
	for (ASKPed* Ped : Peds)
	{
		if (Ped && FVector::Dist(Ped->GetActorLocation(), Where) < Radius) Ped->Scare(Where);
	}
}

void ASKGameMode::OnPlayerTakesCar(ASKCar* Car)
{
	if (!Car) return;
	if (Car->HasAIDriver())
	{
		// Föraren kliver ur och springer iväg
		Car->SetHasDriver(false);
		Car->SetMode(ESKCarMode::Parked);
		const FVector Out = Car->GetActorLocation() + Car->GetActorRightVector() * 260.f + FVector(0, 0, 20.f);
		if (ASKPed* Ped = SpawnPed(Out, false, 0.f))
		{
			Ped->Scare(Car->GetActorLocation());
			Peds.Add(Ped);
		}
		Traffic.Remove(Car);
		Toast(TEXT("Föraren blev rädd och sprang iväg."));
	}
	if (Car->IsPolice())
	{
		Police.Remove(Car);
		AddWanted(2, TEXT("Du tog en polisbil!"));
	}
}

bool ASKGameMode::TryShopInteract(ASKPlayer* Player)
{
	if (!Player || !City) return false;
	const FVector P = Player->GetActorLocation();
	for (const FSKShop& Shop : City->GetShops())
	{
		if (Shop.Type != ESKShopType::Guns || FVector::Dist2D(Shop.Target, P) > 230.f) continue;
		FSKGunOffer O;
		if (!NextGunOffer(O))
		{
			Toast(TEXT("Du har redan alla vapen."));
		}
		else if (Money < O.Price)
		{
			Toast(FString::Printf(TEXT("Du har inte råd. %s kostar %d kr."), O.Name, O.Price));
		}
		else
		{
			Money -= O.Price;
			if (O.Kind == 2) bHasSMG = true;
			else if (O.Kind == 3) bHasShotgun = true;
			else if (O.Kind == 4) bHasRifle = true;
			else if (O.Kind == 6) Grenades += 5;
			else ++PistolLevel;
			SKAudio::Play2D(this, TEXT("SFX_Cash"), 0.6f);
			Toast(FString::Printf(TEXT("Du köpte %s! Q byter vapen, höger mus siktar, vänster skjuter."), O.Name), 6.f);
		}
		return true;
	}
	return false;
}

bool ASKGameMode::NextGunOffer(FSKGunOffer& Out) const
{
	// Ordningen man kan köpa vapnen i
	if (PistolLevel < 1) { Out = { TEXT("Pistol 19"), 900, 1 }; return true; }
	if (!bHasSMG) { Out = { TEXT("kulsprutepistolen"), 2600, 2 }; return true; }
	if (PistolLevel < 2) { Out = { TEXT("Standard-pistolen"), 1800, 1 }; return true; }
	if (!bHasShotgun) { Out = { TEXT("hagelgeväret"), 4200, 3 }; return true; }
	if (!bHasRifle) { Out = { TEXT("automatkarbinen"), 5500, 4 }; return true; }
	if (PistolLevel < 3) { Out = { TEXT("pistolen Tung"), 3200, 1 }; return true; }
	if (Grenades < 20) { Out = { TEXT("5 handgranater"), 1000, 6 }; return true; }
	return false;
}

void ASKGameMode::PhoneJob()
{
	if (HeistStage > 0)
	{
		Toast(TEXT("Telefonen: Du är mitt i Storkuppen! Följ den lila pricken."), 4.f);
		return;
	}
	if (PhoneCalls++ % 3 == 0)
	{
		StartBigHeist();
		return;
	}
	TArray<FSKShop>& Shops = City->GetShops();
	TArray<int32> Options;
	for (int32 k = 0; k < Shops.Num(); ++k)
	{
		if (Shops[k].Type == ESKShopType::Guns || k == JobShop) continue;
		if (PlayTime - Shops[k].RobbedAt < 240.f) continue;
		Options.Add(k);
	}
	if (Options.Num() == 0)
	{
		Toast(TEXT("Telefonen: Inga jobb just nu. Ring senare."));
		return;
	}
	JobShop = Options[FMath::RandRange(0, Options.Num() - 1)];
	SKAudio::Play2D(this, TEXT("SFX_Phone"), 0.7f);
	const FSKShop& Sh = Shops[JobShop];
	JobBonus = Sh.Type == ESKShopType::Bank ? 10000 : (Sh.Type == ESKShopType::Jeweler ? 5000 : 1500);
	const TCHAR* What = Sh.Type == ESKShopType::Bank ? TEXT("Töm valvet på") : (Sh.Type == ESKShopType::Jeweler ? TEXT("Ta smyckena från") : TEXT("Råna kassan på"));
	Toast(FString::Printf(TEXT("Telefonen: %s %s. Bonus %d kr. Följ den gula pricken på kartan."), What, *Sh.Name, JobBonus), 8.f);
}

void ASKGameMode::PlayerKnockedOut()
{
	ASKPlayer* Pl = GetPlayer();
	Money = FMath::Max(0, Money - 500);
	Loot = 0;
	PendingBonus = 0;
	Wanted = 0;
	if (Pl)
	{
		Pl->SetHealth(100.f);
		Pl->PlaceAt(ASKCity::ComputePlayerStart(), -90.f);
	}
	Toast(TEXT("Du vaknade hemma med huvudvärk. Sjukvården kostade 500 kr."), 6.f);
}

void ASKGameMode::TickAudio(float Dt)
{
	APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bInCar = Cast<ASKCar>(Me) != nullptr;
	if (bInCar != bWasInCar)
	{
		bWasInCar = bInCar;
		UpdateRadio(bInCar);
	}
	if (WavesAmb && Me)
	{
		// Vågorna hörs när man närmar sig stranden
		const float Near = FMath::Clamp(1.f - (Sea - Me->GetActorLocation().X) / 9000.f, 0.f, 1.f);
		WavesAmb->SetVolumeMultiplier(0.01f + Near * 0.6f);
		if (CityAmb) CityAmb->SetVolumeMultiplier(0.35f * (1.f - Near * 0.6f));
	}
	if (Alarm)
	{
		AlarmTime -= Dt;
		if (AlarmTime <= 0.f)
		{
			Alarm->Stop();
			Alarm = nullptr;
		}
	}
}

// ---------------------------------------------------------------- bilradio

void ASKGameMode::NextRadio()
{
	Radio = (Radio + 1) % 4;
	SKAudio::Play2D(this, TEXT("SFX_Radio"), 0.5f);
	static const TCHAR* Names[] = { TEXT("Palmviken FM – hiphop"), TEXT("Kustradion – lugna beats"), TEXT("Natt-FM – snabba beats"), TEXT("Radion av") };
	Toast(FString::Printf(TEXT("Radio: %s"), Names[Radio]), 2.5f);
	UpdateRadio(true);
}

void ASKGameMode::UpdateRadio(bool bInCar)
{
	if (RadioAudio) { RadioAudio->Stop(); RadioAudio = nullptr; }
	if (!bInCar)
	{
		// Till fots: lugn bakgrundsmusik
		if (Music) Music->SetVolumeMultiplier(0.22f);
		return;
	}
	if (Music) Music->SetVolumeMultiplier(0.f);
	static const TCHAR* Tracks[] = { TEXT("MUS_Palmviken"), TEXT("MUS_Radio2"), TEXT("MUS_Radio3") };
	if (Radio < 3)
	{
		if (USoundBase* T = SKAudio::Get(Tracks[Radio]))
		{
			RadioAudio = UGameplayStatics::SpawnSound2D(this, T, 0.45f, 1.f, FMath::FRandRange(0.f, 60.f));
		}
	}
}

// ---------------------------------------------------------------- Storkuppen

void ASKGameMode::StartBigHeist()
{
	TArray<FSKShop>& Shops = City->GetShops();
	TArray<int32> Banks;
	for (int32 k = 0; k < Shops.Num(); ++k)
	{
		if (Shops[k].Type == ESKShopType::Bank && PlayTime - Shops[k].RobbedAt > 240.f) Banks.Add(k);
	}
	const TArray<FVector>& Spots = City->GetCurbSpots();
	APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Banks.Num() == 0 || Spots.Num() == 0 || !Me)
	{
		Toast(TEXT("Telefonen: Bankerna är stängda just nu. Ring senare."));
		return;
	}
	HeistBank = Banks[FMath::RandRange(0, Banks.Num() - 1)];
	// Flyktbilen står parkerad en bit bort, men inte för långt
	const FVector P = Me->GetActorLocation();
	int32 Best = 0;
	float BestScore = TNumericLimits<float>::Max();
	for (int32 k = 0; k < Spots.Num(); ++k)
	{
		const float D = FVector::Dist2D(Spots[k], P);
		const float Score = FMath::Abs(D - 6000.f);
		if (Score < BestScore) { BestScore = Score; Best = k; }
	}
	HeistCar = SpawnCar((int32)ESKCarModel::Sports, FLinearColor(0.05f, 0.05f, 0.06f), (int32)ESKCarMode::Parked, Spots[Best], City->GetCurbYaws()[Best]);
	if (!HeistCar)
	{
		Toast(TEXT("Telefonen: Ingen flyktbil hittades. Ring igen."));
		return;
	}
	HeistStage = 1;
	SKAudio::Play2D(this, TEXT("SFX_Phone"), 0.7f);
	Toast(FString::Printf(TEXT("STORKUPPEN: Stjäl den svarta flyktbilen, kör till %s och töm valvet. Lila prick på kartan."), *Shops[HeistBank].Name), 9.f);
}

void ASKGameMode::TickBigHeist(float Dt)
{
	if (HeistStage == 0) return;
	APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Me) return;
	TArray<FSKShop>& Shops = City->GetShops();
	if (!Shops.IsValidIndex(HeistBank)) { HeistStage = 0; return; }
	const FSKShop& Bank = Shops[HeistBank];

	if (HeistStage >= 1 && (!HeistCar || HeistCar->IsWrecked()) && HeistStage != 3)
	{
		HeistStage = 0;
		Toast(TEXT("Flyktbilen är förstörd – Storkuppen misslyckades. Ring igen med J."), 6.f);
		return;
	}
	switch (HeistStage)
	{
	case 1:
		if (Me == HeistCar)
		{
			HeistStage = 2;
			Toast(FString::Printf(TEXT("Bra! Kör till %s. Parkera nära ingången."), *Bank.Name), 6.f);
		}
		break;
	case 2:
		if (FVector::Dist2D(HeistCar->GetActorLocation(), Bank.Door) < 2500.f && Me != HeistCar)
		{
			HeistStage = 3;
			Toast(TEXT("Gå in i banken och håll R vid disken för att tömma valvet."), 6.f);
		}
		break;
	case 3:
		break;
	case 4:
		if (Me == HeistCar && FVector::Dist2D(HeistCar->GetActorLocation(), City->GetHomeCarSpot()) < 1500.f)
		{
			if (Wanted > 0)
			{
				if (FMath::Fmod(PlayTime, 4.f) < Dt) Toast(TEXT("Polisen jagar dig fortfarande – skaka av dig dem innan du kör hem!"), 3.f);
			}
			else
			{
				Money += Loot + 20000;
				Toast(FString::Printf(TEXT("STORKUPPEN KLAR! Du fick %d kr + 20000 kr i bonus. Snyggt, Kaj!"), Loot), 9.f);
				Loot = 0;
				HeistStage = 0;
				SKAudio::Play2D(this, TEXT("SFX_Cash"), 1.f);
			}
		}
		break;
	}
}

bool ASKGameMode::GetObjective(FString& Text, FVector& Where) const
{
	if (!City || HeistStage == 0) return false;
	const TArray<FSKShop>& Shops = City->GetShops();
	if (!Shops.IsValidIndex(HeistBank)) return false;
	switch (HeistStage)
	{
	case 1: Text = TEXT("Storkuppen 1/4: Stjäl den svarta flyktbilen"); Where = HeistCar ? HeistCar->GetActorLocation() : FVector::ZeroVector; return true;
	case 2: Text = FString::Printf(TEXT("Storkuppen 2/4: Kör till %s"), *Shops[HeistBank].Name); Where = Shops[HeistBank].Door; return true;
	case 3: Text = TEXT("Storkuppen 3/4: Töm valvet (håll R)"); Where = Shops[HeistBank].Door; return true;
	case 4: Text = TEXT("Storkuppen 4/4: Fly hem till villan i flyktbilen"); Where = (APawn*)UGameplayStatics::GetPlayerPawn(this, 0) == HeistCar ? City->GetHomeCarSpot() : (HeistCar ? HeistCar->GetActorLocation() : City->GetHomeCarSpot()); return true;
	}
	return false;
}

// ---------------------------------------------------------------- poliser och förare

ASKPed* ASKGameMode::SpawnCop(ASKCar* FromCar, int32 Side)
{
	if (!FromCar) return nullptr;
	const FVector At = FromCar->GetDoorStandPoint(Side) + FVector(0, 0, 100.f);
	ASKPed* Cop = SpawnPed(At, false, FromCar->GetActorRotation().Yaw + Side * 90.f);
	if (Cop) Cop->MakeCop(FromCar);
	return Cop;
}

void ASKGameMode::TickDrivers()
{
	APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Me) return;
	// Ett litet gäng förare (4 vanliga, 2 poliser) som flyttas till bilarna närmast spelaren
	if (Drivers.Num() == 0)
	{
		for (int32 k = 0; k < 6; ++k)
		{
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ASKDriver* D = GetWorld()->SpawnActor<ASKDriver>(ASKDriver::StaticClass(), Me->GetActorLocation() - FVector(0, 0, 5000.f), FRotator::ZeroRotator, SP))
			{
				D->Init(9100 + k * 37, k >= 4);
				Drivers.Add(D);
			}
		}
	}
	const FVector P = Me->GetActorLocation();
	TArray<ASKCar*> Civil, Cops;
	for (TActorIterator<ASKCar> It(GetWorld()); It; ++It)
	{
		ASKCar* C = *It;
		if (C == Me || C->IsWrecked() || C->GetDriver()) continue;
		if (FVector::Dist2D(C->GetActorLocation(), P) > 6000.f) continue;
		if (C->GetMode() == ESKCarMode::Police && !C->CopsAreOut()) Cops.Add(C);
		else if (C->GetMode() == ESKCarMode::Traffic && C->HasAIDriver()) Civil.Add(C);
	}
	auto ByDist = [&P](const ASKCar& A, const ASKCar& B) { return FVector::DistSquared(A.GetActorLocation(), P) < FVector::DistSquared(B.GetActorLocation(), P); };
	Civil.Sort(ByDist);
	Cops.Sort(ByDist);
	// Behåll förare som redan sitter i en bil som fortfarande är aktuell
	TSet<ASKCar*> WantCars;
	for (int32 k = 0; k < FMath::Min(4, Civil.Num()); ++k) WantCars.Add(Civil[k]);
	for (int32 k = 0; k < FMath::Min(2, Cops.Num()); ++k) WantCars.Add(Cops[k]);
	TSet<ASKCar*> Taken;
	for (ASKDriver* D : Drivers)
	{
		if (!D) continue;
		ASKCar* C = D->GetCar();
		if (C && WantCars.Contains(C) && !Taken.Contains(C)) Taken.Add(C);
		else if (C) D->Release();
	}
	for (ASKDriver* D : Drivers)
	{
		if (!D || D->GetCar()) continue;
		for (ASKCar* C : (D->IsPolice() ? Cops : Civil))
		{
			if (WantCars.Contains(C) && !Taken.Contains(C))
			{
				D->SeatIn(C);
				Taken.Add(C);
				break;
			}
		}
	}
}
