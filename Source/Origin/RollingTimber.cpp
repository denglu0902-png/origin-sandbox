// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Camera/CameraComponent.h"

using namespace Grove;

void AOriginWalker::ReleaseWood(bool Left){
    auto Eligible=[](Item I){return I==Log || I==Part;};
    if(!Left && !Eligible(Pack.Right) && Eligible(Pack.Left)) Left=true;
    Item& Hand=Left?Pack.Left:Pack.Right;
    if(!Eligible(Hand)){Say(TEXT("先把原木或自制木件拿在手里"));return;}
    const auto& Wood=Pack.InHand(Hand);
    OriginWorld::Loose D;
    if(Hand==Log){
        if(!Wood.Pockets.empty() || !Wood.Size.Round || Wood.Size.Length<1 || Wood.Size.Width<1){
            Say(TEXT("这块余料请先收进背包"));return;
        }
        D.Moisture=Wood.Moisture;
        D.Length=Wood.Size.Length;D.Tip=D.Diameter=Wood.Size.Width;
    }else{
        if(!Wood.Plan.Valid({4000,4000,150})){Say(TEXT("木件轮廓无效"));return;}
        D.Plan=Wood.Plan;
    }
    const FVector Dir=View->GetForwardVector().GetSafeNormal2D();
    const double Facing=FMath::Atan2(Dir.Y,Dir.X)+(D.Round() || D.Plan.Base.W>D.Plan.Base.H?UE_DOUBLE_PI*.5:0.);
    FVector Where=EyesOnMap()+Dir*85.-FVector::UpVector*(Left?47.:40.);
    if(Intent.Motion){
        const auto& Pose=Left?Intent.Pose.Left:Intent.Pose.Right;
        if(!Pose.Valid || (Pose.Palm.GetLocation()-EyesOnMap()).Size()>240.) return;
        Where=Pose.Palm.GetLocation();
    }
    if(Where.GetAbsMax()>TravelLimit || BlockedRegion(Where) || WallNear(Where,8.) || CargoNear(Where,6.) || BenchCovers(Where,6.) || TreeNear(Where,6.)){
        Say(TEXT("前面有遮挡，换个位置放下木料"));return;
    }
    const bool Timber=D.Round();
    // A small velocity away from the body, independent of the camera pitch.
    Toss(MoveTemp(D),Where,FQuat(FVector::UpVector,Facing),Dir*9.);
    Pack.InHand(Hand)={};Hand=Empty;
    ShowItems();Controls->OnTouch.Broadcast(Left,.18f);
    Say(Timber?TEXT("已松开原木    等它停稳再拾取"):TEXT("已松开木件    等它停稳再拾取"));
}

void AOriginWalker::FreeTimber(){
    auto& T=Stem();
    const FVector U=T.Along(),V=FVector::UpVector^U;
    bool Moved=false;
    for(auto& Part:T.Pieces){
        if(Part.Taken) continue;
        // A felled log sits in the dent it made. Probe beyond the lip on
        // each side. Short separated pieces have less resistance to release.
        const double Mid=Part.Start+Part.Length*.5;
        const double R=T.Radius(Mid),B=R+20.;
        FVector Centre=T.Base+U*(Mid+64.);
        double Side=0.;
        for(double Offset:{-.35,0.,.35}){
            const FVector Q=Centre+U*(Part.Length*Offset);
            Side+=(SoilOffset(Q+V*B)-SoilOffset(Q-V*B))/(6.*B);
        }
        if(FMath::Abs(Side)<(Part.Length>CarryLimit?.105:.073)) continue;
        OriginWorld::Loose D;
        D.Length=FMath::RoundToInt(Part.Length*10.);
        D.Diameter=FMath::FloorToInt(T.Radius(Part.Start)*20.+1.e-5);
        D.Tip=FMath::FloorToInt(T.Radius(Part.Start+Part.Length)*20.+1.e-5);
        D.Moisture=Clock.Exposed(T.GroundSince);
        D.Riven=(Part.Start>.01?1:0) | (Part.Start+Part.Length<T.Length()-.01?2:0);
        Centre.Z=SoilOffset(Centre)+R+5.;
        // Clear the dent using part of the trunk's impact energy.
        const double Speed=FMath::Sqrt(2.*Mating::Gravity*R*.36);
        Toss(MoveTemp(D),Centre,FQuat(FVector::UpVector,FMath::Atan2(U.Y,U.X)),V*(Side<0.?Speed:-Speed));
        Part.Taken=true;Moved=true;++Logs;
    }
    if(Moved){MarkTree(T);BuildLogs();}
}

int AOriginWalker::LooseTimberContact(FVector From,FVector Ray,double& Along)const{
    int Id=-1;
    const int Steps=FMath::Clamp(FMath::CeilToInt(Ray.Size()),1,300);
    int Best=Steps+1;
    for(int I:LocalDrops){
        const auto& D=Drops[I];
        if(!D.Round() || D.Active || (From-D.Site).Size()>D.Half().Size()+Ray.Size()) continue;
        const FQuat R=D.Frame();
        const FVector A=R.UnrotateVector(From-D.Site),B=R.UnrotateVector(Ray)/Steps;
        for(int K=0;K<Best;K++){
            const FVector P=A+B*K;
            const double F=P.X/(.1*D.Length)+.5;
            if(F<0. || F>1.) continue;
            const double Radius=.05*FMath::Lerp(double(D.Diameter),double(D.Tip),F);
            if(P.Y*P.Y+P.Z*P.Z>Radius*Radius) continue;
            Id=I;Best=K;Along=F*.1*D.Length;break;
        }
    }
    return Id;
}

bool AOriginWalker::CutTimber(FVector From,FVector Ray){
    double Along=0.;
    const int Id=LooseTimberContact(From,Ray,Along);
    if(Id<0) return false;
    const auto Old=Drops[Id];
    const int Split=FMath::Abs(Along-.05*Old.Length)<1.5?Old.Length/2:FMath::RoundToInt(Along*10.);
    if(FMath::Min(Split,Old.Length-Split)<MinCutLength*10.){
        Say(TEXT("离断口太近，木头两端各留 40 厘米"));return true;
    }
    const int At=FMath::FloorToInt(FMath::Lerp(double(Old.Diameter),double(Old.Tip),double(Split)/Old.Length));
    const FVector Axis=Old.Frame().GetAxisX();
    Impact=Old.Site+Axis*((Split-Old.Length*.5)*.1);
    MarkRegion(OriginWorld::SiteRegion(Old.Site));
    RemoveDrop(Id,true);SortDrops();
    for(int I=0;I<2;I++){
        OriginWorld::Loose Part;
        Part.Length=I?Old.Length-Split:Split;
        Part.Diameter=I?At:Old.Diameter;Part.Tip=I?Old.Tip:At;
        Part.Roll=Old.Roll;
        Part.Moisture=Clock.Exposed(Old.GroundSince,Old.Moisture);
        Part.Riven=I?1|(Old.Riven&2):2|(Old.Riven&1);
        const double Offset=Part.Length*(I?.05:-.05);
        Toss(MoveTemp(Part),Impact+Axis*Offset,Old.Frame(),Axis*(I?8.:-8.)+FVector::UpVector*16.);
    }
    BurstAge=0.;Flash=.14f;HitAzimuth=Old.Yaw;
    WoodSound(false);Controls->OnTouch.Broadcast(true,.68f);
    Say(FString::Printf(TEXT("劈开原木    %d mm 和 %d mm"),Split,Old.Length-Split));
    return true;
}
