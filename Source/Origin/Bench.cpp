// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Camera/CameraComponent.h"
#include "GroveGeometry.h"
using namespace Grove;
using namespace GroveArt;

namespace {
constexpr double HalfLength=62., HalfWidth=40.;
constexpr int DeckSlot=13, GoodOutline=14, BadOutline=15, PegSlot=16;
}

// The outline has no collision and never creates an inventory surface.
bool AOriginWalker::BenchVisible()const{
    for(const auto& Object:Objects) if(Object.Desk) return true;
    return (BuiltSet && Assembled->IsVisible()) || (Bench->IsVisible() && Bench->IsMeshSectionVisible(0));
}
bool AOriginWalker::FacingFrame()const{
    const V Delta=Station-EyesOnMap();
    const V Look=View->GetForwardVector();
    return TableBuild.Started() && Delta.Size2D()<178. && Look.Z<-.13 &&
        (Delta.GetSafeNormal2D()|Look.GetSafeNormal2D())>.68;
}
bool AOriginWalker::BenchCovers(V P,double Margin)const{
    for(int I:LocalProps) if(Objects[I].Covers(P,Margin)) return true;
    return TableCovers(P,Margin);
}
bool AOriginWalker::TableCovers(V P,double Margin)const{
    if(!TableBuild.Started()) return false;
    V Local=Bench->GetComponentQuat().UnrotateVector(P-Station);
    const double X=BuiltSet?Furniture.Length*.05:HalfLength,Y=BuiltSet?Furniture.Breadth*.05:HalfWidth;
    return FMath::Abs(Local.X)<X+Margin && FMath::Abs(Local.Y)<Y+Margin;
}
void AOriginWalker::AvoidBench(V& P)const{
    for(int I:LocalProps){
        const auto& Object=Objects[I];
        if(!Object.Desk && Object.Roof()<=FootPlane+(Airborne?.02:StepHeight) && !Object.Model.Top.IsEmpty()) continue;
        if(!Object.Covers(P,19.)) continue;
        V Delta=Object.Axes.UnrotateVector(P-Object.Site),Half=Object.Model.Bounds.GetExtent()*.1;
        int Index=Half.X-FMath::Abs(Delta.X)<Half.Y-FMath::Abs(Delta.Y)?0:1;
        Delta[Index]=(Delta[Index]<0?-1.:1.)*(Half[Index]+19.);
        P=Object.Site+Object.Axes.RotateVector(Delta);
    }
    if(!TableBuild.Started()) return;
    const auto Axes=Bench->GetComponentQuat();
    V Local=Axes.UnrotateVector(P-Station);
    const double X=BuiltSet?Furniture.Length*.05:HalfLength,Y=BuiltSet?Furniture.Breadth*.05:HalfWidth;
    if(FMath::Abs(Local.X)>=X+19. || FMath::Abs(Local.Y)>=Y+19.) return;
    if(X-FMath::Abs(Local.X)<Y-FMath::Abs(Local.Y)) Local.X=(Local.X<0?-1.:1.)*(X+19.);
    else Local.Y=(Local.Y<0?-1.:1.)*(Y+19.);
    P=Station+Axes.RotateVector(Local);
}
bool AOriginWalker::RoomForBench(V Site)const{
    const double Radius=PlacingSet?.05*std::hypot(Furniture.Length,Furniture.Breadth):75.;
    for(int I:LocalProps) if(Objects[I].Covers(Site,Radius)) return false;
    if(CargoNear(Site,Radius) || Site.Size2D()<Radius+76 || TreeNear(Site,Radius+12.) || (Site-ClayBank).Size2D()<Radius+111 ||
       FindWood(Site,Radius+35)>=0 || LooseNear(Site,Radius)) return false;
    for(V Rock:Boulders) if((Rock-Site).Size2D()<Rock.Z+Radius) return false;
    if(WallNear(Site,Radius+24.) || Site.GetAbsMax()+Radius>TravelLimit) return false;
    const FTransform Placement=Bench->GetRelativeTransform();
    for(int X=-60;X<=60;X+=15) for(int Y=-40;Y<=40;Y+=10){
        V Test=Placement.TransformPosition(V(X,Y,0));
        if(FMath::Abs(SoilOffset(Test)-Site.Z)>1.6) return false;
    }
    return true;
}
void AOriginWalker::ToggleBench(){
    if(Building){
        Building=BenchSite=Working=false; Pass=0;
        Say(TableBuild.Started()?TEXT("桌架留在原地，回来按 [J] 继续"):TEXT("已取消选址，未消耗木料"));
        UpdateBench();
        return;
    }
    if(TableBuild.Ready()){Say(TEXT("工作桌已经搭好，按住 [Tab] 查看方向"));return;}
    if(Planning){Say(TEXT("先按 [Esc] 退出垒泥模式"));return;}
    if(Pack.Left!=Hatchet){Say(TEXT("按 [E] 收好木料，再按 [1] 拿石斧"));return;}
    if(Pack.Right!=Empty && Pack.Right!=Log){Say(TEXT("先按 [E] 收起右手物品"));return;}
    if(!TableBuild.CanFit(Pack)){Say(TEXT("还需要原木，先按 [E] 收斧再拾取"));return;}
    if(TableBuild.Started() && !FacingFrame()){
        Say(TEXT("走近并看向已搭好的桌架，再按 [J]"));return;
    }
    Building=true; Working=Digging=BenchSite=false; Pass=0;
    LastTracked[0]=LastTracked[1]=false;
    SelectChamber();
    Say(TableBuild.Started()?TEXT("按住左键铺桌面    [Esc] 暂停"):TEXT("低头选平地，绿框内按住左键立桌架    [Esc] 取消"));
    UpdateBench();
}

bool AOriginWalker::WorkBench(double Dt){
    if(!Building) return false;
    const V Eye=EyesOnMap(),Dir=View->GetForwardVector();
    if(!TableBuild.Started()){
        const V Ahead=Dir.GetSafeNormal2D();
        V Point=Eye+Ahead*120.;
        Point.Z=SoilOffset(Point);
        // Pin the site at the start of a stroke. Moving out of reach cancels the stroke.
        if(!Working){
            Station=Point;
            Bench->SetRelativeLocationAndRotation(Station,Ahead.Rotation());
        }
        BenchSite=Dir.Z<-.27 && (Point-Station).Size2D()<25 && RoomForBench(Station);
        Bench->SetMeshSectionVisible(GoodOutline,BenchSite);
        Bench->SetMeshSectionVisible(BadOutline,!BenchSite);
    }else BenchSite=FacingFrame();
    CanWork=BenchSite && TableBuild.CanFit(Pack);
    if(!Intent.Held(EOriginAction::Use) || !CanWork){
        if(Intent.Start(EOriginAction::Use))
            Say(TableBuild.Started()?TEXT("靠近并看向桌架"):TEXT("请低头找平地，避开树根、石头和泥墙"));
        Working=false; Pass=0;
        return true;
    }
    if(Intent.Start(EOriginAction::Use)){Working=true;Pass=0;HintTime=0;}
    if(!Working) return true;
    Pass+=FMath::Min(.08,Dt)/.86;
    if(Pass>=1.){
        Working=CanWork=false;Pass=0;
        if(TableBuild.Fit(Pack)){
            WoodSound(false);
            Controls->OnTouch.Broadcast(true,.58f);
            Building=TableBuild.CanFit(Pack);
            BenchSite=Building;
            AtTable=TableBuild.Ready();
            ShowItems();
            if(AtTable) Say(TEXT("工作桌搭好了    [2] 取原木    [F] 劈木条"));
            else if(Building) Say(TEXT("桌架已立好，松开后再按住左键铺桌面"));
            else Say(TEXT("桌架已立好，再找一段原木，拿石斧回来按 [J]"));
        }
    }
    return true;
}

void AOriginWalker::UpdateBench(){
    const bool Started=TableBuild.Started(),Ready=TableBuild.Ready();
    Bench->SetVisibility(Started || Building);
    Bench->SetMeshSectionVisible(0,Started && !BuiltSet);
    Bench->SetMeshSectionVisible(DeckSlot,Ready && !BuiltSet);
    Bench->SetMeshSectionVisible(PegSlot,Ready && !BuiltSet);
    Bench->SetMeshSectionVisible(18,Ready && TableBuild.Mill);
    Bench->SetMeshSectionVisible(GoodOutline,Building && !Started && BenchSite);
    Bench->SetMeshSectionVisible(BadOutline,Building && !Started && !BenchSite);
    for(int I=0;I<4;I++){
        Bench->SetMeshSectionVisible(I+1,Ready && Pack.Table[I]==Log);
        Bench->SetMeshSectionVisible(I+5,Ready && Pack.Table[I]==Slat);
    }
    if(Ready && Pack.Table[0]==Part){
        const auto& Plan=Pack.TableWood[0].Plan;
        MakePart(Bench,17,Plan,.10/Bench->GetComponentScale().X,V(0,0,85.2));
    }else if(Bench->GetNumSections()>17) Bench->ClearMeshSection(17);
    Bench->SetMeshSectionVisible(9,Ready && Pack.Bag[BrickMold]>0);
    Bench->SetMeshSectionVisible(10,Ready && Forms.InFrame!=Empty);
    Bench->SetMeshSectionVisible(11,Ready && Forms.Board==Wet);
    Bench->SetMeshSectionVisible(12,Ready && Forms.Board==Dry);
    Bench->SetMeshSectionVisible(19,Ready && Forms.Covered);
}
void AOriginWalker::BuildBenchParts(){
    Bench->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Bench->SetVisibility(false);
    Geo Frame,Deck,Pegs;
    Frame.Scale=69; Deck.Scale=85;
    for(double X:{-47.,47.}){
        for(double Y:{-28.,28.}){
            // A shallow splay, through rails and exposed pin ends.
            V Knee(X,Y,74),Foot(1.095*X,1.14*Y,-2.);
            Frame.Tube(Foot,Knee,5.8,4.7,C(.73,.58,.37),9);
            const double Side=Y>0?1.:-1.;
            V Pin=Knee+V(0,Side*6,-3.);
            Pegs.Tube(Pin,Pin+V(0,Side*1.4,0),1.28,1.16,C(.22,.105,.045),10);
        }
        Box(Frame,V(X,0,24),V(3.2,35,3.7),C(.63,.48,.32));
    }
    for(double Side:{-1.,1.}){
        Box(Frame,V(0,Side*30,73.5),V(55.2,4.1,5.5),C(.84,.63,.41));
        Box(Frame,V(Side*47,0,73.5),V(4,26,5.5),C(.75,.58,.39));
        Frame.Tube(V(Side*47,0,25),V(Side*11,0,73),3.65,3.45,C(.60,.44,.29),8);
    }
    // Rail ties the diagonal braces to the deck and both end rails.
    Box(Frame,V(0,0,73.5),V(45,4.4,5.5),C(.84,.68,.45));
    // Split boards run across the short span. Slightly different widths, exposed
    // end grain and planed edges leave each seam readable in the forest shade.
    FRandomStream Rand(2307);
    for(int I=-4;I<=4;I++){
        const double X=I*13.8,Half=Rand.FRandRange(6.46f,6.66f);
        const double Z=85.-Rand.FRandRange(.0f,.21f);
        const double A=-40.+Rand.FRandRange(-.82f,.72f),B=40.+Rand.FRandRange(-.6f,.91f);
        const C Grain=C(.95,.83,.65)*Rand.FRandRange(.78f,1.05f);
        V Edge[6]={{X-Half,0,79},{X-Half,0,Z-.56},{X-Half+.46,0,Z},
                   {X+Half-.46,0,Z},{X+Half,0,Z-.53},{X+Half,0,79}};
        const double U=Rand.FRandRange(0.f,1.f),Offset=Rand.FRandRange(0.f,1.f);
        for(int J=0;J<6;J++){
            V L=Edge[J],R=Edge[(J+1)%6];
            // Edge cross travel points out of the board.
            C Tint=J==2?Grain:(J==1 || J==3)?C(1,.93,.79):Grain*.76f;
            Deck.Strip(L+V(0,A,0),R+V(0,A,0),L+V(0,B,0),R+V(0,B,0),Tint,
                U,U+(L-R).Size()/67.,Offset,Offset+(B-A)/67.);
        }
        for(int Sign:{-1,1}){
            const double Y=Sign<0?A:B;
            V Cut(0,Y,0),Heart(X,Y,Z-3.);
            for(int J=0;J<6;J++){
                V L=Edge[J]+Cut,R=Edge[(J+1)%6]+Cut;
                if(Sign<0) Swap(L,R);
                Deck.Tri(Heart,L,R,Grain);
            }
            V Pin(X+Rand.FRandRange(-.9f,.9f),30*Sign+Rand.FRandRange(-.7f,.7f),Z-.1);
            Pegs.Tube(Pin,Pin+Up*.25,.85,.76,C(.17,.082,.04),9);
        }
    }
    // Hand-cranked spindle and carriage on the far edge of the bench.
    Geo Drill;
    C Iron(.16,.22,.25),Brass(.72,.49,.22),Walnut(.48,.25,.10);
    Box(Drill,V(57,15,84),V(6,24,3),Walnut);
    Box(Drill,V(66,15,85),V(9,25,2),C(.59,.215,.10));
    for(double X:{59.,71.}){
        Drill.Tube(V(X,-7,89),V(X,36,89),1.15,1.15,Iron,12);
        Drill.Tube(V(X,33,87),V(X,33,127),1.7,1.7,Walnut,14);
    }
    Box(Drill,V(65,11,92),V(9,9,2),Brass);
    for(double Y:{5.,17.}) Box(Drill,V(65,Y,96),V(8,1.1,2.4),Iron);
    Box(Drill,V(65,22,122),V(9,16,3),Walnut);
    Drill.Tube(V(65,10,128),V(65,10,107),2.4,2.4,Iron,16);
    Drill.Tube(V(65,10,107),V(65,10,101),1.5,.12,Brass,9);
    auto Spoke=[](double A){return V(65+9*cos(A),10+9*sin(A),129);};
    for(int I=0;I<24;I++){
        Drill.Tube(Spoke(I*PI/12.),Spoke((I+1)*PI/12.),.9,.9,Brass);
        if(I%6==0) Drill.Tube(Spoke(I*PI/12.),V(65,10,129),.7,.7,Iron);
    }
    Drill.Tube(Spoke(PI),Spoke(PI)+Up*7.,1.3,1.3,Walnut);
    Bench->SetMaterial(18,Chips->GetMaterial(0));
    Drill.Push(Bench,18);
    Frame.Push(Bench,0,TEXT("fine_grained_wood"));
    Deck.Push(Bench,DeckSlot,TEXT("fine_grained_wood"));
    Bench->SetMaterial(PegSlot,Chips->GetMaterial(0));
    Pegs.Push(Bench,PegSlot);
    for(int I=0;I<4;I++){
        Geo G;
        V P(0,(I-1.5)*19,94);
        G.Tube(P-V(52,0,0),P+V(52,0,0),9,9,C::White,20);
        G.Push(Bench,I+1,TEXT("pine_bark"));
    }
    for(int Slot:{GoodOutline,BadOutline}){
        Geo Guides;
        const C Hue=Slot==GoodOutline?C(.18,1,.34):C(1,.085,.036);
        for(int X:{-1,1}) for(int Y:{-1,1}){
            V A(X*HalfLength,Y*HalfWidth,4.);
            Guides.Tube(A,A-V(30*X,0,0),1.5,1.5,Hue,8);
            Guides.Tube(A,A-V(0,26*Y,0),1.5,1.5,Hue,8);
            Guides.Tube(A,A+Up*16,1.3,1.3,Hue,8);
        }
        Bench->SetMaterial(Slot,Chips->GetMaterial(0));
        Guides.Push(Bench,Slot);
    }
}

void AOriginWalker::PlaceSet(){
    if(Pocket.Issue!=FitIssue::Ok || Pocket.Joined!=4 || TableBuild.Started()) return;
    if(!DrawSet(Assembled,4,.1)){Pocket.Say(TEXT("木件无法配合，请重新选择"));return;}
    Pocket.Open=false; Sample->SetVisibility(false);Album->SetVisibility(false);
    PlacingSet=true;Working=BenchSite=false;Pass=0;
    Assembled->SetVisibility(true);
    Bench->SetWorldScale3D(V(Furniture.Length/1240.,Furniture.Breadth/800.,1.));
    Bench->SetVisibility(true);
    Say(TEXT("低头找平地，出现绿框后按住左键放下    Esc 返回装配"));
}
void AOriginWalker::EndSetup(bool Keep){
    PlacingSet=Working=BenchSite=CanWork=false; Pass=0;
    BuiltSet=Keep;
    Assembled->SetVisibility(Keep);
    Bench->SetMeshSectionVisible(GoodOutline,false);
    Bench->SetMeshSectionVisible(BadOutline,false);
    if(Keep){
        // Position existing table recipes on the surface of the actual desk.
        const double Scale=FMath::Min(Furniture.Length/1240.,Furniture.Breadth/800.);
        Bench->SetWorldScale3D(V(Scale));
        Bench->SetRelativeLocation(Station+Up*(Furniture.Height*.1-85.*Scale));
    }else{
        Assembled->ClearAllMeshSections();
        Bench->SetWorldScale3D(V::OneVector);
        Bench->SetVisibility(false);
    }
}
bool AOriginWalker::FitOnGround(double Dt){
    if(!PlacingSet) return false;
    if(Intent.Start(EOriginAction::Dig)){
        EndSetup(false);Say(TEXT("已取消放置，五个木件仍在背包里"));return true;
    }
    const V Dir=View->GetForwardVector(),Ahead=Dir.GetSafeNormal2D();
    V Test=EyesOnMap()+Ahead*128.;
    Test.Z=SoilOffset(Test);
    if(!Working){
        Station=Test;
        Bench->SetRelativeLocationAndRotation(Station,Ahead.Rotation());
        Assembled->SetRelativeLocationAndRotation(Station,Ahead.Rotation());
    }
    BenchSite=Dir.Z<-.20 && (Station-Test).Size2D()<22 && RoomForBench(Station);
    CanWork=BenchSite;
    Bench->SetMeshSectionVisible(GoodOutline,BenchSite);
    Bench->SetMeshSectionVisible(BadOutline,!BenchSite);
    if(!BenchSite || !Intent.Held(EOriginAction::Use)){
        if(Intent.Start(EOriginAction::Use)) Say(TEXT("请选一块平地，避开木头、石块和泥墙"));
        Pass=0; Working=false;return true;
    }
    if(Intent.Start(EOriginAction::Use)){Working=true;Pass=0;HintTime=0;}
    if(!Working) return true;
    Pass+=FMath::Min(Dt,.08)/.65;
    if(Pass>=1.){
        const bool Done=Furniture.Commit(Pack,TableBuild);
        EndSetup(Done);
        AtTable=Done;
        if(Done){
            WoodSound(false);
            Controls->OnTouch.Broadcast(true,.6f);
            Say(TEXT("榫卯工作桌已放稳    [T] 摆材料    [F] 合成    [G] 收回"));
        }else Say(TEXT("木件已变动，请重新选择"));
        ShowItems();
    }
    return true;
}
