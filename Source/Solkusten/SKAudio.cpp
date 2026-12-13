#include "SKAudio.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/Package.h"

USoundBase* SKAudio::Get(const TCHAR* Name)
{
	static TMap<FString, TWeakObjectPtr<USoundBase>> Cache;
	const FString Key(Name);
	if (TWeakObjectPtr<USoundBase>* Found = Cache.Find(Key))
	{
		if (Found->IsValid()) return Found->Get();
	}
	const FString Path = FString::Printf(TEXT("/Game/Solkusten/Audio/%s.%s"), Name, Name);
	USoundBase* S = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	Cache.Add(Key, S);
	return S;
}

USoundAttenuation* SKAudio::Falloff(float Radius)
{
	static TMap<int32, TWeakObjectPtr<USoundAttenuation>> Cache;
	const int32 Key = FMath::RoundToInt(Radius);
	if (TWeakObjectPtr<USoundAttenuation>* Found = Cache.Find(Key))
	{
		if (Found->IsValid()) return Found->Get();
	}
	USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage());
	A->AddToRoot();
	A->Attenuation.bAttenuate = true;
	A->Attenuation.bSpatialize = true;
	A->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	A->Attenuation.AttenuationShapeExtents = FVector(Radius * 0.08f, 0.f, 0.f);
	A->Attenuation.FalloffDistance = Radius;
	Cache.Add(Key, A);
	return A;
}

void SKAudio::PlayAt(const UObject* Ctx, const TCHAR* Name, const FVector& At, float Volume, float Pitch, float Radius)
{
	if (USoundBase* S = Get(Name))
	{
		UGameplayStatics::PlaySoundAtLocation(Ctx, S, At, FRotator::ZeroRotator, Volume, Pitch, 0.f, Falloff(Radius));
	}
}

void SKAudio::Play2D(const UObject* Ctx, const TCHAR* Name, float Volume, float Pitch)
{
	if (USoundBase* S = Get(Name))
	{
		UGameplayStatics::PlaySound2D(Ctx, S, Volume, Pitch);
	}
}

UAudioComponent* SKAudio::MakeLoop(UObject* Owner, USceneComponent* AttachTo, const TCHAR* Name, float Radius)
{
	USoundBase* S = Get(Name);
	if (!S || !AttachTo) return nullptr;
	UAudioComponent* A = NewObject<UAudioComponent>(Owner);
	A->SetupAttachment(AttachTo);
	A->SetSound(S);
	A->bAutoActivate = false;
	A->AttenuationSettings = Falloff(Radius);
	A->RegisterComponent();
	return A;
}
