// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "GroveGeometry.h"
#include "Fracture.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "ProceduralMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Fonts/SlateFontInfo.h"
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/PlayerController.h"
#include "OriginSmoke.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Origin, "Origin");

using namespace GroveArt;
using namespace Grove;
using Act=EOriginAction;
namespace {
const C Wood(.81,.43,.15);
const TCHAR* Label(Item I){
    static const FString Names[]={
        NSLOCTEXT("OriginItems", "Empty", "空手").ToString(),
        NSLOCTEXT("OriginItems", "Hatchet", "石斧").ToString(),
        NSLOCTEXT("OriginItems", "Log", "原木").ToString(),
        NSLOCTEXT("OriginItems", "Plank", "木板").ToString(),
        NSLOCTEXT("OriginItems", "Crate", "木箱").ToString(),
        NSLOCTEXT("OriginItems", "Shovel", "铲子").ToString(),
        NSLOCTEXT("OriginItems", "Clay", "黏土").ToString(),
        NSLOCTEXT("OriginItems", "Wet", "湿砖坯").ToString(),
        NSLOCTEXT("OriginItems", "Dry", "干砖坯").ToString(),
        NSLOCTEXT("OriginItems", "Charcoal", "木炭").ToString(),
        NSLOCTEXT("OriginItems", "Ash", "灰烬").ToString(),
        NSLOCTEXT("OriginItems", "Brick", "红砖").ToString(),
        NSLOCTEXT("OriginItems", "Slat", "木条").ToString(),
        NSLOCTEXT("OriginItems", "BrickMold", "木模").ToString(), TEXT("自制木件"),TEXT("木料余块"),TEXT("石刻刀")
    };
    static_assert(UE_ARRAY_COUNT(Names)==ItemCount);
    return *Names[I];
}
}
const TCHAR* AOriginWalker::ItemLabel(Grove::Item I){return Label(I);}
void AOriginWalker::WoodSound(bool FinalCut){
    // A short burst of wood noise followed by damped trunk resonances.
    constexpr int Rate=24000;
    USoundWaveProcedural* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);
    Wave->NumChannels=1;
    Wave->Duration=FinalCut?1.95f:.34f;
    TArray<int16> Samples;
    FRandomStream Noise(512);
    double Low=0;
    for(int I=0;I<Rate*Wave->Duration;++I){
        const double T=double(I)/Rate;
        double N=Noise.FRandRange(-1,1);
        Low=.93*Low+.07*N;
        double S=.43*N*exp(-89*T)+.36*sin(972*T)*exp(-23*T)+.19*sin(1770*T)*exp(-39*T);
        if(FinalCut) S+=Low*(.56*sin(PI*T/1.95)+1.7*exp(-12*FMath::Abs(T-1.78)));
        Samples.Add(int16(FMath::Clamp(S,-1.,1.)*30000));
    }
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    if(UAudioComponent* Voice=UGameplayStatics::SpawnSound2D(GetWorld(),Wave)){
        Voice->StopDelayed(Wave->Duration);
    }
}

AOriginMode::AOriginMode(){
    DefaultPawnClass=AOriginWalker::StaticClass();
    HUDClass=AOriginHUD::StaticClass();
}
AOriginWalker::AOriginWalker(){
    PrimaryActorTick.bCanEverTick=true;
    Controls=CreateDefaultSubobject<UOriginInput>(TEXT("InteractionInput"));
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Body")));
    MapLayer=CreateDefaultSubobject<USceneComponent>(TEXT("MapLayer"));
    MapLayer->SetupAttachment(RootComponent);
    MapLayer->SetAbsolute(true,true,true);
    View=CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    View->SetupAttachment(RootComponent);
    View->FieldOfView=88;
    Axe=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("StoneAxe"));
    Axe->SetupAttachment(View);
    Album=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("InventoryModels"));
    Album->SetVisibleInSceneCaptureOnly(true);
    Assembled=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("JoinedTable"));
    IconCamera=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("InventoryThumbnails"));
    IconCamera->SetupAttachment(RootComponent);
    IconCamera->SetAbsolute(true,true,true);
    IconCamera->bCaptureEveryFrame=IconCamera->bCaptureOnMovement=false;
    Album->SetupAttachment(RootComponent);
    Album->SetAbsolute(true,true,true);
    Assembled->SetupAttachment(MapLayer);
    for(auto* Mesh:{Album.Get(),Assembled.Get()}){
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetVisibility(false);
    }
    Album->SetCastShadow(false);
    Sample=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("WoodStudy"));
    MotorCase=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("MotorHousing"));
    MotorShaft=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("MotorShaft"));
    for(auto* Mesh:{Sample.Get(),MotorCase.Get(),MotorShaft.Get()}){
        Mesh->SetupAttachment(RootComponent);
        Mesh->SetAbsolute(true,true,true);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->SetVisibility(false);
        Mesh->SetVisibleInSceneCaptureOnly(true);
    }
    Lens=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("WoodPreview"));
    Lens->SetupAttachment(RootComponent);
    Lens->SetAbsolute(true,true,true);
    Lens->bCaptureEveryFrame=false;
    Lens->bCaptureOnMovement=false;
    Bench=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Workbench"));
    Bench->SetupAttachment(MapLayer);
    HeldLeft=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("HeldLeft"));
    HeldRight=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("HeldRight"));
    HeldLeft->SetupAttachment(View);
    HeldRight->SetupAttachment(View);
    Spade=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Shovel"));
    LeftPalm=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("LeftPalm"));
    RightPalm=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RightPalm"));
    WorkingClay=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ClayInMotion"));
    for(auto* M:{Spade.Get(),LeftPalm.Get(),RightPalm.Get(),WorkingClay.Get()}){
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetupAttachment(View);
        M->SetCastShadow(false);
    }
    Earth=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TerrainTiles"));
    Crumbs=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("LooseSoil"));
    Furnace=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ClayKiln"));
    ClayCursor=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("PlacementCursor"));
    ClayCursor->SetupAttachment(MapLayer);
    ClayCursor->SetCastShadow(false);
    ClayCursor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Firelight=CreateDefaultSubobject<UPointLightComponent>(TEXT("KilnGlow"));
    Firelight->SetupAttachment(Furnace);
    Firelight->SetRelativeLocation(V(-62,0,25));
    Firelight->SetCastShadows(false);
    Firelight->SetAttenuationRadius(198);
    Firelight->SetLightColor(C(1,.28,.057));
    Firelight->SetVisibility(false);
    Tree=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Pine"));
    Stump=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Base"));
    Forest=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Grove"));
    Chips=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Splinters"));
    for(auto* M : {Tree.Get(),Stump.Get(),Forest.Get(),Chips.Get(),Earth.Get(),Crumbs.Get(),Furnace.Get()}) {
        M->SetupAttachment(MapLayer);
    }
}
void AOriginWalker::BuildTree(){
    const auto& State=Stem().State;
    auto* Crown=Crowns[FocusTree].Get();
    auto* Root=Roots[FocusTree].Get();
    Geo Base,Top,Cut,Split,Needles;
    Cut.Scale=Split.Scale=32;
    const int Sides=FocusTree?40:192;
    for(int I=0;I<Sides;++I){
        double A=2*PI*I/Sides,B=2*PI*(I+1)/Sides;
        auto Ring=[&](double T,int Row){
            double Bite=State.Notch(T),R=State.Pine.Radius+.61*sin(T*7)+.34*cos(T*19)+.21*sin(T*61);
            double Tear=sin(T*47)*.38+.27*cos(T*83);
            if(Row==0) return Rad(T)*(R+11+4*sin(T*6));
            if(Row==1) return Rad(T)*(R+3+sin(T*6))+Up*46;
            if(Row==2) return Rad(T)*R+Up*(114-(2.25+Tear)*Bite);
            if(Row==3) return Rad(T)*(R-3.8*Bite)+Up*(114+Tear*Bite*.4);
            if(Row==4) return Rad(T)*R+Up*(114+(2.85-Tear)*Bite);
            return Rad(T)*State.Pine.TipRadius+Up*State.Pine.Height;
        };
        for(int J=0;J<5;J++){
            V O=J<3?V::ZeroVector:Up*114;
            V P=Ring(A,J)-O,Q=Ring(B,J)-O,D=Ring(A,J+1)-O,E=Ring(B,J+1)-O;
            if(J==2||J==3){
                Geo& G=J==2?Cut:Split;
                C Tint=C(.72,.44,.21)*float(.78+.12*cos(I*53));
                G.Strip(P,Q,D,E,Tint,A*.9,B*.9,0,(D-P).Size()/24);
                if(J==2 && (D-P).Size()>3 && I%3==0)
                    G.Tri(P,Q,P+Up*(1.7+sin(I*3.6))+Rad(A)*1.3,Tint);
            }else{
                Geo& G=J<2?Base:Top;
                auto Map=[&](V X,double T){return FVector2D(T/PI,-(X.Z+O.Z)/104);};
                C Tint=J==0?C(.57,.65,.45):C::White;
                G.Face(P,Q,D,Tint,Map(P,A),Map(Q,B),Map(D,A));
                G.Face(Q,E,D,Tint,Map(Q,B),Map(E,B),Map(D,A));
            }
        }
        V P=Ring(A,3)-Up*114,Q=Ring(B,3)-Up*114;
        const int Rings=FocusTree?6:36;
        for(int K=0;K<Rings;++K){
            double F=double(K)/Rings,G=double(K+1)/Rings;
            C Tint=C(.68,.39,.18)*float(.79+.09*sin(K*3.4)+.11*F);
            Cut.Tri(Up*114+P*F,Up*114+P*G,Up*114+Q*G,Tint);
            Cut.Tri(Up*114+P*F,Up*114+Q*G,Up*114+Q*F,Tint);
            Split.Tri(P*F,Q*G,P*G,Tint);
            Split.Tri(P*F,Q*F,Q*G,Tint);
        }
    }
    for(int I=0;I<11;I++){
        V D=Rad(I*2.4);
        Base.Tube(D*23+Up*(40+12*sin(I)),D*(72+17*cos(I))-Up*3,14,3,C(.5,.55,.41),12);
    }
    const int Branches=FocusTree?18:72;
    for(int I=0;I<Branches;I++){
        V D=Rad(I*2.4);
        V P=Up*(FocusTree?(State.Pine.Height-114.)*(.24+.71*I/Branches):165+I*7.4);
        double L=(141-I*(112./Branches))*(.89+.14*cos(I*73));
        Top.Tube(P,P+D*L+Up*17,3,.35,C(.51,.48,.4));
        for(int J=0;J<20;J++){
            V Start=P+(D*L+Up*17)*(.24+J*.038);
            V End=Start+Rad(I*2.4+sin(J*4.7)*1.3)*(L*.34)+Up*(11+9*sin(J*75));
            for(int K=0;K<10;K++){
                V U=FMath::Lerp(Start,End,K*.095);
                Needles.Tri(U,U+D*6+Up*2,U+Rad(K*2.4)*15+Up*11,C(.045,.095,.029)*float(.8+.35*sin(J)));
            }
        }
    }
    Base.Push(Root,1,TEXT("pine_bark")); Cut.Push(Root);
    Top.Push(Crown,1,TEXT("pine_bark")); Split.Push(Crown,2,TEXT("fine_grained_wood"));
    Needles.Push(Crown);
}
void AOriginWalker::BuildLogs(){
    auto* Crown=Crowns[FocusTree].Get();
    const auto& State=Stem().State;
    auto& Pieces=Stem().Pieces;
    Crown->ClearAllMeshSections();
    const double L=State.Pine.Height-114;
    if(Pieces.IsEmpty()) Pieces.Add(Piece{0,L});
    V D=Stem().Along();
    for(int I=0;I<Pieces.Num();I++){
        if(Pieces[I].Taken) continue;
        Geo Shell,Ends;
        auto Radius=[&](double S){return FMath::Lerp(State.Pine.Radius,State.Pine.TipRadius,S/L);};
        auto Center=[&](double S){
            return Up*S-D*(Radius(S)+SoilOffset(Stem().Base+D*(64+S))-Stem().Base.Z-.5);
        };
        const double Start=Pieces[I].Start,End=Start+Pieces[I].Length;
        const Grove::Fracture::EndGrain Butt(FMath::FloorToInt(Radius(Start)*20.+1.e-5)),Tip(FMath::FloorToInt(Radius(End)*20.+1.e-5));
        const V MidA=Center(Start),MidB=Center(End);
        auto Edge=[&](V Unit,double S){
            const bool First=S==Start;
            const double Jag=S>.01 && S<L-.01?(First?2.5:-2.5)+(First?Butt:Tip).Relief(Unit.X,Unit.Y):0.;
            return (First?MidA:MidB)+Unit*Radius(S)+Up*Jag;
        };
        for(int J=0;J<64;J++){
            double T=J*PI/32,U=(J+1)*PI/32;
            const V X=Rad(T),Y=Rad(U);
            Shell.Strip(Edge(X,Start),Edge(Y,Start),Edge(X,End),Edge(Y,End),C::White,T/PI,U/PI,-Start/104,-End/104);
            for(double S:{Start,End}){
                const int Rings=FocusTree?5:20;
                for(int K=0;K<Rings;K++){
                    double F=double(K)/Rings,G=double(K+1)/Rings;
                    C Tint=C(.54,.31,.14)*float(.93+.15*cos(K*2.8));
                    Ends.Tri(Edge(X*F,S),Edge(X*G,S),Edge(Y*G,S),Tint);
                    if(K) Ends.Tri(Edge(X*F,S),Edge(Y*G,S),Edge(Y*F,S),Tint);
                }
            }
        }
        Shell.Push(Crown,2*I+1,TEXT("pine_bark"));
        Crown->SetMaterial(2*I+2,Chips->GetMaterial(0));
        Ends.Push(Crown,2*I+2);
    }

}

void AOriginWalker::Say(FString Message){
    HintTime=Message.Len()>20?2.65f:1.85f; Hint=MoveTemp(Message);
}
void AOriginWalker::ShowItems(){
    Axe->SetVisibility(Pack.Left==Hatchet);
    Spade->SetVisibility(Pack.Right==Shovel);
    HeldLeft->ClearAllMeshSections();
    HeldRight->ClearAllMeshSections();
    for(int I=0;I<2;I++){
        Item What=I?Pack.Right:Pack.Left;
        if(What==Empty || What==Hatchet || What==Shovel) continue;
        Geo G;
        V P=V::ZeroVector;
        if(What==Offcut){
            MakeOffcut(I?HeldRight.Get():HeldLeft.Get(),0,Pack.HandWood[I]);
            continue;
        }
        if(What==Part){
            const auto& Plan=Pack.HandWood[I].Plan;
            const double Scale=33./FMath::Max3(Plan.Base.W,Plan.Base.H,Plan.Thickness);
            MakePart(I?HeldRight.Get():HeldLeft.Get(),0,Plan,Scale,V(0,0,-Plan.Thickness*Scale*.5));
            continue;
        }
        if(What==Log) G.Tube(P-V(11,0,8),P+V(17,0,10),6,5,C::White,24);
        if(What==Plank) Box(G,P,V(17,6,2),C::White);
        if(What==Crate){
            Box(G,P,V(8,8,7),C(.85,.7,.48));
            for(double Z:{-6.,6.}) Box(G,P+Up*Z,V(8.5,8.5,.85),C::White);
        }
        if(What==Clay) G.Tube(P-Up*4,P+Up*4,6,4.7,C(.58,.23,.12),11);
        if(What==Wet) Box(G,P,V(9,5,3),C(.66,.31,.16));
        G.Push(I?HeldRight:HeldLeft,0,What==Log?TEXT("pine_bark"):(What==Clay || What==Wet?TEXT("mossy_rock"):TEXT("fine_grained_wood")));
    }
    UpdateBench();
}
bool AOriginWalker::LeaveMode(){
    if(Rig.Placing){ReturnAssembly();return true;}
    if(PlacingSet){
        EndSetup(false);
        Pocket.Open=Pocket.Assembly=true;Pocket.Turning=false;InspectSet(true);
        return true;
    }
    if(Building){ToggleBench();return true;}
    if(!Planning) return false;
    Planning=SiteValid=Laying=Working=false;Pass=0.;ClayStroke.clear();WaitRelease=false;
    ClayCursor->SetVisibility(false);SelectChamber();
    Say(TEXT("已退出垒泥模式"));return true;
}
void AOriginWalker::Inventory(){
    AtTable=TableBuild.Ready() && (EyesOnMap()-Station).Size2D()<178;
    SelectChamber();
    auto* Room=ActiveChamber();
    auto Press=[&](Act Key){return Intent.Start(Key);};
    if(Stem().State.Age>=0 || Press(Act::Restart)) return;
    if(PlacingSet) return;
    if(!Planning && !Building && ManageCargo()) return;
    if(!Planning && !Building && Press(Act::ReleaseWood)){
        ReleaseWood(Intent.Held(Act::Precision));return;
    }
    if(!Planning && !Building && Press(Act::ReturnItem) && Intent.Held(Act::Precision)){
        const int Id=AimedStructure();
        if(InFlight) Say(TEXT("请等木件停稳"));
        else if(Id<0 || Objects[Id].Desk) Say(TEXT("请对准普通木装配体，工作桌需保留"));
        else Dismantle(Id);
        return;
    }
    if(!Building && !Planning && Press(Act::Joinery) && Intent.Held(Act::Precision)){BuildRack();return;}
    if(!Building && Press(Act::Joinery)){ToggleBench();return;}
    if(Building){
        if(Press(Act::Place) || Press(Act::Craft) || Press(Act::Plan) || Press(Act::Context) || Press(Act::Shovel))
            Say(TEXT("按 [Esc] 退出搭桌，再操作其他物品"));
        return;
    }
    if(!Planning && Press(Act::Plan)){
        if(!Pack.Bare()){Say(TEXT("先按 [E] 收起手里的物品，腾出双手"));return;}
        Planning=true;
        ClayCursor->SetVisibility(false);
        SiteValid=Laying=Working=false; Pass=0;
        SelectChamber();
        Say(TEXT("按住左键沿相邻格铺泥    右键取回    Shift + 右键敲墙    Esc 返回"));
        return;
    }
    if(Planning){
        if(Press(Act::Shovel) || Press(Act::Axe)){
            Planning=false;
            ClayCursor->SetVisibility(false);
        }else{
            if(Press(Act::Place) || Press(Act::Craft)) Say(TEXT("先按 [Esc] 退出垒泥模式"));
            return;
        }
    }
    auto Stash=[&](Item& Hand){
        Item I=Hand;
        if(Pack.Stow(Hand)) Say(FString::Printf(TEXT("%s 已放入背包"),Label(I)));
    };
    auto Take=[&](bool LeftSide){
        Item& Hand=LeftSide?Pack.Left:Pack.Right;
        if(Hand!=Empty){Say(TEXT("手里已有物品，按 [E] 收起")); return;}
        if(!Intent.Motion && CollectDrop(GroundTarget(),LeftSide)) return;
        int Pick=Nearby, PickupTree=NearbyTree;
        if(Intent.Motion){
            auto& HandPose=LeftSide?Intent.Pose.Left:Intent.Pose.Right;
            if(!HandPose.Valid) return;
            V Palm=HandPose.Palm.GetLocation();
            if(CollectDrop(GroundTarget(&Palm),LeftSide)) return;
            const double H=Palm.Z-SoilOffset(Palm);
            Pick=H>=-12 && H<100?FindWood(Palm,52,&PickupTree):-1;
        }
        if(Pick<0){Say(TEXT("再靠近一点，才能捡起原木")); return;}
        auto& Pieces=Stems[PickupTree].Pieces;
        const auto& State=Stems[PickupTree].State;
        auto* Crown=Crowns[PickupTree].Get();
        if(Pieces[Pick].Length>CarryLimit){Say(TEXT("原木太长，按 [1] 拿石斧，对准木头左键劈砍")); return;}
        Hand=Log;
        const auto& Segment=Pieces[Pick];
        double Radius=FMath::Lerp(State.Pine.Radius,State.Pine.TipRadius,
            (Segment.Start+Segment.Length)/(State.Pine.Height-114));
        Pack.InHand(Hand)={StockSize::FromLog(Segment.Length,Radius),{}};
        Pack.InHand(Hand).Moisture=Clock.Exposed(Stems[PickupTree].GroundSince);
        Say(LeftSide?TEXT("左手捡起原木    [C] 木工设计"):TEXT("右手捡起原木    [C] 木工设计"));
        Pieces[Pick].Taken=true;
        MarkTree(Stems[PickupTree]);
        Crown->SetMeshSectionVisible(2*Pick+1,false);
        Crown->SetMeshSectionVisible(2*Pick+2,false);
        ++Logs; Nearby=FindWood(MapPosition(),165,&NearbyTree);
        Controls->OnTouch.Broadcast(LeftSide,.23f);
    };
    if(Press(Act::Context)){
        if(Pack.Right!=Empty) Stash(Pack.Right);
        else if(Pack.Left!=Empty) Stash(Pack.Left);
        else Take(false);
    }else if(Press(Act::StowLeft) || Press(Act::StowRight)){
        if(Press(Act::StowLeft)) Stash(Pack.Left);
        if(Press(Act::StowRight)) Stash(Pack.Right);
    }else if(Press(Act::GrabLeft) || Press(Act::GrabRight)){
        if(Press(Act::GrabLeft)) Take(true);
        if(Press(Act::GrabRight)) Take(false);
    }else if(Press(Act::Place)){
        if(Room){
            auto& K=Room->Oven;
            if(K.Place(Pack)) Say(K.Load==Dry?TEXT("已放入干砖坯，按 [F] 点火烧砖"):TEXT("已放入原木    烧炭先按 [V] 封窑，再按 [F] 点火"));
            else Say(K.Limited?TEXT("先按 [V] 揭开窑盖"):K.Load!=Empty?TEXT("窑里已有东西"):TEXT("需要干砖坯或原木"));
        }else if(!TableBuild.Ready()) Say(TableBuild.Started()?TEXT("桌架还不能用，拿石斧和原木，面向桌架按 [J]"):TEXT("先备 2 段原木，按 [1] 拿石斧，再按 [J] 搭工作桌"));
        else if(!AtTable) Say(TEXT("请靠近工作桌，或面向搭好的窑"));
        else if(Pack.Table[0]==Part || ((Pack.Left==Part || Pack.Right==Part) && (Pack.OnTable || Pack.Bag[BrickMold])))
            Say(TEXT("请先腾空桌面，自制木件单独摆放"));
        else if(Pack.Place()){
            if(Pack.Table[0]==Part) Say(TEXT("木件已放到桌上    [G] 收回背包"));
            else Say(FString::Printf(TEXT("桌上的%s    %d / 4"),Label(Pack.Table[0]),Pack.OnTable));
        }
        else Say(Pack.OnTable==4?TEXT("材料已放齐，按 [F] 组装"):TEXT("按 [1] 拿石斧、[2] 拿原木，再按 [F] 劈木条"));
    }else if(Press(Act::ReturnItem)){
        if(Room){
            auto& K=Room->Oven;
            Item Output=K.Load;
            if(K.Collect(Pack)) Say(FString::Printf(TEXT("%s 已放入背包"),Label(Output)));
            else Say(K.Busy()?TEXT("正在烧制，请稍候"):K.Limited?TEXT("先按 [V] 揭开窑盖"):TEXT("窑里是空的"));
        }else if(AtTable && Pack.ReturnOne()) Say(TEXT("材料已收回背包"));
        else if(AtTable && Forms.Take(Pack)) Say(TEXT("干砖坯已放入背包"));
        else Say(AtTable && Forms.Board==Wet?TEXT("砖坯还没晾干"):TEXT("这里没有可取的物品"));
    }else if(Press(Act::Vent)){
        if(!Room && AtTable){
            if(!Forms.ToggleCover(Pack)) Say(TEXT("晾板雨棚需要 2 根木条"));
            else Say(Forms.Covered?TEXT("晾板搭好雨棚，雨天仍可晾干"):TEXT("已拆下雨棚，收回 2 根木条"));
        }else if(!Room) Say(TEXT("请靠近并面向搭好的窑或工作桌"));
        else if(!Room->Oven.Toggle(Pack,Room->Area()))
            Say(Room->Oven.Busy()?TEXT("正在烧制，请稍候"):FString::Printf(TEXT("封窑需要 %d 份黏土"),Room->Area()));
        else Say(Room->Oven.Limited?TEXT("已封窑，可以烧炭"):TEXT("已揭开窑盖，封口用的黏土已收回"));
    }else if(Press(Act::Craft)){
        if(Room && Room->Oven.Load!=Empty){
            auto& K=Room->Oven;
            const bool UseCoal=K.Load==Dry && Intent.Held(Act::Precision);
            switch(K.Light(Recipes,Pack,UseCoal)){
            case Kiln::Result::Occupied: Say(TEXT("正在烧制，请稍候"));break;
            case Kiln::Result::NoFuel: Say(UseCoal?TEXT("缺 1 份木炭    [F] 可用原木"):TEXT("还需要一段原木作燃料"));break;
            case Kiln::Result::WrongInput: Say(K.Load==Dry?TEXT("烧砖需要通风，先按 [V] 揭盖"):TEXT("先按 [G] 取出成品"));break;
            default: Say(FString::Printf(TEXT("用%s升温，正在烧制%s"),Label(K.Fuel),Label(K.Pending)));break;
            }
        }else if(Pack.Hew(Recipes)){
            WoodSound(false);
            Say(TableBuild.Ready()?TEXT("劈出 4 根木条，到工作桌旁按 [T] 逐根摆放"):TEXT("劈出 4 根木条，拿石斧按 [J] 先搭好工作桌"));
        }else if(AtTable && !Pack.OnTable && Pack.Bare() && Pack.Bag[BrickMold]){
            switch(Forms.Press(Recipes,Pack)){
            case BrickBench::Result::Filled:
                Say(TEXT("黏土已压实，按 [F] 提起木模"));
                Body.Grime[0]=FMath::Min(1.,Body.Grime[0]+.16);
                Body.Grime[1]=FMath::Min(1.,Body.Grime[1]+.16);
                Controls->OnTouch.Broadcast(true,.3f); HandLinger=.27;break;
            case BrickBench::Result::Released: Say(TEXT("湿砖坯已放到晾板上"));HandLinger=.27;break;
            case BrickBench::Result::BoardFull: Say(TEXT("晾板已占用，等砖坯晾干后按 [G] 取走"));break;
            default: Say(TEXT("装满木模需要 1 份黏土"));break;
            }
        }else{
            Item Result=Pack.Craft(Recipes,AtTable);
            if(Result==BrickMold) Say(TEXT("木模已做好，腾出双手后按 [F] 压入黏土"));
            else if(Result==Crate) Say(TEXT("木箱已做好    [4] 拿起    对准空地按 [X] 放下"));
            else if(Result!=Empty) Say(FString::Printf(TEXT("做好了%s"),Label(Result)));
            else Say(AtTable?TEXT("在工作桌上放齐 4 根木条或 4 段原木"):TEXT("用石斧劈原木可得木条，双手各拿一段原木可做木板"));
        }
    }else{
        Item Slot=Press(Act::Axe)?Hatchet:Press(Act::Timber)?Log:Press(Act::Board)?Plank:
            Press(Act::Box)?Crate:Press(Act::Shovel)?Shovel:Press(Act::PartSlot)?Part:Empty;
        if(Slot==Empty) return;
        Item& Hand=(Slot==Hatchet || (Slot!=Shovel && Pack.Right!=Empty))?Pack.Left:Pack.Right;
        if(!Pack.Bag[Slot]) Say(TEXT("背包里没有这件物品"));
        else if(!Pack.Equip(Slot,Hand)) Say(TEXT("先按 [E] 腾出手"));
        else if(Slot==Crate) Say(TEXT("对准前方约一米半的空地，按 X 放下木箱"));
        else if(Slot==Shovel){
            if(Pack.Left==Hatchet) Pack.Stow(Pack.Left);
            Say(TEXT("已拿起铲子    按住右键挖黏土    按住左键回填"));
        }else if(Slot==Hatchet && Pack.Right==Shovel) Pack.Stow(Pack.Right);
    }
    ShowItems();
    if(AtKiln) UpdateKiln();
}

void AOriginWalker::BeginPlay(){
    Super::BeginPlay();
    GameMenu.Load();
    UpdateBudget(0.,true);
    // Load the material with the other scene assets, before its first one-shot capture.
    Sample->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_cut_wood.M_cut_wood")));
    Say(TEXT("[B] 打开背包和装配    [Esc] 游戏菜单    按住 [Tab] 查看操作"));
    HintTime=3.5f;
    if(!LoadRules()) UE_LOG(LogTemp,Fatal,TEXT("Invalid Origin rules in Content/Rules/Origin.json"));
    SetActorLocationAndRotation(V(-120,0,164),FRotator::ZeroRotator);
    View->SetRelativeRotation(FRotator(Pitch,Yaw,0));
    UMaterialInterface* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/M_Forest.M_Forest"));
    MotorCase->SetMaterial(0,Mat);MotorShaft->SetMaterial(0,Mat);
    for(auto* M : {Tree.Get(),Stump.Get(),Forest.Get(),Chips.Get(),Axe.Get(),Earth.Get(),Spade.Get(),LeftPalm.Get(),RightPalm.Get(),Crumbs.Get(),Furnace.Get()}) {
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if(Mat) M->SetMaterial(0,Mat);
    }
    Tree->SetWorldLocation(Up*114);
    Stump->SetWorldLocation(V::ZeroVector);
    Forest->SetWorldLocation(V::ZeroVector);
    Earth->SetWorldLocation(V::ZeroVector);
    Crumbs->SetWorldLocation(V::ZeroVector);
    BuildEquipment();
    Crowns.Add(Tree);Roots.Add(Stump);BuildTree();
    BuildBenchParts();
    for(auto* Mesh:{HeldLeft.Get(),HeldRight.Get()}){
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
    }
    Furnace->SetWorldLocation(V::ZeroVector);
    BuildClayTools();
    ShowItems();
    Geo Haft,Flint,Wrap;
    Haft.Scale=24; Flint.Scale=19; Wrap.Scale=6;
    for(int I=0;I<26;I++){
        auto Handle=[](double Z,double T){
            return V(-1.5*sin(Z*.089),0,Z)+Rad(T)*(1.62+.27*cos(Z*.13)+.07*sin(T*5+Z*.3));
        };
        double H=-3+I*2;
        for(int J=0;J<24;J++){
            double A=J*PI/12,B=(J+1)*PI/12;
            Haft.Strip(Handle(H,A),Handle(H,B),Handle(H+2,A),Handle(H+2,B),C(.52,.37,.23),A*.16,B*.16,-H/23,-(H+2)/23);
            if(I==25) Haft.Tri(Up*49+V(1,0,0),Handle(49,A),Handle(49,B),C(.6,.44,.3));
        }
    }
    const V Rim[]={{-5,0,43},{-4.4,0,45},{-2,0,46.4},{3,0,47},{8,0,47.8},{12,0,49.1},{14,0,49.6},
        {15.2,0,48.4},{16,0,46},{16.3,0,44},{16.1,0,42},{15.3,0,39.4},{14,0,37.8},{12,0,38.3},{8,0,39.9},{4,0,40.5},{-1,0,40.7},{-4,0,41.5}};
    for(double Sign : {-1.,1.}){
        auto Flake=[&](int J,int K){
            V P=Rim[J%18],Core(4,0,44);
            double F=K/5.;
            return FMath::Lerp(P,Core,F)+V(.36*sin(J%18*17+K),Sign*(2.64*sqrt(F)+.19*sin(J%18*37+K)*sin(F*PI)),.32*cos(J%18*39+K))*sin(PI*F)+V(0,Sign*2.8*F*F,0);
        };
        for(int J=0;J<18;J++) for(int K=0;K<5;K++){
            V A=Flake(J,K),B=Flake(J+1,K),D=Flake(J,K+1),E=Flake(J+1,K+1);
            C Hue=C(.65,.73,.79)*float((K==0?1.48:1)+.13*sin(J*39+K));
            auto Map=[](V P){return FVector2D(P.X,-P.Z)/23;};
            Flint.Face(A,B,D,Hue,Map(A),Map(B),Map(D));
            Flint.Face(B,E,D,Hue*.93f,Map(B),Map(E),Map(D));
        }
    }
    for(int I=0;I<12;I++){
        auto Band=[&](double T,double Side){
            double H=I<6?35.2+I*.94+.16*sin(2*T+I):43.65+(I-8.5)*.87+(I%2?1:-1)*3.1*cos(T);
            double R=I<6?1.98+.09*cos(I):3.33+.05*(I-6);
            double X=I<6?-1.5*sin(H*.089):1.02;
            return V(X+(I<6?R:2.16)*cos(T),R*sin(T),H+Side);
        };
        for(int J=0;J<40;J++){
            double A=J*PI/20,B=(J+1)*PI/20;
            C Tint=C(1,.95,.82)*float(.92+.1*cos(I*31));
            Wrap.Strip(Band(A,-.5),Band(B,-.5),Band(A,.48),Band(B,.48),Tint,A,B,I*.2,I*.2+.18);
            Wrap.Tube(Band(A,.48),Band(B,.48),.064,.064,Tint*.42f,5);
        }
    }
    Haft.Push(Axe,0,TEXT("fine_grained_wood"));
    Flint.Push(Axe,1,TEXT("dark_rock_02"));
    Wrap.Push(Axe,2,TEXT("brown_leather"));
    Axe->SetCastShadow(false);
    Geo Land,Rocks;
    Rocks.Scale=95;
    // Separate the existing camp's rock/plant stream from the new forest.
    FRandomStream Rand(-1090756205);
    auto Ground=[&](V P){P.Z=SoilOffset(P)-.5;return P;};
    for(int I=0;I<255;I++){
        V P=Ground(Rad(I*2.4)*Rand.FRandRange(130,1550));
        if((P-BenchClearing).Size2D()<143 || (P-ClearSite).Size2D()<152 || (P-ClayBank).Size2D()<151) continue;
        double R=Rand.FRandRange(5,25)*(P.Size2D()>500?3:1);
        if(R>11) Boulders.Add(V(P.X,P.Y,R*1.12));
        auto Stone=[&](int J,int K){
            double T=J*PI/6,U=K*.42;
            return P+(Rad(T)*(cos(U)*(1+.12*sin(T*5+I)))+Up*(sin(U)*.7-.25))*R;
        };
        for(int J=0;J<12;J++) for(int K=0;K<4;K++){
            C Hue(.65,.72,.59);
            Rocks.Tri(Stone(J,K),Stone(J+1,K),Stone(J,K+1),Hue);
            Rocks.Tri(Stone(J+1,K),Stone(J+1,K+1),Stone(J,K+1),Hue);
        }
    }
    // Only decorative plants use the startup tier. Rock and resource locations are unchanged.
    const int Blades=Reduced?1800:4400,Fronds=Reduced?54:115;
    for(int I=0;I<Blades;I++){
        V P=Ground(Rad(I*2.4)*Rand.FRandRange(85,1550));
        if((P-ClearSite).Size2D()<108 || (P-BenchClearing).Size2D()<82 || (P-ClayBank).Size2D()<108) continue;
        double H=Rand.FRandRange(7,36)*FMath::Clamp((P.Size2D()-65)/220.,.17,1.);
        C Leaf=C(.102,.158,.034)*Rand.FRandRange(.36,1.35);
        for(int J=0;J<7;J++){
            V D=Rad(I+J*2.4),W=(Up^D)*.53;
            V S=P+D*2,M=S+(D*.2+Up*.56)*H,E=M+(D*.5+Up*Rand.FRandRange(.08,.61))*H;
            Land.Tri(S-W,S+W,M-W,Leaf*.54f);
            Land.Tri(S+W,M+W,M-W,Leaf*.54f);
            Land.Tri(M-W,M+W,E,Leaf);
        }
    }
    for(int I=0;I<Fronds;I++){
        V P=Ground(Rad(I*2.4)*Rand.FRandRange(170,970));
        if((P-ClearSite).Size2D()<161 || (P-BenchClearing).Size2D()<119 || (P-ClayBank).Size2D()<157) continue;
        for(int J=0;J<8;J++){
            V D=Rad(I+J*2.4),W=Up^D;
            double H=Rand.FRandRange(30,81);
            auto Frond=[&](double T){return P+(D*T*T+Up*T*(1.6-T))*H;};
            C Hue=C(.092,.186,.039)*Rand.FRandRange(.44,1.18);
            for(int K=0;K<12;K++){
                double T=K/12.;
                V S=Frond(T),E=Frond(T+.084);
                Land.Tri(S-W*.36,S+W*.36,E,Hue);
                if(K<3) continue;
                for(double Sign:{-1.,1.}){
                    V Q=E+(W*Sign+D*.41+Up*.12)*H*.18*sin(T*PI);
                    Land.Tri(S,Q,E,Hue*float(.5+.55*T));
                }
            }
        }
    }
    Land.Push(Forest);
    Forest->SetMaterial(1,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_forest_ground_04.M_forest_ground_04")));
    UpdateTerrain();BendPlants();
    Rocks.Push(Forest,3,TEXT("mossy_rock"));
    auto* Sun=GetWorld()->SpawnActor<ADirectionalLight>();
    Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
    Sun->SetActorRotation(FRotator(-34,57,0));
    Sun->GetLightComponent()->SetIntensity(4);
    Sun->GetLightComponent()->SetLightColor(C(1,.85,.63));
    auto* Fill=GetWorld()->SpawnActor<ADirectionalLight>();
    Fill->GetLightComponent()->SetMobility(EComponentMobility::Movable);
    Fill->SetActorRotation(FRotator(-36,-34,0));
    Fill->GetLightComponent()->SetCastShadows(false);
    Fill->GetLightComponent()->SetIntensity(1.65f);
    Fill->GetLightComponent()->SetLightColor(C(.65,.8,1));
    auto* Fog=GetWorld()->SpawnActor<AExponentialHeightFog>();
    Fog->GetComponent()->SetMobility(EComponentMobility::Movable);
    Fog->GetComponent()->SetFogDensity(.24f);
    Fog->GetComponent()->SetFogInscatteringColor(C(.38,.5,.59));
    StartWorld();
}

void AOriginWalker::SetupPlayerInputComponent(UInputComponent* Input){
    Super::SetupPlayerInputComponent(Input);
    auto* Player=CastChecked<APlayerController>(GetController());
    Controls->AttachControls(Input,ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer()));
}
void AOriginWalker::MarkHit(V Where){
    Impact=Where;
    const auto& State=Stem().State;
    BuildTree(); BurstAge=0; Flash=.16f;
    WoodSound(State.Cuts==5);
    Controls->OnTouch.Broadcast(true,.85f);
}
void AOriginWalker::Tick(float Dt){
    Super::Tick(Dt);
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC) return;
    Intent=Controls->Read();
    Stream(Dt);
    FinishSave(false);
    if(!GameMenu.Open && (FlyingDrops || !PendingDrops.IsEmpty())) DropStep(FMath::Min(.25f,Dt));
    if(InFlight && !GameMenu.Open) GravityStep(FMath::Min(.25f,Dt));
    if(!Saves.Path.IsEmpty() && !GameMenu.Open && !ReadOnlyWorld){
        SaveClock+=FMath::Min(Dt,.5f);
        if(SaveClock>=90. && !InFlight && !FlyingDrops && !Working && !Rig.Placing && !PlacingSet && Stem().State.Age<0){
            if(!SaveWorld(true)){Say(TEXT("自动保存失败，请在 Esc 菜单重试"));SaveClock=0.;}
        }
    }
    const bool InMenu=EditMenu();
    if(!InMenu) AdvanceJobs(Dt);
    if(InMenu || EditOptions(Dt) || CargoWindow() || EditWorkshop() || (!Hauling && (EditAssembly(Dt) || (!Rig.Placing && (OpenPack(Dt) || EditWood(Dt)))))){
#if !UE_BUILD_SHIPPING
        Grove::SmokeTick(*this,*PC,Dt);
#endif
        return;
    }
    if(Rig.Placing && Intent.Start(Act::Dig)){ReturnAssembly();return;}
    HintTime-=Dt;
    const double PriorYaw=Yaw;
    Yaw+=Intent.Look.X*.13;
    Pitch=FMath::Clamp(Pitch+Intent.Look.Y*.13,-77.,74.);
    const double A=FMath::DegreesToRadians(Yaw), P=FMath::DegreesToRadians(Pitch);
    auto Held=[this](Act Key){return Intent.Held(Key)?1.:0.;};
    V Step=Rad(A)*(Held(Act::Forward)-Held(Act::Back))+Rad(A+PI/2)*(Held(Act::Right)-Held(Act::Left));
    const V Prev=MapPosition();
    if(!Walking || !LastWalk.Equals(Prev,.02)){
        Walking=true;FootMass=Vertical=0.;Airborne=false;
        PlatformAt(Prev,Prev.Z-120.+.1,FootPlane);
    }
    V Pos=Prev+Step.GetSafeNormal()*FMath::Min(Dt,.08f)*225*Pace();
    Pos.Z=0;
    Pos.X=FMath::Clamp(Pos.X,-TravelLimit,TravelLimit);
    Pos.Y=FMath::Clamp(Pos.Y,-TravelLimit,TravelLimit);
    if(Pos.Size2D()<60.) Pos=Pos.GetSafeNormal2D()*60.;
    if(!Step.IsNearlyZero()){
        if(BlockedRegion(Pos)) Pos=Prev;
        EnsureGround(Pos);
        WalkAround(Pos,Prev);
        if(Pos.GetAbsMax()>TravelLimit){Pos=Prev;Say(TEXT("已到当前版本的探索边界"));}
        else if(FMath::Max(FMath::Abs(Pos.X),FMath::Abs(Pos.Y))>=TravelLimit) Say(TEXT("已到当前版本的探索边界"));
        if(BlockedRegion(Pos)) Pos=Prev;
        EnsureGround(Pos);
    }
    if(Hauling && (PriorYaw!=Yaw || (Pos-Prev).SizeSquared2D()>.0001) && !MoveCargo(Pos,Yaw)){
        Yaw=PriorYaw;Pos=Prev;
        if(HintTime<=0.) Say(TEXT("前方受阻    试着后退、转向或按 X 放下"));
    }
    if(!Airborne && !Step.IsNearlyZero()) Footfall(Pos,(Pos-Prev).Size2D());
    const bool Jump=!Hauling && Intent.Start(Act::Expand) && !Rig.Placing && !Building && !Planning && !PlacingSet && !Working;
    GravityWalk(Pos,Dt,Jump,Held(Act::Crouch)>0.);
    LastWalk=Pos;
    MoveOnMap(Pos);
    if(Intent.Pose.HasHead) View->SetWorldLocationAndRotation(ScenePoint(Intent.Pose.Head.GetLocation()),Intent.Pose.Head.GetRotation());
    else View->SetRelativeLocationAndRotation(V::ZeroVector,FRotator(Pitch,Yaw,0));
    const bool CanReset=IsTestSession && Saves.Path.IsEmpty();
    if(Intent.Start(Act::Restart) && !CanReset){
        Say(GameMenu.Practice?TEXT("练习场不会保存，重新打开即可重试"):TEXT("世界会自动保存。按 Esc 可手动保存或退出"));
        return;
    }
    if(Intent.Start(Act::Restart) && CanReset){
        Logs=0; Pack={}; Forms={}; Clock={}; Masonry={}; ActiveOvens.clear();
        Shop={};
        while(!Racks.IsEmpty()) RemoveRack(Racks.Num()-1);
        ResetCargo(); ResetAssembly(); EndSetup(false); Furniture={}; Pocket={};
        TableBuild={}; Station=V::ZeroVector;
        Building=BenchSite=AtTable=false;
        Planning=SiteValid=AtKiln=Laying=Digging=WaitRelease=false;
        ClayCursor->SetVisibility(false);
        Firelight->SetVisibility(false); Furnace->ClearAllMeshSections();
        Pass=0; Working=false; HandLinger=0; CrumbAge=1;
        LastTracked[0]=LastTracked[1]=false;
        ShowItems();
        ResetStand();
        Say(TEXT("已重置本轮物品和建筑，地形保留"));
    }
    Flash=FMath::Max(0.f,Flash-Dt);
    if(Rig.Placing){
        FitAssembly(Dt);
#if !UE_BUILD_SHIPPING
        Grove::SmokeTick(*this,*PC,Dt);
#endif
        return;
    }
    SelectStem(EyesOnMap(),View->GetForwardVector()*201.);
    if(!Hauling) Swing(Dt);
    auto& State=Stem().State;
    const V Local=Pos-Stem().Base;
    InReach=!Intent.Motion && Pack.Left==Hatchet && State.Target(Local.X,Local.Y,Local.Z,A,P)>=0;
    UpdateFall();
    Nearby=FindWood(Pos,165,&NearbyTree);
    AimedLog=-1;
    if(Stem().Landed() && Pack.Left==Hatchet && Pack.Right==Empty && !PlacingSet && !Building && !Intent.Motion){
        V Contact;
        AimedLog=WoodContact(EyesOnMap(),View->GetForwardVector()*201.,AimedDistance,Contact);
        if(AimedLog>=0){
            const auto& Section=Stem().Pieces[AimedLog];
            InReach=AimedDistance-Section.Start>=MinCutLength &&
                Section.Start+Section.Length-AimedDistance>=MinCutLength;
        }
    }
    if(AimedLog>=0 && NearbyTree==FocusTree && Nearby>=0){
        NearbyTree=FocusTree;Nearby=AimedLog;
    }
    Inventory();
    if(!Hauling && OpenBox<0) WorkGround(Dt);
    else {CanWork=CanDig=Working=Digging=false;Pass=0.;}
    UpdateCue(Dt);
    AnimateTools(Dt);
    BurstAge+=Dt;
    Chips->SetVisibility(BurstAge<.68);
    if(BurstAge<.68){
        Geo Debris;
        FRandomStream Rand(State.Cuts+9);
        for(int I=0;I<19;I++){
            const double T=BurstAge;
            V Spin=Rad(Rand.FRandRange(-1.3,1.3)+HitAzimuth);
            V Point=Impact+Spin*Rand.FRandRange(65,190)*T+Up*(Rand.FRandRange(40,205)*T-490*T*T);
            if(Point.Z>1) Debris.Tube(Point,Point+Spin*4*cos(T*32)+Up*4*sin(T*32),.85,.25,Wood,3);
        }
        Chips->SetRelativeLocation(Impact);
        Debris.PushLocal(Chips,Impact);
    }
#if !UE_BUILD_SHIPPING
    Grove::SmokeTick(*this,*PC,Dt);
#endif
}
void AOriginHUD::DrawHUD(){
    Super::DrawHUD();
    auto* Walker=Cast<AOriginWalker>(GetOwningPawn());
    if(!Walker || !Canvas) return;
    if(Walker->GameMenu.Open){
        if(Walker->Rig.Open) DrawAssembly(*Walker);
        else if(Walker->Pocket.Open) DrawPack(*Walker);
        else if(Walker->Sketch.Open) DrawDraft(*Walker);
        DrawMenu(*Walker);return;
    }
    if(Walker->Options.Open()){DrawOptions(*Walker);return;}
    if(Walker->Shop.Open){DrawWorkshop(*Walker);return;}
    if(Walker->OpenBox>=0){DrawCargo(*Walker);return;}
    if(Walker->Rig.Open){DrawAssembly(*Walker);return;}
    if(Walker->Pocket.Open){DrawPack(*Walker);return;}
    if(Walker->Sketch.Open){DrawDraft(*Walker);return;}
    float X=Canvas->SizeX*.5f,Y=Canvas->SizeY*.5f;
    const C Ink=(Walker->CanWork || Walker->CanDig)?C(.54,.98,.7):Walker->InReach?C(1,.64,.16):C::White;
    DrawRect(C(0,0,0,.6f),X-3,Y-3,6,6);
    DrawRect(Ink,X-2,Y-2,4,4);
    if(Walker->InReach || Walker->Flash>0){
        const float Gap=6+Walker->Flash*45;
        for(float Side : {-1.f,1.f}){
            DrawLine(X+Side*Gap,Y,X+Side*(Gap+5),Y,Ink,2);
            DrawLine(X,Y+Side*Gap,X,Y+Side*(Gap+5),Ink,2);
        }
    }
    const bool Details=Walker->Intent.Held(Act::Inspect);
    const float Size=FMath::Clamp(FMath::Min(X/640.f,Y/360.f),.72f,2.25f);
    if(Walker->Stem().State.Fall<1. && (Walker->Flash>0 || (Details && Walker->InReach))) for(int I=0;I<5;I++) DrawRect(I<Walker->Stem().State.Cuts?Wood:C(.08,.08,.08,.7),X-58+I*24,Canvas->SizeY-(Details?62*Size:60),20,6);
    auto& W=*Walker;
    // Rasterise at the displayed size so fine strokes in Chinese characters stay legible.
    struct FHudLine final : FCanvasTextItem {
        using FCanvasTextItem::FCanvasTextItem;
        using FCanvasTextItem::GetTextSize;
    };
    const FSlateFontInfo DefaultFont=GEngine->GetMediumFont()->GetLegacySlateFontInfo();
    auto Panel=[&](const FString& S,float CX,float CY,float Scale,C Tint){
        if(S.IsEmpty()) return;
        FSlateFontInfo Font=DefaultFont;
        Font.Size=FMath::Max(10.f,FMath::RoundToFloat(13.f*Scale));
        FHudLine TextLine(FVector2D::ZeroVector,FText::FromString(S),Font,Tint);
        FVector2D Extent=TextLine.GetTextSize(1.f);
        const float Padding=12.f*Size;
        const float MaxWidth=FMath::Max(1.f,2*X-4*Padding);
        if(Extent.X>MaxWidth){
            TextLine.Scale=FVector2D(1.,1.)*(MaxWidth/Extent.X);
            Extent=TextLine.GetTextSize(1.f);
        }
        const float L=FMath::RoundToFloat(FMath::Clamp(float(CX-.5*Extent.X),Padding+4,2*X-float(Extent.X)-Padding-4));
        const float Top=FMath::RoundToFloat(CY-.5f*float(Extent.Y));
        DrawRect(C(.009,.015,.013,.82f),L-Padding,Top-5*Size,Extent.X+2*Padding,Extent.Y+10*Size);
        TextLine.Position=FVector2D(L,Top);
        Canvas->DrawItem(TextLine);
    };
    C Gold(.99,.8,.48);
    auto& Bag=W.Pack.Bag;
    auto Bar=[&](float Top,float Alpha,C Tint){
        const float Span=100*Size;
        DrawRect(C(.009,.015,.013,.8),X-Span,Top,Span*2,5);
        DrawRect(Tint,X-Span,Top,Span*2*Alpha,5);
    };
    if(W.Rig.Placing){
        if(W.Working) Bar(Y+26,W.Pass,C(.54,.98,.7));
        else{
            FString Help=W.Rig.Info;
            if(W.ReleaseRisk) Help+=TEXT("    Shift + 按住左键试放，散件落地后可捡取");
            else if(W.BenchSite) Help=W.Candidate.Site.Z>W.SoilOffset(W.Candidate.Site)+.01?
                TEXT("支撑稳定    按住左键叠放"):TEXT("按住左键放下");
            Panel(Help+TEXT("    滚轮旋转    Esc 返回装配"),X,2*Y-78*Size,Size,W.BenchSite && !W.ReleaseRisk?C(.54,.98,.7):Gold);
        }
        return;
    }
    if(W.Working){
        Bar(Y+26,W.Pass,C(.54,.98,.7));
        if(W.CanDig && W.Intent.Held(Act::Dig) && !Details)
            Panel(FString::Printf(TEXT("背包里的黏土    %d 份"),Bag[Clay]),X,Y+56*Size,Size,Gold);
        if(W.Pack.Right!=Shovel && !W.Planning && !W.Building && !W.PlacingSet) Bar(Y+35,W.Body.Energy/W.Body.Capacity,Gold);
    }
    if(W.HintTime>0 && !W.Working && !Details) Panel(W.Hint,X,Y+52*Size,Size,Gold);
    if(!Details){
        if(!W.Working && W.HintTime<=0. && W.Options.Visible>0. && !W.Options.Cue.IsEmpty())
            Panel(W.Options.Cue,X,Y+54*Size,Size,Gold);
        return;
    }
    if(W.Hauling){
        Panel(W.CargoHelp(),X,2*Y-75*Size,Size,Gold);
        Panel(TEXT("[Esc] 游戏菜单    搬运时可保存"),X,28*Size,Size,C::White);
        return;
    }
    const auto Sky=W.Clock.Current();
    const int Minute=W.Clock.Minute();
    Panel(FString::Printf(TEXT("%02d:%02d   %s    体力 %.0f    负重 %.1f kg    B 背包"),
        Minute/60,Minute%60,Sky==Weather::Rain?TEXT("阵雨"):Sky==Weather::Wind?TEXT("有风"):TEXT("晴"),
        W.Body.Energy,W.CarryKg()),X,31*Size,Size,C::White);
    Panel(FString::Printf(TEXT("Q  左手  %s       E  右手  %s"),Label(W.Pack.Left),Label(W.Pack.Right)),X,2*Y-33*Size,Size,Gold);
    FString Action;
    if(W.PlacingSet){
        Action=TEXT("绿框内按住左键放置榫卯工作桌    Esc 返回装配");
    }else if(W.Building){
        Action=W.TableBuild.Started()?TEXT("按住左键铺桌面    [Esc] 暂停"):TEXT("按住左键立桌架    [Esc] 取消选址");
        const TCHAR* Help=W.TableBuild.Started()?(W.BenchSite?TEXT("已完成桌架，还需 1 段原木"):TEXT("靠近并看向桌架")):
            (W.BenchSite?TEXT("绿框内可以搭桌，桌架和桌面各用 1 段原木"):TEXT("低头看向平地，避开石头、树根和泥墙"));
        Panel(Help,X,2*Y-136*Size,Size,Gold);
    }else if(W.Planning){
        Action=TEXT("左键垒泥    右键取回顶层    Shift + 右键敲掉瞄准层    Esc 退出");
        FString Help=!Bag[Clay]?TEXT("黏土用完了，可以取回已垒的泥，或去挖土"):
            W.Masonry.Locked(W.Target)?TEXT("先揭开窑盖，取空窑内的物品"):
            !W.SiteValid?TEXT("请走近些，或换一块空地"):
            W.Masonry.LowEdges.count(W.Target)?TEXT("这处墙还不够高，再垒一层"):
            FString::Printf(TEXT("此处高度  %d / %d 层      可用的窑  %d 座"),W.Masonry.Height(W.Target),ClayField::Limit,int(W.Masonry.Chambers.size()));
        Panel(Help,X,2*Y-136*Size,Size,Gold);
        if(W.Masonry.Chambers.empty())
            Panel(NSLOCTEXT("OriginHud", "KilnTip", "中间留空，四周连同四角至少垒两层").ToString(),X,2*Y-178*Size,Size*.94f,C::White);
    }else if(W.CanDig) Action=TEXT("按住右键挖黏土    按住左键回填");
    else if(auto* Room=W.ActiveChamber()){
        const auto& K=Room->Oven;
        if(K.Busy()){
            const TCHAR* Phase=K.Stage()==Kiln::Phase::Heating?TEXT("升温"):K.Stage()==Kiln::Phase::Soaking?TEXT("保温"):TEXT("冷却");
            Action=FString::Printf(TEXT("%s    %s  %d%%    燃料 %s%s"),Label(K.Pending),Phase,
                FMath::FloorToInt(K.Elapsed/K.Duration*100.),Label(K.Fuel),
                !K.Limited && K.Burning() && W.Clock.Current()==Weather::Rain?TEXT("    雨中减速"):TEXT(""));
        }
        else if(K.Limited) Action=K.Load==Log?TEXT("已封窑    [F] 点火烧炭    [V] 揭盖"):TEXT("[V] 揭开窑盖");
        else if(K.Load==Dry) Action=TEXT("干砖坯    [F] 原木点火    [Shift + F] 木炭快烧    [G] 取回");
        else if(K.Load==Log) Action=FString::Printf(TEXT("烧炭先按 [V] 封窑（%d 份黏土）    [F] 点火    [G] 取回"),Room->Area());
        else if(K.Load!=Empty) Action=FString::Printf(TEXT("[G] 取出%s"),Label(K.Load));
        else Action=TEXT("空窑    [T] 放入干砖坯或原木    [K] 改建");
    }else if(W.Pack.Left==Hatchet && (W.Pack.Right==Log || W.Pack.Right==Plank))
        Action=TEXT("[F] 劈成四根木条");
    else if(W.AtTable){
        Panel(W.Forms.Covered?TEXT("晾板有雨棚    [V] 拆下并收回 2 根木条"):TEXT("晾板露天    [V] 用 2 根木条搭雨棚"),X,2*Y-136*Size,Size,Gold);
        if(W.Forms.Board==Wet && !W.Pack.OnTable){
            const double Rate=W.Forms.DryRate(W.Clock.Current());
            Action=Rate>0.?FString::Printf(TEXT("按当前天气还需晾 %.1f 秒    %s"),W.Forms.Left/Rate,
                W.Forms.InFrame==Wet?TEXT("下一块已压好"):TEXT("晾干后按 [G] 取走")):TEXT("阵雨中暂停晾坯    搭雨棚或等雨停");
        }else if(W.Forms.Board==Dry && !W.Pack.OnTable) Action=TEXT("[G] 取走晾干的砖坯");
        else if(W.Pack.Table[0]==Part) Action=TEXT("[G] 收回自制木件    [6] 从背包取出");
        else if(W.Pack.Left==Part || W.Pack.Right==Part) Action=TEXT("[T] 摆上空桌    [C] 查看模型    [E] 收起");
        else if(W.Pack.OnTable || Bag[Slat])
            Action=FString::Printf(TEXT("工作桌  %d / 4    [T] 放入材料    [G] 取回    [F] 组装"),W.Pack.OnTable);
        else if(Bag[BrickMold]){
            if(!W.Pack.Bare()) Action=TEXT("按 [E] 腾出双手，再用木模");
            else Action=W.Forms.InFrame==Clay?TEXT("[F] 压坯并晾晒    [L] 退回黏土"):W.Forms.InFrame==Wet?TEXT("[F] 提起木模，晾晒砖坯"):TEXT("[F] 往木模里压入 1 份黏土");
        }else Action=TEXT("[1] 石斧   [2] 原木    [F] 劈木条    [T] 放到桌上");
    }
    else if(W.CanWork) Action=W.Pack.Right==Shovel?TEXT("按住左键用铲子回填"):TEXT("按住左键徒手回填，会消耗体力");
    else if(W.Nearby>=0){
        double L=W.Stems[W.NearbyTree].Pieces[W.Nearby].Length;
        Action=FString::Printf(TEXT("长 %.2f 米    %s"),L/100,L>W.CarryLimit?TEXT("[1] 石斧    对准倒木左键劈砍"):
            L>=2*W.MinCutLength?TEXT("左键持斧劈砍    [Q] 左手    [E] 拾取或收起"):TEXT("[Q] 左手拾取    [E] 拾取或收起"));
    }else if(W.Pack.Right==Shovel || (W.Pack.Left==Empty && W.Pack.Right==Empty))
        Action=W.Pack.Right==Shovel?TEXT("对准红土，按住右键挖黏土    左键回填"):TEXT("按住左键徒手回填");
    else Action=W.Pack.Left==Hatchet?TEXT("左键砍树    [E] 收起石斧"):TEXT("[E] 收起物品    [1] 拿石斧");
    if(W.AimedLog>=0 && !W.Building && !W.PlacingSet){
        const auto& Timber=W.Stem().Pieces[W.AimedLog];
        double L=W.AimedDistance-Timber.Start;
        Action=W.InReach?FString::Printf(TEXT("左键劈砍    %.2f 米  +  %.2f 米"),L/100,(Timber.Length-L)/100):
            TEXT("靠近木段中间劈砍，每端需留 40 厘米");
    }
    if(W.Pack.Left==Log && W.Pack.Right==Log && !W.AtKiln) Action+=TEXT("    [F] 合成木板");
    if(W.Planning) Action=FString::Printf(TEXT("黏土 %d    按住左键沿相邻格铺泥    右键取回    Shift + 右键敲掉一层    Esc 返回"),Bag[Clay]);
    else if(!W.Building && !W.PlacingSet && !W.AtTable && !W.AtKiln && W.InReach && W.AimedLog<0 && W.Pack.Left==Hatchet)
        Action=TEXT("左键 砍树");
    auto Mark=[&](V Site,FString Name,float Row,double Height=124.){
        const double Metres=(Site-W.MapPosition()).Size2D()*.01;
        if(Metres>=5.) Name+=FString::Printf(TEXT(" %.0f 米"),Metres);
        V Screen=Project(W.ScenePoint(Site)+Up*Height);
        V Eye; FRotator Look;
        GetOwningPlayerController()->GetPlayerViewPoint(Eye,Look);
        bool ToRight=((W.ScenePoint(Site)-Eye)^Look.Vector()).Z<0;
        if(Screen.Z>0 && Screen.X>85*Size && Screen.X<2*X-85*Size && Screen.Y>207*Size && Screen.Y<2*Y-204*Size)
            Panel(Name,Screen.X,Screen.Y,Size*.9,Gold);
        else Panel(ToRight?Name+TEXT(" >"):FString(TEXT("< "))+Name,ToRight?2*X-92*Size:92*Size,Y+Row*Size,Size,Gold);
    };
    if(!W.AtTable && !W.Building && W.TableBuild.Started())
        Mark(W.Station,W.TableBuild.Ready()?NSLOCTEXT("OriginHud", "Bench", "工作桌").ToString():TEXT("桌架"),-23);
    if(!W.TableBuild.Started() && !W.Building && !W.PlacingSet && W.MapPosition().Size2D()>800.)
        Mark(V(-120.,0.,0.),TEXT("营地"),-23,80.);
    if(!W.TableBuild.Started() && (W.Building || W.PlacingSet))
        Mark(BenchClearing,TEXT("林间空地"),-23,28.);
    if(!W.Planning && !W.Building && !W.AtKiln){
        if(!W.Masonry.Chambers.empty()){
            V Nearest=V::ZeroVector;
            double Range=1.e9;
            for(auto& Pair:W.Masonry.Chambers){
                V Where=W.SpotPosition(Pair.first);
                const double Distance=(Where-W.MapPosition()).Size2D();
                if(Distance<Range){Nearest=Where; Range=Distance;}
            }
            Mark(Nearest,NSLOCTEXT("OriginHud", "Kiln", "土窑").ToString(),22,63.);
        }else if(Bag[Clay] && W.Masonry.Columns.empty()) Mark(ClearSite,NSLOCTEXT("OriginHud", "Clearing", "空地").ToString(),22,30.);
    }
    V Source;
    if(!W.CanDig && !W.Planning && !W.Building && W.NearestClay(Source)) Mark(Source,NSLOCTEXT("OriginHud", "ClayBank", "黏土").ToString(),65,22.);
    if(!W.Planning && !W.PlacingSet && !W.Building){
        const int LooseId=W.GroundTarget();
        if(W.Drops.IsValidIndex(LooseId)){
            const auto& D=W.Drops[LooseId];
            const FString Name=D.Mud?TEXT("散落的黏土"):D.Round()?FString::Printf(TEXT("原木  %d mm  含水 %.0f%%"),D.Length,W.Clock.Exposed(D.GroundSince,D.Moisture)):FString::Printf(TEXT("%s  %d × %d × %d mm"),
                D.Snapped?TEXT("断木"):TEXT("木件"),D.Plan.Base.W,D.Plan.Base.H,D.Plan.Thickness);
            Action=Name+(D.Round() && D.Length>W.CarryLimit*10.?TEXT("    [1] 拿斧    对准木头左键劈短"):
                TEXT("    [Q] 左手捡    [E] 右手捡或收起手中物品"));
        }else{
            const auto Inspection=W.StructureDetails(W.AimedStructure());
            if(!Inspection.IsEmpty()) Action=Inspection;
        }
    }
    if(!W.Building && !W.Planning && !W.PlacingSet && !W.AtTable && !W.AtKiln && W.Nearby<0 &&
       !W.InReach && !W.CanWork && !W.CanDig && W.Pack.Bare() && W.GroundTarget()<0 && W.AimedStructure()<0)
        Action=TEXT("J 建造     C 木工     长按 F 更多操作");
    if(!W.Building && !W.Planning && !W.PlacingSet){
        const auto Info=W.CargoHelp();
        if(!Info.IsEmpty()) Action=Info;
    }
    Panel(Action,X,2*Y-94*Size,Size,C::White);
}
