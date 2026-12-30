// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OriginInput.generated.h"

class UEnhancedInputComponent;
class UInputMappingContext;
class UInputAction;
class UEnhancedInputLocalPlayerSubsystem;

// Physical keys and XR controller buttons never appear in the simulation.
UENUM(BlueprintType)
enum class EOriginAction : uint8 {
    Forward,Back,Left,Right,Crouch,Inspect,Use,GrabLeft,Context,GrabRight,
    StowLeft,StowRight,Place,ReturnItem,Craft,Axe,Timber,Board,Box,
    Shovel,Vent,Restart,Exit,LookX,LookY,Dig,Plan,Joinery,Design,PartSlot,Accept,Erase,Undo,Wheel,
    Number0,Number7,Number8,Number9,Expand,Backpack,Pan,TreeToggle,Precision,ReleaseWood,Workshop,Count UMETA(Hidden)
};

USTRUCT(BlueprintType)
struct FOriginHand {
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadWrite) bool Valid=false;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) bool Grip=false;
    // Absolute map coordinates in centimetres, independent of the local render origin. Contact is palm centre or the held tool's working edge.
    UPROPERTY(EditAnywhere,BlueprintReadWrite) FTransform Palm=FTransform::Identity;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) FTransform Contact=FTransform::Identity;
};

USTRUCT(BlueprintType)
struct FOriginPose {
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadWrite) FOriginHand Left;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) FOriginHand Right;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) bool HasHead=false;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) FTransform Head=FTransform::Identity;
};

struct FOriginControls {
    uint64 Down=0,Pressed=0;
    FVector2D Look=FVector2D::ZeroVector;
    FOriginPose Pose;
    bool Motion=false,NewPose=false;
    float Wheel=0;
    static uint64 Bit(EOriginAction A){return uint64(1)<<uint8(A);}
    bool Held(EOriginAction A)const{return (Down&Bit(A))!=0;}
    bool Start(EOriginAction A)const{return (Pressed&Bit(A))!=0;}
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOriginTouch,bool,LeftHand,float,Strength);

UCLASS(ClassGroup=(Origin),meta=(BlueprintSpawnableComponent))
class UOriginInput : public UActorComponent {
    GENERATED_BODY()
public:
    void AttachControls(UInputComponent* Input,UEnhancedInputLocalPlayerSubsystem* Local);
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    FOriginControls Read();
    // Optional game-thread adapter. The pack has no dependency on an XR runtime.
    UFUNCTION(BlueprintCallable,Category="Origin|Tracking") void SubmitPose(const FOriginPose& Frame);
    UFUNCTION(BlueprintCallable,Category="Origin|Tracking") void EndTracking();
    UFUNCTION(BlueprintCallable,Category="Origin|Input") void SetAction(EOriginAction Action,bool Held);
    UPROPERTY(BlueprintAssignable,Category="Origin|Feedback") FOriginTouch OnTouch;
private:
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> WorldMapping;
    UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> Actions;
    TWeakObjectPtr<UEnhancedInputComponent> BoundInput;
    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> Subsystem;
    FOriginPose Latest;
    double LastPose=-1;
    uint64 Previous=0,Injected=0,Queued=0;
    bool Fresh=false,LeftReady=false,RightReady=false;
};
