// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Fracture.h"
#include "Camera/CameraComponent.h"

namespace {
using Drop=OriginWorld::Loose;
using V=FVector;
void Pose(const Drop& D,UProceduralMeshComponent* Mesh){
    const double T=D.Active && !D.Seated?FMath::Min(1.,D.Age/.16):1.;
    Mesh->SetRelativeLocationAndRotation(D.Site,T>=1.?D.Rotation():FQuat::Slerp(D.Initial,D.Rotation(),T));
}
void TimberMesh(const Drop& D,UProceduralMeshComponent* Mesh){
    GroveArt::Geo Bark,Ends;
    using C=FLinearColor;
    constexpr int Strips=36;
    const double Half=D.Length*.05;
    const Grove::Fracture::EndGrain Butt(D.Diameter),Tip(D.Tip);
    auto Point=[&](bool Right,V Radial){
        const bool Rough=(D.Riven&(Right?2:1))!=0;
        const double X=Rough?(Right?Tip:Butt).Relief(Radial.Y,Radial.Z):0.;
        return V((Right?Half:-Half)+X,0.,0.)+Radial*(.05*(Right?D.Tip:D.Diameter));
    };
    for(int I=0;I<Strips;++I){
        auto Edge=[](int J){
            const double A=2.*UE_DOUBLE_PI*J/Strips;
            return V(0.,FMath::Cos(A),FMath::Sin(A));
        };
        const V A=Edge(I),B=Edge(I+1);
        Bark.Strip(Point(false,A),Point(false,B),Point(true,A),Point(true,B),C::White,I/18.,(I+1)/18.,0.,Half/45.);
        for(int K=0;K<7;K++){
            const double S=K/7.,T=(K+1)/7.;
            const C Shade(.73,.39,.16);
            const C Grain=Shade*float(.88+.12*FMath::Cos(K*2.7)+.065*FMath::Sin(I*.45));
            Ends.Tri(Point(false,A*S),Point(false,B*T),Point(false,A*T),Grain);
            Ends.Tri(Point(true,A*S),Point(true,A*T),Point(true,B*T),Grain);
            if(K){
                Ends.Tri(Point(false,A*S),Point(false,B*S),Point(false,B*T),Grain);
                Ends.Tri(Point(true,A*S),Point(true,B*T),Point(true,B*S),Grain);
            }
        }
    }
    Bark.Push(Mesh,0,TEXT("pine_bark"));Ends.Push(Mesh,1,TEXT("cut_wood"));
}
// Fine torn strands attached to the projecting ends of the actual jagged
// solid. They are surface detail and never generate inventory.
void Bristles(const Drop& D,GroveArt::Geo& G){
    const auto& S=D.Plan.Base;
    if(S.Path.size()<7) return;
    // Count changes across the seam. A short fragment can be wider
    // across the grain than along it, so don't infer this from its bounds.
    int StepsX=0,StepsY=0;
    for(size_t I=0;I<S.Path.size();++I){
        const auto A=S.Path[I],B=S.Path[(I+1)%S.Path.size()];
        StepsX+=A.X==B.X;StepsY+=A.Y==B.Y;
    }
    const bool LongX=StepsX>StepsY;
    auto Along=[&](Grove::Dot2 P){return LongX?P.X:P.Y;};
    const V Axis=LongX?V::ForwardVector:V::RightVector;
    const double Mid=LongX?S.X+S.W*.5:S.Y+S.H*.5;
    for(int I=0;I<int(S.Path.size());++I){
        const auto P=S.Path[I];
        const int J=Along(P);
        const int Side=J>Mid?1:-1;
        if((J-Along(S.Path[(I+1)%S.Path.size()]))*Side<0 ||
           (J-Along(S.Path[(I+S.Path.size()-1)%S.Path.size()]))*Side<0) continue;
        const int Across=LongX?P.Y-S.Y:P.X-S.X;
        if(Across<=0 || Across>=(LongX?S.H:S.W)) continue;
        const double Height=D.Half().Z;
        for(int K=0;K<3;++K){
            const double F=FMath::Sin(I*7.71+K*4.12);
            const V Root(.1*(P.X-S.X-S.W*.5),.1*(P.Y-S.Y-S.H*.5),Height*(K-1)*.8);
            const V Tip=Root+Axis*Side*(.64+.43*F)+V::UpVector*(.13*F);
            G.Tube(Root-Axis*Side*.18,Tip,.078,.013,FLinearColor::White,4);
        }
    }
}
bool Between(const Drop& D,V Origin,V Direction,double& Best){
    const auto R=D.Rotation();
    const V P=R.UnrotateVector(Origin-D.Site),A=R.UnrotateVector(Direction);
    const V H=D.Half()+V(1.4,1.4,.4);
    double Near=0.,Far=Best;
    for(int K=0;K<3;++K){
        if(FMath::Abs(A[K])<1.e-7){
            if(FMath::Abs(P[K])>H[K]) return false;
            continue;
        }
        const double L=(-H[K]-P[K])/A[K],U=(H[K]-P[K])/A[K];
        Near=FMath::Max(Near,FMath::Min(L,U));Far=FMath::Min(Far,FMath::Max(L,U));
        if(Near>Far) return false;
    }
    if(Near>=Best) return false;
    Best=Near;return true;
}
}
void AOriginWalker::DisplayDrop(int Id){
    if(DropMeshes[Id]) return;
    const auto& D=Drops[Id];
    auto* Mesh=StandMesh();
    GroveArt::Geo G;
    if(D.Round()){
        TimberMesh(D,Mesh);
        DropMeshes[Id]=Mesh;Pose(D,Mesh);return;
    }
    if(D.Mud){
        const FLinearColor Hue(.86,.33,.13);
        G.Tube(V(0,0,-5.5),V(0,0,2.),7.,9.2,Hue,9);
        G.Tube(V(0,0,2.),V(-.8,1.,5.5),9.2,5.,Hue,9);
    }else{
        WoodSurface::Make(G,D.Plan,.1,V(0,0,-D.Half().Z));
        if(D.Snapped) Bristles(D,G);
    }
    G.Push(Mesh,0,D.Mud?TEXT("mossy_rock"):TEXT("cut_wood"));
    DropMeshes[Id]=Mesh;
    Pose(D,Mesh);
}
void AOriginWalker::SortDrops(){
    DropMeshes.SetNum(Drops.Num());
    LocalDrops.Reset();MovingDrops.Reset();PendingDrops.Reset();
    const double Range=(RadiusTiles+1)*double(Grove::Land::Side);
    const V Eye=MapPosition();
    for(int I=0;I<Drops.Num();++I){
        const auto& D=Drops[I];
        if(D.Active) MovingDrops.Add(I);
        const double Distance=(Eye-D.Site).Size2D();
        if(Distance<=Range+320.) LocalDrops.Add(I);
        if(Distance<=Range && !DropMeshes[I]) PendingDrops.Add(I);
        if(Distance>Range+320. && DropMeshes[I]){
            DropMeshes[I]->DestroyComponent();DropMeshes[I]=nullptr;
        }
    }
    PendingDrops.Sort([&](int A,int B){return (Drops[A].Site-Eye).SizeSquared2D()>(Drops[B].Site-Eye).SizeSquared2D();});
    FlyingDrops=!MovingDrops.IsEmpty();
}
void AOriginWalker::RemoveDrop(int Id,bool WakeAbove){
    // Unload is a record transfer. Only removal in the live world can
    // remove support from another resting object.
    if(WakeAbove){
        const auto& Base=Drops[Id];
        for(int J:LocalDrops){
            auto& D=Drops[J];
            if(J==Id || D.Active || D.Site.Z<=Base.Site.Z) continue;
            if((D.Site-Base.Site).SizeSquared2D()>FMath::Square(D.Half().Size2D()+Base.Half().Size2D()+1.)) continue;
            D.Active=true;D.Age=.25;D.Initial=D.Rotation();D.Quiet=0.;
            MarkRegion(OriginWorld::SiteRegion(D.Site));
        }
    }
    if(DropMeshes[Id]) DropMeshes[Id]->DestroyComponent();
    DropMeshes.RemoveAtSwap(Id,1,EAllowShrinking::No);
    Drops.RemoveAtSwap(Id,1,EAllowShrinking::No);
}
void AOriginWalker::DropStep(double Dt){
    for(int I=0;I<3 && !PendingDrops.IsEmpty();I++) DisplayDrop(PendingDrops.Pop(EAllowShrinking::No));
    if(!FlyingDrops) return;
    SimulateDebris(Dt);
    for(int I=MovingDrops.Num()-1;I>=0;--I){
        const int Id=MovingDrops[I];
        if(DropMeshes[Id]) Pose(Drops[Id],DropMeshes[Id]);
        if(!Drops[Id].Active) MovingDrops.RemoveAtSwap(I,1,EAllowShrinking::No);
    }
    FlyingDrops=!MovingDrops.IsEmpty();
    if(!FlyingDrops) DropClock=0.;
}
bool AOriginWalker::LooseNear(FVector P,double Radius)const{
    for(int I:LocalDrops){
        const auto& D=Drops[I];
        const V H=D.Half(),Q=FQuat(V::UpVector,D.Yaw).UnrotateVector(P-D.Site).GetAbs();
        if(Q.X<H.X+Radius && Q.Y<H.Y+Radius) return true;
    }
    return false;
}
void AOriginWalker::Toss(Drop D,V From,FQuat Rotation,V Kick){
    const double Phase=2.39996323*(Drops.Num()+1);
    D.Yaw=FMath::UnwindRadians(FMath::DegreesToRadians(Rotation.Rotator().Yaw));
    D.Initial=Rotation;D.Site=From;D.Active=true;
    D.Site.X=FMath::Clamp(From.X,-TravelLimit,TravelLimit);
    D.Site.Y=FMath::Clamp(From.Y,-TravelLimit,TravelLimit);
    D.Site.Z=FMath::Max(From.Z,SoilOffset(D.Site)+D.Half().Z+.02);
    if(D.Round()) D.GroundSince=Clock.Seconds;
    D.Velocity=Kick;
    if(Kick.IsNearlyZero() && !D.Round()){
        const double Push=D.Mud?72.:D.Snapped?100.:58.;
        D.Velocity=V(FMath::Cos(Phase)*Push,FMath::Sin(Phase)*Push,22.+12.*FMath::Cos(Phase));
        D.TurnRate=1.6*FMath::Sin(Phase);
    }
    MarkRegion(OriginWorld::SiteRegion(D.Site));
    const int Id=Drops.Add(MoveTemp(D));
    DropMeshes.Add(nullptr);
    LocalDrops.Add(Id);MovingDrops.Add(Id);PendingDrops.Add(Id);
    FlyingDrops=true;
}
void AOriginWalker::DropBoard(const Mating::Member& Board,V From,FQuat Rotation,bool Snap,double Fraction,double Overload){
    Drop D;D.Plan=Board.Data->Plan;
    std::array<Grove::WoodPlan,2> Halves;
    if(Snap && Grove::Fracture::Divide(D.Plan,Fraction,Halves,Overload)){
        double Volume=0.;
        for(auto& Half:Halves){
            Grove::Pile Row;Row.Kind=Grove::Part;Row.Example.Plan=Half;
            Mating::ShapeData Piece;
            if(!Piece.Build(Row)){Volume=-1.;break;}
            Volume+=Piece.Volume;
        }
        if(FMath::Abs(Volume-Board.Data->Volume)<.01){
            const bool Deep=D.Plan.Thickness>FMath::Max(D.Plan.Base.W,D.Plan.Base.H);
            const bool AlongY=D.Plan.Base.H>D.Plan.Base.W;
            const V Axis=Rotation.RotateVector(Deep?V::UpVector:AlongY?V::RightVector:V::ForwardVector);
            auto Length=[&](const Grove::WoodPlan& P){return .1*(Deep?P.Thickness:AlongY?P.Base.H:P.Base.W);};
            const double Whole=Length(D.Plan);
            for(int I=0;I<2;I++){
                Drop Piece;Piece.Snapped=true;Piece.Plan=MoveTemp(Halves[I]);
                const double Offset=(Whole-Length(Piece.Plan))*(I?.5:-.5);
                Toss(MoveTemp(Piece),From+Axis*Offset,Rotation);
            }
            return;
        }
    }
    // Preserve rare profiles which cannot be divided without cutting a
    // pocket or generating an invalid solid. Never restore removed volume.
    Toss(MoveTemp(D),From,Rotation);
}
int AOriginWalker::GroundTarget(const V* Palm)const{
    if(LocalDrops.IsEmpty()) return -1;
    const V Eye=EyesOnMap(),Dir=View->GetForwardVector();
    double Best=Palm?35.:297.;
    int Hit=-1;
    for(int I:LocalDrops){
        const auto& D=Drops[I];
        if(D.Active || !DropMeshes[I]) continue;
        if(Palm){
            const V Q=D.Rotation().UnrotateVector(*Palm-D.Site).GetAbs()-D.Half();
            const double Distance=Q.ComponentMax(V::ZeroVector).Size();
            if(Distance<Best){Best=Distance;Hit=I;}
        }else if(Between(D,Eye,Dir,Best)) Hit=I;
    }
    if(Hit>=0 && !Palm){
        for(int I:LocalProps) if(Objects[I].Intersect(Eye,Dir)<Best-.5) return -1;
        for(double T=12.;T<Best-3.;T+=6.){
            const V P=Eye+Dir*T;
            const auto Cell=Grove::ClayField::Snap(P.X,P.Y);
            const int H=Masonry.Height(Cell);
            if(P.Z<SoilOffset(P) || (H && P.Z<SpotPosition(Cell).Z+H*Grove::ClayField::Rise)) return -1;
        }
    }
    return Hit;
}
bool AOriginWalker::CollectDrop(int Id,bool Left){
    if(!Drops.IsValidIndex(Id) || Drops[Id].Active) return false;
    Grove::Item& Hand=Left?Pack.Left:Pack.Right;
    if(Hand!=Grove::Empty) return false;
    const auto& D=Drops[Id];
    if(D.Round() && D.Length>CarryLimit*10.){
        Say(TEXT("原木过长    拿石斧对准木头劈短"));return true;
    }
    Hand=D.Round()?Grove::Log:D.Mud?Grove::Clay:Grove::Part;
    if(D.Round()){
        Pack.InHand(Hand)={{D.Length,D.Tip,D.Tip,true},{}};
        Pack.InHand(Hand).Moisture=Clock.Exposed(D.GroundSince,D.Moisture);
    }
    else if(!D.Mud) Pack.InHand(Hand)={{D.Plan.Base.W,D.Plan.Base.H,D.Plan.Thickness},D.Plan};
    const TCHAR* Name=D.Round()?TEXT("原木"):D.Mud?TEXT("黏土"):D.Snapped?TEXT("断木"):TEXT("木件");
    Say(FString::Printf(TEXT("%s捡起%s    [E] 收进背包"),Left?TEXT("左手"):TEXT("右手"),Name));
    MarkRegion(OriginWorld::SiteRegion(D.Site));
    RemoveDrop(Id,true);SortDrops();ShowItems();
    Controls->OnTouch.Broadcast(Left,.23f);
    return true;
}
