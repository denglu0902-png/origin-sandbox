// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "GroveGeometry.h"

using namespace GroveArt;
using namespace Grove;
using Cmd=EOriginAction;

V AOriginWalker::SpotPosition(Spot Cell)const{
    V P(Cell.X*ClayField::Step,Cell.Y*ClayField::Step,0);
    P.Z=SoilOffset(P);
    return P;
}
bool AOriginWalker::HasClayMesh()const{
    auto* Section=Furnace->GetProcMeshSection(1);
    return Section && !Section->ProcVertexBuffer.IsEmpty();
}
Chamber* AOriginWalker::ActiveChamber(){
    if(!AtKiln) return nullptr;
    auto I=Masonry.Chambers.find(Selected);
    return I==Masonry.Chambers.end()?nullptr:&I->second;
}

void AOriginWalker::SelectChamber(){
    AtKiln=false;
    if(Planning || Building) return;
    const V Eye=EyesOnMap(),Dir=View->GetForwardVector().GetSafeNormal2D();
    double Best=1.e6;
    if(AtTable){
        V Delta=Station-Eye;
        if((Delta|Dir)>Delta.Size2D()*.55) Best=1.075*Delta.Size2D()-(Delta|Dir);
    }
    for(auto& Pair:Masonry.Chambers){
        if(FMath::Abs(Pair.first.X*ClayField::Step-Eye.X)>826. ||
           FMath::Abs(Pair.first.Y*ClayField::Step-Eye.Y)>826.) continue;
        for(Spot P:Pair.second.Floor){
            V To=SpotPosition(P)-Eye;
            const double Distance=To.Size2D(),Along=To|Dir;
            if(Distance>195. || Along<Distance*.55) continue;
            const double Score=Distance-Along+.075*Distance;
            if(Score<Best){Selected=Pair.first; AtKiln=true; Best=Score;}
        }
    }
    if(AtKiln) AtTable=false;
}

bool AOriginWalker::PointAtClay(Spot& Point,int* Level)const{
    if(Level) *Level=0;
    const V Eye=EyesOnMap(),Dir=View->GetForwardVector();
    if(Intent.Motion){
        if(!Intent.Pose.Right.Valid) return false;
        V Tip=Intent.Pose.Right.Contact.GetLocation();
        Point=ClayField::Snap(Tip.X,Tip.Y);
        double Surface=SpotPosition(Point).Z+Masonry.Height(Point)*ClayField::Rise;
        if(Level) *Level=FMath::Max(0,Masonry.Height(Point)-1);
        return (Tip-Eye).Size()<240 && FMath::Abs(Tip.Z-Surface)<19.;
    }
    if(Dir.Z>=-.04) return false;
    // Intersect the first solid surface along the view ray, including existing walls.
    for(double T=10;T<310;T+=1.5){
        V P=Eye+Dir*T;
        if((P-Eye).Size2D()>222) break;
        Spot Hit=ClayField::Snap(P.X,P.Y);
        int Count=Masonry.Height(Hit);
        if(P.Z<=(Count?SpotPosition(Hit).Z+Count*ClayField::Rise:SoilOffset(P))){
            Point=Hit;
            if(Level && Count) *Level=FMath::Clamp(FMath::FloorToInt((P.Z-SpotPosition(Hit).Z)/ClayField::Rise),0,Count-1);
            return true;
        }
    }
    return false;
}
bool AOriginWalker::WallNear(V Where,double Radius)const{
    bool Hit=false;
    Masonry.Nearby(ClayField::Snap(Where.X,Where.Y),1+FMath::CeilToInt(Radius/ClayField::Step),
        [&](Spot P,int){Hit|=(Where-SpotPosition(P)).SizeSquared2D()<Radius*Radius;});
    return Hit;
}
bool AOriginWalker::CanBuildHere(Spot Cell)const{
    if(!Masonry.CanAdd(Cell)) return false;
    V P=SpotPosition(Cell);
    if(CargoNear(P,15.) || (P-MapPosition()).Size2D()<43 || P.Size2D()<82 || P.GetAbsMax()>TravelLimit || TreeNear(P,25.) ||
       BenchCovers(P,23.) || (P-ClayBank).Size2D()<121 || FindWood(P,47)>=0 || LooseNear(P,14.)) return false;
    for(V Rock:Boulders) if((P-Rock).Size2D()<Rock.Z+16) return false;
    for(int I:{-12,0,12}) for(int J:{-12,0,12})
        if(FMath::Abs(SoilOffset(P+V(I,J,0.))-P.Z)>2.) return false;
    return true;
}

bool AOriginWalker::WorkClay(double Dt){
    if(!Planning){
        if(Laying){Laying=Working=false;Pass=0;}
        WaitRelease=false;ClayStroke.clear();
        return false;
    }
    int Layer=0;
    bool Hit=PointAtClay(Target,&Layer);
    SiteValid=Hit && CanBuildHere(Target);
    CanWork=SiteValid && Pack.Bag[Clay]>0;
    Digging=false;
    const bool Held=Intent.Held(Cmd::Use);
    if(!Held || Intent.Start(Cmd::Use)){WaitRelease=false;ClayStroke.clear();}
    if(!Held || !CanWork || StrokeCell!=Target){
        if(Laying && Held) WaitRelease=true;
        Working=Laying=false;Pass=0;
    }
    if(!Held && Intent.Start(Cmd::Dig)){
        if(Hit && Intent.Held(Cmd::Precision) && !Masonry.Locked(Target)){
            if(!BreakWall(Target,Layer)) Say(TEXT("请瞄准要敲掉的墙层"));
        }else if(Hit && Masonry.Lift(Target,Pack)){
            HintTime=0;
            ScatterClay(Masonry.CheckBraces(Target));
            UpdateClayMesh();
            Controls->OnTouch.Broadcast(false,.29f);
        }else Say(Hit && Masonry.Locked(Target)?TEXT("先揭开窑盖，取空窑内的物品"):TEXT("请对准已经垒好的黏土"));
    }
    const bool Follow=Held && !Laying && CanWork && !ClayStroke.empty() && !ClayStroke.count(Target) &&
        FMath::Abs(LastClay.X-Target.X)+FMath::Abs(LastClay.Y-Target.Y)==1 && Masonry.Height(Target)==StrokeHeight;
    if((Held && Intent.Start(Cmd::Use) && !WaitRelease) || Follow){
        if(CanWork){StrokeHeight=Masonry.Height(Target);StrokeCell=Target;Laying=Working=true;Pass=0;HintTime=0;}
        else if(!Hit) Say(TEXT("走近一些，低头对准地面"));
        else if(Masonry.Locked(Target)) Say(TEXT("先揭开窑盖，取空窑内的物品"));
        else if(!SiteValid) Say(TEXT("这里放不下，请换一处平地或较矮的墙"));
        else Say(TEXT("黏土用完了    [Esc] 退出垒泥    [5] 拿铲子"));
    }
    if(Laying){
        Pass+=FMath::Min(.08,Dt)/.46;
        if(Pass>=1.){
            WaitRelease=true; Laying=Working=false; Pass=0;
            const size_t Before=Masonry.Chambers.size();
            if(Masonry.Deposit(StrokeCell,Pack)){
                LastClay=StrokeCell;ClayStroke.insert(LastClay);
                for(int I=0;I<2;I++) Body.Grime[I]=FMath::Min(1.,Body.Grime[I]+.08);
                HandLinger=.13;
                Controls->OnTouch.Broadcast(true,.34f);
                Controls->OnTouch.Broadcast(false,.34f);
                auto Lost=Masonry.CheckBraces(StrokeCell);
                ScatterClay(Lost);
                UpdateClayMesh();
                if(!Lost.empty()) Say(TEXT("泥墙太高，先在相邻位置加支撑    散泥可捡回"));
                else if(Masonry.Chambers.size()>Before) Say(TEXT("窑搭好了    [Esc] 退出垒泥    [T] 装料"));
                else if(Masonry.Chambers.size()<Before) Say(TEXT("窑腔被填住了，按右键取回泥团"));
                else if(!Pack.Bag[Clay]) Say(TEXT("黏土用完了    [Esc] 退出垒泥    [5] 拿铲子"));
            }
        }
    }
    ClayCursor->SetVisibility(Hit);
    if(Hit){
        const int StackHeight=Masonry.Height(Target);
        ClayCursor->SetRelativeLocation(SpotPosition(Target)+Up*(StackHeight*ClayField::Rise+1.9));
        ClayCursor->SetMeshSectionVisible(0,CanWork);
        ClayCursor->SetMeshSectionVisible(1,!CanWork);
    }
    return true;
}

void AOriginWalker::AdvanceJobs(double Dt){
    const auto Was=Clock.Current();
    bool Dried=false,Changed=false;
    Clock.Advance(Dt,[&](Weather Conditions,double Span){
        if(Forms.Advance(Span,Conditions)) Dried=true;
        for(Spot Site:ActiveOvens){
            auto It=Masonry.Chambers.find(Site);
            if(It==Masonry.Chambers.end()){Changed=true;continue;}
            auto& K=It->second.Oven;
            const bool Lit=K.Burning();
            if(K.Advance(Span,Conditions)){
                Changed=true;
                if((MapPosition()-SpotPosition(Site)).Size2D()<195.)
                    Say(K.Limited?TEXT("烧好了    [V] 揭盖    [G] 取出"):TEXT("烧好了，按 [G] 取出"));
            }else if(Lit!=K.Burning()) Changed=true;
        }
    });
    AdvanceRacks();
    if(Dried){
        UpdateBench();
        if(TableBuild.Ready() && (MapPosition()-Station).Size2D()<178) Say(TEXT("砖坯已晾干，按 [G] 取走"));
    }
    if(Was!=Clock.Current() && HintTime<=0.){
        if(Clock.Current()==Weather::Rain)
            Say(Forms.Board==Wet && !Forms.Covered?TEXT("下雨了，晾坯暂停    到工作桌按 [V] 搭雨棚"):TEXT("阵雨开始    露天木料会受潮"));
        else if(Clock.Current()==Weather::Wind) Say(TEXT("雨停起风    木料和砖坯干得更快"));
    }
    // Refresh the visible fire only on stage transitions. Cooling ovens
    // must stay in the active list until their products are ready.
    if(Changed) UpdateKiln();
    double Closest=3200.;
    for(Spot Site:ActiveOvens){
        auto It=Masonry.Chambers.find(Site);
        if(It==Masonry.Chambers.end() || !It->second.Oven.Burning()) continue;
        const auto& K=It->second.Oven;
        const V Where=SpotPosition(Site);
        const double D=(MapPosition()-Where).Size2D();
        if(D<Closest){
            Closest=D;
            Firelight->SetRelativeLocation(Where-ClayPivot+Up*(K.Limited?31.:35.));
            Firelight->SetIntensity((K.Limited?140:405)+37*sin(K.Elapsed*13)+29*cos(K.Elapsed*21.4));
        }
    }
    Firelight->SetVisibility(Closest<3200.);
}

namespace {
// Coils bow slightly at their sides and share an overlapping footprint. Each deposit
// contributes a visible seam. Neighbours continue to use their own heights.
void Clump(Geo& G,V P,double Seed,double ScaleZ=1.,int Connections=15){
    auto Surface=[&](double T,double F){
        double A=cos(T),B=sin(T);
        bool Exposed=!(Connections&(A>0?1:2)) && !(Connections&(B>0?4:8));
        double Span=Exposed?12.42/pow(pow(A,4.)+pow(B,4.),.25):12.42/pow(pow(A,8.)+pow(B,8.),.125);
        double Edge=.955+.063*sin(PI*F)+.018*cos(5*T+Seed)+.012*sin(7*T-Seed+F);
        double Z=F*15.5-.97+.42*sin(T*3.+Seed+F*.3)+.17*cos(7*T-Seed);
        return P+V(A*Span*Edge,B*Span*Edge,Z*ScaleZ);
    };
    C Hue=C(.97,.405,.156)*float(.89+.09*sin(Seed*1.51));
    constexpr int Count=24;
    for(int I=0;I<Count;I++){
        double A=2*PI*I/Count,B=2*PI*(I+1)/Count;
        for(int J=0;J<4;J++){
            double F=J*.25,U=F+.25;
            V X=Surface(A,F),Y=Surface(B,F),D=Surface(A,U),E=Surface(B,U);
            C Tint=Hue*(J==0?.77f:1.f);
            G.Tri(X,Y,D,Tint); G.Tri(Y,E,D,Tint);
        }
        G.Tri(Surface(A,1),Surface(B,1),P+Up*(15.2*ScaleZ),Hue*1.1f);
    }
}
}
void AOriginWalker::UpdateClayMesh(){
    Geo G;
    G.Scale=77;
    VisibleClayCentre=ClayField::Snap(MapPosition().X,MapPosition().Y);
    ClayPivot=V(VisibleClayCentre.X*ClayField::Step,VisibleClayCentre.Y*ClayField::Step,0.);
    Furnace->SetRelativeLocation(ClayPivot);
    Masonry.Nearby(VisibleClayCentre,144,[&](Spot P,int StackSize){
        for(int N=0;N<StackSize;N++){
            int Adjacent=(Masonry.Height({P.X+1,P.Y})>N?1:0) | (Masonry.Height({P.X-1,P.Y})>N?2:0)
                | (Masonry.Height({P.X,P.Y+1})>N?4:0) | (Masonry.Height({P.X,P.Y-1})>N?8:0);
            Clump(G,SpotPosition(P)+Up*(N*ClayField::Rise),P.X*2.7+P.Y*4.61+N*5.1,1.,Adjacent);
        }
    });
    if(G.Points.IsEmpty()) Furnace->ClearMeshSection(1);
    else G.PushLocal(Furnace,ClayPivot,1,TEXT("mossy_rock"));
    UpdateKiln();
}
void AOriginWalker::UpdateKiln(){
    Geo KilnContents,Fire;
    KilnContents.Scale=57;
    ActiveOvens.clear();
    for(const auto& Pair:Masonry.Chambers){
        const Chamber& Room=Pair.second;
        const Kiln& K=Room.Oven;
        if(K.Busy()) ActiveOvens.push_back(Pair.first);
        if(FMath::Abs(Pair.first.X-VisibleClayCentre.X)>156 || FMath::Abs(Pair.first.Y-VisibleClayCentre.Y)>156)
            continue;
        int MinTop=ClayField::Limit;
        for(auto P:Room.Rim) MinTop=FMath::Min(MinTop,Masonry.Height(P));
        if(K.Limited){
            for(auto P:Room.Floor) Clump(KilnContents,SpotPosition(P)+Up*(MinTop*ClayField::Rise),P.X+P.Y*3.2,.28);
        }
        V Q=SpotPosition(Pair.first)+Up*12;
        if(K.Load==Log || K.Load==Charcoal)
            for(int I=-1;I<=1;I++){
                V A=Q+V(-9,I*6,0);
                KilnContents.Tube(A,A+V(18,0,1),3.35,3.,K.Load==Log?C(.65,.39,.175):C(.064,.055,.05),10);
            }
        if(K.Load==Dry || K.Load==Brick)
            Box(KilnContents,Q,V(9,5,3.6),K.Load==Dry?C(.99,.82,.56):C(.98,.26,.079));
        if(K.Load==Ash) KilnContents.Tube(Q-Up*6,Q+Up*1,10,6,C(.74,.72,.73),13);
        if(K.Burning() && !K.Limited){
            for(int I=0;I<10;I++){
                V A=Q+Rad(2.4*I)*7.;
                Fire.Tube(A,A+Up*(22+7*cos(I*3.8))+V(1,1,0),3.5,0,C(1,.26+.13*cos(I*5),.021),7);
            }
        }
    }
    if(KilnContents.Points.IsEmpty()) Furnace->ClearMeshSection(2);
    else KilnContents.PushLocal(Furnace,ClayPivot,2,TEXT("mossy_rock"));
    if(Fire.Points.IsEmpty()) Furnace->ClearMeshSection(3);
    else {Furnace->SetMaterial(3,Chips->GetMaterial(0));Fire.PushLocal(Furnace,ClayPivot,3);}
}

void AOriginWalker::BuildClayTools(){
    for(int S=0;S<2;S++){
        Geo G;
        C Tint=S?C(1,.145,.055):C(.27,1,.54);
        for(int X:{-1,1}) for(int Y:{-1,1}){
            V A(X*11.7,Y*11.7,0);
            G.Tube(A,A-V(7*X,0,0),.46,.46,Tint,6);
            G.Tube(A,A-V(0,7*Y,0),.46,.46,Tint,6);
            G.Tube(A,A+Up*3,.43,.43,Tint,6);
        }
        ClayCursor->SetMaterial(S,Chips->GetMaterial(0));
        G.Push(ClayCursor,S);
    }
    ClayCursor->SetVisibility(false);
    // Freshly split faces are lighter than the weathered workbench.
    auto CutWood=[](Geo& G,V P,V R,C Hue){
        Box(G,P,R,Hue);
        int Long=R.X>=R.Y?0:1;
        for(int Side=0;Side<3;Side++){
            if(Side==Long) continue;
            int Across=3-Side-Long;
            int Bands=FMath::Max(5,int(R[Across]*4.));
            for(int Sign:{-1,1}) for(int I=0;I<Bands;I++){
                double K=I*2.16+P.X*.314+P.Y*.42+Side*3.14;
                V A=P,B=P,D=P;
                A[Side]+=Sign*(R[Side]+.015);
                A[Across]+=R[Across]*((I+.5)*2./Bands-1.);
                A[Long]+=R[Long]*(-.77+.21*cos(K*3.));
                B=A;B[Long]+=R[Long]*(1.+.5*cos(K));B[Across]+=.09*sin(4.*K);
                D=A;D[Across]+=.09+.053*cos(K*14.);
                C Tint=Hue*float(.61+.15*sin(2.77*K));
                if(((B-A)^(D-A))[Side]*Sign>0) G.Tri(A,B,D,Tint); else G.Tri(A,D,B,Tint);
            }
        }
    };
    const C Wood(.48,.255,.119);
    const V Seat(-24,-17,90),Drying(-24,17,89);
    Geo Frame,Filling,Damp,Dried;
    Frame.Scale=37;
    for(int I=0;I<4;I++){
        Geo Piece;
        const int Side=(I%2)?1:-1;
        V Radius=I<2?V(1.4,7,4.7):V(16.4,1.32,4.7);
        V Offset=I<2?V(Side*15,0,0):V(0,Side*8.33,0);
        CutWood(Frame,Seat+Offset,Radius,Wood*float(.97+.075*sin(9.*I)));
        CutWood(Piece,V(26,(I-1.5)*12,86.5),V(I<2?7.:16.4,4.65,1.5),Wood*float(.91+.089*sin(4.*I)));
        Bench->SetMaterial(I+5,Chips->GetMaterial(0));
        Piece.Push(Bench,I+5);
    }
    for(int X:{-1,1}) for(int Y:{-1,1}){
        V Pin=Seat+V(X*15,Y*8.25,4.6);
        Frame.Tube(Pin,Pin+Up*.47,.74,.72,C(.143,.073,.032),10);
    }
    CutWood(Frame,Drying-Up*3,V(18,11,1),Wood*.72f);
    Box(Filling,Seat,V(13.6,7.,4.5),C(.66,.255,.13));
    Box(Damp,Drying+Up*2,V(13.6,7.,4),C(.64,.24,.105));
    Box(Dried,Drying+Up*1.8,V(13.,6.7,3.8),C(1,.78,.58));
    Bench->SetMaterial(9,Chips->GetMaterial(0));
    Frame.Push(Bench,9);
    Filling.Push(Bench,10,TEXT("mossy_rock"));
    Damp.Push(Bench,11,TEXT("mossy_rock"));
    Dried.Push(Bench,12,TEXT("mossy_rock"));
    Geo Shelter;
    for(double Side:{-1.,1.}){
        const V Peg=Drying+V(17.*Side,0.,-1.);
        Shelter.Tube(Peg,Peg+Up*20.,1.,.85,Wood,6);
    }
    for(int I=-2;I<=2;I++) CutWood(Shelter,Drying+V(0.,I*5.,20.-I*.55),V(20.,2.6,.65),Wood);
    Shelter.Push(Bench,19,TEXT("cut_wood"));
    UpdateBench();
}
