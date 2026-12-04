#pragma once

#include "Animation/AnimInstance.h"
#include "PlayerLocomotionAnimInstance.generated.h"

UCLASS(Transient)
class UPlayerLocomotionAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    static const FName FullBodySlot;
    void PlayPistolRecoil(float Pitch);
    float GetPistolRecoilPitch() const;

protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;

private:
    double RecoilStartTime = -1.;
    float RecoilStartPitch = 0.f;
    float RecoilPeakPitch = 0.f;
};
