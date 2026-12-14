#include "SKPoseMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

USKPoseMesh::USKPoseMesh()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;   // efter att animationen är klar
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCastShadow(false);
}

void USKPoseMesh::Init(USkeletalMeshComponent* InSource)
{
	Source = InSource;
	if (!Source) return;
	SetSkinnedAssetAndUpdate(Source->GetSkinnedAsset());
	AddTickPrerequisiteComponent(Source);
}

void USKPoseMesh::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Source || !GetSkinnedAsset()) return;
	CopyPoseFromSkeletalComponent(Source);
	if (Override) Override(this);
	RefreshBoneTransforms();
	for (USkinnedMeshComponent* F : Followers)
	{
		if (F) F->MarkRenderDynamicDataDirty();
	}
}

void USKPoseMesh::TwoBoneIK(FName A, FName B, FName C, const FVector& TargetWorld, const FVector& PoleWorld)
{
	const FTransform CT = GetComponentTransform();
	const FVector T = CT.InverseTransformPosition(TargetWorld);
	const FVector P = CT.InverseTransformPosition(PoleWorld);

	FTransform TA = GetBoneTransformByName(A, EBoneSpaces::ComponentSpace);
	const FVector a = TA.GetLocation();
	const FVector b = GetBoneLocationByName(B, EBoneSpaces::ComponentSpace);
	const FVector c = GetBoneLocationByName(C, EBoneSpaces::ComponentSpace);
	const float L1 = FVector::Dist(a, b), L2 = FVector::Dist(b, c);
	if (L1 < 1.f || L2 < 1.f) return;

	FVector D = T - a;
	const float Len = FMath::Clamp((float)D.Size(), FMath::Abs(L1 - L2) + 0.5f, L1 + L2 - 0.5f);
	const FVector Dir = D.GetSafeNormal();
	if (Dir.IsNearlyZero()) return;
	const FVector Goal = a + Dir * Len;

	// Armbågen/knät: vinkeln vid axeln enligt cosinussatsen, åt det håll Pole visar
	const float CosA = FMath::Clamp((L1 * L1 + Len * Len - L2 * L2) / (2.f * L1 * Len), -1.f, 1.f);
	const float SinA = FMath::Sqrt(FMath::Max(0.f, 1.f - CosA * CosA));
	FVector PoleDir = (P - a) - Dir * FVector::DotProduct(P - a, Dir);
	if (!PoleDir.Normalize()) PoleDir = FVector::CrossProduct(Dir, FVector::RightVector).GetSafeNormal();
	const FVector Elbow = a + Dir * (L1 * CosA) + PoleDir * (L1 * SinA);

	// Vrid övre benet så att det pekar mot armbågen
	const FQuat Q1 = FQuat::FindBetweenNormals((b - a).GetSafeNormal(), (Elbow - a).GetSafeNormal());
	TA.SetRotation(Q1 * TA.GetRotation());
	SetBoneTransformByName(A, TA, EBoneSpaces::ComponentSpace);

	// Vrid nedre benet så att handen/foten hamnar på målet
	FTransform TB = GetBoneTransformByName(B, EBoneSpaces::ComponentSpace);
	const FVector b2 = TB.GetLocation();
	const FVector c2 = GetBoneLocationByName(C, EBoneSpaces::ComponentSpace);
	const FQuat Q2 = FQuat::FindBetweenNormals((c2 - b2).GetSafeNormal(), (Goal - b2).GetSafeNormal());
	TB.SetRotation(Q2 * TB.GetRotation());
	SetBoneTransformByName(B, TB, EBoneSpaces::ComponentSpace);
}
