#pragma once

#include "GameFramework/Actor.h"
#include "Components/TimelineComponent.h"
#include "PistolShot.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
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
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY() TObjectPtr<UNiagaraComponent> Laser;
    UPROPERTY() TObjectPtr<UNiagaraSystem> MuzzleFlash;
    FTimeline Flight;
    FVector Origin;
    FVector Destination;
};
