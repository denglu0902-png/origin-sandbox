// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"

namespace {
using PieceBody=OriginWorld::Loose;
using Vec=FVector;
constexpr double StepTime=1./120.;
constexpr double Gcm=Mating::Gravity;
double ApproachZero(double V,double Increment){
    return V<0.?FMath::Min(0.,V+Increment):FMath::Max(0.,V-Increment);
}
double MassOf(PieceBody& D){
    if(D.Mass>0.) return D.Mass;
    if(D.Mud) return D.Mass=4.;
    if(D.Round()){
        const double A=D.Diameter*.5,B=D.Tip*.5;
        return D.Mass=FMath::Max(.01,490.e-9*UE_DOUBLE_PI*D.Length*(A*A+A*B+B*B)/3.);
    }
    double Volume=.5*Grove::WoodObject::AreaTwice(D.Plan.Base)*D.Plan.Thickness;
    for(const auto& Cut:D.Plan.Cuts)
        Volume-=.5*Grove::WoodObject::AreaTwice(Cut)*(Cut.Depth?Cut.Depth:D.Plan.FaceDepth(Cut.Side));
    return D.Mass=FMath::Max(.01,Volume*600.e-9);
}
struct Footprint {
    Vec P,H,U,V;
    explicit Footprint(Vec Centre,Vec Half,double Yaw):P(Centre),H(Half),
        U(FMath::Cos(Yaw),FMath::Sin(Yaw),0.),V(-U.Y,U.X,0.){}
    explicit Footprint(const PieceBody& D):Footprint(D.Site,D.Half(),D.Yaw){}
    double Span(Vec Axis)const{return H.X*FMath::Abs(U|Axis)+H.Y*FMath::Abs(V|Axis);}
    // Centre of the intersection of the two projected edges gives a
    // stable lever arm even in parallel edge/edge contact.
    double Lever(const Footprint& Other,Vec Across)const{
        const double R=Span(Across),Near=(Other.P-P)|Across,S=Other.Span(Across);
        return .5*(FMath::Max(-R,Near-S)+FMath::Min(R,Near+S));
    }
};
struct Touch {
    Vec Axis{};
    double Depth=0.;
    bool Detect(const Footprint& A,const Footprint& B,bool SideOnly=false){
        const Vec Diff=A.P-B.P;
        const double Dz=A.H.Z+B.H.Z-FMath::Abs(Diff.Z);
        if(Dz<=0.) return false;
        if(Diff.SizeSquared2D()>FMath::Square(A.H.Size2D()+B.H.Size2D())) return false;
        Depth=1.e12;
        for(Vec Direction:{A.U,A.V,B.U,B.V}){
            const double L=Diff|Direction;
            const double Pen=A.Span(Direction)+B.Span(Direction)-FMath::Abs(L);
            if(Pen<=0.) return false;
            if(Pen<Depth){Depth=Pen;Axis=L<0.?-Direction:Direction;}
        }
        if(!SideOnly && Dz<Depth && FMath::Abs(Diff.Z)>.45*FMath::Min(A.H.Z,B.H.Z)){
            Depth=Dz;Axis=Diff.Z<0.?-Vec::UpVector:Vec::UpVector;
        }
        return true;
    }
};
}

// All positions and velocities are in absolute map centimetres. This solver
// does not depend on streaming mesh pivots or a physics scene near (0,0).
struct FOriginDebris {
    AOriginWalker& W;
    double Peak=0.;
    struct Obstacle {Footprint Shape;bool Tall;};
    TArray<Obstacle> Fixed;
    TArray<int> Nearby;
    TArray<Vec> Previous;
    explicit FOriginDebris(AOriginWalker& Walker):W(Walker){}
    void Cache(double Dt){
        // Static contacts local to moving bodies, gathered once per tick.
        for(const int I:W.LocalProps){
            const auto& O=W.Objects[I];
            const Vec H=O.Model.Bounds.GetExtent()*.1;
            Fixed.Add({Footprint(O.Site+Vec::UpVector*H.Z,H,FMath::DegreesToRadians(O.Axes.Rotator().Yaw)),true});
        }
        auto AddCarrier=[&](const OriginWorld::Carrier& D){
            const Vec H(36.,D.Box.Wheels?47.:36.,D.Box.Wheels?39.:25.);
            Fixed.Add({Footprint(D.Site+Vec::UpVector*H.Z,H,FMath::DegreesToRadians(D.Angle)),true});
        };
        for(const auto& R:W.Racks){
            Fixed.Add({Footprint(R.Site+Vec::UpVector*38.,Vec(31.,43.,38.),FMath::DegreesToRadians(R.Angle)),true});
        }
        for(const auto& D:W.Cargo) AddCarrier(D);
        if(W.Hauling && W.Transit.Box.Wheels) AddCarrier(W.Transit);
        if(W.TableBuild.Started())
            Fixed.Add({Footprint(W.Station,Vec(62.,40.,50.),FMath::DegreesToRadians(W.Bench->GetRelativeRotation().Yaw)),true});
        for(const auto& T:W.Stems) if(T.Live){
            const double Rad=T.State.Pine.Radius;
            Fixed.Add({Footprint(T.Base,Vec(Rad*.84,Rad*.84,80.),0.),true});
            if(!T.Landed()) continue;
            for(const auto& L:T.Pieces) if(!L.Taken){
                // The falling trunk sweeps mud outwards. Bound the footprint
                // conservatively using the radius at the thicker end.
                const double R=T.Radius(L.Start);
                auto At=T.Base+T.Along()*(64.+L.Start+.5*L.Length);
                At.Z=W.SoilOffset(At)+R;
                Fixed.Add({Footprint(At,Vec(L.Length*.5,R,R),T.Face),true});
            }
        }
        for(Vec P:W.Boulders){
            const double Rad=P.Z*.77;
            P.Z=W.SoilOffset(P)+Rad;
            Fixed.Add({Footprint(P,Vec(Rad),0.),false});
        }
        // Skip distant sleepers even if the visibility range is large.
        // For a manual save the single call can span the entire trajectory.
        const double Reach=FMath::Max(400.,1100.*Dt+100.);
        Vec Low(DBL_MAX),High(-DBL_MAX);
        for(int I:W.MovingDrops){
            const auto& D=W.Drops[I];
            const Vec Extent(Reach+D.Half().Size2D());
            Low=Low.ComponentMin(D.Site-Extent);High=High.ComponentMax(D.Site+Extent);
            Nearby.Add(I);
        }
        for(int I:W.LocalDrops){
            const auto& D=W.Drops[I];
            if(D.Active) continue;
            const double R=D.Half().Size2D();
            if(D.Site.X+R>=Low.X && D.Site.X-R<=High.X && D.Site.Y+R>=Low.Y && D.Site.Y-R<=High.Y)
                Nearby.Add(I);
        }
        // Prune distant obstacles from the narrow phase. The extra reach
        // includes one long frame at terminal speed plus a contact margin.
        for(int K=Fixed.Num()-1;K>=0;--K){
            const auto& O=Fixed[K].Shape;
            bool Close=false;
            for(int I:W.MovingDrops){
                const auto& D=W.Drops[I];
                if((O.P-D.Site).SizeSquared2D()<FMath::Square(D.Half().Size2D()+O.H.Size2D()+Reach)){
                    Close=true;break;
                }
            }
            if(!Close) Fixed.RemoveAtSwap(K,1,EAllowShrinking::No);
        }
    }
    void Wake(int I){
        auto& D=W.Drops[I];
        if(!D.Active){
            D.Active=true;D.Age=1.;D.Initial=D.Rotation();
            if(W.MovingDrops.AddUnique(I)==Previous.Num()) Previous.Add(D.Site);
        }
        D.Quiet=0.;
    }
    // Estimate the actual local contact plane from the terrain under the
    // two ends and across the object. A single centre sample misses ridges.
    void Floor(PieceBody& D,double Dt){
        const auto H=D.Half();
        const double A=FMath::Max(4.,H.X),B=FMath::Max(D.Round()?10.:4.,H.Y);
        const Vec U(FMath::Cos(D.Yaw),FMath::Sin(D.Yaw),0.),V(-U.Y,U.X,0.);
        const double Centre=W.SoilOffset(D.Site);
        if(D.Site.Z>Centre+H.Z+H.Size2D()*.55+40.) return;
        double Left=W.SoilOffset(D.Site-U*A),Right=W.SoilOffset(D.Site+U*A);
        const double Side1=W.SoilOffset(D.Site-V*B),Side2=W.SoilOffset(D.Site+V*B);
        const double Taper=D.Round()?(D.Diameter-D.Tip)*.05:0.;
        Left+=H.Z;Right+=H.Z-Taper;
        const double Dx=FMath::Clamp((Right-Left)/2./A,-1.,1.);
        const double Dy=FMath::Clamp((Side2-Side1)/2./B,-1.,1.);
        const Vec N=(Vec::UpVector-U*Dx-V*Dy).GetSafeNormal();
        double Z=FMath::Max(.5*(Left+Right),Centre+H.Z-.5*Taper);
        if(!D.Round()){
            for(double Sign:{-1.,1.}) for(double Across:{-1.,1.}){
                const Vec Q=U*(Sign*H.X)+V*(Across*H.Y);
                Z=FMath::Max(Z,W.SoilOffset(D.Site+Q)+H.Z-(Dx*H.X*Sign+Dy*H.Y*Across));
            }
        }else{
            for(double S:{-.5,.5}) Z=FMath::Max(Z,W.SoilOffset(D.Site+U*(S*A))+H.Z-.5*Taper*(S+1.)-Dx*S*A);
        }
        Z+=(H.Z-.5*Taper)*(1./N.Z-1.)+.025;
        if(D.Site.Z>Z+.05) return;
        D.Site.Z=Z;
        D.Normal=N;
        const double Vn=D.Velocity|N;
        const double Hit=FMath::Max(0.,-Vn);
        Peak=FMath::Max(Hit,Peak);
        if(Vn>15.) return;
        D.Velocity-=N*Vn;
        const bool Bounce=Hit>75.;
        const double NormalImpulse=FMath::Max(Gcm*Dt*N.Z,Hit);
        const Vec Axis=(U-N*(U|N)).GetSafeNormal(),Across=N^Axis;
        if(D.Round()){
            // Tangential impulse at the bark. I = m r²/2, so one unit
            // of contact impulse changes surface slip by three units.
            const double R=FMath::Max(.1,H.Z-.5*Taper);
            double Along=D.Velocity|Axis,Side=D.Velocity|Across;
            const double Slip=Side+D.RollRate*R;
            const double J=FMath::Clamp(Slip/3.,-.42*NormalImpulse,.42*NormalImpulse);
            Side-=J;D.RollRate-=2.*J/R;
            Along=ApproachZero(Along,.38*NormalImpulse);
            const double Loss=(.019+.00055*FMath::Abs(Side))*Gcm*Dt*N.Z;
            if(FMath::Abs(Side+D.RollRate*R)<.02){
                Side=ApproachZero(Side,Loss);
                D.RollRate=-Side/R;
            }
            D.Velocity=Axis*Along+Across*Side;
        }else{
            const double Speed=D.Velocity.Size();
            const double Friction=D.Mud?.59:(Speed<5.?.46:.32);
            if(Speed>0.) D.Velocity*=ApproachZero(Speed,Friction*NormalImpulse)/Speed;
        }
        D.TurnRate=ApproachZero(D.TurnRate,(D.Round()?1.8:3.6)*Dt);
        if(Bounce){
            D.Velocity+=N*(Hit*(D.Mud?.05:D.Round()?.21:.14));
            D.Initial=D.Rotation();
        }else D.Seated=true;
    }
    void Obstruct(PieceBody& D,const Footprint& Box,bool Tall){
        Touch C;
        const Footprint Shape(D);
        if(!C.Detect(Shape,Box,Tall)) return;
        D.Site+=C.Axis*(C.Depth+.012);
        const double Closing=-(D.Velocity|C.Axis);
        if(C.Axis.Z>.5){
            D.Seated=true;
            D.TurnRate=ApproachZero(D.TurnRate,.05);
            D.RollRate=ApproachZero(D.RollRate,.08);
            D.Velocity.X=ApproachZero(D.Velocity.X,1.);
            D.Velocity.Y=ApproachZero(D.Velocity.Y,1.);
        }
        if(Closing>0.){
            D.Velocity+=C.Axis*(Closing*(Closing>42.?1.19:1.));
            if(C.Axis.Z<.5) D.RollRate*=.25;
            Peak=FMath::Max(Peak,Closing);
        }
    }
    void Barriers(PieceBody& D){
        for(const auto& O:Fixed) Obstruct(D,O.Shape,O.Tall);
        if(W.Masonry.Columns.empty()) return;
        constexpr double Size=Grove::ClayField::Step;
        W.Masonry.Nearby(Grove::ClayField::Snap(D.Site.X,D.Site.Y),1+FMath::CeilToInt(D.Half().Size2D()/Size),
            [&](Grove::Spot P,int H){
                const double Rise=H*Grove::ClayField::Rise*.5;
                const Vec At=W.SpotPosition(P)+Vec::UpVector*Rise;
                Obstruct(D,Footprint(At,Vec(Size*.5,Size*.5,Rise),0.),false);
            });
    }
    void Pair(int I,int J){
        auto& A=W.Drops[I];auto& B=W.Drops[J];
        if(!A.Active && !B.Active) return;
        const Footprint X(A),Y(B);
        Touch Contact;
        if(!Contact.Detect(X,Y)) return;
        const Vec N=Contact.Axis,T=Vec::UpVector^N;
        const bool Vertical=FMath::Abs(N.Z)>.5;
        const double ArmA=Vertical?0.:X.Lever(Y,T),ArmB=Vertical?0.:Y.Lever(X,T);
        const double Closing=-((A.Velocity-B.Velocity)|N)+ArmA*A.TurnRate-ArmB*B.TurnRate;
        if(Closing>26. || Contact.Depth>1.){
            if(!A.Active) Wake(I);
            if(!B.Active) Wake(J);
        }
        const bool SupportA=N.Z<-.5 && (A.Seated || !A.Active);
        const bool SupportB=N.Z>.5 && (B.Seated || !B.Active);
        const double IA=SupportA || !A.Active?0.:1./MassOf(A);
        const double IB=SupportB || !B.Active?0.:1./MassOf(B);
        const double Sum=IA+IB;
        if(Sum<1.e-9) return;
        const double Push=FMath::Max(0.,Contact.Depth-.004)/Sum;
        A.Site+=N*(Push*IA);B.Site-=N*(Push*IB);
        if(Closing<=0.) return;
        // Effective rotational mass for the planar off-centre impulse.
        const double InvA=3.*IA/X.H.SizeSquared2D(),InvB=3.*IB/Y.H.SizeSquared2D();
        const double Restitution=Closing<32.?0.:A.Mud || B.Mud?.07:.31;
        const double Force=(1.+Restitution)*Closing/(Sum+ArmA*ArmA*InvA+ArmB*ArmB*InvB);
        A.TurnRate-=Force*ArmA*InvA;B.TurnRate+=Force*ArmB*InvB;
        Vec Impulse=N*Force;
        const Vec Lateral=(A.Velocity-B.Velocity)-N*((A.Velocity-B.Velocity)|N);
        Impulse-=Lateral.GetClampedToMaxSize(.26*Force*Sum)/Sum;
        A.Velocity+=Impulse*IA;B.Velocity-=Impulse*IB;
        if(Vertical && !Restitution){
            auto Rest=[&](PieceBody& D){
                D.Seated=true;
                D.TurnRate=ApproachZero(D.TurnRate,.008*Closing);
                D.RollRate=ApproachZero(D.RollRate,.012*Closing);
            };
            if(SupportA) Rest(B);
            if(SupportB) Rest(A);
        }
        if(Closing>14.){
            ++W.DropImpacts;
            Peak=FMath::Max(Peak,Closing);
        }
    }
    void Integrate(double Dt){
        const int StartCount=W.MovingDrops.Num();
        Previous.Reset(StartCount);
        for(int K=0;K<StartCount;K++){
            auto& D=W.Drops[W.MovingDrops[K]];
            Previous.Add(D.Site);
            if(!D.Active) continue;
            D.Age+=Dt;D.Seated=false;
            D.Site+=D.Velocity*Dt;
            D.Site.Z-=.5*Gcm*Dt*Dt;
            D.Velocity.Z-=Gcm*Dt;
            D.Yaw=FMath::UnwindRadians(D.Yaw+Dt*D.TurnRate);
            D.Roll=FMath::UnwindRadians(D.Roll+Dt*D.RollRate);
            Floor(D,Dt);
            Barriers(D);
        }
        // Re-evaluate contacts after each correction. Sleeping pairs cost
        // nothing, and broad phase candidates are sorted on the world X axis.
        Nearby.Sort([&](int I,int J){
            const auto& A=W.Drops[I];const auto& B=W.Drops[J];
            return A.Site.X-A.Half().Size2D()<B.Site.X-B.Half().Size2D();
        });
        for(int Pass=0;Pass<3;++Pass) for(int K=0;K<Nearby.Num();++K){
            const int I=Nearby[K];const auto& A=W.Drops[I];
            const double R=A.Half().Size2D();
            for(int L=K+1;L<Nearby.Num();++L){
                const int J=Nearby[L];const auto& B=W.Drops[J];
                const double Reach=R+B.Half().Size2D();
                if(B.Site.X-A.Site.X>Reach) break;
                if((A.Active || B.Active) && FMath::Abs(A.Site.Y-B.Site.Y)<Reach) Pair(I,J);
            }
        }
        for(int K=0;K<W.MovingDrops.Num();K++){
            auto& D=W.Drops[W.MovingDrops[K]];
            if(!D.Active) continue;
            const auto H=D.Half();
            D.TurnRate=FMath::Clamp(D.TurnRate,-8.,8.);
            D.Velocity=D.Velocity.GetClampedToMaxSize(1100.);
            D.Site.X=FMath::Clamp(D.Site.X,-W.TravelLimit,W.TravelLimit);
            D.Site.Y=FMath::Clamp(D.Site.Y,-W.TravelLimit,W.TravelLimit);
            const double Spin=FMath::Abs(D.RollRate)*H.Z+FMath::Abs(D.TurnRate)*H.Size2D();
            if(D.Seated && Spin<1.6 && D.Velocity.SizeSquared()<2.25) D.Quiet+=Dt;
            else D.Quiet=0.;
            // A moving object can leave the streamer's loaded neighbourhood.
            // Do not roll into an unfetched saved region or manufacture it.
            // Commit after the last overlap correction. A sleeping object
            // may cross a region border from that correction alone.
            const Vec Before=Previous[K];
            auto Key=OriginWorld::SiteRegion(D.Site);
            const auto OldKey=OriginWorld::SiteRegion(Before);
            if(Key!=OldKey){
                if(W.MissingRegions.Contains(Key) || (W.Saves.Index.Contains(Key) && !W.Resident.Contains(Key))){
                    Key=OldKey;D.Site=Before;D.Velocity=Vec::ZeroVector;D.RollRate=D.TurnRate=0.;
                }else{
                    W.MarkRegion(OldKey);
                    W.MarkRegion(Key);
                }
            }
            const bool Stop=D.Seated && (D.Age>30. || (D.Site-W.MapPosition()).Size2D()>3800.);
            if(D.Quiet>=.16 || Stop){
                D.Active=false;D.RollRate=D.TurnRate=0.;D.Velocity=Vec::ZeroVector;
                W.MarkRegion(Key);
            }
        }
    }
    void Advance(double Dt){
        Cache(Dt);
        W.DropClock+=Dt;W.KnockDelay=FMath::Max(0.,W.KnockDelay-Dt);
        while(W.DropClock+1.e-10>=StepTime){
            W.DropClock-=StepTime;
            // Extra substeps for fast, thin pieces. A swept contact with
            // the height field is also clamped analytically at touchdown.
            int Slices=1;
            bool Live=false;
            for(int I:W.MovingDrops){
                const auto& D=W.Drops[I];
                if(!D.Active) continue;
                Live=true;
                const double Span=FMath::Max(.35,D.Half().GetMin());
                Slices=FMath::Max(Slices,FMath::Min(12,FMath::CeilToInt(D.Velocity.Size()*StepTime/Span)));
            }
            if(!Live) break;
            for(int K=0;K<Slices;++K) Integrate(StepTime/Slices);
        }
        if(Peak>72. && W.KnockDelay<=0.){
            W.WoodSound(false);W.KnockDelay=.13;
            if(Peak>140.) W.Controls->OnTouch.Broadcast(false,float(FMath::Min(.65,Peak/850.)));
        }
    }
};
void AOriginWalker::SimulateDebris(double Dt){
    FOriginDebris(*this).Advance(Dt);
}
