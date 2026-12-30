// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Fracture.h"
#include "Camera/CameraComponent.h"

using namespace Mating;
namespace {
// Grow the dark separation line only where neighbouring bundles have
// actually let go. Use the same local seam as the two resulting solids.
void ShowFibreBreak(UProceduralMeshComponent* Mesh,const Build& Model,const Member& Board,
                    const Grove::Fracture::FibreBreak& Tear,int Split,double Age){
    const auto& P=Board.Data->Plan;
    if(!Mesh || !Tear.Count || P.Base.Kind!=Grove::Shape::Rectangle || !P.Cuts.empty()) return;
    const bool AlongY=P.Base.H>P.Base.W;
    const int Length=FMath::Max(P.Base.W,P.Base.H),Width=FMath::Min(P.Base.W,P.Base.H);
    if(P.Thickness>Length) return;
    GroveArt::Geo Mark;
    const V Centre=Model.Datum();
    const FLinearColor Hue(.06,.019,.007);
    for(double Side:{-1.,1.}){
        auto Point=[&](int I,int Cross){
            const double A=Split+Tear.Offset[I]-Length*.5,B=Cross-Width*.5;
            return (Board.Point(V(AlongY?B:A,AlongY?A:B,Side*(P.Thickness*.5+.24)))-Centre)*.1;
        };
        for(int I=0;I<Tear.Count;++I){
            if(Tear.FailedAt[I]>Age) continue;
            const int From=Width*I/Tear.Count,To=Width*(I+1)/Tear.Count-(I+1<Tear.Count?1:0);
            const double Radius=.065+.13*(Age-Tear.FailedAt[I])/Tear.Seconds;
            Mark.Tube(Point(I,From),Point(I,To),Radius,Radius,Hue,4);
            if(I && Tear.FailedAt[I-1]<=Age)
                Mark.Tube(Point(I-1,From-1),Point(I,From),Radius,Radius,Hue,4);
        }
    }
    if(!Mark.Points.IsEmpty()) Mark.Push(Mesh,1,TEXT("cut_wood"));
}
struct Course {
    int Id=-1;
    const Installed* Item=nullptr;
    double Level=0.;
    TArray<Weight> Loads;
    TArray<int> Below;
    Check Result;
    double Roof()const{return Level+Item->Model.Bounds.GetSize().Z*.1;}
};
}
struct FOriginStack {
    TArray<Course> Layers;
    int Failure=-1;
    // Limit evaluation to the overlapping group touched by this edit.
    // All indices expire before any array mutation or streaming operation.
    FOriginStack(const AOriginWalker& W,const Installed& Seed,int Skip=-1){
        TArray<const Installed*> Queue{&Seed};
        TSet<int> Seen;
        auto Include=[&](const Installed& Obj,int Id){
            auto& Node=Layers.AddDefaulted_GetRef();
            Node.Id=Id;Node.Item=&Obj;
        };
        if(&Seed==&W.Candidate) Include(Seed,-1);
        for(int K=0;K<Queue.Num();++K){
            for(int Id:W.LocalProps){
                if(Id==Skip || Seen.Contains(Id)) continue;
                const auto& Obj=W.Objects[Id];
                if(Obj.Desk || (&Obj!=Queue[K] && !Overlaps(*Queue[K],Obj))) continue;
                Include(Obj,Id);Seen.Add(Id);
                if(&Obj!=&Seed) Queue.Add(&Obj);
            }
        }
        Layers.Sort([](const Course& A,const Course& B){return A.Item->Site.Z<B.Item->Site.Z;});
        // Predict the lowest reachable seat for each course without changing
        // the saved position. Equal-height piers can support one beam.
        for(int I=0;I<Layers.Num();++I){
            auto& L=Layers[I];
            const auto& Obj=*L.Item;
            if(Obj.Motion.Pulse>0.) for(int J=0;J<Obj.Model.Parts.Num();++J){
                const auto& M=Obj.Model.Parts[J];
                L.Loads.Add({J,M.Data->Volume*600.e-9*Obj.Motion.Pulse,M.Point(M.Data->Centroid)});
            }
            if(W.FootMass>0. && FMath::Abs(Obj.Roof()-W.FootPoint.Z)<.01){
                const int Tread=Obj.Tread(W.FootPoint);
                if(Tread>=0) L.Loads.Add({Tread,W.FootMass,Obj.ToLocal(W.FootPoint)});
            }
            L.Level=W.SoilOffset(Obj.Site);
            if(FMath::Abs(Obj.Site.Z-L.Level)<.02) L.Level=Obj.Site.Z;
            for(int J=0;J<I;++J){
                const double Top=Layers[J].Roof();
                if(Top<L.Level-.001 || !Overlaps(Obj,*Layers[J].Item)) continue;
                if(Top>L.Level+.001) L.Below.Reset();
                L.Level=FMath::Max(L.Level,Top);L.Below.Add(J);
            }
        }
        // Each contact exports its own reaction at the correct XY, including
        // contributions from higher courses. No duplicated mass at forks.
        for(int I=Layers.Num()-1;I>=0;--I){
            auto& L=Layers[I];
            const Installed& Obj=*L.Item;
            TArray<Bearing> Feet;
            TArray<double> Up;
            for(int J:L.Below) Contact(Obj,*Layers[J].Item,J,Feet);
            L.Result=L.Below.IsEmpty()?Obj.Model.Test(Obj.Model.Floor,L.Loads):Obj.Model.Test(Feet,L.Loads,&Up);
            if(!L.Result.Safe()){
                Failure=I;
                continue;
            }
            TMap<FIntVector,FVector> Transferred;
            for(int K=0;K<Feet.Num();++K){
                if(Up[K]<1.e-12) continue;
                const auto& B=Feet[K];
                auto& Lower=Layers[B.Base];
                V Q=Lower.Item->ToLocal(Obj.ToMap(V(B.Point,Obj.Model.Bounds.Min.Z)));
                Q.Z=Lower.Item->Model.Bounds.Max.Z;
                Transferred.FindOrAdd(FIntVector(B.Base,B.Foot,B.Piece),V::ZeroVector)+=V(Q.X,Q.Y,1.)*Up[K];
            }
            for(const auto& Pair:Transferred){
                auto& Lower=Layers[Pair.Key.X];
                const V Sum=Pair.Value;
                Lower.Loads.Add({Pair.Key.Y,Sum.Z,V(Sum.X/Sum.Z,Sum.Y/Sum.Z,Lower.Item->Model.Bounds.Max.Z)});
            }
        }
    }
    void Activate(AOriginWalker& W,int Dropped=-1,double Height=0.)const{
        for(int K=0;K<Layers.Num();++K){
            const auto& L=Layers[K];
            auto& O=W.Objects[L.Id];
            if(L.Id==Dropped) O.Site.Z+=Height;
            const bool Fails=K==Failure;
            if(O.Site.Z<L.Level+.001 && !Fails) continue;
            if(OriginWorld::Regional(O)) W.MarkRegion(OriginWorld::SiteRegion(O.Site));
            Flight& F=O.Motion;F={};F.Moving=true;F.Floor=FMath::Min(O.Site.Z,L.Level);
            F.Guided=L.Id==Dropped && Height<=20.;
            W.InFlight=true;
            if(W.Props[L.Id]) W.Props[L.Id]->SetRelativeLocation(O.Site);
            if(!Fails) continue;
            F.Failure=L.Result;
            if(F.Failure.Fault!=Risk::Tipping || F.Failure.Outward.IsNearlyZero()) continue;
            F.Alone=Layers.Num()==1 && L.Below.IsEmpty();
            const V Normal(F.Failure.Outward,0.);
            const V Pivot(F.Failure.Pivot,O.Model.Bounds.Min.Z);
            F.At=O.ToMap(Pivot);F.At.Z=F.Floor;
            F.Axis=O.Axes.RotateVector(V::UpVector^Normal);
            const V C=(F.Failure.Center-Pivot)*.1;
            F.Height=C.Z;F.Lever=FMath::Max(.025,C|Normal);
            // Approximate the inertia of each part by its solid stock plus
            // the parallel-axis term at its measured (cut) mass centroid.
            double Inertia=0.;
            for(const Member& M:O.Model.Parts){
                const V CenterOfPart=(M.Point(M.Data->Centroid)-Pivot)*.1;
                const auto& Plan=M.Data->Plan;
                const V Size=V(Plan.Base.W,Plan.Base.H,Plan.Thickness)*.1;
                const V Axis=M.Rotation.UnrotateVector(V::UpVector^Normal);
                Inertia+=M.Data->Volume*600.e-9*(FMath::Square(CenterOfPart|Normal)+FMath::Square(CenterOfPart.Z)+
                    (Size.SizeSquared()-(Size*Axis).SizeSquared())/12.);
                for(V Q:M.Data->Mesh.Points){
                    V Offset=M.Point(Q)-Pivot;
                    double Along=Offset|Normal;
                    if(Along>.001 && (Offset.Z>.001 || !F.Alone)){
                        const double Gap=F.Alone?0.:10.*FMath::Max(0.,F.Floor-W.SoilOffset(O.ToMap(M.Point(Q))));
                        const double Radius=FMath::Sqrt(Along*Along+Offset.Z*Offset.Z);
                        if(Gap<Radius) F.Impact=FMath::Min(F.Impact,
                            FMath::Atan2(FMath::Max(0.,Offset.Z),Along)+FMath::Asin(Gap/Radius));
                    }
                }
            }
            F.Radius2=Inertia/O.Model.Kg;
            // A shelf or a loaded column tears free when the joint opens.
            if(!F.Alone) F.Impact=FMath::Min(F.Impact,.42);
        }
    }
};
int AOriginWalker::PlatformAt(FVector P,double MaxZ,double& SurfaceZ)const{
    int Id=-1;
    SurfaceZ=SoilOffset(P);
    const auto Cell=Grove::ClayField::Snap(P.X,P.Y);
    const int H=Masonry.Height(Cell);
    if(H && !Masonry.Locked(Cell)){
        const double Wall=SpotPosition(Cell).Z+H*Grove::ClayField::Rise;
        if(Wall<=MaxZ) SurfaceZ=FMath::Max(SurfaceZ,Wall);
    }
    for(int I:LocalProps){
        const auto& O=Objects[I];
        if(O.Motion.Moving || O.Desk || O.Roof()>MaxZ || O.Roof()<=SurfaceZ || O.Tread(P)<0) continue;
        SurfaceZ=O.Roof();Id=I;
    }
    return Id;
}
void AOriginWalker::GravityWalk(FVector& P,double Seconds,bool Jump,bool Crouch){
    if(Jump && !Airborne && !Crouch){
        Vertical=320.;Airborne=true;
    }
    double FloorZ;
    const int Id=PlatformAt(P,FootPlane+(Airborne?.02:StepHeight),FloorZ);
    if(!Airborne && FloorZ<FootPlane-.01) Airborne=true;
    double LandingSpeed=0.;
    if(Airborne){
        const double AtContact=Vertical*Vertical+2.*Mating::Gravity*(FootPlane-FloorZ);
        const double Time=FMath::Clamp(Seconds,0.,.25);
        FootPlane+=Vertical*Time-.5*Mating::Gravity*Time*Time;
        Vertical-=Mating::Gravity*Time;
        if(FootPlane<=FloorZ && Vertical<=0.){
            LandingSpeed=FMath::Sqrt(FMath::Max(0.,AtContact));Airborne=false;
        }
    }
    if(!Airborne){FootPlane=FloorZ;Vertical=0.;}
    if(LandingSpeed>145.){
        const double Energy=(PlayerKg+CarryKg())*FMath::Square(LandingSpeed*.01)*.5;
        Controls->OnTouch.Broadcast(true,float(FMath::Clamp(Energy/700.,.1,1.)));
        const auto Cell=Grove::ClayField::Snap(P.X,P.Y);
        const int H=Masonry.Height(Cell);
        if(Id<0 && H && Energy>180. && !Masonry.Locked(Cell)){
            BreakWall(Cell,FMath::Max(0,H-FMath::FloorToInt(Energy/150.)));
        }
    }
    P.Z=FootPlane+(Crouch?120.:164.);
    if(Airborne || InFlight || Id<0){FootMass=0.;return;}
    // The player acts as a point load on the actual tread, never on the
    // empty bounding rectangle. Reuse the solution until position or mass changes.
    const FVector ContactPoint(P.X,P.Y,FloorZ);
    // Knees absorb the impulse over an effective stopping distance.
    const double Pulse=Grove::Fracture::Shock(LandingSpeed,30.,Mating::Gravity);
    const double Mass=(PlayerKg+CarryKg())*(1.+Pulse);
    if(FootPoint.Equals(ContactPoint,.001) && FMath::Abs(FootMass-Mass)<.001) return;
    FootPoint=ContactPoint;FootMass=Mass;
    const FOriginStack Under(*this,Objects[Id]);
    if(Under.Failure<0) return;
    Under.Activate(*this);
    Say(Under.Layers[Under.Failure].Result.Label()+(Pulse>.1?TEXT("    落地冲击过大"):TEXT("    脚下支撑正在失稳")));
}
double AOriginWalker::SupportLevel(const Mating::Installed& Item)const{
    double Z=SoilOffset(Item.Site);
    for(int Id:LocalProps){
        auto& Other=Objects[Id];
        if(Other.Roof()>Z && Mating::Overlaps(Item,Other)) Z=Other.Roof();
    }
    return Z;
}
FString AOriginWalker::CheckSeat(){
    ReleaseRisk=false;
    if(InFlight) return TEXT("请等木件停稳");
    for(int Id:LocalProps){
        const auto& O=Objects[Id];
        if((Candidate.Desk || O.Desk) && Mating::Overlaps(Candidate,O)) return TEXT("工作桌需独立放在地面");
    }
    for(const auto& R:Racks) if(Candidate.Covers(R.Site,53.)) return TEXT("请先移开制坯台");
    for(const auto& Load:Cargo) if(Candidate.Covers(Load.Site,Load.Radius())) return TEXT("请先移开木箱");
    const FOriginStack Trial(*this,Candidate);
    if(Trial.Failure<0) return {};
    const auto& Weak=Trial.Layers[Trial.Failure];
    const auto& R=Weak.Result;
    const FString Reason=(Weak.Id>=0?FString(TEXT("下层  ")):FString())+R.Label();
    if(R.Fault==Mating::Risk::Detached || Candidate.Desk) return Reason;
    if(R.Fault==Mating::Risk::Tipping && R.Outward.IsNearlyZero()) return TEXT("请让平整的底面贴住支撑");
    ReleaseRisk=true;
    return Reason;
}
int AOriginWalker::AimedStructure()const{
    const FVector Eye=EyesOnMap(),Dir=View->GetForwardVector();
    double Best=310.;int Hit=-1;
    for(int I:LocalProps){
        const auto& O=Objects[I];
        if((O.Site-Eye).Size2D()>Best+O.Model.Bounds.GetExtent().Size2D()*.1) continue;
        const double T=O.Intersect(Eye,Dir);
        if(T<Best){Hit=I;Best=T;}
    }
    return Hit;
}
FString AOriginWalker::StructureDetails(int Id)const{
    if(!Objects.IsValidIndex(Id)) return {};
    if(InFlight) return TEXT("结构正在移动");
    const auto& O=Objects[Id];
    if(O.Desk) return {};
    FOriginStack Study(*this,O);
    for(const auto& L:Study.Layers) if(L.Id==Id){
        const auto& R=L.Result;
        return FString::Printf(TEXT("自重 %.1f kg    上方 %.1f kg    %s    %s    [Shift + G] 拆到地上，上层可能掉落"),
            O.Model.Kg,R.Mass-O.Model.Kg,*R.Utilization(),*R.Label());
    }
    return {};
}
void AOriginWalker::ReleaseStructure(int Id,double Drop){
    const FOriginStack Study(*this,Objects[Id]);
    Study.Activate(*this,Id,Drop);
}
void AOriginWalker::LandingWave(int Id,double Factor){
    auto& O=Objects[Id];
    O.Motion.Pulse=Factor;
    const FOriginStack Shock(*this,O);
    for(auto& L:Shock.Layers) Objects[L.Id].Motion.Pulse=0.;
    if(Shock.Failure<0) return;
    Shock.Activate(*this);
    Say(TEXT("落地冲击    ")+Shock.Layers[Shock.Failure].Result.Label());
}

void AOriginWalker::SeparateMember(const Mating::Installed& Old,bool Broken){
    const auto& List=Old.Model.Parts;
    const auto& F=Old.Motion;
    const auto& Failure=F.Failure;
    int Weak=Failure.Weak;
    const bool JointOnly=Failure.Fault==Risk::Joint || Failure.Fault==Risk::Detached;
    FQuat Tilt=FQuat::Identity;
    if(F.Angle>0. && !F.Axis.IsNearlyZero()) Tilt=FQuat(F.Axis,FMath::Min(F.Angle,F.Impact));
    // A tipping span hits the ground at its outboard end. Take the actual
    // contact member, and put the break near the edge of the lost support.
    double Fraction=Failure.Fracture;
    if(Broken && !List.IsValidIndex(Weak)){
        double Low=1.e15;
        for(int I=0;I<List.Num();++I){
            const auto& M=List[I];
            for(auto P:M.Data->Mesh.Points){
                const V Point=F.At+Tilt.RotateVector(Old.ToMap(M.Point(P))-F.At);
                const double Height=Point.Z-SoilOffset(Point);
                if(Height<Low){Low=Height;Weak=I;}
            }
        }
        if(Weak<0) Weak=0;
        const auto& M=List[Weak];const auto& S=M.Data->Plan.Base;
        const V Pin=M.Rotation.UnrotateVector(Old.ToLocal(F.At)-M.Position);
        Fraction=FMath::Clamp(.5+(S.W>=S.H?Pin.X/S.W:Pin.Y/S.H),.2,.8);
    }
    // Cut only the failed edge or member. Label the remaining connected
    // components in parent-first order, without changing their world poses.
    TArray<TArray<int>> Groups;
    TArray<int> Component,Index;
    Component.Init(-1,List.Num());Index.Init(-1,List.Num());
    for(int I=0;I<List.Num();++I){
        int Parent=List[I].Mate.Fixed.Piece;
        if(Broken && !JointOnly && I==Weak) continue;
        const bool Connected=Broken && I!=Weak && Parent>=0 && Parent<I && Component[Parent]>=0;
        int Group=Connected?Component[Parent]:Groups.AddDefaulted();
        Component[I]=Group;Index[I]=Groups[Group].Add(I);
    }
    auto Scatter=[&](int I,bool Snap){
        const auto& Board=List[I];
        const V CenterOfBoard=Old.ToMap(Board.Position);
        const V From=F.Angle>0.?F.At+Tilt.RotateVector(CenterOfBoard-F.At):CenterOfBoard;
        DropBoard(Board,From,Tilt*Old.Axes*Board.Rotation,Snap,Fraction,Failure.Ratio);
    };
    for(const auto& Group:Groups){
        if(Group.Num()<2) continue;
        Mating::Installed Kept;Kept.Axes=Old.Axes;
        for(int I:Group){
            auto& Piece=Kept.Model.Parts.Add_GetRef(List[I]);
            if(I==Group[0]) Piece.Mate={};
            else Piece.Mate.Fixed.Piece=Index[Piece.Mate.Fixed.Piece];
        }
        Kept.Model.Measure();Kept.Site=Old.ToMap(Kept.Model.Datum());
        if(OriginWorld::Regional(Kept)) MarkRegion(OriginWorld::SiteRegion(Kept.Site));
        Objects.Add(MoveTemp(Kept));Props.Add(nullptr);
    }
    SortStructures();
    if(Broken && !JointOnly) Scatter(Weak,true);
    for(const auto& Group:Groups) if(Group.Num()==1) Scatter(Group[0],false);
}
bool AOriginWalker::Dismantle(int Id,bool Broken){
    if(!Objects.IsValidIndex(Id) || Objects[Id].Desk || (InFlight && !Broken)) return false;
    Mating::Installed Old=MoveTemp(Objects[Id]);
    if(OriginWorld::Regional(Old)) MarkRegion(OriginWorld::SiteRegion(Old.Site));
    FootMass=0.;
    if(Props[Id]) Props[Id]->DestroyComponent();
    Props.RemoveAtSwap(Id,1,EAllowShrinking::No);
    Objects.RemoveAtSwap(Id,1,EAllowShrinking::No);
    const int Before=Drops.Num();
    SeparateMember(Old,Broken);
    const FOriginStack After(*this,Old);
    After.Activate(*this);
    WoodSound(false);
    const int Count=Drops.Num()-Before;
    const bool Snapped=Count>0 && Drops[Before].Snapped;
    const TCHAR* Why=!Broken?TEXT("已拆下"):Snapped?TEXT("木材折断"):TEXT("连接脱开");
    Say(Count?FString::Printf(TEXT("%s    本次掉落 %d 件木料    [Q / E] 拾取"),Why,Count):FString(Why));
    return true;
}

// A free-standing assembly may find a second, stable resting face. Bake
// that rigid rotation into its member poses so the world format stays the
// same and future contact queries see the new bottom and upper surfaces.
bool AOriginWalker::RestOnSide(int Id){
    auto& O=Objects[Id];
    const auto& F=O.Motion;
    if(!F.Alone || F.Axis.IsNearlyZero()) return false;
    const FQuat Spin(O.Axes.UnrotateVector(F.Axis),F.Impact);
    Mating::Installed Down;
    Down.Axes=O.Axes;
    Down.Model.Parts=O.Model.Parts;
    const FVector Pin=O.ToLocal(F.At);
    for(auto& M:Down.Model.Parts){
        M.Rotation=(Spin*M.Rotation).GetNormalized();
        M.Position=Pin+Spin.RotateVector(M.Position-Pin);
    }
    Down.Model.Measure();
    if(!Down.Model.Stable) return false;
    Down.Site=O.ToMap(Down.Model.Datum());
    if(Down.Covers(MapPosition(),19.) || Down.Covers(GroveArt::ClayBank,105.)) return false;
    for(int J:LocalProps) if(J!=Id && Mating::Overlaps(Down,Objects[J])) return false;
    for(const auto& T:Stems) if(T.Live && Down.Covers(T.Base,T.State.Pine.Radius+18.)) return false;
    for(FVector Rock:Boulders) if(Down.Covers(Rock,Rock.Z+2.)) return false;
    const FVector Half=Down.Model.Bounds.GetExtent()*.1;
    const int NX=FMath::Max(1,FMath::CeilToInt(Half.X/6.)),NY=FMath::Max(1,FMath::CeilToInt(Half.Y/6.));
    for(int I=0;I<=NX;I++) for(int J=0;J<=NY;J++){
        const FVector Q=Down.Site+Down.Axes.RotateVector(FVector((2.*I/NX-1.)*Half.X,(2.*J/NY-1.)*Half.Y,0.));
        if(Q.GetAbsMax()>TravelLimit || FMath::Abs(SoilOffset(Q)-Down.Site.Z)>1.6 ||
            TableCovers(Q,6.) || LooseNear(Q,3.) || FindWood(Q,30.)>=0 || Masonry.Columns.count(Grove::ClayField::Snap(Q.X,Q.Y))) return false;
    }
    if(OriginWorld::Regional(O)) MarkRegion(OriginWorld::SiteRegion(O.Site));
    O=MoveTemp(Down);
    if(OriginWorld::Regional(O)) MarkRegion(OriginWorld::SiteRegion(O.Site));
    if(Props[Id]){
        Mating::Studio Assembly;static_cast<Mating::Build&>(Assembly)=O.Model;
        GroveArt::Geo G;Assembly.Draw(G,false);
        G.Push(Props[Id],0,TEXT("cut_wood"));
        Props[Id]->SetRelativeLocationAndRotation(O.Site,O.Axes);
    }
    SortStructures();WoodSound(false);
    Say(TEXT("装配体侧翻，已在新的支撑面停稳"));
    return true;
}
void AOriginWalker::GravityStep(double Seconds){
    if(!InFlight) return;
    // Resolve all vertical trajectories before a joint failure can trigger
    // another support search. No actor or array index survives an edit.
    bool Falling=false;int Fault=-1;
    double Remaining=Seconds;
    for(int Id=0;Id<Objects.Num();++Id){
        auto& O=Objects[Id];auto& F=O.Motion;
        if(!F.Moving) continue;
        if(!F.Failure.Safe() && O.Site.Z>F.Floor){
            const double H=O.Site.Z-F.Floor;
            const double Travel=2.*H/(F.Speed+FMath::Sqrt(F.Speed*F.Speed+2.*Mating::Gravity*H));
            Remaining=FMath::Max(0.,Seconds-Travel);
        }
        const double Height=O.Site.Z-F.Floor;
        const double Speed2=F.Speed*F.Speed+2.*Mating::Gravity*FMath::Max(0.,Height);
        const bool Landed=F.Fall(O.Site.Z,Seconds);
        if(Props[Id] && F.Angle==0.) Props[Id]->SetRelativeLocation(O.Site);
        if(!Landed){Falling=true;continue;}
        if(F.Failure.Safe()){
            const double Pulse=F.Guided?0.:Grove::Fracture::Shock(FMath::Sqrt(Speed2),8.,Mating::Gravity);
            F={};F.Pulse=Pulse;WoodSound(false);
        }else Fault=Id;
    }
    if(Falling) return;
    if(Fault<0){
        InFlight=false;FootMass=0.;
        for(int I=0;I<Objects.Num();++I){
            const double Factor=Objects[I].Motion.Pulse;
            if(Factor<=0.) continue;
            LandingWave(I,Factor);
            if(InFlight) break;
        }
        return;
    }
    for(auto& Other:Objects) Other.Motion.Pulse=0.;
    auto& O=Objects[Fault];
    auto& F=O.Motion;
    if(F.Failure.Fault==Risk::Bending || F.Failure.Fault==Risk::Column || F.Failure.Fault==Risk::Bearing){
        const int I=F.Failure.Weak;
        if(O.Model.Parts.IsValidIndex(I)){
            const auto& P=O.Model.Parts[I].Data->Plan;
            const int Length=FMath::Max(P.Base.W,P.Base.H);
            const int Split=FMath::Clamp(FMath::RoundToInt(Length*F.Failure.Fracture),Length/5,Length-Length/5);
            const auto Tear=Grove::Fracture::Tear(Length,FMath::Min(P.Base.W,P.Base.H),P.Thickness,Split,F.Failure.Ratio);
            if(F.TearAge==0. && Tear.Seconds>0.) WoodSound(false);
            const double TimeLeft=FMath::Max(0.,Tear.Seconds-F.TearAge);
            F.TearAge+=Remaining;
            if(F.TearAge<Tear.Seconds){
                ShowFibreBreak(Props[Fault],O.Model,O.Model.Parts[I],Tear,Split,F.TearAge);
                return;
            }
            Remaining=FMath::Max(0.,Remaining-TimeLeft);
            if(Props[Fault] && Props[Fault]->GetNumSections()>1) Props[Fault]->ClearMeshSection(1);
        }
    }
    if(!F.Axis.IsNearlyZero()){
        const bool Hit=F.Tip(Remaining);
        if(Props[Fault]){
            const FQuat Spin(F.Axis,FMath::Min(F.Impact,F.Angle));
            Props[Fault]->SetRelativeLocationAndRotation(F.At+Spin.RotateVector(O.Site-F.At),Spin*O.Axes);
        }
        if(!Hit) return;
        if(RestOnSide(Fault)){InFlight=false;return;}
    }
    InFlight=false;
    if(!Dismantle(Fault,true)){
        F={};
        if(Props[Fault]) Props[Fault]->SetRelativeLocationAndRotation(O.Site,O.Axes);
    }
}
