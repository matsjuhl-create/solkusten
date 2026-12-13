// Ljud: hämtar ljuden som init_unreal.py importerar till /Game/Solkusten/Audio.
#pragma once

#include "CoreMinimal.h"

class USoundBase;
class USoundAttenuation;
class UAudioComponent;
class USceneComponent;

namespace SKAudio
{
	SOLKUSTEN_API USoundBase* Get(const TCHAR* Name);
	SOLKUSTEN_API USoundAttenuation* Falloff(float Radius);
	SOLKUSTEN_API void PlayAt(const UObject* Ctx, const TCHAR* Name, const FVector& At, float Volume = 1.f, float Pitch = 1.f, float Radius = 4000.f);
	SOLKUSTEN_API void Play2D(const UObject* Ctx, const TCHAR* Name, float Volume = 1.f, float Pitch = 1.f);
	// Ett loopande ljud som sitter fast på en komponent (t.ex. motor eller siren). Startar inte förrän man anropar Play().
	SOLKUSTEN_API UAudioComponent* MakeLoop(UObject* Owner, USceneComponent* AttachTo, const TCHAR* Name, float Radius);
}
