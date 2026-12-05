#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Engine/TargetPoint.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "Components/ActorComponent.h"
#include "RangedGuard.generated.h"

class UAISenseConfig_Sight;
class UAnimSequence;
class UTextRenderComponent;
class UNiagaraComponent;
UENUM(BlueprintType)
enum class EGuardState : uint8 { Patrol, Suspicious, Combat, Search };
enum class EGuardAim { Idle, Track, Lock };

UCLASS(ClassGroup=Gameplay, meta=(BlueprintSpawnableComponent))
class UGuardTestHealth : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health") float Health = 100;
    virtual void BeginPlay() override;
    static UGuardTestHealth* FindOrAdd(AActor* Actor);
    UFUNCTION() void Damaged(AActor* Actor, float Amount, const UDamageType* Type, AController* InstigatorController, AActor* Source);
};

UCLASS()
class ARangedGuard : public ACharacter
{
    GENERATED_BODY()
public:
    ARangedGuard();
    virtual void PostRegisterAllComponents() override;
    UPROPERTY(VisibleAnywhere, Category="Guard|Animation") TObjectPtr<UStaticMeshComponent> GuardPistol;
    UPROPERTY(EditDefaultsOnly, Category="Guard|Animation") TObjectPtr<UAnimSequence> PistolIdle;
    UPROPERTY(EditDefaultsOnly, Category="Guard|Animation") TObjectPtr<UAnimSequence> PistolMove;
    UPROPERTY(EditDefaultsOnly, Category="Guard|Animation") TObjectPtr<UAnimSequence> TurnLeft;
    UPROPERTY(EditDefaultsOnly, Category="Guard|Animation") TObjectPtr<UAnimSequence> TurnRight;
    UPROPERTY(EditAnywhere, Category="Guard|Turning", meta=(ClampMin="1", ClampMax="80", Units="Degrees")) float UpperLimit = 45;
    UPROPERTY(EditAnywhere, Category="Guard|Turning", meta=(ClampMin="45", ClampMax="89", Units="Degrees")) float ObserveThreshold = 60;
    UPROPERTY(EditAnywhere, Category="Guard|Turning", meta=(ClampMin="0", Units="s")) float TurnDelay = .15f;
    UPROPERTY(EditAnywhere, Category="Guard|Turning", meta=(ClampMin="1")) float UpperDegreesPerSecond = 240;
    UPROPERTY(EditAnywhere, Category="Guard|Turning", meta=(ClampMin="0.08", Units="s")) float CombatStepDuration = .18f;
    UPROPERTY(EditAnywhere, Category="Guard|Turning", meta=(ClampMin="1")) float CombatAimDegreesPerSecond = 1080.f;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Guard|Turning") float UpperBodyYaw = 0;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Guard|Turning") float DesiredLookYaw = 0;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Guard|Turning") bool bIsTurning = false;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Guard|Turning") int32 TurnInstance = 0;
    int32 TurnSide = 1;
    float TurnTime = 0;
    float StepPhase = 0;
    float TurnAngle = 0;
    float TurnProgress = 0;
    float PendingTime = 0;
    int32 PendingSide = 0;
    float LookYawActual() const { return GetActorRotation().Yaw + UpperBodyYaw; }
    UAnimSequence* TurnClip() const { return TurnSide > 0 ? TurnRight.Get() : TurnLeft.Get(); }
    UFUNCTION(BlueprintCallable, Category="Guard|Turning")
    void UpdateLook(float Yaw, float Threshold, float Dt, bool bAllowStep, bool bAlign = false, bool bCombatPace = false);
    void ReleaseTurn(bool bMoving);
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Guard|Patrol") TArray<TObjectPtr<ATargetPoint>> PatrolPoints;
    // Planted toe travel of A_Kenney_Pistol_Run at the default mesh scale (0.46).
    UPROPERTY(EditDefaultsOnly, Category="Guard|Animation", meta=(ClampMin="1", Units="cm/s")) float RunReferenceSpeed = 353.f;
    UPROPERTY(EditAnywhere, Category="Guard|Movement") float PatrolSpeed = 240;
    UPROPERTY(EditAnywhere, Category="Guard|Movement") float SearchSpeed = 350;
    UPROPERTY(EditAnywhere, Category="Guard|Movement", meta=(ClampMin="0", Units="cm/s")) float CombatMoveSpeed = 150;
    UPROPERTY(EditAnywhere, Category="Guard|Movement") float ArrivalRadius = 60;
    UPROPERTY(EditAnywhere, Category="Guard|Movement") float PatrolWait = 1;
    UPROPERTY(EditAnywhere, Category="Guard|Movement") float SearchTimeout = 6;
    UPROPERTY(EditAnywhere, Category="Guard|Movement") float LookDuration = 3;
    UPROPERTY(EditAnywhere, Category="Guard|Recognition") float SuspicionGain = 60;
    UPROPERTY(EditAnywhere, Category="Guard|Recognition") float SuspicionDecay = 30;
    UPROPERTY(EditAnywhere, Category="Guard|Recognition") float MemoryHold = .5;
    UPROPERTY(EditAnywhere, Category="Guard|Recognition") float SearchDelay = .8f;
    UPROPERTY(EditAnywhere, Category="Guard|Attack") float TrackingTime = .8f;
    UPROPERTY(EditAnywhere, Category="Guard|Attack", meta=(ClampMin="0", Units="s")) float Cooldown = 1.5f;
    UPROPERTY(EditAnywhere, Category="Guard|Attack", meta=(ClampMin="0", Units="s")) float CooldownVariation = .2f;
    UPROPERTY(EditAnywhere, Category="Guard|Attack") float ShotRange = 1600;
    UPROPERTY(EditAnywhere, Category="Guard|Attack") float ShotDamage = 20;
    UPROPERTY(EditAnywhere, Category="Guard|Animation", meta=(ClampMin="0", ClampMax="35", Units="Degrees")) float RecoilPitch = 14.f;
    UPROPERTY(EditAnywhere, Category="Guard") bool bDebug = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UGuardTestHealth> Vitals;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USceneComponent> Muzzle;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UNiagaraComponent> AimEffect;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Status;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SuspicionBar;
    UPROPERTY() TObjectPtr<UMaterialInterface> Yellow;
    UPROPERTY() TObjectPtr<UMaterialInterface> Red;
    UFUNCTION(BlueprintCallable, CallInEditor, Category="Guard|Debug") void DebugKill();
    void ShowStatus(const FString& Label, FColor Color);

};

UCLASS()
class ARangedGuardController : public AAIController
{
    GENERATED_BODY()
public:
    ARangedGuardController();
    virtual void Tick(float Dt) override;
    virtual void OnPossess(APawn* Pawn) override;
    virtual void OnUnPossess() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual FAIRequestID RequestMove(const FAIMoveRequest& Request, FNavPathSharedPtr Path) override;
    virtual void OnMoveCompleted(FAIRequestID Id, const FPathFollowingResult& Result) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Guard") EGuardState State = EGuardState::Patrol;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Guard") float Suspicion = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Guard") bool bCanSeePlayer = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Guard") bool bHasLastSeen = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Guard") FVector LastSeenLocation;
    void DisableGuard();
private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UAIPerceptionComponent> Senses;
    UPROPERTY(VisibleAnywhere, Instanced) TObjectPtr<UAISenseConfig_Sight> Sight;
    UPROPERTY() TObjectPtr<ARangedGuard> Guard;
    UPROPERTY() TObjectPtr<APawn> Player;
    UPROPERTY() TObjectPtr<UGuardTestHealth> PlayerHealth;
    UFUNCTION() void Sensed(AActor* Actor, FAIStimulus Stimulus);
    void ChangeGuardState(EGuardState Next);
    void CancelAim();
    bool EyeClear() const;
    bool IsPlayerInShotRange() const;
    virtual void GetActorEyesViewPoint(FVector& Location, FRotator& Rotation) const override;
    void Attack(double Now);
    bool StartAttackEffect(const FTransform& Transform);
    UFUNCTION() void HandleAttackRelease(AActor* AttackEffect);
    void BeginOrbit();
    void UpdateOrbit(bool bTargetVisible, float Dt);
    void StopOrbit();
    void MoveToGuardLocation(FVector Destination);
    void AdvanceRoute(double Now, float Dt);
    void BeginLook(double Now);
    FHitResult Trace(FVector Start, FVector End) const;
    EGuardAim Aim = EGuardAim::Idle;
    FVector LockedDirection;
    bool bAligning = false, bPatrolTurn = false;
    float ScanCenter = 0;
    float SeenYaw = 0;
    double LostAt = 0, Deadline = 0, TrackingEndsAt = 0, NextAim = 0;
    TWeakObjectPtr<AActor> ActiveAttackEffect;
    FVector OrbitCenter = FVector::ZeroVector;
    float OrbitRadius = 0;
    int32 OrbitSide = 1;
    int32 PatrolIndex = 0, FailedPoints = 0;
    bool bSight = false, bLooking = false, bHolding = false;
    FAIRequestID MoveId = FAIRequestID::InvalidRequest;
    TOptional<bool> MoveResult;
};
