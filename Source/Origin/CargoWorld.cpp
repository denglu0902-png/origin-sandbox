// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "GroveGeometry.h"
#include "Camera/CameraComponent.h"

using namespace GroveArt;
using namespace Grove;
using OriginWorld::Carrier;

namespace {
// Mesh coordinates in centimetres. The cart wheel set has its own pivot
// so it can turn with distance without rebuilding a mesh every frame.
void WheelPair(Geo& G,V Centre){
    for(double Side:{-1.,1.}){
        V Hub=Centre+V(0,Side*41.,0),Axle(0,3.,0);
        G.Tube(Hub-Axle*2.,Hub+Axle*2.,5.,5.,C(.67,.41,.19),12);
        auto Rim=[&](double A){return Hub+V(cos(A)*20.,0.,sin(A)*20.);};
        for(int I=0;I<24;I++){
            V A=Rim(I*PI/12.),B=Rim((I+1)*PI/12.);
            G.Tube(A,B,2.9,2.9,C(.53,.29,.13),8);
            if(I%3==0) G.Tube(Hub,A,1.7,1.7,C(.9,.6,.29),6);
        }
    }
}
void BuildCarrier(UProceduralMeshComponent* Mesh,const Carrier& Data,bool Mobile){
    Mesh->ClearAllMeshSections();
    Geo Planks,Frame;
    const bool Cart=Data.Box.Wheels;
    const double Z=Cart?26.:0.;
    const C Rail(.62,.39,.19),Board(.99,.76,.47);
    Box(Planks,V(0,0,Z+2.),V(34,32,2),Rail);
    for(double S:{-1.,1.}){
        for(int I=0;I<5;I++){
            const double H=Z+8.5+I*9.;
            Box(Planks,V(33*S,0,H),V(1.45,32,4.2),Board);
            Box(Planks,V(0,31*S,H),V(32,1.45,4.2),Board);
        }
        for(double T:{-1.,1.})
            Box(Frame,V(33*S,31*T,Z+25),V(2.5,2.5,25),Rail);
        for(double H:{5.,47.}){
            Box(Frame,V(35*S,0,Z+H),V(1,33,2.4),Rail);
            Box(Frame,V(0,33*S,Z+H),V(34,1,2.4),Rail);
        }
        Box(Frame,V(0,34*S,Z+37),V(10.,2.6,2.1),Rail);
        if(Cart){
            Frame.Tube(V(24,24*S,24),V(-93,24*S,65),2.6,2.6,Rail,10);
            Frame.Tube(V(-93,24*S,65),V(-111,24*S,68),3.1,3.1,Board,10);
            Box(Frame,V(-27,24*S,13),V(2,2,13),Rail);
        }
    }
    if(Cart){
        Frame.Tube(V(0,-46,23),V(0,46,23),3,3,Rail,10);
        if(!Mobile) WheelPair(Frame,Up*23.);
    }
    Planks.Push(Mesh,0,TEXT("fine_grained_wood"));
    Frame.Push(Mesh,1,TEXT("cut_wood"));
    // The visible top layer is illustrative. The manifest holds every actual unit.
    Geo Top;
    const int N=Data.Box.Count();
    const double Fill=Z+7.+FMath::Min(33.,N*3.5);
    for(int I=0;I<FMath::Min(6,N);I++){
        const Item Kind=Data.Box.Goods[N-I-1].Kind;
        V P(14.-28.*(I/3),-18.+(I%3)*18.,Fill);
        if(Kind==Log || Kind==Slat){
            const double R=Kind==Log?7.:3.;
            Top.Tube(P-V(12,0,0),P+V(12,0,0),R,R,C(.45,.22,.11),10);
        }else{
            const C Hue=Kind==Charcoal?C(.05,.04,.03):Kind==Brick || Kind==Clay || Kind==Wet?
                C(.73,.18,.08):C(.85,.59,.34);
            Box(Top,P,V(12,8,5),Hue);
        }
    }
    if(N) Top.Push(Mesh,2,TEXT("mossy_rock"));
}
}

void AOriginWalker::RefreshCargo(int Rebuild){
    CargoMeshes.SetNum(Cargo.Num());
    for(int I=0;I<Cargo.Num();I++){
        const auto& D=Cargo[I];
        auto& M=CargoMeshes[I];
        if(M && I!=Rebuild) continue;
        if(!M) M=StandMesh();
        BuildCarrier(M,D,false);
        M->SetRelativeLocationAndRotation(D.Site,FRotator(0,D.Angle,0));
    }
    if(Hauling && !MobileMesh){
        MobileMesh=StandMesh();
        BuildCarrier(MobileMesh,Transit,true);
        if(Transit.Box.Wheels){
            CartWheels=StandMesh();
            Geo Wheels;
            WheelPair(Wheels,V::ZeroVector);
            Wheels.Push(CartWheels,0,TEXT("cut_wood"));
        }
    }
    if(!Hauling){
        if(MobileMesh){MobileMesh->DestroyComponent();MobileMesh=nullptr;}
        if(CartWheels){CartWheels->DestroyComponent();CartWheels=nullptr;}
        WheelTurn=0.;
    }else PoseCargo();
}
void AOriginWalker::PoseCargo(){
    if(!MobileMesh) return;
    const FRotator Face(0.,Transit.Angle,0.);
    MobileMesh->SetRelativeLocationAndRotation(Transit.Site+Up*(Transit.Box.Wheels?0.:49.),Face);
    if(CartWheels) CartWheels->SetRelativeLocationAndRotation(Transit.Site+Up*23.,
        Face.Quaternion()*FQuat(V::RightVector,WheelTurn));
}
void AOriginWalker::RemoveCargo(int Index){
    if(OpenBox==Index) OpenBox=-1;
    else if(OpenBox==Cargo.Num()-1) OpenBox=Index;
    if(CargoMeshes[Index]) CargoMeshes[Index]->DestroyComponent();
    CargoMeshes.RemoveAtSwap(Index,1,EAllowShrinking::No);
    Cargo.RemoveAtSwap(Index,1,EAllowShrinking::No);
}
void AOriginWalker::ResetCargo(){
    while(!Cargo.IsEmpty()) RemoveCargo(Cargo.Num()-1);
    Hauling=false;Transit={};OpenBox=-1;
    RefreshCargo();
}
void AOriginWalker::CargoChanged(int Index){
    MarkRegion(OriginWorld::SiteRegion(Cargo[Index].Site));
    RefreshCargo(Index);
}
bool AOriginWalker::CargoNear(V P,double Margin,int Ignore)const{
    // Regional storage and production fixtures both reserve ground space.
    for(const auto& R:Racks){
        if((R.Site-P).SizeSquared2D()>FMath::Square(54.+Margin)) continue;
        const V Q=FRotator(0.,R.Angle,0.).UnrotateVector(P-R.Site);
        if(FMath::Abs(Q.X)<=31.+Margin && FMath::Abs(Q.Y)<=43.+Margin) return true;
    }
    for(int I=0;I<Cargo.Num();I++){
        if(I==Ignore) continue;
        const auto& D=Cargo[I];
        if((D.Site-P).SizeSquared2D()>FMath::Square(125.+Margin)) continue;
        const V Q=FRotator(0,D.Angle,0).UnrotateVector(P-D.Site);
        if(Q.X>=-36.-Margin && Q.X<=36.+Margin && FMath::Abs(Q.Y)<=(D.Box.Wheels?47.:36.)+Margin) return true;
        if(D.Box.Wheels && Q.X<0. && Q.X>=-112.-Margin && FMath::Abs(FMath::Abs(Q.Y)-24.)<4.+Margin) return true;
    }
    return false;
}
bool AOriginWalker::CargoRoom(V& Site,double Radius,int Ignore)const{
    Site.Z=SoilOffset(Site);
    if(Site.GetAbsMax()+Radius>TravelLimit || BlockedRegion(Site) || TreeNear(Site,Radius) ||
       BenchCovers(Site,Radius) || CargoNear(Site,Radius,Ignore) || WallNear(Site,Radius+14.) ||
       LooseNear(Site,Radius) || FindWood(Site,Radius+28.)>=0) return false;
    for(const auto& Rock:Boulders) if((Rock-Site).Size2D()<Rock.Z+Radius) return false;
    for(int I=0;I<8;I++){
        const V Edge=Site+Rad(I*PI/4.)*(Radius*.78);
        if(FMath::Abs(SoilOffset(Edge)-Site.Z)>12.) return false;
    }
    return true;
}
int AOriginWalker::CargoTarget()const{
    double Best=304.;
    int Found=-1;
    const V Eye=EyesOnMap(),Ray=View->GetForwardVector();
    for(int I=0;I<Cargo.Num();I++){
        const auto& D=Cargo[I];
        if((D.Site-Eye).SizeSquared2D()>FMath::Square(260.)) continue;
        const FRotator Face(0,D.Angle,0);
        V A=Face.UnrotateVector(Eye-D.Site);
        V B=A+Face.UnrotateVector(Ray)*Best;
        const FBox Bounds(V(-37,-37,0),V(37,37,D.Box.Wheels?79.:52.));
        V Hit,Normal;float T=0.f;
        if(FMath::LineExtentBoxIntersection(Bounds,A,B,V::ZeroVector,Hit,Normal,T)){
            Found=I; Best*=T;
        }
    }
    return Found;
}
bool AOriginWalker::PlaceCrate(bool Left){
    auto& Hand=Left?Pack.Left:Pack.Right;
    if(Hauling || Hand!=Crate) return false;
    Carrier D;
    D.Angle=FRotator::NormalizeAxis(Yaw);
    V Ray=View->GetForwardVector();
    const V Eye=EyesOnMap();
    if(Ray.Z>-.38 || Airborne){Say(TEXT("站稳后对准前方空地，按 X 放箱"));return false;}
    V Site=Eye+Ray*((SoilOffset(Eye)-Eye.Z)/Ray.Z);
    Site=Eye+Ray*((SoilOffset(Site)-Eye.Z)/Ray.Z);
    if((Site-MapPosition()).Size2D()<84. || (Site-MapPosition()).Size2D()>236. ||
       !CargoRoom(Site,D.Radius())){
        Say(TEXT("请对准前方约一米半的平坦空地"));return false;
    }
    D.Site=Site;
    Hand=Empty;Pack.InHand(Hand)={};
    CargoChanged(Cargo.Add(MoveTemp(D)));
    ShowItems();
    Say(TEXT("已放下木箱    F 存取    V 安装轮架    空手 E 搬起"));
    return true;
}
bool AOriginWalker::LiftCargo(int Index){
    if(Hauling || !Cargo.IsValidIndex(Index) || !Pack.Bare() || Airborne) return false;
    auto& D=Cargo[Index];
    if(!D.Box.CanMove()){Say(TEXT("总重超过 50 kg    取出部分货物或按 V 安装轮架"));return false;}
    if((MapPosition()-D.Site).Size2D()>260.) return false;
    if((MapPosition()-D.Site).Size2D()<D.Radius()+18.){
        Say(TEXT("离箱子太近，请后退一步再搬运"));return false;
    }
    MarkRegion(OriginWorld::SiteRegion(D.Site));
    Transit=MoveTemp(D);
    RemoveCargo(Index);
    Hauling=true; RefreshCargo();
    Say(Transit.Box.Wheels?TEXT("正在推车    WASD 移动    鼠标转向    X 停车"):TEXT("双手搬运中    X 放下木箱"));
    return true;
}
bool AOriginWalker::ParkCargo(){
    if(!Hauling) return false;
    V Site=Transit.Site;
    // The current footprint was already occupied before this interaction.
    // Nearby loose pieces may have arrived while the player was stationary.
    // Releasing the handles in place must not trap the player in transport mode.
    if(BlockedRegion(Site) || CargoNear(Site,0.) || (Site-MapPosition()).Size2D()<Transit.Radius()+18. || Airborne){
        Say(TEXT("放不下，移到平坦空地再按 X"));return false;
    }
    Transit.Site=Site;
    Hauling=false;
    const int I=Cargo.Add(MoveTemp(Transit)); Transit={};
    CargoChanged(I);
    Say(TEXT("货物已停稳    对准箱子按 F 存取"));
    return true;
}
// Check the whole path even on a sharp turn. A failed step moves neither
// the carrier nor the player. In particular it cannot jump a narrow wall.
bool AOriginWalker::MoveCargo(V Player,double Heading){
    const V Direction=FRotator(0.,Heading,0.).Vector();
    V Next=Player+Direction*(Transit.Box.Wheels?140.:101.);
    const V Delta=Next-Transit.Site;
    const int N=FMath::Max(1,FMath::CeilToInt(Delta.Size2D()/16.));
    if(N>25) return false;
    V Probe=Transit.Site;
    for(int I=1;I<=N;I++){
        V Step=Transit.Site+Delta*(double(I)/N);
        if(!CargoRoom(Step,Transit.Radius()) || FMath::Abs(Step.Z-Probe.Z)>14.) return false;
        Probe=Step;
    }
    if(Transit.Box.Wheels)
        WheelTurn=FMath::UnwindRadians(WheelTurn+(Delta|Direction)/23.);
    Transit.Site=Probe;
    Transit.Angle=FRotator::NormalizeAxis(Heading);
    PoseCargo();
    return true;
}
