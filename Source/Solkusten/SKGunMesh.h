// SKGunMesh: bygger riktiga 3D-pistoler av profiler (sidovyer) som "extruderas" till rätt tjocklek,
// precis som en vapentillverkare fräser ut delarna. Mantel (slide), ram med vinklat grepp, varbygel,
// avtryckare, sikten, greppräfflor, utkastarport, pipa och magasin.
//
// Koordinater i cm: X = framåt längs pipan, Z = upp, Y = åt sidan. Greppets mitt ligger runt (-6, 0, -3.5).
#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

namespace SKGun
{
	struct FPistolInfo
	{
		float MuzzleX = 11.f;   // var pipan slutar (för mynningsflamman)
		float BoreZ = 3.0f;     // pipans höjd
		FVector Grip = FVector(-6.f, 0.f, -3.5f);   // var handen håller
	};

	// Kind: 1 = Pistol 19 (kompakt, plastram), 2 = Standard (fullstor, sandfärgad ram), 3 = Tung (stor, rostfri mantel, hane)
	SOLKUSTEN_API FPistolInfo BuildPistol(UProceduralMeshComponent* Frame, UProceduralMeshComponent* Slide, int32 Kind);
}
