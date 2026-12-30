// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Camera/CameraComponent.h"

// Installed parts remain logical objects. Only nearby assemblies need a
// render component and participate in local placement and movement queries.
void AOriginWalker::SortStructures(){
    SortDrops();
    LocalProps.Reset();PendingProps.Reset();
    Props.SetNum(Objects.Num());
    const FVector Eye=MapPosition();
    const double Range=(RadiusTiles+1)*double(Grove::Land::Side);
    for(int I=0;I<Objects.Num();I++){
        const auto& Item=Objects[I];
        const double Rim=Item.Model.Bounds.GetExtent().Size2D()*.1;
        const double D=(Eye-Item.Site).Size2D()-Rim;
        if(D<Range+800.) LocalProps.Add(I);
        if(D<=Range && !Props[I]) PendingProps.Add(I);
        if(D>Range+800. && Props[I]){
            Props[I]->DestroyComponent();Props[I]=nullptr;
        }
    }
    PendingProps.Sort([&](int A,int B){return (Objects[A].Site-Eye).SizeSquared2D()>(Objects[B].Site-Eye).SizeSquared2D();});
}
void AOriginWalker::DrawStructure(){
    if(PendingProps.IsEmpty()) return;
    const int Index=PendingProps.Pop(EAllowShrinking::No);
    const auto& Obj=Objects[Index];
    Mating::Studio Assembly;
    static_cast<Mating::Build&>(Assembly)=Obj.Model;
    GroveArt::Geo G;
    Assembly.Draw(G,false);
    auto* Mesh=StandMesh();
    G.Push(Mesh,0,TEXT("cut_wood"));
    Mesh->SetRelativeLocationAndRotation(Obj.Site,Obj.Axes);
    Props[Index]=Mesh;
}
void AOriginWalker::BeginPlacement(){
    if(!Rig.CanPlace() || (Rig.Desk && (TableBuild.Started() || Rig.WorkTop()<0))) return;
    Candidate={};
    Candidate.Model=static_cast<const Mating::Build&>(Rig);Candidate.Desk=Rig.Desk;
    Ghost=NewObject<UProceduralMeshComponent>(this);
    Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ghost->SetupAttachment(MapLayer);
    Ghost->RegisterComponent();
    GroveArt::Geo Geometry;
    Rig.Draw(Geometry,false);
    Geometry.Push(Ghost,0,TEXT("cut_wood"));
    Rig.Open=false;Rig.Placing=true;
    Sample->SetVisibility(false);
    Working=BenchSite=CanWork=InReach=false;
    Flash=HintTime=0;Pass=0;
    FitAssembly(0.);
}
void AOriginWalker::ReturnAssembly(){
    if(Ghost) Ghost->DestroyComponent();
    Candidate={};ReleaseRisk=false;
    Ghost=nullptr;Rig.Placing=false;
    Working=BenchSite=CanWork=false;Pass=0;
    OpenAssembly(false);
}
void AOriginWalker::ResetAssembly(){
    if(Ghost) Ghost->DestroyComponent();
    for(auto& Mesh:Props) if(Mesh) Mesh->DestroyComponent();
    for(auto& Mesh:DropMeshes) if(Mesh) Mesh->DestroyComponent();
    DropMeshes.Reset();Drops.Reset();LocalDrops.Reset();MovingDrops.Reset();PendingDrops.Reset();FlyingDrops=false;DropClock=KnockDelay=0.;DropImpacts=0;
    Candidate={};InFlight=ReleaseRisk=Walking=false;FootMass=0.;
    Props.Reset();LocalProps.Reset();PendingProps.Reset();Objects.Reset();Ghost=nullptr;Rig={};
}
void AOriginWalker::FitAssembly(double Dt){
    using namespace GroveArt;
    const V Dir=View->GetForwardVector(),Ahead=Dir.GetSafeNormal2D();
    const V Half=Rig.Bounds.GetExtent()*.1;
    if(!Working && Intent.Wheel) Rig.Heading=FMath::Fmod(Rig.Heading+15.*Intent.Wheel,360.);
    FRotator Turn=Ahead.Rotation();Turn.Yaw+=Rig.Heading;
    const auto InFrame=Turn.UnrotateVector(Ahead).GetAbs();
    const double Reach=FMath::Max(93.,(Half|InFrame)+53.);
    V Point=EyesOnMap()+Ahead*Reach;
    Point.Z=SoilOffset(Point);
    if(!Working){
        Candidate.Site=Point;Candidate.Axes=Turn.Quaternion();
        Candidate.Site.Z=SupportLevel(Candidate);
        Ghost->SetRelativeLocationAndRotation(Candidate.Site,Candidate.Axes);
    }
    ReleaseRisk=false;
    const auto Axes=Ghost->GetComponentQuat();
    const V Site=Ghost->GetRelativeLocation();
    auto Near=[&](V P,double Gap){
        V Local=Axes.UnrotateVector(P-Site);
        return FMath::Abs(Local.X)<Half.X+Gap && FMath::Abs(Local.Y)<Half.Y+Gap;
    };
    auto Problem=[&]()->FString{
        if(Dir.Z>-.19) return TEXT("请低头选择放置点");
        if((Point-Site).Size2D()>22. || Near(MapPosition(),21.)) return TEXT("请退开一点再放置");
        if(Site.Z-SoilOffset(Site)>215.) return TEXT("位置太高，请靠近较低的支撑");
        for(const auto& T:Stems) if(T.Live && Near(T.Base,T.State.Pine.Radius+18.)) return TEXT("离树根太近");
        if(Near(ClayBank,105.)) return TEXT("请避开黏土区");
        for(V Rock:Boulders) if(Near(Rock,Rock.Z+2.)) return TEXT("石块挡住了位置");
        bool Wall=false;
        Masonry.Nearby(Grove::ClayField::Snap(Site.X,Site.Y),FMath::CeilToInt((Half.Size2D()+48.)/Grove::ClayField::Step),
            [&](Grove::Spot Cell,int){Wall|=Near(SpotPosition(Cell),20.);});
        if(Wall) return TEXT("请避开泥墙");
        // Sample the entire footprint, including the corners of long beams.
        const int NX=FMath::Max(1,FMath::CeilToInt(Half.X/6.)),NY=FMath::Max(1,FMath::CeilToInt(Half.Y/6.));
        for(int I=0;I<=NX;I++) for(int J=0;J<=NY;J++){
            V Q=Site+Axes.RotateVector(V((2.*I/NX-1.)*Half.X,(2.*J/NY-1.)*Half.Y,0.));
            if(Q.GetAbsMax()>TravelLimit) return TEXT("请靠近可通行区域");
            if(FMath::Abs(SoilOffset(Q)-SoilOffset(Site))>1.6) return TEXT("地面高低差太大");
            if(TableCovers(Q,8.)) return TEXT("与已有物件重叠");
            if(FindWood(Q,30.)>=0 || LooseNear(Q,3.)) return TEXT("地上的木料挡住了位置");
        }
        return CheckSeat();
    };
    Rig.Info=Problem();
    const bool Force=ReleaseRisk && Intent.Held(EOriginAction::Precision);
    CanWork=BenchSite=Rig.Info.IsEmpty() || Force;
    if(!BenchSite && Intent.Start(EOriginAction::Use))
        UE_LOG(LogTemp,Display,TEXT("Assembly placement blocked at %s %s"),*Site.ToString(),*Rig.Info);
    if(!BenchSite || !Intent.Held(EOriginAction::Use)){Working=false;Pass=0;return;}
    if(Intent.Start(EOriginAction::Use) && Dt>0.) Working=true;
    if(!Working) return;
    Pass+=FMath::Min(.08,Dt)/.65;
    if(Pass<1.) return;
    if(!Rig.Take(Pack)){
        ReturnAssembly();Rig.Say(TEXT("背包中缺少对应木件，未扣材料。收回木件后再试"));return;
    }
    const bool Desk=Rig.Desk;
    if(Desk){
        const auto& Top=Rig.Parts[Rig.WorkTop()];
        auto& Board=Top.Data->Plan.Base;
        Furniture.Length=FMath::Max(Board.W,Board.H);
        Furniture.Breadth=FMath::Min(Board.W,Board.H);
        Furniture.Height=FMath::RoundToInt(Rig.Bounds.GetSize().Z);
        Station=Site+Axes.RotateVector((Top.Position-Rig.Bounds.GetCenter())*.1);
        Station.Z=Site.Z;
        double Scale=FMath::Min(Furniture.Length/1240.,Furniture.Breadth/800.);
        auto X=Axes.RotateVector(Top.Dir(Board.W>=Board.H?V::ForwardVector:V::RightVector));
        Bench->SetRelativeLocationAndRotation(Station+Up*(Furniture.Height*.1-85.*Scale),X.Rotation());
        Bench->SetWorldScale3D(V(Scale));
        BuiltSet=true;TableBuild.Progress=Grove::Workbench::Stage::Finished;
        AtTable=(MapPosition()-Station).Size2D()<178.;
    }
    auto& Placed=Objects.AddDefaulted_GetRef();
    Placed.Model=MoveTemp(static_cast<Mating::Build&>(Rig));
    Placed.Site=Site;Placed.Axes=Axes;Placed.Desk=Desk;
    if(OriginWorld::Regional(Placed)) MarkRegion(OriginWorld::SiteRegion(Placed.Site));
    LocalProps.Add(Props.Add(Ghost));Ghost=nullptr;Rig={};Pocket={};Candidate={};ReleaseRisk=false;
    if(!Desk) ReleaseStructure(Objects.Num()-1,Force?55.:20.);
    Working=BenchSite=CanWork=false;Pass=0;
    WoodSound(false);Controls->OnTouch.Broadcast(true,.56f);
    ShowItems();
    Say(Force?FString(TEXT("试放中    散落的木料需手动拾取")):Desk?TEXT("工作桌已放下    [T] 摆材料    [F] 合成    [G] 收回"):
        FString::Printf(TEXT("装配完成    %d 个木件    约 %.2f 千克"),Placed.Model.Parts.Num(),Placed.Model.Kg));
}
