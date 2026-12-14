#include "SKCrowd.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SKMat.h"

DEFINE_LOG_CATEGORY_STATIC(LogSKCrowd, Log, All);

namespace
{
	// Sätter alla "slumpa"-flaggor och frön som personens blueprint har, även inne i strukturer
	void RandomizeProps(UStruct* Type, void* Data, FRandomStream& R, int32 Depth)
	{
		if (!Type || !Data || Depth > 3) return;
		for (TFieldIterator<FProperty> It(Type); It; ++It)
		{
			FProperty* P = *It;
			const FString Name = P->GetName();
			void* V = P->ContainerPtrToValuePtr<void>(Data);
			if (FBoolProperty* B = CastField<FBoolProperty>(P))
			{
				if (Name.Contains(TEXT("Random"))) B->SetPropertyValue(V, true);
			}
			else if (FIntProperty* I = CastField<FIntProperty>(P))
			{
				if (Name.Contains(TEXT("Seed"))) I->SetPropertyValue(V, R.RandRange(1, 1000000));
			}
			else if (FStructProperty* S = CastField<FStructProperty>(P))
			{
				RandomizeProps(S->Struct, V, R, Depth + 1);
			}
		}
	}
}

namespace
{
	// City Sample-kropparna heter t.ex. m_med_nrw_body (man) och f_med_nrw_body (kvinna)
	bool LooksMale(AActor* A, FString& Names)
	{
		bool bMale = false, bFemale = false;
		TArray<USkeletalMeshComponent*> Comps;
		A->GetComponents(Comps);
		for (USkeletalMeshComponent* S : Comps)
		{
			USkinnedAsset* Asset = S->GetSkinnedAsset();
			if (!Asset) continue;
			const FString N = Asset->GetName().ToLower();
			Names += N + TEXT(" ");
			if (N.StartsWith(TEXT("m_")) || N.Contains(TEXT("_m_")) || (N.Contains(TEXT("male_")) && !N.Contains(TEXT("female")))) bMale = true;
			if (N.StartsWith(TEXT("f_")) || N.Contains(TEXT("_f_")) || N.Contains(TEXT("female"))) bFemale = true;
		}
		return bMale && !bFemale;
	}
}

AActor* SKCrowd::Dress(ACharacter* Character, int32 Seed, bool bWantMale)
{
	if (!Character || !Character->GetWorld()) return nullptr;
	static TWeakObjectPtr<UClass> Cached;
	if (!Cached.IsValid())
	{
		Cached = LoadClass<AActor>(nullptr, TEXT("/Game/CitySampleCrowd/Blueprints/BP_CrowdCharacter.BP_CrowdCharacter_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	UClass* Cls = Cached.Get();
	if (!Cls) return nullptr;

	USkeletalMeshComponent* Body = Character->GetMesh();
	AActor* A = Character->GetWorld()->SpawnActorDeferred<AActor>(Cls, Body->GetComponentTransform(), Character, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!A) return nullptr;
	FRandomStream R(Seed);
	RandomizeProps(Cls, A, R, 0);
	A->FinishSpawning(Body->GetComponentTransform());

	// Spelaren ska vara en kille: prova igen tills det blir en man (högst 12 försök)
	if (bWantMale)
	{
		// Skriv ut personens inställningar i loggen (för att kunna välja utseende senare)
		static bool bDumped = false;
		if (!bDumped)
		{
			bDumped = true;
			for (TFieldIterator<FProperty> It(Cls); It; ++It)
			{
				FString Val;
				It->ExportTextItem_Direct(Val, It->ContainerPtrToValuePtr<void>(A), nullptr, nullptr, PPF_None);
				UE_LOG(LogSKCrowd, Log, TEXT("Egenskap %s (%s) = %s"), *It->GetName(), *It->GetCPPType(), *Val.Left(300));
			}
		}
		for (int32 Try = 0; Try < 12; ++Try)
		{
			FString Names;
			const bool bOk = LooksMale(A, Names);
			UE_LOG(LogSKCrowd, Log, TEXT("Försök %d: %s -> %s"), Try, *Names, bOk ? TEXT("man") : TEXT("inte man"));
			if (bOk) break;
			A->Destroy();
			A = Character->GetWorld()->SpawnActorDeferred<AActor>(Cls, Body->GetComponentTransform(), Character, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!A) return nullptr;
			RandomizeProps(Cls, A, R, 0);
			A->FinishSpawning(Body->GetComponentTransform());
		}
	}

	A->SetActorEnableCollision(false);
	A->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	TArray<USkeletalMeshComponent*> Comps;
	A->GetComponents(Comps);
	for (USkeletalMeshComponent* S : Comps)
	{
		S->SetLeaderPoseComponent(Body);
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	// Den gamla figuren syns inte men fortsätter att animeras
	Body->SetVisibility(false, false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	return A;
}

AActor* SKCrowd::DressMesh(USkeletalMeshComponent* Body, AActor* Owner, int32 Seed)
{
	if (!Body || !Body->GetWorld()) return nullptr;
	UClass* Cls = LoadClass<AActor>(nullptr, TEXT("/Game/CitySampleCrowd/Blueprints/BP_CrowdCharacter.BP_CrowdCharacter_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Cls) return nullptr;
	AActor* A = Body->GetWorld()->SpawnActorDeferred<AActor>(Cls, Body->GetComponentTransform(), Owner, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!A) return nullptr;
	FRandomStream R(Seed);
	RandomizeProps(Cls, A, R, 0);
	A->FinishSpawning(Body->GetComponentTransform());
	A->SetActorEnableCollision(false);
	A->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	TArray<USkeletalMeshComponent*> Comps;
	A->GetComponents(Comps);
	for (USkeletalMeshComponent* S : Comps)
	{
		S->SetLeaderPoseComponent(Body);
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Body->SetVisibility(false, false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	return A;
}

// ---------------------------------------------------------------- Kaj

namespace
{
	void SetNumberProp(AActor* A, const TCHAR* Name, int32 Value)
	{
		FProperty* P = A->GetClass()->FindPropertyByName(FName(Name));
		if (!P) { UE_LOG(LogSKCrowd, Warning, TEXT("Kaj: egenskapen %s finns inte"), Name); return; }
		void* V = P->ContainerPtrToValuePtr<void>(A);
		if (FIntProperty* I = CastField<FIntProperty>(P)) I->SetPropertyValue(V, Value);
		else if (FByteProperty* B = CastField<FByteProperty>(P)) B->SetPropertyValue(V, (uint8)Value);
		else if (FEnumProperty* E = CastField<FEnumProperty>(P)) E->GetUnderlyingProperty()->SetIntPropertyValue(V, (int64)Value);
		else if (FBoolProperty* Bo = CastField<FBoolProperty>(P)) Bo->SetPropertyValue(V, Value != 0);
	}
}

AActor* SKCrowd::DressKaj(ACharacter* Character)
{
	if (!Character || !Character->GetWorld()) return nullptr;
	UClass* Cls = LoadClass<AActor>(nullptr, TEXT("/Game/CitySampleCrowd/Blueprints/BP_CrowdCharacter.BP_CrowdCharacter_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Cls) return nullptr;
	USkeletalMeshComponent* Body = Character->GetMesh();
	AActor* A = Character->GetWorld()->SpawnActorDeferred<AActor>(Cls, Body->GetComponentTransform(), Character, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!A) return nullptr;
	// Kajs utseende: man, normal kroppsbyggnad, kort hår, ingen mustasch
	SetNumberProp(A, TEXT("RandomOptions"), 0);
	SetNumberProp(A, TEXT("Skeleton"), 0);
	SetNumberProp(A, TEXT("Body Shape"), 0);
	SetNumberProp(A, TEXT("HeadIndex"), 3);
	SetNumberProp(A, TEXT("SkinTextureIndex"), 2);
	SetNumberProp(A, TEXT("SkinTextureModifierIndex"), 0);
	SetNumberProp(A, TEXT("HairIndex"), 0);
	SetNumberProp(A, TEXT("EyebrowsIndex"), 1);
	SetNumberProp(A, TEXT("MustacheIndex"), 0);
	SetNumberProp(A, TEXT("BeardIndex"), 0);
	SetNumberProp(A, TEXT("HairColorIndex"), 1);
	SetNumberProp(A, TEXT("OutfitIndex"), 0);
	SetNumberProp(A, TEXT("AccessoryIndex"), 0);
	SetNumberProp(A, TEXT("ScaleFactorIndex"), 1);
	A->FinishSpawning(Body->GetComponentTransform());
	FString Names;
	const bool bMale = LooksMale(A, Names);
	UE_LOG(LogSKCrowd, Log, TEXT("Kaj: %s -> %s"), *Names, bMale ? TEXT("man") : TEXT("INTE man"));
	if (!bMale)
	{
		A->Destroy();
		return Dress(Character, 24072, true);
	}
	A->SetActorEnableCollision(false);
	A->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	TArray<USkeletalMeshComponent*> Comps;
	A->GetComponents(Comps);
	for (USkeletalMeshComponent* S : Comps)
	{
		S->SetLeaderPoseComponent(Body);
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Body->SetVisibility(false, false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	return A;
}

// ---------------------------------------------------------------- kläder

namespace
{
	FVector RefBonePos(const FReferenceSkeleton& Ref, const TCHAR* Bone, bool& bOk)
	{
		int32 Idx = Ref.FindBoneIndex(FName(Bone));
		if (Idx == INDEX_NONE) { bOk = false; return FVector::ZeroVector; }
		const TArray<FTransform>& Pose = Ref.GetRefBonePose();
		FTransform T = Pose[Idx];
		int32 Parent = Ref.GetParentIndex(Idx);
		while (Parent != INDEX_NONE)
		{
			T = T * Pose[Parent];
			Parent = Ref.GetParentIndex(Parent);
		}
		return T.GetLocation();
	}

	bool IsClothingMesh(const FString& N)
	{
		static const TCHAR* Keys[] = { TEXT("buttondown"), TEXT("buttonopen"), TEXT("crewneck"), TEXT("turtleneck"), TEXT("blazer"),
			TEXT("jeans"), TEXT("slacks"), TEXT("suit"), TEXT("vest"), TEXT("_tie"), TEXT("shirt"), TEXT("_top"), TEXT("_btm"),
			TEXT("longsleeve"), TEXT("tee"), TEXT("skirt"), TEXT("dress"), TEXT("hoodie"), TEXT("jacket"), TEXT("coat"), TEXT("sweater") };
		for (const TCHAR* K : Keys) if (N.Contains(K)) return true;
		return false;
	}
}

void SKCrowd::ApplyOutfit(AActor* Look, const FSKOutfit& O, USkinnedMeshComponent* Leader, const FLinearColor& Skin)
{
	if (!Look) return;
	UMaterialInterface* ClothMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Solkusten/Materials/M_SK_Cloth5.M_SK_Cloth5"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!ClothMat) return;

	TArray<USkeletalMeshComponent*> Comps;
	Look->GetComponents(Comps);
	USkeletalMeshComponent* BodyComp = nullptr;
	USkeletalMeshComponent* Shell = nullptr;
	for (USkeletalMeshComponent* C : Comps)
	{
		if (C->ComponentHasTag(TEXT("SKClothes"))) { Shell = C; continue; }
		USkinnedAsset* Asset = C->GetSkinnedAsset();
		if (!Asset) continue;
		const FString N = Asset->GetName().ToLower();
		if (N.EndsWith(TEXT("_body")) || N.Contains(TEXT("_body_"))) BodyComp = C;
		else if (IsClothingMesh(N)) C->SetVisibility(false);   // gamla kläderna av
	}
	if (!BodyComp) return;
	// En hel kropp att sätta kläderna på (City Sample-personerna har bara händer under sina kläder)
	// Kajs manliga kropp (gjord i MetaHuman Creator), annars mallkroppen
	USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Solkusten/Characters/KajGeo/MH_Kaj_Body.MH_Kaj_Body"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!SK) SK = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Solkusten/Characters/SKM_KajBody.SKM_KajBody"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!SK) SK = LoadObject<USkeletalMesh>(nullptr, TEXT("/MetaHumanCharacter/Body/IdentityTemplate/SKM_Body.SKM_Body"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!SK)
	{
		UE_LOG(LogSKCrowd, Warning, TEXT("Kläder: hittar ingen hel kropp"));
		return;
	}

	if (!Shell)
	{
		Shell = NewObject<USkeletalMeshComponent>(Look);
		Shell->ComponentTags.Add(TEXT("SKClothes"));
		Shell->SetupAttachment(BodyComp);
		Shell->SetSkinnedAssetAndUpdate(SK);
		Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shell->RegisterComponent();
		Shell->SetLeaderPoseComponent(Leader ? Leader : BodyComp->LeaderPoseComponent.Get());
	}

	// Var kroppens leder sitter i viloställningen: där börjar ärmar, midja och byxben
	const FReferenceSkeleton& Ref = SK->GetRefSkeleton();
	bool bOk = true;
	const FVector SL = RefBonePos(Ref, TEXT("upperarm_l"), bOk), SR = RefBonePos(Ref, TEXT("upperarm_r"), bOk);
	const FVector EL = RefBonePos(Ref, TEXT("lowerarm_l"), bOk), ER = RefBonePos(Ref, TEXT("lowerarm_r"), bOk);
	const FVector WL = RefBonePos(Ref, TEXT("hand_l"), bOk), WR = RefBonePos(Ref, TEXT("hand_r"), bOk);
	const FVector Spine = RefBonePos(Ref, TEXT("spine_01"), bOk);
	const FVector Neck = RefBonePos(Ref, TEXT("neck_01"), bOk);
	const FVector Knee = RefBonePos(Ref, TEXT("calf_l"), bOk);
	const FVector Foot = RefBonePos(Ref, TEXT("foot_l"), bOk);
	bool bBall = true;
	const FVector Ball = RefBonePos(Ref, TEXT("ball_l"), bBall);
	if (!bOk)
	{
		UE_LOG(LogSKCrowd, Warning, TEXT("Kläder: hittade inte alla ben i %s"), *SK->GetName());
		return;
	}
	FVector Front = bBall ? (Ball - Foot) : FVector(0, 1, 0);
	Front.Z = 0.f;
	Front = Front.GetSafeNormal();
	UE_LOG(LogSKCrowd, Log, TEXT("Kläder %s: axel %s armbåge %s midja %.1f hals %.1f knä %.1f fram %s"),
		*O.Name, *SL.ToString(), *EL.ToString(), Spine.Z, Neck.Z, Knee.Z, *Front.ToString());

	auto V = [](const FVector& P) { return FLinearColor(P.X, P.Y, P.Z, 0.f); };
	for (int32 i = 0; i < Shell->GetNumMaterials(); ++i)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(ClothMat, Shell);
		M->SetVectorParameterValue(TEXT("SL"), V(SL));
		M->SetVectorParameterValue(TEXT("SR"), V(SR));
		M->SetVectorParameterValue(TEXT("EL"), V(EL));
		M->SetVectorParameterValue(TEXT("ER"), V(ER));
		M->SetVectorParameterValue(TEXT("WL"), V(WL));
		M->SetVectorParameterValue(TEXT("WR"), V(WR));
		M->SetVectorParameterValue(TEXT("Front"), V(Front));
		M->SetVectorParameterValue(TEXT("NeckPos"), V(Neck));
		M->SetVectorParameterValue(TEXT("Levels"), FLinearColor(Spine.Z + 2.f, Neck.Z, Knee.Z, 0.f));
		M->SetVectorParameterValue(TEXT("Levels2"), FLinearColor(Foot.Z, 0.7f, 0.f, 0.f));
		M->SetVectorParameterValue(TEXT("Style"), FLinearColor(O.Sleeve, O.PantsLen, (float)O.Pattern, 0.f));
		M->SetVectorParameterValue(TEXT("ShirtCol"), O.Shirt);
		M->SetVectorParameterValue(TEXT("Shirt2Col"), O.Shirt2);
		M->SetVectorParameterValue(TEXT("PantsCol"), O.Pants);
		M->SetVectorParameterValue(TEXT("SkinCol"), Skin);
		Shell->SetMaterial(i, M);
	}

	// Polismössa
	TArray<UStaticMeshComponent*> Statics;
	Look->GetComponents(Statics);
	for (UStaticMeshComponent* S : Statics)
	{
		if (S->ComponentHasTag(TEXT("SKCap"))) S->DestroyComponent();
	}
	if (O.bPoliceCap && Leader)
	{
		UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		const FVector Head = Leader->GetSocketLocation(TEXT("head"));
		const FRotator Yaw(0.f, Look->GetActorRotation().Yaw + 90.f, 0.f);   // personens framåt (figuren är vriden -90)
		const FVector Fwd = Yaw.Vector();
		struct FCapPart { UStaticMesh* Mesh; FVector Off; FVector Scale; FLinearColor Col; };
		const FCapPart Parts[] = {
			{ Cyl, FVector(0, 0, 15.f), FVector(0.21f, 0.21f, 0.09f), FLinearColor(0.02f, 0.03f, 0.07f) },     // mössans kulle
			{ Cyl, FVector(0, 0, 19.5f), FVector(0.24f, 0.24f, 0.02f), FLinearColor(0.02f, 0.03f, 0.07f) },    // platt topp
			{ Cube, Fwd * 11.f + FVector(0, 0, 12.f), FVector(0.1f, 0.18f, 0.01f), FLinearColor(0.01f, 0.01f, 0.01f) }, // skärm
			{ Cube, Fwd * 10.5f + FVector(0, 0, 16.f), FVector(0.01f, 0.05f, 0.04f), FLinearColor(0.8f, 0.65f, 0.2f) }, // märke
		};
		for (const FCapPart& P : Parts)
		{
			if (!P.Mesh) continue;
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Look);
			C->ComponentTags.Add(TEXT("SKCap"));
			C->SetStaticMesh(P.Mesh);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetMaterial(0, SKMat::Surface(C, P.Col, P.Col.R > 0.5f ? 1.f : 0.f, 0.5f));
			C->RegisterComponent();
			C->SetWorldLocationAndRotation(Head + P.Off, Yaw);
			C->SetWorldScale3D(P.Scale);
			C->AttachToComponent(Leader, FAttachmentTransformRules::KeepWorldTransform, TEXT("head"));
		}
	}
}

const TArray<FSKOutfit>& SKCrowd::Wardrobe()
{
	static TArray<FSKOutfit> W;
	if (W.Num() == 0)
	{
		auto C = [](uint32 Hex) { return FLinearColor(FColor((Hex >> 16) & 255, (Hex >> 8) & 255, Hex & 255)); };
		auto Add = [&](const TCHAR* N, uint32 S, uint32 S2, uint32 P, float Sl, float PL, int32 Pat)
		{
			FSKOutfit O; O.Name = N; O.Shirt = C(S); O.Shirt2 = C(S2); O.Pants = C(P); O.Sleeve = Sl; O.PantsLen = PL; O.Pattern = Pat;
			W.Add(O);
		};
		Add(TEXT("Vit t-shirt och jeansshorts"), 0xE8E6E0, 0x202020, 0x41608A, 0.5f, 0.f, 0);
		Add(TEXT("Svart t-shirt med tryck och khakishorts"), 0x1A1A1C, 0xE07A1F, 0xB09A70, 0.5f, 0.f, 2);
		Add(TEXT("Randig t-shirt och vita shorts"), 0x1E2C55, 0xEDEDED, 0xE4E0D6, 0.5f, 0.f, 1);
		Add(TEXT("Röd t-shirt och svarta shorts"), 0xB0201E, 0x101010, 0x1C1C1E, 0.5f, 0.f, 0);
		Add(TEXT("Linne och badshorts"), 0xF2F2F2, 0x101010, 0x15A5B5, 0.08f, 0.f, 0);
		Add(TEXT("Grön t-shirt och kamouflageshorts"), 0x3F6B35, 0xD8D0B0, 0x6B6A45, 0.5f, 0.f, 2);
		Add(TEXT("Svart långärmad tröja och jeans"), 0x18181A, 0x303030, 0x33486B, 2.0f, 1.f, 0);
		Add(TEXT("Gul huvtröja och grå byxor"), 0xE0B020, 0x2A2A2A, 0x55585E, 2.0f, 1.f, 0);
	}
	return W;
}

FSKOutfit SKCrowd::PoliceUniform()
{
	FSKOutfit O;
	O.Name = TEXT("Polisuniform");
	O.Shirt = FLinearColor(0.025f, 0.04f, 0.10f);
	O.Shirt2 = FLinearColor(0.85f, 0.85f, 0.9f);   // reflexmärke på bröstet
	O.Pants = FLinearColor(0.02f, 0.03f, 0.07f);
	O.Sleeve = 0.55f;
	O.PantsLen = 1.f;
	O.Pattern = 2;
	O.bPoliceCap = true;
	return O;
}
