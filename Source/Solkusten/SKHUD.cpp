#include "SKHUD.h"
#include "SKGameMode.h"
#include "SKCity.h"
#include "SKCar.h"
#include "SKPlayer.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Kismet/GameplayStatics.h"

using namespace SKGrid;

void ASKHUD::DrawShadowText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, bool bCenter, bool bRight)
{
	UFont* Font = GEngine->GetLargeFont();
	float W = 0, H = 0;
	GetTextSize(Text, W, H, Font, Scale);
	if (bCenter) X -= W * 0.5f;
	if (bRight) X -= W;
	DrawText(Text, FLinearColor(0, 0, 0, 0.75f * Color.A), X + 2.f, Y + 2.f, Font, Scale);
	DrawText(Text, Color, X, Y, Font, Scale);
}

void ASKHUD::DrawStar(float CX, float CY, float R, const FLinearColor& Color)
{
	FVector2D Pts[10];
	for (int32 k = 0; k < 10; ++k)
	{
		const float A = -PI * 0.5f + k * PI / 5.f;
		const float Rad = (k % 2 == 0) ? R : R * 0.45f;
		Pts[k] = FVector2D(CX + FMath::Cos(A) * Rad, CY + FMath::Sin(A) * Rad);
	}
	for (int32 k = 0; k < 10; ++k)
	{
		DrawLine(Pts[k].X, Pts[k].Y, Pts[(k + 1) % 10].X, Pts[(k + 1) % 10].Y, Color, 2.5f);
	}
	// Fyll i mitten
	for (float r = R * 0.45f; r > 0.f; r -= 2.f)
	{
		DrawRect(Color, CX - r * 0.7f, CY - r * 0.7f + R * 0.08f, r * 1.4f, r * 1.4f);
	}
}

bool ASKHUD::ClipLine(FVector2D& A, FVector2D& B, float MinX, float MinY, float MaxX, float MaxY) const
{
	float T0 = 0.f, T1 = 1.f;
	const FVector2D D = B - A;
	const float P[4] = { -D.X, D.X, -D.Y, D.Y };
	const float Q[4] = { A.X - MinX, MaxX - A.X, A.Y - MinY, MaxY - A.Y };
	for (int32 i = 0; i < 4; ++i)
	{
		if (FMath::IsNearlyZero(P[i])) { if (Q[i] < 0.f) return false; continue; }
		const float T = Q[i] / P[i];
		if (P[i] < 0.f) { if (T > T1) return false; T0 = FMath::Max(T0, T); }
		else { if (T < T0) return false; T1 = FMath::Min(T1, T); }
	}
	const FVector2D A0 = A;
	A = A0 + D * T0;
	B = A0 + D * T1;
	return true;
}

void ASKHUD::DrawMinimap(float X, float Y, float Size)
{
	ASKGameMode* GM = SKGetGameMode(this);
	ASKCity* City = SKGetCity(GetWorld());
	APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	APlayerController* PC = GetOwningPlayerController();
	if (!GM || !City || !Me || !PC) return;

	const float Scale = Size / 24000.f;  // 240 m runt spelaren syns
	const FVector P = Me->GetActorLocation();
	const float CamYaw = PC->GetControlRotation().Yaw;
	const float Rad = FMath::DegreesToRadians(-CamYaw - 90.f);
	const float CosA = FMath::Cos(Rad), SinA = FMath::Sin(Rad);
	const FVector2D C(X + Size * 0.5f, Y + Size * 0.5f);
	auto ToMap = [&](const FVector& W)
	{
		const float DX = (W.X - P.X) * Scale, DY = (W.Y - P.Y) * Scale;
		return C + FVector2D(DX * CosA - DY * SinA, DX * SinA + DY * CosA);
	};

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X - 4.f, Y - 4.f, Size + 8.f, Size + 8.f);
	DrawRect(FLinearColor(0.16f, 0.27f, 0.2f, 0.85f), X, Y, Size, Size);

	// Havet
	{
		FVector2D A = ToMap(FVector(Sea, -40000.f, 0)), B = ToMap(FVector(Sea, YE + 40000.f, 0));
		if (ClipLine(A, B, X + 4.f, Y + 4.f, X + Size - 4.f, Y + Size - 4.f)) DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(0.2f, 0.55f, 0.8f, 0.9f), 6.f);
	}
	// Gator
	const FLinearColor Road(0.75f, 0.75f, 0.72f, 0.95f);
	const float Thick = FMath::Max(3.f, 2 * RW * Scale);
	const float In = Thick * 0.5f + 1.f;   // tjocka linjer får inte sticka utanför kartan
	for (int32 i = 0; i < NX; ++i)
	{
		FVector2D A = ToMap(FVector(VX(i), 0, 0)), B = ToMap(FVector(VX(i), YE, 0));
		if (ClipLine(A, B, X + In, Y + In, X + Size - In, Y + Size - In)) DrawLine(A.X, A.Y, B.X, B.Y, Road, Thick);
	}
	for (int32 j = 0; j < NY; ++j)
	{
		FVector2D A = ToMap(FVector(0, HY(j), 0)), B = ToMap(FVector(XE, HY(j), 0));
		if (ClipLine(A, B, X + In, Y + In, X + Size - In, Y + Size - In)) DrawLine(A.X, A.Y, B.X, B.Y, Road, Thick);
	}

	auto Blip = [&](const FVector& W, const FLinearColor& Col, float R, bool bClampEdge)
	{
		FVector2D M = ToMap(W);
		const bool bInside = M.X > X && M.X < X + Size && M.Y > Y && M.Y < Y + Size;
		if (!bInside)
		{
			if (!bClampEdge) return;
			M.X = FMath::Clamp(M.X, X + R, X + Size - R);
			M.Y = FMath::Clamp(M.Y, Y + R, Y + Size - R);
		}
		DrawRect(FLinearColor(0, 0, 0, 0.8f), M.X - R - 1.5f, M.Y - R - 1.5f, 2 * R + 3.f, 2 * R + 3.f);
		DrawRect(Col, M.X - R, M.Y - R, 2 * R, 2 * R);
	};

	const TArray<FSKShop>& Shops = City->GetShops();
	for (int32 k = 0; k < Shops.Num(); ++k)
	{
		const FSKShop& Sh = Shops[k];
		FLinearColor Col = Sh.Type == ESKShopType::Guns ? FLinearColor(0.9f, 0.2f, 0.2f) : FLinearColor(0.3f, 0.9f, 0.4f);
		if (Sh.Type == ESKShopType::Bank) Col = FLinearColor(0.3f, 0.6f, 1.f);
		if (Sh.Type == ESKShopType::Jeweler) Col = FLinearColor(1.f, 0.85f, 0.3f);
		Blip(Sh.Door, Col, 4.f, false);
	}
	if (GM->GetJobShop() >= 0 && Shops.IsValidIndex(GM->GetJobShop()))
	{
		const float Pulse = 6.f + 2.f * FMath::Sin(GM->GetPlayTime() * 6.f);
		Blip(Shops[GM->GetJobShop()].Door, FLinearColor(1.f, 0.9f, 0.f), Pulse, true);
	}
	Blip(City->GetHomeDoor(), FLinearColor::White, 5.f, true);
	{
		FString ObjText; FVector ObjAt;
		if (GM->GetObjective(ObjText, ObjAt))
		{
			const float Pulse2 = 5.f + 2.f * FMath::Sin(GM->GetPlayTime() * 6.f);
			Blip(ObjAt, FLinearColor(0.75f, 0.3f, 1.f), Pulse2, true);
		}
	}
	const bool bFlash = FMath::Fmod(GM->GetPlayTime(), 0.5f) < 0.25f;
	for (ASKCar* Cop : GM->GetPoliceCars())
	{
		if (Cop && Cop->GetMode() == ESKCarMode::Police) Blip(Cop->GetActorLocation(), bFlash ? FLinearColor(1, 0.1f, 0.1f) : FLinearColor(0.2f, 0.4f, 1.f), 4.f, false);
	}

	// Spelaren: en pil som pekar dit man är vänd
	const float MeYaw = FMath::DegreesToRadians(Me->GetActorRotation().Yaw - CamYaw - 90.f);
	const FVector2D Tip = C + FVector2D(FMath::Cos(MeYaw), FMath::Sin(MeYaw)) * 10.f;
	const FVector2D L = C + FVector2D(FMath::Cos(MeYaw + 2.5f), FMath::Sin(MeYaw + 2.5f)) * 7.f;
	const FVector2D R = C + FVector2D(FMath::Cos(MeYaw - 2.5f), FMath::Sin(MeYaw - 2.5f)) * 7.f;
	DrawLine(Tip.X, Tip.Y, L.X, L.Y, FLinearColor::White, 3.f);
	DrawLine(Tip.X, Tip.Y, R.X, R.Y, FLinearColor::White, 3.f);
	DrawLine(L.X, L.Y, R.X, R.Y, FLinearColor::White, 3.f);

	// Norr-markering
	const FVector2D N = ToMap(P + FVector(0, -11000.f, 0));
	DrawShadowText(TEXT("N"), FMath::Clamp(N.X, X + 8.f, X + Size - 8.f), FMath::Clamp(N.Y, Y + 4.f, Y + Size - 20.f) - 10.f, FLinearColor::White, 0.7f, true);
}

void ASKHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;
	ASKGameMode* GM = SKGetGameMode(this);
	ASKCity* City = SKGetCity(GetWorld());
	if (!GM) return;

	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float U = H / 1080.f;   // skala efter skärmhöjd

	// Uppe till höger: klocka, pengar, stjärnor
	if (City) DrawShadowText(City->GetClockText(), W - 40.f * U, 30.f * U, FLinearColor::White, 1.1f * U, false, true);
	DrawShadowText(FString::Printf(TEXT("%d kr"), GM->GetMoney()), W - 40.f * U, 70.f * U, FLinearColor(0.45f, 1.f, 0.5f), 1.6f * U, false, true);
	if (GM->GetLoot() > 0)
	{
		DrawShadowText(FString::Printf(TEXT("Väskan: %d kr"), GM->GetLoot()), W - 40.f * U, 125.f * U, FLinearColor(1.f, 0.85f, 0.3f), 1.0f * U, false, true);
	}
	const int32 Wanted = GM->GetWanted();
	const bool bBlink = GM->GetWantedFlash() > 3.f && FMath::Fmod(GM->GetPlayTime(), 0.6f) < 0.3f;
	for (int32 k = 0; k < 5; ++k)
	{
		const bool bOn = k < Wanted;
		const FLinearColor Col = bOn ? (bBlink ? FLinearColor(1, 1, 1, 0.5f) : FLinearColor(1.f, 0.85f, 0.2f)) : FLinearColor(1, 1, 1, 0.18f);
		DrawStar(W - (60.f + (4 - k) * 42.f) * U, 175.f * U, 15.f * U, Col);
	}

	// Uppdrag i Storkuppen
	{
		FString ObjText; FVector ObjAt;
		if (GM->GetObjective(ObjText, ObjAt))
		{
			DrawShadowText(ObjText, W * 0.5f, 40.f * U, FLinearColor(0.85f, 0.6f, 1.f), 1.1f * U, true);
			if (APawn* P0 = UGameplayStatics::GetPlayerPawn(this, 0))
			{
				DrawShadowText(FString::Printf(TEXT("%d m"), FMath::RoundToInt(FVector::Dist2D(P0->GetActorLocation(), ObjAt) / 100.f)), W * 0.5f, 75.f * U, FLinearColor(1, 1, 1, 0.8f), 0.8f * U, true);
			}
		}
	}

	// Karta nere till vänster
	DrawMinimap(40.f * U, H - 300.f * U, 260.f * U);

	// Hastighet och skador i bilen
	APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (ASKCar* Car = Cast<ASKCar>(Me))
	{
		DrawShadowText(FString::Printf(TEXT("%d"), FMath::RoundToInt(Car->GetSpeedKmh())), W - 70.f * U, H - 150.f * U, FLinearColor::White, 2.6f * U, false, true);
		DrawShadowText(TEXT("km/h"), W - 40.f * U, H - 90.f * U, FLinearColor(1, 1, 1, 0.8f), 0.9f * U, false, true);
		const float HP = FMath::Clamp(Car->GetHealth() / 100.f, 0.f, 1.f);
		DrawRect(FLinearColor(0, 0, 0, 0.5f), W - 240.f * U, H - 55.f * U, 200.f * U, 10.f * U);
		DrawRect(FLinearColor::LerpUsingHSV(FLinearColor(1, 0.15f, 0.1f), FLinearColor(0.3f, 0.9f, 0.3f), HP), W - 240.f * U, H - 55.f * U, 200.f * U * HP, 10.f * U);
	}
	else if (ASKPlayer* Pl = Cast<ASKPlayer>(Me))
	{
		const float HP = FMath::Clamp(Pl->GetHealth() / 100.f, 0.f, 1.f);
		DrawRect(FLinearColor(0, 0, 0, 0.5f), 40.f * U, H - 28.f * U, 260.f * U, 8.f * U);
		DrawRect(FLinearColor(0.3f, 0.9f, 0.3f), 40.f * U, H - 28.f * U, 260.f * U * HP, 8.f * U);
		// Vapenhjulet: sex fack runt mitten, det valda lyser
		if (Pl->IsWheelOpen())
		{
			const float CX = W * 0.5f, CY = H * 0.5f, R = 190.f * U, Box = 118.f * U;
			DrawRect(FLinearColor(0, 0, 0, 0.35f), 0, 0, W, H);
			static const TCHAR* Names[] = { TEXT("Händer"), TEXT("Pistol"), TEXT("Kulsprutepistol"), TEXT("Hagelgevär"), TEXT("Automatkarbin"), TEXT("Handgranat") };
			for (int32 k = 0; k < 6; ++k)
			{
				const float A = FMath::DegreesToRadians(k * 60.f);
				const float X = CX + FMath::Sin(A) * R, Y = CY - FMath::Cos(A) * R;
				const bool bSel = Pl->GetWheelSelection() == k;
				const bool bHave = Pl->HasSlot(k);
				DrawRect(bSel ? FLinearColor(1.f, 0.55f, 0.15f, 0.85f) : FLinearColor(0.05f, 0.05f, 0.07f, 0.8f), X - Box * 0.5f, Y - Box * 0.35f, Box, Box * 0.7f);
				FString Label = Names[k];
				if (k == 5) Label += FString::Printf(TEXT(" (%d)"), GM->GetGrenades());
				DrawShadowText(Label, X, Y - 10.f * U, bHave ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f), 0.75f * U, true);
				if (!bHave) DrawShadowText(TEXT("saknas"), X, Y + 12.f * U, FLinearColor(0.6f, 0.4f, 0.4f), 0.6f * U, true);
			}
			DrawShadowText(TEXT("Rör musen och släpp Tab"), CX, CY - 10.f * U, FLinearColor(1, 1, 1, 0.8f), 0.8f * U, true);
		}
		if (Pl->IsAiming())
		{
			const float CX = W * 0.5f, CY = H * 0.5f;
			DrawLine(CX - 12.f, CY, CX - 4.f, CY, FLinearColor::White, 2.f);
			DrawLine(CX + 4.f, CY, CX + 12.f, CY, FLinearColor::White, 2.f);
			DrawLine(CX, CY - 12.f, CX, CY - 4.f, FLinearColor::White, 2.f);
			DrawLine(CX, CY + 4.f, CX, CY + 12.f, FLinearColor::White, 2.f);
		}
	}

	// Rånet: väskan fylls
	const float Rob = GM->GetRobProgress();
	if (Rob >= 0.f)
	{
		const float BW = 420.f * U, BX = (W - BW) * 0.5f, BY = H * 0.62f;
		DrawShadowText(TEXT("Fyller väskan..."), W * 0.5f, BY - 40.f * U, FLinearColor::White, 1.f * U, true);
		DrawRect(FLinearColor(0, 0, 0, 0.6f), BX - 3.f, BY - 3.f, BW + 6.f, 22.f * U + 6.f);
		DrawRect(FLinearColor(1.f, 0.8f, 0.2f), BX, BY, BW * FMath::Clamp(Rob, 0.f, 1.f), 22.f * U);
	}

	// Tips nere i mitten
	if (!GM->GetHint().IsEmpty())
	{
		DrawShadowText(GM->GetHint(), W * 0.5f, H - 110.f * U, FLinearColor::White, 1.1f * U, true);
	}

	// Meddelanden uppe till vänster (som SMS)
	const float A = GM->GetToastAlpha();
	if (A > 0.f && !GM->GetToast().IsEmpty())
	{
		UFont* Font = GEngine->GetLargeFont();
		float TW = 0, TH = 0;
		GetTextSize(GM->GetToast(), TW, TH, Font, 0.95f * U);
		DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.72f * A), 30.f * U, 30.f * U, TW + 40.f * U, TH + 26.f * U);
		DrawRect(FLinearColor(1.f, 0.35f, 0.55f, A), 30.f * U, 30.f * U, 5.f * U, TH + 26.f * U);
		DrawText(GM->GetToast(), FLinearColor(1, 1, 1, A), 52.f * U, 43.f * U, Font, 0.95f * U);
	}

	// Kontroller de första sekunderna
	if (GM->GetPlayTime() < 30.f)
	{
		const float Fade = FMath::Clamp(30.f - GM->GetPlayTime(), 0.f, 1.f);
		const TCHAR* Lines[] = {
			TEXT("WASD  gå / kör"), TEXT("Shift  spring    Alt  gå lugnt"), TEXT("Mus  titta    V  kamera"),
			TEXT("E  bil / köpa    R (håll)  råna"), TEXT("Mellanslag  hoppa / handbroms"),
			TEXT("J  telefon: rånjobb"), TEXT("Q  pistol    Höger mus  sikta    Vänster mus  skjut") };
		float LY = 140.f * U;
		for (const TCHAR* L : Lines)
		{
			DrawShadowText(L, 40.f * U, LY, FLinearColor(1, 1, 1, 0.85f * Fade), 0.8f * U);
			LY += 30.f * U;
		}
	}
}
