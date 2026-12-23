#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "VMMovement.generated.h"

// CharacterMovement normally allows crouching while falling. Apply the same
// restriction to local movement, server simulation and saved move replays.
UCLASS()
class UVMMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    virtual bool CanCrouchInCurrentState() const override
    {
        return IsMovingOnGround() && Super::CanCrouchInCurrentState();
    }
};
