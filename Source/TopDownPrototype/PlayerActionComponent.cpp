#include "PlayerActionComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Blueprint/UserWidget.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "PistolShot.h"
#include "RangedGuard.h"
#include "PlayerLocomotionAnimInstance.h"
#include "UObject/ConstructorHelpers.h"

UPlayerActionComponent::UPlayerActionComponent()
    : ShootKey(EKeys::LeftMouseButton), CrouchKey(EKeys::LeftControl), DodgeKey(EKeys::LeftShift)
{
    PrimaryComponentTick.bCanEverTick = true;
    PistolGrip.SetScale3D(FVector(0.01));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DefaultIdle(TEXT("/Game/Character/KenneyCharacter/A_Idle_Root_Idle.A_Idle_Root_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DefaultRun(TEXT("/Game/Character/KenneyCharacter/A_Run_Root_Run.A_Run_Root_Run"));
    static ConstructorHelpers::FClassFinder<UUserWidget> GameOver(TEXT("/Game/BluePrint/UI/WBP_GameOver"));
    Idle = DefaultIdle.Object;
    Run = DefaultRun.Object;
    GameOverWidgetClass = GameOver.Class;
}

void UPlayerActionComponent::BeginPlay()
{
    Super::BeginPlay();
    Character = Cast<ACharacter>(GetOwner());
    if (!Character)
    {
        SetComponentTickEnabled(false);
        return;
    }
    Vitals = UGuardTestHealth::FindOrAdd(Character);
    TInlineComponentArray<USkeletalMeshComponent*> Meshes(Character);
    for (USkeletalMeshComponent* Mesh : Meshes)
    {
        if (Mesh->GetFName() == TEXT("PlayerBody") || (Mesh->GetSkeletalMeshAsset() && Mesh->GetAnimClass()))
        {
            Body = Mesh;
            break;
        }
    }
    if (Body)
    {
        Body->SetAnimInstanceClass(UPlayerLocomotionAnimInstance::StaticClass());
    }
    UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
    Movement->GetNavAgentPropertiesRef().bCanCrouch = true;
}

void UPlayerActionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    UnbindPlayerInput();
    if (IsValid(GameOverWidget))
    {
        GameOverWidget->RemoveFromParent();
    }
    Super::EndPlay(Reason);
}

void UPlayerActionComponent::ShowGameOver()
{
    const APawn* Pawn = Cast<APawn>(GetOwner());
    APlayerController* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
    if (!Controller || !Controller->IsLocalController() || GameOverWidget) return;

    UnbindPlayerInput();
    SetComponentTickEnabled(false);
    Controller->SetIgnoreMoveInput(true);
    Controller->SetIgnoreLookInput(true);

    GameOverWidget = CreateWidget<UUserWidget>(Controller, GameOverWidgetClass);
    if (GameOverWidget)
    {
        if (auto* Reason = Cast<UTextBlock>(GameOverWidget->GetWidgetFromName(TEXT("GameOverReason"))))
        {
            Reason->SetText(NSLOCTEXT("PlayerDeath", "GameOverReason", "你已阵亡"));
        }
        GameOverWidget->AddToPlayerScreen(100);
        FInputModeUIOnly InputMode;
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        if (UWidget* RestartButton = GameOverWidget->GetWidgetFromName(TEXT("RestartButton")))
        {
            InputMode.SetWidgetToFocus(RestartButton->TakeWidget());
        }
        Controller->SetInputMode(InputMode);
        Controller->SetShowMouseCursor(true);
    }

    UGameplayStatics::SetGamePaused(Controller, true);
}

void UPlayerActionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
    Super::TickComponent(DeltaTime, TickType, Tick);
    APlayerController* Controller = Cast<APlayerController>(Character->GetController());
    if (Controller != BoundController.Get())
    {
        UnbindPlayerInput();
        if (Controller && Controller->IsLocalController())
        {
            BindPlayerInput(Controller);
        }
    }
    if (bDodging)
    {
        AdvanceDodge(DeltaTime);
    }
}

void UPlayerActionComponent::BindPlayerInput(APlayerController* Controller)
{
    auto* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer());
    if (!InputSubsystem)
    {
        return;
    }
    ActionInput = NewObject<UEnhancedInputComponent>(Controller);
    ActionInput->RegisterComponent();
    ActionMapping = NewObject<UInputMappingContext>(this);
    auto BindPressed = [this](const FKey& Key, void (UPlayerActionComponent::*Callback)())
    {
        UInputAction* Action = NewObject<UInputAction>(ActionMapping);
        Action->ValueType = EInputActionValueType::Boolean;
        Action->bConsumeInput = false;
        ActionMapping->MapKey(Action, Key);
        ActionInput->BindAction(Action, ETriggerEvent::Started, this, Callback);
        return Action;
    };
    UInputAction* ShootAction = BindPressed(ShootKey, &UPlayerActionComponent::Shoot);
    if (ShootKey != EKeys::RightMouseButton)
    {
        ActionMapping->MapKey(ShootAction, EKeys::RightMouseButton);
    }
    BindPressed(DodgeKey, &UPlayerActionComponent::Dodge);
    UInputAction* Crouch = BindPressed(CrouchKey, &UPlayerActionComponent::BeginCrouch);
    ActionInput->BindAction(Crouch, ETriggerEvent::Completed, this, &UPlayerActionComponent::EndCrouch);
    ActionInput->BindAction(Crouch, ETriggerEvent::Canceled, this, &UPlayerActionComponent::EndCrouch);
    InputSubsystem->AddMappingContext(ActionMapping, 0);
    Controller->PushInputComponent(ActionInput);
    BoundController = Controller;
}

void UPlayerActionComponent::UnbindPlayerInput()
{
    if (APlayerController* Controller = BoundController.Get())
    {
        Controller->PopInputComponent(ActionInput);
        if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer()))
        {
            Subsystem->RemoveMappingContext(ActionMapping);
        }
    }
    if (ActionInput)
    {
        ActionInput->DestroyComponent();
    }
    ActionInput = nullptr;
    ActionMapping = nullptr;
    BoundController.Reset();
}

bool UPlayerActionComponent::EquipPistol(UStaticMesh* Mesh)
{
    static const FName HandSocket(TEXT("RightHand"));
    static const FName MuzzleSocket(TEXT("Muzzle"));
    if (!Mesh || !Body || HasPistol() || !Body->DoesSocketExist(HandSocket))
    {
        return false;
    }
    HeldPistol = NewObject<UStaticMeshComponent>(Character, TEXT("HeldPistol"));
    HeldPistol->SetStaticMesh(Mesh);
    HeldPistol->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeldPistol->SetCastShadow(false);
    HeldPistol->SetupAttachment(Body, HandSocket);
    HeldPistol->SetRelativeTransform(PistolGrip);
    HeldPistol->SetVisibility(!bDodging || bDodgeRecovering);
    HeldPistol->RegisterComponent();

    PistolMuzzle = NewObject<USceneComponent>(Character, TEXT("PistolMuzzle"));
    if (HeldPistol->DoesSocketExist(MuzzleSocket))
    {
        PistolMuzzle->SetupAttachment(HeldPistol, MuzzleSocket);
    }
    else
    {
        PistolMuzzle->SetupAttachment(HeldPistol);
        PistolMuzzle->SetRelativeTransform(PistolMuzzleOffset);
    }
    PistolMuzzle->RegisterComponent();
    return true;
}

void UPlayerActionComponent::Shoot()
{
    if (!HasPistol() || !IsValid(PistolMuzzle) || !Vitals || Vitals->Health <= 0 || (bDodging && !bDodgeRecovering)) return;

    const FVector Start = PistolMuzzle->GetComponentLocation();
    FVector Direction = PistolMuzzle->GetForwardVector().GetSafeNormal2D();
    if (Direction.IsNearlyZero())
    {
        Direction = Character->GetActorForwardVector().GetSafeNormal2D();
    }
    APistolShot::Fire(Character, Start, Direction, ShotRange, ShotDamage, Body, RecoilPitch);
}

void UPlayerActionComponent::BeginCrouch()
{
    if (!bDodging)
    {
        Character->Crouch();
    }
}

void UPlayerActionComponent::EndCrouch()
{
    Character->UnCrouch();
}

void UPlayerActionComponent::Dodge()
{
    UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
    UAnimInstance* Animation = Body ? Body->GetAnimInstance() : nullptr;
    if (bDodging || Character->bIsCrouched || !Movement->IsMovingOnGround() || !DodgeRoll || !Animation)
    {
        return;
    }
    const float PlayRate = FMath::Max(DodgePlayRate, 0.01f);
    const float EffectiveRate = PlayRate * DodgeRoll->RateScale * Body->GlobalAnimRateScale;
    if (EffectiveRate <= 0.f)
    {
        return;
    }
    const float Duration = DodgeRoll->GetPlayLength() / EffectiveRate;
    const float BlendIn = FMath::Clamp(DodgeBlendInTime, 0.f, Duration * 0.25f);
    const float BlendOut = FMath::Clamp(DodgeBlendOutTime, 0.f, Duration * 0.25f);
    UAnimMontage* Montage = Animation->PlaySlotAnimationAsDynamicMontage(
        DodgeRoll, UPlayerLocomotionAnimInstance::FullBodySlot, BlendIn, BlendOut, PlayRate);
    if (!Montage)
    {
        return;
    }
    FOnMontageBlendingOutStarted BlendOutDelegate;
    BlendOutDelegate.BindUObject(this, &UPlayerActionComponent::OnDodgeBlendOut);
    Animation->Montage_SetBlendingOutDelegate(BlendOutDelegate, Montage);
    DodgeDirection = Character->GetPendingMovementInputVector().GetSafeNormal2D();
    if (DodgeDirection.IsNearlyZero())
    {
        DodgeDirection = Character->GetVelocity().GetSafeNormal2D();
    }
    if (DodgeDirection.IsNearlyZero())
    {
        DodgeDirection = Character->GetActorForwardVector().GetSafeNormal2D();
    }
    Character->SetActorRotation(DodgeDirection.Rotation());
    Movement->StopMovementImmediately();
    Movement->DisableMovement();
    DodgeElapsed = 0.f;
    DodgeDuration = Duration;
    bDodgeTravelBlocked = false;
    bDodgeRecovering = false;
    bDodging = true;
    if (HeldPistol)
    {
        HeldPistol->SetVisibility(false);
    }
}

void UPlayerActionComponent::AdvanceDodge(float DeltaTime)
{
    // Finish the displacement before the animation's recovery frames.
    const float TravelTime = FMath::Max(DodgeDuration * 0.70f, UE_SMALL_NUMBER);
    const float Before = FMath::SmoothStep(0.f, TravelTime, DodgeElapsed);
    DodgeElapsed += DeltaTime;
    const float After = FMath::SmoothStep(0.f, TravelTime, DodgeElapsed);
    if (!bDodgeRecovering && !bDodgeTravelBlocked && DodgeDistance > 0.f && After > Before)
    {
        FHitResult Hit;
        Character->AddActorWorldOffset(DodgeDirection * DodgeDistance * (After - Before), true, &Hit);
        bDodgeTravelBlocked = Hit.IsValidBlockingHit();
    }
    if (DodgeElapsed >= DodgeDuration)
    {
        FinishDodge();
    }
}

void UPlayerActionComponent::OnDodgeBlendOut(UAnimMontage*, bool bInterrupted)
{
    if (!bDodging)
    {
        return;
    }
    BeginDodgeRecovery();
    if (bInterrupted)
    {
        FinishDodge();
    }
}

void UPlayerActionComponent::BeginDodgeRecovery()
{
    if (bDodgeRecovering)
    {
        return;
    }
    bDodgeRecovering = true;
    Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    if (HeldPistol)
    {
        HeldPistol->SetVisibility(true);
    }
}

void UPlayerActionComponent::FinishDodge()
{
    BeginDodgeRecovery();
    bDodging = false;
}
