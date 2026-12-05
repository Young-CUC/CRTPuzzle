#include "PistolShot.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "PlayerLocomotionAnimInstance.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

namespace
{
    const FName ResolvedShotTag(TEXT("ResolvedPistolShot"));

    template <typename T>
    bool SetAttackEffectValue(AActor& Effect, FName Name, const T& Value)
    {
        const FStructProperty* Property = FindFProperty<FStructProperty>(Effect.GetClass(), Name);
        if (!Property || Property->Struct != TBaseStructure<T>::Get())
        {
            return false;
        }
        Property->CopyCompleteValue(Property->ContainerPtrToValuePtr<void>(&Effect), &Value);
        return true;
    }

    bool SetAttackEffectHit(AActor& Effect, const FTransform& Transform, const FVector& End, const FHitResult& Hit)
    {
        const FBoolProperty* HitProperty = FindFProperty<FBoolProperty>(Effect.GetClass(), TEXT("bHit"));
        if (!HitProperty || !SetAttackEffectValue(Effect, TEXT("Transform"), Transform)
            || !SetAttackEffectValue(Effect, TEXT("Start"), Transform.GetLocation())
            || !SetAttackEffectValue(Effect, TEXT("End"), End)
            || !SetAttackEffectValue(Effect, TEXT("Impact Point"), End)
            || !SetAttackEffectValue(Effect, TEXT("Normal"), FVector(Hit.ImpactNormal)))
        {
            return false;
        }
        HitProperty->SetPropertyValue_InContainer(&Effect, Hit.bBlockingHit);
        return true;
    }

    FHitResult ApplyShot(APawn* Shooter, const FVector& Start, const FVector& Direction, const FVector& Far,
        float Damage, USkeletalMeshComponent* Body, float RecoilPitch)
    {
        const FHitResult Hit = APistolShot::Trace(Shooter, Start, Far);
        if (AActor* Target = Hit.GetActor())
        {
            UGameplayStatics::ApplyPointDamage(Target, Damage, Direction, Hit, Shooter->GetController(), Shooter, nullptr);
        }
        if (auto* Anim = Cast<UPlayerLocomotionAnimInstance>(Body ? Body->GetAnimInstance() : nullptr))
        {
            Anim->PlayPistolRecoil(RecoilPitch);
        }
        return Hit;
    }
}

APistolShot::APistolShot()
{
    static ConstructorHelpers::FClassFinder<AActor> PlayerEffect(TEXT("/Game/VFX/GE_Attack_Player"));
    static ConstructorHelpers::FClassFinder<AActor> GuardEffect(TEXT("/Game/VFX/GE_Attack"));
    PlayerAttackEffectClass = PlayerEffect.Class;
    GuardAttackEffectClass = GuardEffect.Class;
}

FHitResult APistolShot::Trace(APawn* Shooter, const FVector& Start, const FVector& End)
{
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(PistolTrace), false, Shooter);
    TArray<AActor*> Attached;
    Shooter->GetAttachedActors(Attached, true, true);
    Params.AddIgnoredActors(Attached);
    Shooter->GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
    return Hit;
}

void APistolShot::Fire(APawn* Shooter, FVector Start, FVector Direction, float Range, float Damage,
    USkeletalMeshComponent* Body, float RecoilPitch)
{
    if (!Shooter || Range <= 0.f || !Direction.Normalize()) return;
    const FVector Far = Start + Direction * Range;
    const FHitResult Hit = ApplyShot(Shooter, Start, Direction, Far, Damage, Body, RecoilPitch);
    const FVector End = Hit.bBlockingHit ? Hit.ImpactPoint : Far;

    const TSubclassOf<AActor> EffectClass = GetDefault<APistolShot>()->PlayerAttackEffectClass;
    if (!EffectClass) return;

    const FTransform Transform(Direction.Rotation(), Start);
    AActor* Effect = Shooter->GetWorld()->SpawnActorDeferred<AActor>(EffectClass, Transform, Shooter, Shooter,
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Effect) return;

    if (!SetAttackEffectHit(*Effect, Transform, End, Hit))
    {
        UE_LOG(LogTemp, Error, TEXT("Attack GE %s is missing its shot data properties."), *GetNameSafe(EffectClass.Get()));
        Effect->Destroy();
        return;
    }

    Effect->Tags.Add(ResolvedShotTag);
    Effect->FinishSpawning(Transform);
}

TSubclassOf<AActor> APistolShot::GetGuardAttackEffectClass()
{
    return GetDefault<APistolShot>()->GuardAttackEffectClass;
}

void APistolShot::ResolveGuardAttack(APawn* Shooter, AActor& Effect, float Range, float Damage,
    USkeletalMeshComponent* Body, float RecoilPitch)
{
    if (Range <= 0.f) return;

    const FTransform Transform = Effect.GetActorTransform();
    const FVector Start = Transform.GetLocation();
    const FVector Direction = Transform.GetRotation().GetForwardVector();
    const FVector Far = Start + Direction * Range;
    const FHitResult Hit = ApplyShot(Shooter, Start, Direction, Far, Damage, Body, RecoilPitch);
    const FVector End = Hit.bBlockingHit ? Hit.ImpactPoint : Far;
    if (SetAttackEffectHit(Effect, Transform, End, Hit))
    {
        Effect.Tags.AddUnique(ResolvedShotTag);
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("Attack GE %s is missing its shot data properties."), *Effect.GetClass()->GetName());
    }
}
