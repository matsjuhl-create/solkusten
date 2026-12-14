#include "SKGunMesh.h"
#include "SKMat.h"
#include "ProceduralMeshComponent.h"

namespace
{
	// En del av vapnet med ett eget material
	struct FSec
	{
		TArray<FVector> V;
		TArray<int32> T;
		TArray<FVector> N;
		TArray<FVector2D> UV;

		// Triangeln läggs in åt båda hållen, så att den alltid syns utifrån
		void Tri(int32 A, int32 B, int32 C)
		{
			T.Add(A); T.Add(B); T.Add(C);
			T.Add(A); T.Add(C); T.Add(B);
		}
		int32 Vert(const FVector& P, const FVector& Nrm)
		{
			N.Add(Nrm);
			UV.Add(FVector2D(P.X + P.Y, P.Z) * 0.25f);
			return V.Add(P);
		}
	};

	float Area(const TArray<FVector2D>& P)
	{
		float A = 0.f;
		for (int32 i = 0; i < P.Num(); ++i)
		{
			const FVector2D& p = P[i];
			const FVector2D& q = P[(i + 1) % P.Num()];
			A += p.X * q.Y - q.X * p.Y;
		}
		return A * 0.5f;
	}

	bool InTri(const FVector2D& P, const FVector2D& A, const FVector2D& B, const FVector2D& C)
	{
		const float D1 = FVector2D::CrossProduct(B - A, P - A);
		const float D2 = FVector2D::CrossProduct(C - B, P - B);
		const float D3 = FVector2D::CrossProduct(A - C, P - C);
		return D1 >= 0.f && D2 >= 0.f && D3 >= 0.f;
	}

	// Delar upp en (moturs) polygon i trianglar med "öronklippning"
	void Triangulate(const TArray<FVector2D>& P, TArray<int32>& Out)
	{
		TArray<int32> Idx;
		for (int32 i = 0; i < P.Num(); ++i) Idx.Add(i);
		int32 Guard = 0;
		while (Idx.Num() > 3 && Guard++ < 1000)
		{
			bool bCut = false;
			for (int32 i = 0; i < Idx.Num(); ++i)
			{
				const int32 a = Idx[(i + Idx.Num() - 1) % Idx.Num()], b = Idx[i], c = Idx[(i + 1) % Idx.Num()];
				if (FVector2D::CrossProduct(P[b] - P[a], P[c] - P[b]) <= 0.f) continue;   // inte ett "öra"
				bool bInside = false;
				for (int32 k : Idx)
				{
					if (k == a || k == b || k == c) continue;
					if (InTri(P[k], P[a], P[b], P[c])) { bInside = true; break; }
				}
				if (bInside) continue;
				Out.Add(a); Out.Add(b); Out.Add(c);
				Idx.RemoveAt(i);
				bCut = true;
				break;
			}
			if (!bCut) break;
		}
		if (Idx.Num() == 3) { Out.Add(Idx[0]); Out.Add(Idx[1]); Out.Add(Idx[2]); }
	}

	// Sidoprofil (X, Z) som görs Y0..Y1 tjock
	void Extrude(FSec& S, TArray<FVector2D> P, float Y0, float Y1)
	{
		if (P.Num() < 3) return;
		if (Area(P) < 0.f) Algo::Reverse(P);
		TArray<int32> Tris;
		Triangulate(P, Tris);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const float Y = Side ? Y1 : Y0;
			const FVector Nrm(0, Side ? 1.f : -1.f, 0);
			const int32 Base = S.V.Num();
			for (const FVector2D& p : P) S.Vert(FVector(p.X, Y, p.Y), Nrm);
			for (int32 t = 0; t + 2 < Tris.Num(); t += 3) S.Tri(Base + Tris[t], Base + Tris[t + 1], Base + Tris[t + 2]);
		}
		for (int32 i = 0; i < P.Num(); ++i)
		{
			const FVector2D a = P[i], b = P[(i + 1) % P.Num()];
			const FVector2D E = (b - a).GetSafeNormal();
			const FVector Nrm(E.Y, 0.f, -E.X);   // utåt för en moturs polygon
			const int32 Base = S.V.Num();
			S.Vert(FVector(a.X, Y0, a.Y), Nrm);
			S.Vert(FVector(b.X, Y0, b.Y), Nrm);
			S.Vert(FVector(b.X, Y1, b.Y), Nrm);
			S.Vert(FVector(a.X, Y1, a.Y), Nrm);
			S.Tri(Base, Base + 1, Base + 2);
			S.Tri(Base, Base + 2, Base + 3);
		}
	}

	void Box(FSec& S, const FVector& Mn, const FVector& Mx)
	{
		Extrude(S, { FVector2D(Mn.X, Mn.Z), FVector2D(Mx.X, Mn.Z), FVector2D(Mx.X, Mx.Z), FVector2D(Mn.X, Mx.Z) }, Mn.Y, Mx.Y);
	}

	// Ett böjt band (t.ex. varbygeln) längs en mittlinje
	void Band(FSec& S, const TArray<FVector2D>& Line, float Thick, float HalfW)
	{
		TArray<FVector2D> L, R;
		for (int32 i = 0; i < Line.Num(); ++i)
		{
			const FVector2D Prev = Line[FMath::Max(0, i - 1)], Next = Line[FMath::Min(Line.Num() - 1, i + 1)];
			const FVector2D Dir = (Next - Prev).GetSafeNormal();
			const FVector2D Nrm(-Dir.Y, Dir.X);
			L.Add(Line[i] + Nrm * Thick * 0.5f);
			R.Add(Line[i] - Nrm * Thick * 0.5f);
		}
		// Varje bit för sig blir enklast och helt säkert konvext
		for (int32 i = 0; i + 1 < Line.Num(); ++i)
		{
			Extrude(S, { R[i], R[i + 1], L[i + 1], L[i] }, -HalfW, HalfW);
		}
	}

	void Commit(UProceduralMeshComponent* C, int32 Index, FSec& S, UMaterialInterface* M)
	{
		if (S.V.Num() == 0) return;
		C->CreateMeshSection_LinearColor(Index, S.V, S.T, S.N, S.UV, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		C->SetMaterial(Index, M);
	}
}

SKGun::FPistolInfo SKGun::BuildPistol(UProceduralMeshComponent* Frame, UProceduralMeshComponent* Slide, int32 Kind)
{
	FPistolInfo Info;
	if (!Frame || !Slide) return Info;
	Frame->ClearAllMeshSections();
	Slide->ClearAllMeshSections();

	// Mått per modell
	const float Front = Kind == 3 ? 13.5f : (Kind == 2 ? 12.5f : 11.f);   // mantelns framkant
	const float Rear = Kind == 3 ? -7.2f : -6.6f;                            // mantelns bakkant
	const float Top = Kind == 3 ? 4.9f : 4.5f;                               // mantelns ovansida
	const float Bot = 1.6f;                                                  // mellan mantel och ram
	const float SW = Kind == 3 ? 1.45f : 1.27f;                              // halva mantelbredden
	const float GW = Kind == 3 ? 1.6f : 1.5f;                                // halva greppbredden
	const float GripLen = Kind == 1 ? 8.0f : 9.0f;                           // hur långt greppet går ner
	const float Ang = FMath::DegreesToRadians(Kind == 3 ? 16.f : 21.f);      // greppvinkel
	const float Tan = FMath::Tan(Ang);
	Info.MuzzleX = Front + 0.3f;
	Info.BoreZ = (Bot + Top) * 0.5f + 0.2f;
	Info.Grip = FVector(-5.15f - GripLen * 0.45f * Tan, 0.f, -GripLen * 0.45f);

	// Material
	const FLinearColor SlideCol = Kind == 3 ? FLinearColor(0.55f, 0.55f, 0.57f) : FLinearColor(0.035f, 0.036f, 0.04f);
	const FLinearColor FrameCol = Kind == 2 ? FLinearColor(0.32f, 0.25f, 0.16f) : FLinearColor(0.028f, 0.028f, 0.03f);
	UMaterialInterface* MSlide = SKMat::Surface(Slide, SlideCol, Kind == 3 ? 1.f : 0.55f, Kind == 3 ? 0.28f : 0.38f);
	UMaterialInterface* MDark = SKMat::Surface(Slide, FLinearColor(0.015f, 0.015f, 0.017f), 0.4f, 0.5f);
	UMaterialInterface* MSteel = SKMat::Surface(Slide, FLinearColor(0.22f, 0.22f, 0.23f), 1.f, 0.22f);
	UMaterialInterface* MFrame = SKMat::Surface(Frame, FrameCol, 0.f, 0.78f);
	UMaterialInterface* MBlack = SKMat::Surface(Frame, FLinearColor(0.02f, 0.02f, 0.022f), 0.f, 0.6f);
	UMaterialInterface* MDot = SKMat::Glow(Slide, FLinearColor(0.9f, 1.f, 0.85f), 1.5f);

	// ---------------- Mantel (rör sig bakåt när man skjuter)
	FSec SSlide, SSerr, SSteel, SDot;
	Extrude(SSlide, {
		FVector2D(Rear, Bot), FVector2D(Front, Bot), FVector2D(Front, Top - 0.7f), FVector2D(Front - 0.7f, Top),
		FVector2D(Rear + 0.4f, Top), FVector2D(Rear, Top - 0.5f) }, -SW, SW);
	// Avfasad ovankant (mantelns "axlar")
	Extrude(SSlide, { FVector2D(Rear + 0.4f, Top), FVector2D(Front - 0.7f, Top), FVector2D(Front - 0.9f, Top + 0.25f), FVector2D(Rear + 0.6f, Top + 0.25f) }, -SW + 0.35f, SW - 0.35f);
	// Greppräfflor bak på manteln, och fram på de större modellerna
	for (int32 k = 0; k < 8; ++k)
	{
		const float X = Rear + 0.5f + k * 0.42f;
		Box(SSerr, FVector(X, -SW - 0.04f, Bot + 0.6f), FVector(X + 0.18f, SW + 0.04f, Top - 0.5f));
	}
	if (Kind >= 2)
	{
		for (int32 k = 0; k < 6; ++k)
		{
			const float X = Front - 4.2f + k * 0.42f;
			Box(SSerr, FVector(X, -SW - 0.04f, Bot + 0.6f), FVector(X + 0.18f, SW + 0.04f, Top - 0.6f));
		}
	}
	// Utkastarport med pipans överdel (ljusare stål) på höger sida
	Box(SSteel, FVector(0.6f, -0.2f, Top - 0.3f), FVector(5.0f, SW - 0.15f, Top + 0.02f));
	Box(SDot, FVector(0.6f, SW - 0.15f, Top - 0.9f), FVector(4.4f, SW + 0.02f, Top - 0.3f));   // portens öppning (mörk)
	// Pipans mynning och lopp
	Box(SSteel, FVector(Front - 0.1f, -0.55f, Info.BoreZ - 0.55f), FVector(Front + 0.15f, 0.55f, Info.BoreZ + 0.55f));
	Box(SDot, FVector(Front + 0.15f, -0.3f, Info.BoreZ - 0.3f), FVector(Front + 0.2f, 0.3f, Info.BoreZ + 0.3f));
	// Sikten: bakre med skåra, främre med prick
	Box(SSerr, FVector(Rear + 0.6f, -0.8f, Top), FVector(Rear + 1.4f, -0.18f, Top + 0.62f));
	Box(SSerr, FVector(Rear + 0.6f, 0.18f, Top), FVector(Rear + 1.4f, 0.8f, Top + 0.62f));
	Box(SSerr, FVector(Front - 1.5f, -0.22f, Top), FVector(Front - 0.9f, 0.22f, Top + 0.55f));
	FSec SDots;
	Box(SDots, FVector(Rear + 0.55f, -0.62f, Top + 0.25f), FVector(Rear + 0.6f, -0.35f, Top + 0.45f));
	Box(SDots, FVector(Rear + 0.55f, 0.35f, Top + 0.25f), FVector(Rear + 0.6f, 0.62f, Top + 0.45f));
	Box(SDots, FVector(Front - 1.55f, -0.12f, Top + 0.28f), FVector(Front - 1.5f, 0.12f, Top + 0.48f));

	Commit(Slide, 0, SSlide, MSlide);
	Commit(Slide, 1, SSerr, MDark);
	Commit(Slide, 2, SSteel, MSteel);
	Commit(Slide, 3, SDot, MBlack);
	Commit(Slide, 4, SDots, MDot);

	// ---------------- Ram med grepp
	FSec SFrame, SParts;
	const float DustFront = Front - 1.0f;
	const float GripTopFront = -2.3f;
	const float BotZ = -GripLen;
	const FVector2D FrontBot(GripTopFront - GripLen * Tan, BotZ);
	const FVector2D BackTop(-8.0f, -0.3f);
	const FVector2D BackBot(BackTop.X - (GripLen - 0.3f) * Tan, BotZ + 0.3f);
	TArray<FVector2D> F = {
		FVector2D(Rear + 0.2f, Bot), FVector2D(DustFront, Bot),                 // under manteln
		FVector2D(DustFront, 0.6f), FVector2D(DustFront - 0.5f, 0.15f),        // framkant med "tillbehörsskena"
		FVector2D(2.5f, 0.15f), FVector2D(2.2f, -0.1f),                        // fram till varbygeln
		FVector2D(GripTopFront, -0.1f) };
	F.Append({ FrontBot, BackBot, BackTop,                                     // greppets botten och rygg
		FVector2D(-8.7f, 0.5f), FVector2D(-8.4f, 1.1f),                         // bävertass (skyddar handen)
		FVector2D(Rear + 0.2f, 1.2f) });
	Extrude(SFrame, F, -GW, GW);
	// Skenan under pipan
	for (int32 k = 0; k < 3; ++k)
	{
		const float X = DustFront - 1.0f - k * 1.0f;
		Box(SParts, FVector(X - 0.35f, -GW + 0.2f, 0.0f), FVector(X, GW - 0.2f, 0.2f));
	}
	// Varbygel
	Band(SParts, { FVector2D(2.45f, 0.1f), FVector2D(2.3f, -1.6f), FVector2D(1.7f, -2.45f), FVector2D(0.5f, -2.7f),
		FVector2D(-1.2f, -2.55f), FVector2D(GripTopFront - 0.9f * Tan - 0.2f, -1.4f) }, 0.55f, 0.75f);
	// Avtryckare
	Extrude(SParts, { FVector2D(0.9f, 0.0f), FVector2D(1.1f, -0.9f), FVector2D(0.8f, -1.8f), FVector2D(0.35f, -1.8f),
		FVector2D(0.55f, -0.9f), FVector2D(0.3f, 0.0f) }, -0.32f, 0.32f);
	// Magasinsspärr, slidestopp och isärtagningsspak
	Box(SParts, FVector(-1.9f, -GW - 0.15f, -1.0f), FVector(-1.1f, -GW + 0.1f, -0.2f));
	Box(SParts, FVector(-4.2f, -GW - 0.12f, 0.9f), FVector(-2.0f, -GW + 0.1f, 1.4f));
	Box(SParts, FVector(1.0f, -GW - 0.1f, 0.6f), FVector(1.9f, GW + 0.1f, 1.0f));
	// Hane (bara Tung)
	if (Kind == 3)
	{
		Extrude(SParts, { FVector2D(Rear - 0.2f, 1.9f), FVector2D(Rear + 0.3f, 2.0f), FVector2D(Rear - 0.6f, 3.6f), FVector2D(Rear - 1.1f, 3.4f) }, -0.4f, 0.4f);
	}
	// Magasinets bottenplatta
	FSec SMag;
	Extrude(SMag, { FVector2D(FrontBot.X + 0.2f, BotZ), FVector2D(BackBot.X - 0.1f, BotZ),
		FVector2D(BackBot.X - 0.3f, BotZ - 0.8f), FVector2D(FrontBot.X + 0.05f, BotZ - 0.8f) }, -GW - 0.1f, GW + 0.1f);
	// Greppytan: små rutor som känns som "stippling"
	FSec SStip;
	for (int32 r = 0; r < 4; ++r)
	{
		for (int32 c = 0; c < 3; ++c)
		{
			const float Z = -1.6f - r * (GripLen - 2.2f) / 4.f;
			const float X = -5.15f + 1.75f - c * 1.25f - (-Z + 0.55f) * Tan;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const float Y0 = Side ? GW : -GW - 0.05f;
				Box(SStip, FVector(X - 0.7f, Y0, Z - 1.1f), FVector(X, Y0 + 0.05f, Z));
			}
		}
	}

	Commit(Frame, 0, SFrame, MFrame);
	Commit(Frame, 1, SParts, MBlack);
	Commit(Frame, 2, SMag, MBlack);
	Commit(Frame, 3, SStip, SKMat::Surface(Frame, FrameCol * 0.7f, 0.f, 0.95f));
	return Info;
}
