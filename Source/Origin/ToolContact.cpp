// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Camera/CameraComponent.h"
#include "GroveGeometry.h"

using namespace GroveArt;
using namespace Grove;

// Return the first contact on the same tapered, ground-following centreline
// used by BuildLogs. Coordinates are along the original trunk, in centimetres.
int AOriginWalker::WoodContact(V From,V Ray,double& Along,V& Point)const{
    return ContactOn(Stem(),From,Ray,Along,Point);
}
int AOriginWalker::ContactOn(const FOriginStem& T,V From,V Ray,double& Along,V& Point)const{
    if(!T.Landed() || Ray.IsNearlyZero()) return -1;
    const auto& Pieces=T.Pieces;
    const auto& State=T.State;
    const V Axis=T.Along();
    const double L=T.Length(),Length=Ray.Size();
    const int Steps=FMath::Clamp(int(Length)+1,2,300);
    for(int J=0;J<=Steps;J++){
        const V Where=From+Ray*(double(J)/Steps);
        const double D=((Where-T.Base)|Axis)-64.;
        if(D<0 || D>L) continue;
        const double R=FMath::Lerp(State.Pine.Radius,State.Pine.TipRadius,D/L);
        V Base=T.Base+Axis*(D+64.);
        Base.Z=0.;
        V Centre=Base+Up*(R+SoilOffset(Base)-.5);
        if((Where-Centre).SizeSquared()>R*R) continue;
        for(int I=0;I<Pieces.Num();I++){
            const auto& Section=Pieces[I];
            if(Section.Taken || D<Section.Start || D>Section.Start+Section.Length) continue;
            Point=Where; Along=D;
            const double Mid=Section.Start+.5*Section.Length;
            if(FMath::Abs(Along-Mid)<1.5) Along=Mid;
            return I;
        }
    }
    return -1;
}
bool AOriginWalker::StrikeWood(V From,V Ray){
    double D=0.; V Contact;
    auto& Pieces=Stem().Pieces;
    const int I=WoodContact(From,Ray,D,Contact);
    if(I<0) return false;
    const auto Old=Pieces[I];
    const double First=D-Old.Start,Last=Old.Length-First;
    if(First<MinCutLength || Last<MinCutLength){
        Say(Old.Length<MinCutLength*2?TEXT("这段太短了，可以直接收起"):TEXT("离断口太近，两端各留至少 40 厘米"));
        return false;
    }
    Pieces[I].Length=First;
    const Piece End{D,Last};
    Pieces.Insert(End,I+1);
    MarkTree(Stem());
    BuildLogs();FreeTimber(); Impact=Contact; BurstAge=0; Flash=.14f;
    HitAzimuth=Stem().Face;
    WoodSound(false);Controls->OnTouch.Broadcast(true,.74f);
    Say(FString::Printf(TEXT("劈出 %.2f 米和 %.2f 米两段木头"),First/100,Last/100));
    return true;
}
void AOriginWalker::Swing(double Dt){
    auto& State=Stem().State;
    const bool Segmented=Stem().Landed();
    if(!Building && !PlacingSet && !Intent.Motion && Pack.Left==Hatchet && Pack.Right==Empty &&
       Intent.Start(EOriginAction::Use) && State.Age<0){
        if(Segmented){State.Age=0;State.Resolved=false;}
        else State.Start();
        StrokeBase=EyesOnMap();
        StrokeAxis=View->GetForwardVector()*(Segmented?201.:State.Reach);
        SplitReach=0.;SwingSound();
        if(Segmented){
            double Along=0.; V Point;
            if(WoodContact(StrokeBase,StrokeAxis,Along,Point)>=0) SplitReach=(Point-StrokeBase).Size();
        }else{
            auto Probe=State;
            const V P=StrokeBase-Stem().Base;
            const double F=Probe.Strike(P.X,P.Y,P.Z,StrokeAxis.X,StrokeAxis.Y,StrokeAxis.Z);
            if(F>=0) SplitReach=F*StrokeAxis.Size();
        }
    }
    if(State.Advance(Dt) && !Intent.Motion && Pack.Left==Hatchet &&
        (StrokeBase-EyesOnMap()).Size()<40){
        if(CutTimber(StrokeBase,StrokeAxis.GetSafeNormal()*201.)) return;
        if(Segmented){StrikeWood(StrokeBase,StrokeAxis);return;}
        HitStem(StrokeBase,StrokeAxis);
    }
}

void AOriginWalker::WorkGround(double Dt){
    const bool Spading=Pack.Right==Shovel;
    const bool Bare=Pack.Left==Empty && Pack.Right==Empty;
    auto Cover=[this](double X,double Y){return SoilCovered(X,Y);};
    CanWork=CanDig=false;
    HandLinger=FMath::Max(0.,HandLinger-Dt);
    CrumbAge+=Dt;
    Body.Rest(Dt);
    if(FitOnGround(Dt) || WorkBench(Dt) || WorkClay(Dt)) return;
    const bool Dig=Spading && Intent.Held(EOriginAction::Dig);
    if(Intent.Start(EOriginAction::Dig) && !Spading) Say(TEXT("先按 [5] 拿铲子，再挖黏土"));
    auto Mine=[&](V Point,bool Apply){
        return Grove::Land::Inner(Point.X,Point.Y)?Soil.Dig(Point.X,Point.Y,Apply,Cover):DigOut(Point,Apply);
    };
    auto TouchSoil=[&](V Point,bool Apply){
        if(Dig) return Mine(Point,Apply);
        const bool Inner=Soil.Level(Point.X,Point.Y,Spading,Apply,Cover);
        return LevelOut(Point,Spading,Apply) || Inner;
    };
    auto Stroke=[&](V Point,int Side){
        if(!Spading && !Body.Ready()) return;
        if(!TouchSoil(Point,true)) return;
        if(Dig){
            ++Pack.Bag[Clay];
            Say(FString::Printf(TEXT("挖到 1 份黏土，背包里共 %d 份"),Pack.Bag[Clay]));
        }
        if(!Spading){
            Body.Spend(Side);
            WorkSide=1-Side;
        }
        UpdateTerrain();
        CrumbOrigin=V(Point.X,Point.Y,SoilOffset(Point)); CrumbAge=0;
        HandLinger=.38;
        Controls->OnTouch.Broadcast(Side==0,Spading?.58f:.3f);
    };
    if(Intent.Motion){
        // Each tracking gap disarms the sweep. Never interpolate across a dropout.
        Working=false; Pass=0;
        const double Now=GetWorld()->GetTimeSeconds();
        for(int I=0;I<2;I++){
            const auto& H=I?Intent.Pose.Right:Intent.Pose.Left;
            const V Tip=H.Contact.GetLocation();
            if(!H.Valid || (Tip-EyesOnMap()).Size()>240){
                LastTracked[I]=Armed[I]=false; TrackedTravel[I]=0; continue;
            }
            if(!Intent.NewPose) continue;
            const double Step=Now-LastContact[I];
            LastContact[I]=Now;
            V From=LastPoint[I],Delta=Tip-From;
            LastPoint[I]=Tip;
            if(!LastTracked[I] || Step<=0 || Step>.15 || Delta.Size()>95){
                LastTracked[I]=true; Armed[I]=false; TrackedTravel[I]=0; continue;
            }
            if(I==0 && Pack.Left==Hatchet && !Spading){
                SelectStem(From,Delta);
                if((From-Stem().Base).Size2D()>Stem().State.Pine.Radius+21) Armed[I]=true;
                if(Armed[I] && Delta.Size()/Step>86){
                    if(CutTimber(From,Delta)){Armed[I]=false;continue;}
                    if(Stem().Landed()){
                        if(StrikeWood(From,Delta)) Armed[I]=false;
                        continue;
                    }
                    const int Before=Stem().State.Cuts;
                    HitStem(From,Delta);
                    if(Stem().State.Cuts!=Before) Armed[I]=false;
                }
            }else if(Bare || (Spading && I==1)){
                double Ht=Tip.Z-SoilOffset(Tip);
                if(Ht>9){Armed[I]=true; TrackedTravel[I]=0;}
                if(Ht< -12){Armed[I]=false; TrackedTravel[I]=0;}
                if(Armed[I] && Ht<=6 && Ht>=-12 && TouchSoil(Tip,false)){
                    CanWork=true;
                    TrackedTravel[I]+=Delta.Size2D();
                    if(TrackedTravel[I]>=11){
                        Stroke(Tip,I); Armed[I]=false; TrackedTravel[I]=0;
                    }
                }
            }
        }
        return;
    }
    LastTracked[0]=LastTracked[1]=false;
    const V Dir=View->GetForwardVector(),Eye=EyesOnMap();
    const bool Holding=Dig || Intent.Held(EOriginAction::Use);
    const double Reach=Spading?196.:114.;
    if((Bare || Spading) && Dir.Z<-.35 && Stem().State.Age<0){
        V Aim=Eye+Dir*((-.5-Eye.Z)/Dir.Z);
        for(int I=0;I<3;I++) Aim=Eye+Dir*((SoilOffset(Aim)-.5-Eye.Z)/Dir.Z);
        bool Close=(Aim-Eye).Size2D()<=Reach;
        bool Blocked=SoilCovered(Aim.X,Aim.Y);
        CanDig=Spading && Close && !Blocked && Mine(Aim,false);
        CanWork=Dig?CanDig:Close && !Blocked && TouchSoil(Aim,false);
        if(Intent.Start(Dig?EOriginAction::Dig:EOriginAction::Use) && !CanWork){
            if(!Close) Say(TEXT("请走近一点，低头对准地面"));
            else if(Blocked) Say(TEXT("地面被挡住了"));
            else if(Dig) Say(TEXT("请换一处红土，按住 [Tab] 查看方向"));
            else Say(TEXT("这里没有需要回填的坑"));
        }
        if(Working && ((Aim-Patch).Size2D()>24 || Spading!=WorkWithShovel || Digging!=Dig)){Working=false; Pass=0;}
        if(Holding && CanWork && (Spading || Body.Ready())){
            if(!Working){
                Patch=Aim; Working=true; WorkWithShovel=Spading; Digging=Dig;
                if(!Dig) HintTime=0;
            }
            double Old=Pass;
            Pass+=FMath::Min(Dt,.08)/(Spading?.64:.82);
            if(Old<.66 && Pass>=.66) Stroke(Patch,Spading?1:WorkSide);
            if(Pass>=1.){Pass=0; Working=false;}
            return;
        }
        if(Holding && CanWork && !Spading && !Body.Ready()) Say(TEXT("体力不足，休息一下"));
    }
    Pass=0; Working=false; Digging=false;
}
