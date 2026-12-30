// SPDX-License-Identifier: MPL-2.0
#include "Mating.h"

namespace Mating {
namespace {
constexpr double NewtonPerKg=Gravity*.01;
// Game parameters in N/mm². These are effective stresses for a hand-made
// joint, not design values for a real building.
constexpr double Seating=1.8,Fastening=1.2,Flexure=6.,Grain=8.,Elastic=6500.;
using Points=TArray<Bearing>;
TArray<int> Boundary(const Points& Contacts){
    TArray<int> Order,Result;
    for(int I=0;I<Contacts.Num();++I) Order.Add(I);
    Order.Sort([&](int I,int J){
        P2 A=Contacts[I].Point,B=Contacts[J].Point;
        return A.X==B.X?A.Y<B.Y:A.X<B.X;
    });
    auto Push=[&](int First,int I){
        while(Result.Num()>First){
            const auto A=Contacts[Result.Last(1)].Point,B=Contacts[Result.Last()].Point;
            if(P2::CrossProduct(B-A,Contacts[I].Point-A)>1.e-6) break;
            Result.Pop(EAllowShrinking::No);
        }
        Result.Add(I);
    };
    for(int I:Order) Push(1,I);
    int Middle=Result.Num();
    for(int I=Order.Num()-2;I>=0;--I) Push(Middle,Order[I]);
    if(Result.Num()>1) Result.Pop();
    return Result;
}
struct ForcePoint {double X,Kg,Couple;};
struct Balance {
    // Section checks are in the longest horizontal stock direction.
    TArray<ForcePoint,TInlineAllocator<8>> Events;
    P2 Axis=P2::ZeroVector;
    double Modulus=0.,Span=0.,Zero=0.,At=.5;
    void Beam(const Member& M){
        const auto& Plan=M.Data->Plan;
        const V Size(Plan.Base.W,Plan.Base.H,Plan.Thickness);
        const V LocalUp=M.Rotation.UnrotateVector(V::UpVector).GetAbs();
        double Depth=Size|LocalUp,Length=0.;
        for(int K=0;K<3;++K) if(LocalUp[K]<.001 && Size[K]>Length){
            V Direction=V::ZeroVector;
            Direction[K]=1.;
            Direction=M.Dir(Direction);
            Axis=P2(Direction.X,Direction.Y);Length=Size[K];
        }
        if(Length>Depth*2.){
            Modulus=(M.Data->Volume/Length)*Depth/6.;
            Span=Length;Zero=Axis|P2(M.Position.X,M.Position.Y);
        }
    }
    void Force(P2 P,double M,P2 Couple=P2::ZeroVector){
        if(Modulus>0.) Events.Add({Axis|P,M,Axis|Couple});
    }
    double Bending(){
        if(Modulus<=0. || Events.Num()<2) return 0.;
        Events.Sort([](const ForcePoint& A,const ForcePoint& B){return A.X<B.X;});
        double Previous=Events[0].X,Shear=0.,Torque=0.,Peak=0.;
        for(auto& F:Events){
            Torque+=(F.X-Previous)*Shear;
            if(FMath::Abs(Torque)>Peak){
                Peak=FMath::Abs(Torque);At=FMath::Clamp(.5+(F.X-Zero)/Span,.2,.8);
            }
            Shear+=F.Kg;Torque-=F.Couple;
            if(FMath::Abs(Torque)>Peak){
                Peak=FMath::Abs(Torque);At=FMath::Clamp(.5+(F.X-Zero)/Span,.2,.8);
            }
            Previous=F.X;
        }
        return Peak*NewtonPerKg/(Modulus*Flexure);
    }
    double Kg=0.,Area=0.,Up=0.;
    P2 Moment=P2::ZeroVector;
    void Add(P2 P,double M){Kg+=M;Moment+=M*P;Force(P,M);}
};
double ColumnLimit(const Member& M){
    const auto& Plan=M.Data->Plan;
    const double X=Plan.Base.W,Y=Plan.Base.H,Z=Plan.Thickness;
    const V D=M.Rotation.UnrotateVector(V::UpVector).GetAbs();
    const double Length=D.X*X+D.Y*Y+D.Z*Z;
    const double Area=M.Data->Volume/FMath::Max(Length,.001);
    const double Thin=FMath::Min3(X,Y,Z);
    const double I=Area*FMath::Min(Area,Thin*Thin)/12.;
    return FMath::Min(Grain*Area,UE_DOUBLE_PI*UE_DOUBLE_PI*Elastic*I/(Length*Length));
}
}
void Build::GroundHull(){
    Hull=Boundary(Floor);
    for(int I:Hull) Support.Add(Floor[I].Point);
}
Check Build::Test(const TArray<Bearing>& Feet,const TArray<Weight>& Loads,TArray<double>* Reactions)const{
    Check R;
    R.Mass=Kg;R.Center=GravityCentre*Kg;
    if(Reactions) Reactions->Init(0.,Feet.Num());
    TArray<Balance> Flow;
    Flow.SetNum(Parts.Num());
    for(int I=0;I<Parts.Num();I++){
        const auto& M=Parts[I];
        V C=M.Point(M.Data->Centroid);
        Flow[I].Beam(M);
        Flow[I].Add(P2(C.X,C.Y),M.Data->Volume*600.e-9);
    }
    for(auto& L:Loads){
        if(L.Kg<=0. || !Parts.IsValidIndex(L.Piece)) continue;
        R.Mass+=L.Kg;R.Center+=L.Point*L.Kg;
        Flow[L.Piece].Add(P2(L.Point.X,L.Point.Y),L.Kg);
    }
    if(R.Mass>0.) R.Center/=R.Mass;
    for(int I=1;I<Parts.Num();++I){
        if(!Joints.IsValidIndex(I) || Joints[I].Area<.05){
            R.Weak=I;R.Fault=Risk::Detached;return R;
        }
    }
    TArray<int> Temporary;
    const auto& Ring=(&Feet==&Floor)?Hull:(Temporary=Boundary(Feet));
    if(Ring.Num()<3 || R.Mass<=0.){R.Fault=Risk::Tipping;return R;}
    const P2 LoadCenter(R.Center.X,R.Center.Y);
    double Area=0.;
    P2 Mid=P2::ZeroVector;
    for(auto& B:Feet){
        Mid+=B.Point*B.Area;Area+=B.Area;Flow[B.Piece].Area+=B.Area;
    }
    Mid/=Area;
    // Connect the center of pressure of the full footprint to each hull
    // edge. Barycentric weights on the containing triangle are nonnegative
    // and conserve vertical force and both tipping moments.
    R.Edge=1.e15;
    int L=-1,H=-1;
    double Left=0.,Right=0.;
    for(int K=0;K<Ring.Num();K++){
        const int I=Ring[K],J=Ring[(K+1)%Ring.Num()];
        P2 A=Feet[I].Point,B=Feet[J].Point,D=B-A;
        double Len=D.Size();
        if(Len<1.e-8) continue;
        const double Edge=P2::CrossProduct(D,LoadCenter-A)/Len;
        if(Edge<R.Edge){
            R.Edge=Edge;R.Outward=P2(D.Y,-D.X)/Len;
            R.Pivot=LoadCenter+R.Outward*Edge;
        }
        const double Den=P2::CrossProduct(A-Mid,B-Mid);
        if(L>=0 || Den<1.e-8) continue;
        double U=P2::CrossProduct(LoadCenter-Mid,B-Mid)/Den;
        double W=P2::CrossProduct(A-Mid,LoadCenter-Mid)/Den;
        if(FMath::Min(U,W)>=-1.e-8 && U+W<=1.+1.e-8){
            L=I;H=J;Left=FMath::Max(0.,U);Right=FMath::Max(0.,W);
        }
    }
    if(R.Edge<=.001 || L<0){R.Fault=Risk::Tipping;return R;}
    // Each seated pair is one distributed reaction for bending. Individual
    // vertices remain separate for pressure, load transfer and tipping.
    TMap<FIntVector,FVector> Seats;
    for(int I=0;I<Feet.Num();++I){
        auto& B=Feet[I];
        const double Mass=R.Mass*((1.-Left-Right)*(B.Area/Area)+(I==L?Left:0.)+(I==H?Right:0.));
        auto& F=Flow[B.Piece];
        F.Up+=Mass;F.Kg-=Mass;F.Moment-=B.Point*Mass;
        if(F.Modulus>0.) Seats.FindOrAdd(FIntVector(B.Piece,B.Base,B.Foot),V::ZeroVector)+=V(B.Point,1.)*Mass;
        if(Reactions) (*Reactions)[I]=Mass;
    }
    for(const auto& S:Seats){
        V Q=S.Value;
        if(Q.Z>1.e-10) Flow[S.Key.X].Force(P2(Q.X/Q.Z,Q.Y/Q.Z),-Q.Z);
    }
    auto Stress=[&](int Part,double Ratio,Risk Fault){
        if(Ratio>R.Ratio){
            R.Ratio=Ratio;R.Weak=Part;
            if(Ratio>1.){R.Fault=Fault;R.Fracture=Fault==Risk::Bending?Flow[Part].At:.5;}
        }
    };
    for(int I=Parts.Num()-1;I>=0;--I){
        const auto& M=Parts[I];
        auto& F=Flow[I];
        if(F.Area>0.) Stress(I,F.Up*NewtonPerKg/(F.Area*Seating),Risk::Bearing);
        const double Through=FMath::Max(F.Up,FMath::Max(F.Kg+F.Up,FMath::Abs(F.Kg)));
        Stress(I,Through*NewtonPerKg/ColumnLimit(M),Risk::Column);
        if(I==0){Stress(I,F.Bending(),Risk::Bending);continue;}
        const Patch& J=Joints[I];
        // Cut the mate tree at this connection. The entire subtree includes
        // its own upward reactions, so attaching legs last works too.
        const double Torque=(F.Moment-P2(J.Center.X,J.Center.Y)*F.Kg).Size()*NewtonPerKg;
        const double Direct=FMath::Abs(F.Kg)*NewtonPerKg/(J.Area*Fastening);
        Stress(I,Direct+Torque*6./(Flexure*J.Area*J.Span),Risk::Joint);
        auto& Parent=Flow[M.Mate.Fixed.Piece];
        Parent.Moment+=F.Moment;Parent.Kg+=F.Kg;
        const P2 Pin(J.Center.X,J.Center.Y);
        const P2 Couple=F.Moment-F.Kg*Pin;
        F.Force(Pin,-F.Kg,-Couple);Parent.Force(Pin,F.Kg,Couple);
        Stress(I,F.Bending(),Risk::Bending);
    }
    return R;
}
Check Build::Press(Weight Extra)const{
    return Test(Floor,{Extra});
}
double Build::Limit(Weight Extra)const{
    if(!EmptyLoad.Safe() || !Parts.IsValidIndex(Extra.Piece)) return 0.;
    double Low=0.,High=1000.;
    for(int N=0;N<17;++N){
        Extra.Kg=(Low+High)*.5;
        (Press(Extra).Safe()?Low:High)=Extra.Kg;
    }
    return Low;
}
void Studio::TestPoint(int Piece,V Point,double Mass){
    if(!Parts.IsValidIndex(Piece)){Probe={};Reading=EmptyLoad;Capacity=0.;return;}
    Probe={Piece,FMath::Clamp(Mass,0.,1000.),Point};
    Reading=Press(Probe);Capacity=Limit(Probe);
}
FString Check::Utilization()const{
    if(Fault==Risk::Tipping || Fault==Risk::Detached) return {};
    if(Ratio<.01) return TEXT("受力 <1%");
    return FString::Printf(TEXT("受力 %.1f%%"),Ratio*100.);
}
FString Check::Label()const{
    switch(Fault){
    case Risk::Detached:return FString::Printf(TEXT("木件 %02d 没有贴合"),Weak+1);
    case Risk::Tipping:return TEXT("重心越界，会倾倒");
    case Risk::Joint:return FString::Printf(TEXT("木件 %02d 接头过载"),Weak+1);
    case Risk::Bending:return FString::Printf(TEXT("木件 %02d 横梁弯曲过载"),Weak+1);
    case Risk::Column:return FString::Printf(TEXT("木件 %02d 可能压弯"),Weak+1);
    case Risk::Bearing:return FString::Printf(TEXT("木件 %02d 支点过载"),Weak+1);
    default:return TEXT("稳定");
    }
}
bool Flight::Fall(double& Z,double Seconds){
    if(Z<=Floor){Z=Floor;Speed=0.;return true;}
    const double H=Z-Floor;
    const double D=Speed*Seconds+.5*Gravity*Seconds*Seconds;
    if(D>=H){Z=Floor;Speed=0.;return true;}
    Z-=D;Speed+=Gravity*Seconds;
    return false;
}
bool Flight::Tip(double Seconds){
    constexpr double Step=1./120.;
    Clock+=Seconds;
    while(Clock+1.e-10>=Step && Angle<Impact){
        const double Arm=Lever*FMath::Cos(Angle)+Height*FMath::Sin(Angle);
        const double Accel=Gravity*Arm/FMath::Max(.01,Radius2);
        Angle+=Step*(Omega+.5*Step*Accel);
        Omega+=Step*Accel;Clock-=Step;
    }
    return Angle>=Impact;
}
}
