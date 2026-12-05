#pragma once

#include "Engine/HitResult.h"
#include "GameFramework/Actor.h"
#include "PistolShot.generated.h"

class USkeletalMeshComponent;

UCLASS(NotBlueprintable)
class APistolShot : public AActor
{
    GENERATED_BODY()
public:
    APistolShot();
    static FHitResult Trace(APawn* Shooter, const FVector& Start, const FVector& End);
    static void Fire(APawn* Shooter, FVector Start, FVector Direction, float Range, float Damage,
        USkeletalMeshComponent* Body, float RecoilPitch);
    static TSubclassOf<AActor> GetGuardAttackEffectClass();
    static void ResolveGuardAttack(APawn* Shooter, AActor& Effect, float Range, float Damage,
        USkeletalMeshComponent* Body, float RecoilPitch);
private:
    UPROPERTY() TSubclassOf<AActor> PlayerAttackEffectClass;
    UPROPERTY() TSubclassOf<AActor> GuardAttackEffectClass;
};
