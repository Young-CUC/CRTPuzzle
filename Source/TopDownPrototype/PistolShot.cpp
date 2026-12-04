#include "PistolShot.h"

#include "GameFramework/Pawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "PlayerLocomotionAnimInstance.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

APistolShot::APistolShot()
{
    PrimaryActorTick.bCanEverTick = true;
    Laser = CreateDefaultSubobject<UNiagaraComponent>("Laser");
    SetRootComponent(Laser);
    Laser->SetAutoActivate(false);
    Laser->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<UNiagaraSystem> LaserAsset(TEXT("/Game/VFX/Niagara/NS_Laser_Pistol"));
    static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FlashAsset(TEXT("/Game/VFX/Niagara/NS_Shoot"));
    Laser->SetAsset(LaserAsset.Object);
    MuzzleFlash = FlashAsset.Object;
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
    const FHitResult Hit = Trace(Shooter, Start, Far);
    const FVector End = Hit.bBlockingHit ? Hit.ImpactPoint : Far;
    if (Hit.GetActor())
        UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Damage, Direction, Hit, Shooter->GetController(), Shooter, nullptr);
    if (auto* Anim = Cast<UPlayerLocomotionAnimInstance>(Body ? Body->GetAnimInstance() : nullptr))
        Anim->PlayPistolRecoil(RecoilPitch);

    FActorSpawnParameters Params;
    Params.Instigator = Shooter;
    Params.Owner = Shooter;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Shot = Shooter->GetWorld()->SpawnActor<APistolShot>(Start, Direction.Rotation(), Params);
    if (!Shot) return;
    Shot->Origin = Start;
    Shot->Destination = End;
    Shot->Flight.SetTimelineLengthMode(TL_TimelineLength);
    Shot->Flight.SetTimelineLength(1.f);
    const float TravelSeconds = FMath::Max(.035f, float(FVector::Distance(Start, End)) / 5500.f);
    Shot->Flight.SetPlayRate(1.f / TravelSeconds);
    Shot->Flight.PlayFromStart();
    Shot->Laser->Activate(true);
    if (auto* Flash = UNiagaraFunctionLibrary::SpawnSystemAtLocation(Shooter, Shot->MuzzleFlash, Start, Direction.Rotation()))
    {
        // Stop emission after one muzzle burst; auto-destroy waits for the smoke to finish.
        FTimerHandle Burst;
        Shooter->GetWorldTimerManager().SetTimer(Burst, Flash, &UNiagaraComponent::Deactivate, .1f, false);
    }
}

void APistolShot::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Flight.TickTimeline(DeltaSeconds);
    SetActorLocation(FMath::Lerp(Origin, Destination, Flight.GetPlaybackPosition()));
    if (!Flight.IsPlaying()) Destroy();
}
