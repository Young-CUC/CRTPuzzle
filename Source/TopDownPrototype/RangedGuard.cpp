#include "RangedGuard.h"
#include "PistolShot.h"
#include "NiagaraComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PlayerActionComponent.h"
#include "PlayerLocomotionAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"
#include "DrawDebugHelpers.h"
#include "TimerManager.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"
#include "Camera/PlayerCameraManager.h"

UGuardTestHealth* UGuardTestHealth::FindOrAdd(AActor* Actor)
{
    if (auto* Existing = Actor->FindComponentByClass<UGuardTestHealth>()) return Existing;
    auto* Vitals = NewObject<UGuardTestHealth>(Actor, TEXT("GuardTestHealth"));
    Actor->AddInstanceComponent(Vitals);
    Vitals->RegisterComponent();
    return Vitals;
}

void UGuardTestHealth::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Capsule = Cast<UCapsuleComponent>(GetOwner()->GetRootComponent()))
        Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    GetOwner()->OnTakeAnyDamage.AddDynamic(this, &UGuardTestHealth::Damaged);
}
void UGuardTestHealth::Damaged(AActor* Actor, float Amount, const UDamageType*, AController*, AActor*)
{
    if (Health <= 0 || Amount <= 0) return;
    Health = FMath::Max(0.f, Health - Amount);
    const TCHAR* Role = Cast<ARangedGuard>(Actor) ? TEXT("敌人") : TEXT("玩家");
    UKismetSystemLibrary::PrintString(this, FString::Printf(TEXT("%s生命值降低，剩余 %.0f"), Role, Health));
    if (Health > 0.f) return;

    if (ARangedGuard* Guard = Cast<ARangedGuard>(Actor))
    {
        Guard->Destroy();
    }
    else if (UPlayerActionComponent* Actions = Actor->FindComponentByClass<UPlayerActionComponent>())
    {
        Actions->ShowGameOver();
    }
}

ARangedGuard::ARangedGuard()
{
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AIControllerClass = ARangedGuardController::StaticClass();
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate.Yaw = 540;
    GetCapsuleComponent()->InitCapsuleSize(36, 86);
    BaseEyeHeight = 52;
    Vitals = CreateDefaultSubobject<UGuardTestHealth>("Vitals");
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Amber(TEXT("/Game/BluePrint/AI/M_GuardBarYellow"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Alert(TEXT("/Game/BluePrint/AI/M_GuardBarRed"));
    Yellow = Amber.Object;
    Red = Alert.Object;
    auto Shape = [&](FName Name, FVector Position, FVector Scale)
    {
        auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetupAttachment(RootComponent);
        Part->SetStaticMesh(Cube.Object);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetRelativeLocation(Position);
        Part->SetRelativeScale3D(Scale);
        return Part;
    };
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/Character/KenneyCharacter/SK_KenneyCharacter"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Skin(TEXT("/Game/Character/KenneyCharacter/Materials/M_nobody"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Character/KenneyCharacter/Animations/A_Kenney_Pistol_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Move(TEXT("/Game/Character/KenneyCharacter/Animations/A_Kenney_Pistol_Run"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Left(TEXT("/Game/Character/KenneyCharacter/Animations/A_Kenney_Pistol_TurnLeft90"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Right(TEXT("/Game/Character/KenneyCharacter/Animations/A_Kenney_Pistol_TurnRight90"));
    TurnLeft = Left.Object;
    TurnRight = Right.Object;
    PistolIdle = Idle.Object;
    PistolMove = Move.Object;
    GetMesh()->SetSkeletalMeshAsset(Body.Object);
    GetMesh()->SetMaterial(0, Skin.Object);
    GetMesh()->SetRelativeTransform(FTransform(FRotator(0,-90,0), FVector(0,0,-86), FVector(.46)));
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    GetMesh()->SetAnimInstanceClass(UPlayerLocomotionAnimInstance::StaticClass());

    static ConstructorHelpers::FObjectFinder<UStaticMesh> PistolMesh(TEXT("/Game/BluePrint/Interaction/Pistol/SM_KenneyPistol/StaticMeshes/SM_KenneyPistol"));
    GuardPistol = CreateDefaultSubobject<UStaticMeshComponent>("GuardPistol");
    GuardPistol->SetupAttachment(GetMesh(), TEXT("RightHand"));
    GuardPistol->SetStaticMesh(PistolMesh.Object);
    GuardPistol->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GuardPistol->SetCanEverAffectNavigation(false);
    // BP_PlayerCharacter's grip is expressed in the imported right-hand bone's local units.
    GuardPistol->SetRelativeTransform(FTransform(FQuat(-.112217,.980970,-.155116,.032317).GetNormalized(),
        FVector(-.010303,-.080472,-.050854), FVector(.0065)));
    Muzzle = CreateDefaultSubobject<USceneComponent>("Muzzle");
    Muzzle->SetupAttachment(GuardPistol);
    // Center of the front barrel ring in SM_KenneyPistol mesh coordinates.
    Muzzle->SetRelativeLocationAndRotation(FVector(0, -26.01, 1.317), FRotator(0, -90, 0));
    // Keep the component available to older Blueprint and level instances.
    AimEffect = CreateDefaultSubobject<UNiagaraComponent>("AimEffect");
    AimEffect->SetupAttachment(Muzzle);
    AimEffect->SetAutoActivate(false);
    SuspicionBar = Shape("SuspicionBar", FVector(0,0,105), FVector(.9,.05,.05));
    SuspicionBar->SetVisibility(false);
    SuspicionBar->SetMaterial(0, Yellow);
    Status = CreateDefaultSubobject<UTextRenderComponent>("Status");
    Status->SetupAttachment(RootComponent);
    Status->SetRelativeLocation(FVector(0,0,110));
    Status->SetHorizontalAlignment(EHTA_Center);
    Status->SetWorldSize(40);
    Status->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Status->SetText(FText::GetEmpty());
}
void ARangedGuard::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();
    if (IsValid(AimEffect))
    {
        AimEffect->SetAutoActivate(false);
        AimEffect->DeactivateImmediate();
        AimEffect->SetAsset(nullptr);
    }
    if (!IsValid(GuardPistol) || !IsValid(Muzzle)) return;
    // Older placed guards can retain serialized component parents and offsets.
    if (GuardPistol->GetAttachParent() != GetMesh() || GuardPistol->GetAttachSocketName() != TEXT("RightHand"))
    {
        GuardPistol->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, TEXT("RightHand"));
        GuardPistol->SetRelativeTransform(GetDefault<ARangedGuard>()->GuardPistol->GetRelativeTransform());
    }
    Muzzle->AttachToComponent(GuardPistol, FAttachmentTransformRules::KeepRelativeTransform);
    Muzzle->SetRelativeTransform(GetDefault<ARangedGuard>()->Muzzle->GetRelativeTransform());
}
void ARangedGuard::ShowStatus(const FString& Label, FColor Color)
{
    if (Status->Text.ToString() != Label) Status->SetText(FText::FromString(Label));
    Status->SetTextRenderColor(Color);
    if (auto* Camera = UGameplayStatics::GetPlayerCameraManager(this,0))
        Status->SetWorldRotation((Camera->GetCameraLocation()-Status->GetComponentLocation()).Rotation());
}
void ARangedGuard::DebugKill()
{
    if(GetWorld()->IsGameWorld()) UGameplayStatics::ApplyDamage(this, Vitals->Health, nullptr, this, nullptr);
}
ARangedGuardController::ARangedGuardController()
{
    PrimaryActorTick.bCanEverTick = true;
    Senses = CreateDefaultSubobject<UAIPerceptionComponent>("GuardPerception");
    SetPerceptionComponent(*Senses);
    Sight = CreateDefaultSubobject<UAISenseConfig_Sight>("Sight");
    Sight->SightRadius = 1200;
    Sight->LoseSightRadius = 1400;
    Sight->PeripheralVisionAngleDegrees = 45;
    Sight->AutoSuccessRangeFromLastSeenLocation = FAISystem::InvalidRange;
    Sight->DetectionByAffiliation.bDetectNeutrals = true;
    Senses->ConfigureSense(*Sight);
    Senses->SetDominantSense(Sight->GetSenseImplementation());
    bSetControlRotationFromPawnOrientation = true;
}
void ARangedGuardController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    Guard = Cast<ARangedGuard>(InPawn);
    if (!Guard) return;
    Senses->ForgetAll();
    Senses->OnTargetPerceptionUpdated.AddUniqueDynamic(this,&ARangedGuardController::Sensed);
    Player = nullptr;
    PlayerHealth = nullptr;
    bSight = bCanSeePlayer = false;
    PatrolIndex = FailedPoints = 0;
    NextAim = 0;
    SeenYaw = Guard->GetActorRotation().Yaw;
    SetActorTickEnabled(true);
    ChangeGuardState(EGuardState::Patrol);
}
void ARangedGuardController::DisableGuard()
{
    MoveId = FAIRequestID::InvalidRequest;
    MoveResult.Reset();
    StopMovement();
    ClearFocus(EAIFocusPriority::Gameplay);
    Senses->OnTargetPerceptionUpdated.RemoveDynamic(this,&ARangedGuardController::Sensed);
    CancelAim();
    if (IsValid(Guard))
    {
        StopOrbit();
        Guard->ReleaseTurn(false);
        Guard->ShowStatus(TEXT(""),FColor::White);
        Guard->SuspicionBar->SetVisibility(false);
    }
    SetActorTickEnabled(false);
}
void ARangedGuardController::OnUnPossess()
{
    DisableGuard();
    Guard = nullptr;
    Super::OnUnPossess();
}
void ARangedGuardController::EndPlay(const EEndPlayReason::Type Reason)
{
    DisableGuard();
    Super::EndPlay(Reason);
}
void ARangedGuardController::Sensed(AActor* Actor, FAIStimulus Stimulus)
{
    if (Actor != UGameplayStatics::GetPlayerPawn(this,0) || Stimulus.Type != UAISense::GetSenseID<UAISense_Sight>()) return;
    bSight = Stimulus.WasSuccessfullySensed();
    if (!bSight && bCanSeePlayer)
    {
        bCanSeePlayer = false;
        LostAt = GetWorld()->GetTimeSeconds();
        CancelAim();
    }
}
FHitResult ARangedGuardController::Trace(FVector Start, FVector End) const
{
    return APistolShot::Trace(Guard, Start, End);
}
bool ARangedGuardController::EyeClear() const
{
    if (!bSight || !IsValid(Player)) return false;
    const FVector Eyes = Guard->GetPawnViewLocation();
    const FVector Center = Player->GetActorLocation();
    // Recheck the current cone and obstruction between perception updates.
    const FVector Offset = Center - Eyes;
    const auto* Config = Senses->GetSenseConfig<UAISenseConfig_Sight>();
    if (!Config) return false;
    const float Range = bCanSeePlayer ? Config->LoseSightRadius : Config->SightRadius;
    if (Offset.SizeSquared() > FMath::Square(Range)) return false;
    const float Facing = FVector::DotProduct(FRotator(0,Guard->LookYawActual(),0).Vector(),Offset.GetSafeNormal2D());
    return Facing >= FMath::Cos(FMath::DegreesToRadians(Config->PeripheralVisionAngleDegrees))
        && Trace(Eyes,Center).GetActor() == Player;
}

bool ARangedGuardController::IsPlayerInShotRange() const
{
    return IsValid(Player) && Guard->ShotRange > 0.f
        && FVector::DistSquared(Guard->Muzzle->GetComponentLocation(), Player->GetActorLocation())
            <= FMath::Square(double(Guard->ShotRange));
}

void ARangedGuardController::GetActorEyesViewPoint(FVector& Location, FRotator& Rotation) const
{
    Super::GetActorEyesViewPoint(Location, Rotation);
    if (IsValid(Guard))
    {
        Location = Guard->GetPawnViewLocation();
        Rotation = FRotator(0, Guard->LookYawActual(), 0);
    }
}

void ARangedGuard::ReleaseTurn(bool bMoving)
{
    bIsTurning = false;
    PendingSide = 0;
    PendingTime = 0;
    GetCharacterMovement()->bOrientRotationToMovement = bMoving;
    if (bMoving) UpperBodyYaw = 0;
}

void ARangedGuard::UpdateLook(float Yaw, float Threshold, float Dt, bool bAllowStep, bool bAlign, bool bCombatPace)
{
    DesiredLookYaw = FRotator::NormalizeAxis(Yaw);
    float Error = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, DesiredLookYaw);
    const int32 Side = FMath::Abs(Error) > 179.5f ? TurnSide : (Error >= 0 ? 1 : -1);
    if (!bIsTurning)
    {
        const bool bShouldStep = bAllowStep && !GetCharacterMovement()->bOrientRotationToMovement
            && FMath::Abs(Error) > Threshold && GetVelocity().SizeSquared2D() < 25;
        if (!bShouldStep || PendingSide != Side) PendingTime = 0;
        PendingSide = bShouldStep ? Side : 0;
        if (bShouldStep && (PendingTime += Dt) >= (bCombatPace ? 0.f : TurnDelay))
        {
            ++TurnInstance;
            TurnSide = Side;
            // End alignment at the captured scan center. Combat steps must also converge
            // when the designer narrows the upper-body range.
            TurnAngle = Side * (bAlign ? FMath::Min(90.f,FMath::Abs(Error)) :
                FMath::Min(90.f,FMath::Abs(Error) + UpperLimit));
            TurnTime = TurnProgress = PendingTime = StepPhase = 0;
            bIsTurning = true;
        }
    }
    if (bIsTurning)
    {
        UAnimSequence* Clip = TurnClip();
        const float Duration = Clip ? Clip->GetPlayLength() : .6f;
        if (bCombatPace)
        {
            // Entering combat can accelerate a step already in progress. Keep its sample time monotonic.
            StepPhase = FMath::Max(StepPhase, 1.f - FMath::Sqrt(FMath::Max(0.f, 1.f - TurnTime / Duration)));
            StepPhase = FMath::Min(1.f, StepPhase + Dt / FMath::Max(.08f, CombatStepDuration));
            TurnTime = Duration * StepPhase * (2.f - StepPhase);
        }
        else TurnTime = FMath::Min(Duration, TurnTime + Dt);
        const bool bDone = TurnTime >= Duration;
        const float Progress = bDone ? 1.f : Clip ?
            FMath::Clamp(Clip->EvaluateCurveData(TEXT("TurnProgress"), FAnimExtractContext(double(TurnTime))), TurnProgress, 1.f) :
            FMath::SmoothStep(0.f, Duration, TurnTime);
        AddActorWorldRotation(FRotator(0, TurnAngle * (Progress - TurnProgress), 0));
        // Preserve the previous world aim as far as the torso can reach.
        UpperBodyYaw -= TurnAngle * (Progress - TurnProgress);
        TurnProgress = Progress;
        bIsTurning = !bDone;
    }
    Error = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, DesiredLookYaw);
    if (FMath::Abs(Error) > 179.5f) Error = 180.f * Side;
    const float Target = FMath::Clamp(Error, -UpperLimit, UpperLimit);
    float Speed = UpperDegreesPerSecond;
    if (bCombatPace)
    {
        // Close large gaps quickly, then ease into the final few degrees.
        const float Gap = FMath::Abs(Target - UpperBodyYaw);
        Speed = FMath::Min(CombatAimDegreesPerSecond, FMath::Max(120.f, Gap * 32.f));
    }
    UpperBodyYaw = FMath::Clamp(FMath::FInterpConstantTo(UpperBodyYaw, Target, Dt, Speed), -UpperLimit, UpperLimit);
}
void ARangedGuardController::CancelAim()
{
    Aim = EGuardAim::Idle;
    AActor* Effect = ActiveAttackEffect.Get();
    ActiveAttackEffect.Reset();
    if (Effect) Effect->Destroy();
}
void ARangedGuardController::ChangeGuardState(EGuardState Next)
{
    MoveId = FAIRequestID::InvalidRequest;
    MoveResult.Reset();
    StopMovement();
    ClearFocus(EAIFocusPriority::Gameplay);
    CancelAim();
    State = Next;
    StopOrbit();
    const double Now = GetWorld()->GetTimeSeconds();
    Deadline = Now;
    bHolding = bLooking = bAligning = bPatrolTurn = false;
    if (Next == EGuardState::Search || Next == EGuardState::Patrol) Guard->ReleaseTurn(false);
    Guard->GetCharacterMovement()->bOrientRotationToMovement = false;
    if (Next == EGuardState::Patrol)
    {
        Guard->UpperBodyYaw = 0;
        Guard->DesiredLookYaw = Guard->GetActorRotation().Yaw;
        Suspicion = 0;
        bHasLastSeen = false;
        FailedPoints = 0;
        Guard->GetCharacterMovement()->MaxWalkSpeed = Guard->PatrolSpeed;
    }
    else if (Next == EGuardState::Combat)
    {
        Guard->GetCharacterMovement()->MaxWalkSpeed = Guard->CombatMoveSpeed;
    }
    else if (Next == EGuardState::Search)
    {
        Guard->GetCharacterMovement()->MaxWalkSpeed = Guard->SearchSpeed;
        Deadline = Now + Guard->SearchTimeout;
        MoveToGuardLocation(LastSeenLocation);
    }
}
void ARangedGuardController::MoveToGuardLocation(FVector Destination)
{
    FAIMoveRequest Request(Destination);
    Request.SetAcceptanceRadius(Guard->ArrivalRadius);
    Request.SetReachTestIncludesAgentRadius(false);
    Request.SetAllowPartialPath(false);
    auto Result = MoveTo(Request);
    if (Result.Code == EPathFollowingRequestResult::RequestSuccessful) MoveId = Result.MoveId;
    else MoveResult = Result.Code == EPathFollowingRequestResult::AlreadyAtGoal;
}
FAIRequestID ARangedGuardController::RequestMove(const FAIMoveRequest& Request, FNavPathSharedPtr Path)
{
    const FAIRequestID Id = Super::RequestMove(Request, Path);
    if (Id.IsValid() && IsValid(Guard))
    {
        Guard->ReleaseTurn(!Request.CanStrafe());
        CancelAim();
    }
    return Id;
}
void ARangedGuardController::OnMoveCompleted(FAIRequestID Id,const FPathFollowingResult& Result)
{
    Super::OnMoveCompleted(Id,Result);
    if (IsValid(Guard) && GetMoveStatus() == EPathFollowingStatus::Idle) Guard->ReleaseTurn(false);
    if (MoveId.IsValid() && MoveId == Id)
    {
        MoveId = FAIRequestID::InvalidRequest;
        MoveResult = Result.IsSuccess();
    }
}
void ARangedGuardController::AdvanceRoute(double Now, float Dt)
{
    const int32 Count = Guard->PatrolPoints.Num();
    if (!Count || bHolding || MoveId.IsValid() || GetMoveStatus() == EPathFollowingStatus::Moving) return;
    if (MoveResult.IsSet())
    {
        bool Success = MoveResult.GetValue();
        MoveResult.Reset();
        FailedPoints = Success ? 0 : FailedPoints + 1;
        Guard->ReleaseTurn(false);
        if ((!Success && FailedPoints >= Count) || (Success && Count == 1))
        {
            bHolding = true;
            if (!Success) UE_LOG(LogTemp, Warning, TEXT("%s: no reachable patrol points"),*Guard->GetName());
            return;
        }
        PatrolIndex = (PatrolIndex+1)%Count;
        if (Success && IsValid(Guard->PatrolPoints[PatrolIndex]))
        {
            const FVector Next = Guard->PatrolPoints[PatrolIndex]->GetActorLocation() - Guard->GetActorLocation();
            bPatrolTurn = FMath::Abs(FMath::FindDeltaAngleDegrees(Guard->GetActorRotation().Yaw, Next.Rotation().Yaw)) > 110;
        }
        Deadline = Now + (Success ? (bPatrolTurn ? Guard->PatrolWait : 0.f) : .25f);
    }
    if (Now < Deadline) return;
    PatrolIndex %= Count;
    if (IsValid(Guard->PatrolPoints[PatrolIndex]))
    {
        const FVector Destination = Guard->PatrolPoints[PatrolIndex]->GetActorLocation();
        if (bPatrolTurn)
        {
            const float Yaw = (Destination - Guard->GetActorLocation()).Rotation().Yaw;
            Guard->UpdateLook(Yaw, Guard->ObserveThreshold, Dt, true);
            if (Guard->bIsTurning || FMath::Abs(FMath::FindDeltaAngleDegrees(Guard->GetActorRotation().Yaw,Yaw)) > Guard->ObserveThreshold) return;
            bPatrolTurn = false;
        }
        MoveToGuardLocation(Destination);
    }
    else MoveResult = false;
}
void ARangedGuardController::BeginLook(double Now)
{
    MoveId = FAIRequestID::InvalidRequest;
    StopMovement();
    MoveResult.Reset();
    Guard->ReleaseTurn(false);
    ScanCenter = SeenYaw;
    bAligning = bLooking = true;
    Deadline = Now + Guard->LookDuration;
}
void ARangedGuardController::Attack(double Now)
{
    if (!IsPlayerInShotRange())
    {
        CancelAim();
        return;
    }

    if (!ActiveAttackEffect.IsValid()) Aim = EGuardAim::Idle;
    if (Aim == EGuardAim::Idle)
    {
        if (Now < NextAim || GetMoveStatus() == EPathFollowingStatus::Moving) return;
    }

    const FVector Start = Guard->Muzzle->GetComponentLocation();
    const FRotator Target = (LastSeenLocation - Start).Rotation();
    // The imported barrel points down local -Y. The muzzle's yaw follows its evaluated pose.
    const float BarrelYaw = Guard->Muzzle->GetForwardVector().Rotation().Yaw;
    const FVector Direction = Aim == EGuardAim::Lock ? LockedDirection : FRotator(Target.Pitch, BarrelYaw, 0).Vector();
    if (Aim == EGuardAim::Idle)
    {
        Aim = EGuardAim::Track;
        TrackingEndsAt = Now + Guard->TrackingTime;
        if (!StartAttackEffect(FTransform(Direction.Rotation(), Start)))
        {
            Aim = EGuardAim::Idle;
            NextAim = Now + FMath::Max(0.1f, Guard->Cooldown);
        }
        return;
    }

    ActiveAttackEffect->SetActorLocationAndRotation(Start, Direction.Rotation());
    if (Aim == EGuardAim::Track && Now >= TrackingEndsAt)
    {
        const float AimError = FMath::Abs(FMath::FindDeltaAngleDegrees(BarrelYaw, Target.Yaw));
        const bool bOnTarget = AimError <= 5.f || Trace(Start, Start + Direction * Guard->ShotRange).GetActor() == Player;
        const float LandingYaw = Guard->GetActorRotation().Yaw
            + (Guard->bIsTurning ? Guard->TurnAngle * (1.f - Guard->TurnProgress) : 0.f);
        if (bOnTarget && FMath::Abs(FMath::FindDeltaAngleDegrees(LandingYaw, BarrelYaw)) <= Guard->UpperLimit + 1.f)
        {
            LockedDirection = Direction;
            Aim = EGuardAim::Lock;
        }
    }
}

bool ARangedGuardController::StartAttackEffect(const FTransform& Transform)
{
    const TSubclassOf<AActor> EffectClass = APistolShot::GetGuardAttackEffectClass();
    if (!EffectClass) return false;

    const FName HandlerName = GET_FUNCTION_NAME_CHECKED(ARangedGuardController, HandleAttackRelease);
    const FMulticastDelegateProperty* Release = FindFProperty<FMulticastDelegateProperty>(EffectClass.Get(), TEXT("OnAttackRelease"));
    if (!Release || !Release->SignatureFunction || !Release->SignatureFunction->IsSignatureCompatibleWith(FindFunctionChecked(HandlerName)))
    {
        UE_LOG(LogTemp, Error, TEXT("%s requires OnAttackRelease with one Actor argument."), *EffectClass->GetName());
        return false;
    }

    AActor* Effect = GetWorld()->SpawnActorDeferred<AActor>(EffectClass, Transform, Guard, Guard,
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Effect) return false;

    FScriptDelegate Callback;
    Callback.BindUFunction(this, HandlerName);
    Release->AddDelegate(Callback, Effect, Release->ContainerPtrToValuePtr<void>(Effect));
    ActiveAttackEffect = Effect;
    Effect->Tags.AddUnique(FName(TEXT("ManagedGuardAttack")));
    Effect->FinishSpawning(Transform);
    if (!IsValid(Effect)) return false;
    Effect->AttachToComponent(Guard->Muzzle, FAttachmentTransformRules::KeepWorldTransform);
    return true;
}

void ARangedGuardController::HandleAttackRelease(AActor* AttackEffect)
{
    if (!IsValid(AttackEffect) || AttackEffect != ActiveAttackEffect.Get() || !IsValid(Guard)
        || Guard->Vitals->Health <= 0.f || State != EGuardState::Combat) return;

    // The effect can release between controller ticks, after the player has moved.
    if (!IsValid(PlayerHealth) || PlayerHealth->Health <= 0.f || !IsPlayerInShotRange() || !EyeClear())
    {
        CancelAim();
        return;
    }

    ActiveAttackEffect.Reset();
    Aim = EGuardAim::Idle;
    const double Now = GetWorld()->GetTimeSeconds();
    const float Variation = FMath::Max(0.f, Guard->CooldownVariation);
    NextAim = Now + FMath::Max(0.f, Guard->Cooldown + FMath::FRandRange(-Variation, Variation));
    APistolShot::ResolveGuardAttack(Guard, *AttackEffect, Guard->ShotRange, Guard->ShotDamage, Guard->GetMesh(), Guard->RecoilPitch);
    if (bCanSeePlayer && IsValid(PlayerHealth) && PlayerHealth->Health > 0.f && Now < NextAim) BeginOrbit();
}
void ARangedGuardController::BeginOrbit()
{
    OrbitCenter = LastSeenLocation;
    const FVector Offset = Guard->GetActorLocation() - OrbitCenter;
    OrbitRadius = Offset.Size2D();
    const FVector Tangent(-Offset.Y, Offset.X, 0);
    // Both arcs are equidistant from a stationary player. Prefer the side away
    // from their travel, using their facing as a tie-breaker when they stand still.
    FVector Travel = Player->GetVelocity().GetSafeNormal2D();
    if (Travel.IsNearlyZero()) Travel = Player->GetActorForwardVector().GetSafeNormal2D();
    const double Approach = FVector::DotProduct(Tangent.GetSafeNormal(), Travel);
    OrbitSide = FMath::IsNearlyZero(Approach, .01) ? (FMath::RandBool() ? 1 : -1) : (Approach > 0 ? -1 : 1);
    Guard->ReleaseTurn(false);
    Guard->UpperBodyYaw = 0;
    UpdateOrbit(true, GetWorld()->GetDeltaSeconds());
}

void ARangedGuardController::StopOrbit()
{
    if (OrbitRadius <= 0) return;
    OrbitRadius = 0;
    Guard->ConsumeMovementInputVector();
    Guard->GetCharacterMovement()->StopMovementImmediately();
}

void ARangedGuardController::UpdateOrbit(bool bTargetVisible, float Dt)
{
    const FVector Feet = Guard->GetNavAgentLocation();
    const FVector Bearing = (LastSeenLocation - Feet).GetSafeNormal2D();
    if (!Bearing.IsNearlyZero())
    {
        Guard->DesiredLookYaw = Bearing.Rotation().Yaw;
        Guard->SetActorRotation(FRotator(0, Guard->DesiredLookYaw, 0));
    }
    const float Speed = Guard->CombatMoveSpeed;
    if (!bTargetVisible || Speed <= 0 || OrbitRadius < 1.f) return;

    auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    const auto* Data = Nav ? Nav->GetNavDataForProps(Guard->GetNavAgentPropertiesRef(), Feet) : nullptr;
    if (!Data) return;
    const FVector Radial = (Feet - OrbitCenter).GetSafeNormal2D() * OrbitRadius;
    const auto PointOnArc = [&](float Distance)
    {
        const float Angle = FMath::RadiansToDegrees(Distance / OrbitRadius) * OrbitSide;
        FVector Point = OrbitCenter + Radial.RotateAngleAxis(Angle, FVector::UpVector);
        Point.Z = Feet.Z;
        return Point;
    };

    // Test a short stretch of the actual arc. Nav clearance handles walls and
    // ledges, while the capsule sweep also sees obstacles added during play.
    const auto* Capsule = Guard->GetCapsuleComponent();
    const FCollisionShape Hull = Capsule->GetCollisionShape(-2.f);
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(GuardOrbit), false, Guard);
    const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
    const FVector BodyOffset = Guard->GetActorLocation() - Feet;
    const float Step = Speed * FMath::Max(.12f, Dt);
    for (int32 SideAttempt = 0; SideAttempt < 2; ++SideAttempt)
    {
        FVector From = Feet;
        bool bClear = true;
        for (int32 Sample = 1; Sample <= 3; ++Sample)
        {
            const FVector To = PointOnArc(Step * Sample);
            FNavLocation Ground;
            FVector Hit;
            if (!Nav->ProjectPointToNavigation(To, Ground, FVector(8, 8, 80), Data)
                || FVector::DistSquared2D(To, Ground.Location) > FMath::Square(5.f)
                || Data->Raycast(From, Ground.Location, Hit, nullptr, this)
                || GetWorld()->SweepTestByChannel(From + BodyOffset, Ground.Location + BodyOffset,
                    FQuat::Identity, Capsule->GetCollisionObjectType(), Hull, Params, Responses))
            {
                bClear = false;
                break;
            }
            From = Ground.Location;
        }
        if (bClear)
        {
            const FVector Next = PointOnArc(FMath::Max(1.f, Speed * Dt));
            Guard->AddMovementInput((Next - Feet).GetSafeNormal2D());
            return;
        }
        OrbitSide = -OrbitSide;
    }
    Guard->GetCharacterMovement()->StopMovementImmediately();
}

void ARangedGuardController::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!IsValid(Guard) || Guard->Vitals->Health <= 0) { DisableGuard(); return; }
    if (!PlayerHealth)
    {
        Player = UGameplayStatics::GetPlayerPawn(this,0);
        if (Player)
        {
            PlayerHealth = UGuardTestHealth::FindOrAdd(Player);
        }
    }
    const double Now = GetWorld()->GetTimeSeconds();
    const bool Alive = IsValid(Player) && IsValid(PlayerHealth) && PlayerHealth->Health > 0;
    const bool Seen = Alive && EyeClear();
    const float PreviousSeenYaw = SeenYaw;
    if (!Alive && State != EGuardState::Patrol) ChangeGuardState(EGuardState::Patrol);
    if (Seen)
    {
        LastSeenLocation = Player->GetActorLocation();
        const FVector Offset = LastSeenLocation - Guard->GetActorLocation();
        if (Offset.SizeSquared2D() > KINDA_SMALL_NUMBER) SeenYaw = Offset.Rotation().Yaw;
        bHasLastSeen = true;
    }
    else if (bCanSeePlayer)
    {
        LostAt = Now;
        CancelAim();
    }
    const bool PreviouslyVisible = bCanSeePlayer;
    bCanSeePlayer = Seen;
    if (Seen && State == EGuardState::Patrol) ChangeGuardState(EGuardState::Suspicious);
    if (State == EGuardState::Suspicious)
    {
        if (Seen)
        {
            if (PreviouslyVisible) Suspicion = FMath::Min(100.f,Suspicion + Guard->SuspicionGain*Dt);
            if (Suspicion >= 100) ChangeGuardState(EGuardState::Combat);
        }
        else
        {
            const double DecayTime = FMath::Clamp(Now-LostAt-Guard->MemoryHold,0.,double(Dt));
            Suspicion = FMath::Max(0.f,Suspicion-float(DecayTime)*Guard->SuspicionDecay);
            if (Suspicion <= 0) ChangeGuardState(EGuardState::Patrol);
        }
    }
    if (State == EGuardState::Suspicious) Guard->UpdateLook(SeenYaw, Guard->ObserveThreshold, Dt, true);
    if (State == EGuardState::Search && Seen) ChangeGuardState(EGuardState::Combat);
    if (State == EGuardState::Combat && !Seen)
    {
        StopOrbit();
        if (Now - LostAt >= Guard->SearchDelay) ChangeGuardState(EGuardState::Search);
    }
    else if (State == EGuardState::Combat && Now < NextAim)
        UpdateOrbit(Seen, Dt);
    else if (State == EGuardState::Combat)
    {
        StopOrbit();
        float AimYaw = SeenYaw;
        if (Aim == EGuardAim::Lock) AimYaw = LockedDirection.Rotation().Yaw;
        else if (bHasLastSeen)
        {
            // Solve the barrel bearing about the spine pivot. Using a ray from last frame's
            // muzzle to steer the next frame overshoots badly when the player is close.
            const FVector Pivot = Guard->GetMesh()->GetSocketLocation(TEXT("Spine"));
            const FVector ToTarget = LastSeenLocation - Pivot;
            const FVector BarrelForward = Guard->Muzzle->GetForwardVector();
            const FVector BarrelRight = FVector::CrossProduct(FVector::UpVector, BarrelForward.GetSafeNormal2D());
            const float Lateral = FVector::DotProduct(Guard->Muzzle->GetComponentLocation() - Pivot, BarrelRight);
            const float Radius = ToTarget.Size2D();
            if (Radius > KINDA_SMALL_NUMBER)
                AimYaw = ToTarget.Rotation().Yaw - FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Lateral / Radius, -1.f, 1.f)));
            // Compensate the pose evaluation delay only for continuous visible motion.
            const float DeltaYaw = FMath::FindDeltaAngleDegrees(PreviousSeenYaw, SeenYaw);
            if (PreviouslyVisible && Dt > SMALL_NUMBER && FMath::Abs(DeltaYaw) <= 720.f * Dt)
                AimYaw += FMath::Clamp(DeltaYaw * (1.f + .022f / Dt), -20.f, 20.f);
        }
        Guard->UpdateLook(AimYaw, Guard->UpperLimit, Dt, Aim != EGuardAim::Lock, false, true);
        Attack(Now);
    }
    if (State == EGuardState::Search)
    {
        if (!bLooking && (MoveResult.IsSet() || Now >= Deadline)) BeginLook(Now);
        // Turning toward the search area uses the same time budget as scanning.
        if (bLooking && Now >= Deadline)
        {
            ChangeGuardState(EGuardState::Patrol);
        }
        else if (bAligning)
        {
            Guard->UpdateLook(ScanCenter, 1.f, Dt, true, true);
            if (!Guard->bIsTurning && Guard->GetVelocity().SizeSquared2D() < 25 &&
                FMath::Abs(FMath::FindDeltaAngleDegrees(Guard->GetActorRotation().Yaw, ScanCenter)) <= 1.f)
            {
                bAligning = false;
            }
        }
        else if (bLooking)
        {
            const double Phase = 1.-(Deadline-Now)/FMath::Max(.01f,Guard->LookDuration);
            const float Scan = FMath::Clamp(1.35f * float(FMath::Sin(Phase*2*PI)), -1.f, 1.f);
            Guard->UpdateLook(ScanCenter + Guard->UpperLimit * Scan, Guard->ObserveThreshold, Dt, false);
        }
    }
    if (State == EGuardState::Patrol) AdvanceRoute(Now, Dt);
    if (Guard->GetCharacterMovement()->bOrientRotationToMovement && Guard->GetVelocity().SizeSquared2D() > 25)
    {
        Guard->DesiredLookYaw = Guard->GetVelocity().Rotation().Yaw;
    }
    FString Label;
    FColor Color = FColor::White;
    if (State == EGuardState::Suspicious) { Label = FString::Printf(TEXT("? %d%%"),FMath::RoundToInt(Suspicion)); Color = FColor::Yellow; }
    if (State == EGuardState::Combat) { Label = TEXT("!"); Color = FColor::Red; }
    if (State == EGuardState::Search) Label = TEXT("SEARCH");
    if (Guard->bDebug)
    {
        Label += FString::Printf(TEXT(" %s %.0f"),*UEnum::GetValueAsString(State),Suspicion);
        const FVector Eyes = Guard->GetPawnViewLocation();
        const auto Arrow = [&](float Yaw, float Length, FColor Tint)
        {
            DrawDebugDirectionalArrow(GetWorld(), Eyes, Eyes + FRotator(0,Yaw,0).Vector()*Length, 15, Tint, false, -1, 0, 2);
        };
        Arrow(Guard->GetActorRotation().Yaw, 85, FColor::Blue);
        Arrow(Guard->LookYawActual(), 140, FColor::Green);
        Arrow(Guard->DesiredLookYaw, 115, FColor::Yellow);
        if (const auto* Config = Senses->GetSenseConfig<UAISenseConfig_Sight>())
        {
            const float Range = bCanSeePlayer ? Config->LoseSightRadius : Config->SightRadius;
            Arrow(Guard->LookYawActual()-Config->PeripheralVisionAngleDegrees, Range, FColor::Cyan);
            Arrow(Guard->LookYawActual()+Config->PeripheralVisionAngleDegrees, Range, FColor::Cyan);
        }
        if (bHasLastSeen) DrawDebugSphere(GetWorld(),LastSeenLocation,18,8,FColor::Cyan);
    }
    Guard->ShowStatus(Label,Color);
    Guard->SuspicionBar->SetVisibility(State == EGuardState::Suspicious);
    if (State == EGuardState::Suspicious)
    {
        Guard->SuspicionBar->SetWorldRotation(Guard->Status->GetComponentRotation());
        Guard->SuspicionBar->SetWorldScale3D(FVector(.04,.9*Suspicion/100.,.055));
    }
}
