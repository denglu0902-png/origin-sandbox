// SPDX-License-Identifier: MPL-2.0
#include "OriginInput.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "InputCoreTypes.h"

using Cmd=EOriginAction;
void UOriginInput::AttachControls(UInputComponent* Input,UEnhancedInputLocalPlayerSubsystem* Local){
    auto* Enhanced=CastChecked<UEnhancedInputComponent>(Input);
    if(Subsystem.IsValid() && WorldMapping) Subsystem->RemoveMappingContext(WorldMapping);
    Subsystem=Local;
    BoundInput=Enhanced;
    Previous=0;
    WorldMapping=NewObject<UInputMappingContext>(this);
    Actions.Init(nullptr,int(Cmd::Count));
    auto Map=[&](Cmd C,FKey K,EInputActionValueType T=EInputActionValueType::Boolean){
        UInputAction* Action=NewObject<UInputAction>(this);
        Action->ValueType=T;
        Actions[int(C)]=Action;
        WorldMapping->MapKey(Action,K);
        Enhanced->BindActionValue(Action);
    };
    Map(Cmd::Forward,EKeys::W); Map(Cmd::Back,EKeys::S);
    Map(Cmd::Left,EKeys::A); Map(Cmd::Right,EKeys::D);
    Map(Cmd::LookX,EKeys::MouseX,EInputActionValueType::Axis1D);
    Map(Cmd::LookY,EKeys::MouseY,EInputActionValueType::Axis1D);
    Map(Cmd::Crouch,EKeys::LeftControl); Map(Cmd::Inspect,EKeys::Tab);
    Map(Cmd::Use,EKeys::LeftMouseButton); Map(Cmd::GrabLeft,EKeys::Q); Map(Cmd::Context,EKeys::E);
    Map(Cmd::TreeToggle,EKeys::F9); Map(Cmd::Backpack,EKeys::B); Map(Cmd::Place,EKeys::T); Map(Cmd::ReturnItem,EKeys::G);
    Map(Cmd::Craft,EKeys::F); Map(Cmd::Axe,EKeys::One); Map(Cmd::Timber,EKeys::Two);
    Map(Cmd::Board,EKeys::Three); Map(Cmd::Box,EKeys::Four); Map(Cmd::Shovel,EKeys::Five);
    Map(Cmd::Vent,EKeys::V); Map(Cmd::Dig,EKeys::RightMouseButton); Map(Cmd::Plan,EKeys::K);
    Map(Cmd::Joinery,EKeys::J);
    Map(Cmd::Design,EKeys::C); Map(Cmd::PartSlot,EKeys::Six);
    Map(Cmd::Accept,EKeys::Enter); Map(Cmd::Erase,EKeys::BackSpace); Map(Cmd::Undo,EKeys::Z);
    Map(Cmd::Wheel,EKeys::MouseWheelAxis,EInputActionValueType::Axis1D);
    Map(Cmd::Number0,EKeys::Zero); Map(Cmd::Number7,EKeys::Seven);
    Map(Cmd::Number8,EKeys::Eight); Map(Cmd::Number9,EKeys::Nine);
    Map(Cmd::Expand,EKeys::SpaceBar); Map(Cmd::Pan,EKeys::MiddleMouseButton);
    const Cmd Digits[]={Cmd::Number0,Cmd::Axe,Cmd::Timber,Cmd::Board,Cmd::Box,Cmd::Shovel,
        Cmd::PartSlot,Cmd::Number7,Cmd::Number8,Cmd::Number9};
    const FKey Pad[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,
        EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
    for(int I=0;I<10;I++) WorldMapping->MapKey(Actions[int(Digits[I])],Pad[I]);
    Map(Cmd::Precision,EKeys::LeftShift);WorldMapping->MapKey(Actions[int(Cmd::Precision)],EKeys::RightShift);
    Map(Cmd::ReleaseWood,EKeys::X);
    Map(Cmd::Workshop,EKeys::L);
    Map(Cmd::Restart,EKeys::R); Map(Cmd::Exit,EKeys::Escape);
    if(Local) Local->AddMappingContext(WorldMapping,0);
}
void UOriginInput::EndPlay(const EEndPlayReason::Type Reason){
    if(Subsystem.IsValid() && WorldMapping) Subsystem->RemoveMappingContext(WorldMapping);
    Super::EndPlay(Reason);
}
void UOriginInput::SubmitPose(const FOriginPose& Frame){
    const double Now=FPlatformTime::Seconds();
    if(Now-LastPose>.15) LeftReady=RightReady=false;
    Latest=Frame;
    if(Frame.Left.Palm.ContainsNaN() || Frame.Left.Contact.ContainsNaN()) Latest.Left.Valid=false;
    if(Frame.Right.Palm.ContainsNaN() || Frame.Right.Contact.ContainsNaN()) Latest.Right.Valid=false;
    if(Frame.Head.ContainsNaN()) Latest.HasHead=false;
    if(!Latest.Left.Valid) LeftReady=false;
    if(!Latest.Right.Valid) RightReady=false;
    LastPose=Now;
    Fresh=true;
}
void UOriginInput::EndTracking(){
    Latest={}; LastPose=-1; Injected=Queued=0;
    LeftReady=RightReady=Fresh=false;
}
void UOriginInput::SetAction(Cmd A,bool Held){
    if(A>=Cmd::Count) return;
    const uint64 Mask=FOriginControls::Bit(A);
    if(Held){if(!(Injected&Mask)) Queued|=Mask; Injected|=Mask;}
    else Injected&=~Mask;
}
FOriginControls UOriginInput::Read(){
    FOriginControls Out;
    Out.Down=Injected;
    if(auto* EC=BoundInput.Get()){
        for(int I=0;I<Actions.Num();I++){
            if(!Actions[I]) continue;
            const auto Value=EC->GetBoundActionValue(Actions[I]);
            if(I==int(Cmd::LookX)) Out.Look.X=Value.Get<float>();
            else if(I==int(Cmd::LookY)) Out.Look.Y=Value.Get<float>();
            else if(I==int(Cmd::Wheel)) Out.Wheel=Value.Get<float>();
            else if(Value.Get<bool>()) Out.Down|=Out.Bit(Cmd(I));
        }
    }
    Out.Motion=LastPose>=0;
    if(Out.Motion && FPlatformTime::Seconds()-LastPose<=.15){
        Out.Pose=Latest; Out.NewPose=Fresh;
        auto BindGrip=[&](const FOriginHand& H,bool& Ready,Cmd A){
            if(!H.Valid) Ready=false;
            else if(!H.Grip) Ready=true;
            else if(Ready) Out.Down|=Out.Bit(A);
        };
        BindGrip(Latest.Left,LeftReady,Cmd::GrabLeft);
        BindGrip(Latest.Right,RightReady,Cmd::GrabRight);
    }else if(Out.Motion){
        LeftReady=RightReady=false;
        Injected=Queued=0;
        Out.Down&=Out.Bit(Cmd::Exit)|Out.Bit(Cmd::Inspect);
    }
    Out.Pressed=(Out.Down & ~Previous)|Queued;
    Fresh=false; Queued=0; Previous=Out.Down;
    return Out;
}
