// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "GroveGeometry.h"
#include "Camera/CameraComponent.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMemory.h"
#include "Async/Async.h"

using namespace GroveArt;
namespace Land=Grove::Land;
namespace {
FIntPoint CellFor(V P){return {Land::Cell(P.X),Land::Cell(P.Y)};}
int DistanceCells(FIntPoint A,FIntPoint B){return FMath::Max(FMath::Abs(A.X-B.X),FMath::Abs(A.Y-B.Y));}
bool Core(FIntPoint Cell){return Land::Camp(Cell.X,Cell.Y);}
}

UProceduralMeshComponent* AOriginWalker::StandMesh(){
    auto* M=NewObject<UProceduralMeshComponent>(this);
    M->SetMobility(EComponentMobility::Movable);
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetGenerateOverlapEvents(false);
    M->SetCanEverAffectNavigation(false);
    M->SetMaterial(0,Chips->GetMaterial(0));
    M->SetupAttachment(MapLayer);
    M->RegisterComponent();
    return M;
}

// Pure data travels to worker threads. Only the game thread creates or
// destroys components, handles materials, or reads a mutable world record.
struct FOriginPatchMesh {
    FIntPoint Cell;
    uint32 Epoch=0;
    uint8 Standing=0;
    TArray<float> Offsets;
    bool HasBank=false,Reduced=false;
    TSet<int> Spent;
    TArray<V> Points,Normals;
    TArray<FProcMeshTangent> Tangents;
    TArray<FVector2D> UVs;
    TArray<C> Colors;
    TArray<int32> Ids;
    Geo Trunks,Leaves;
    static constexpr int N=Land::Count,Stride=N+3;
    void Build(){
        const V Origin(Cell.X*double(Land::Side),Cell.Y*double(Land::Side),0.);
        double ZGrid[Stride*Stride];
        for(int J=-1;J<=N+1;J++) for(int I=-1;I<=N+1;I++){
            const int Index=(J+1)*Stride+I+1;
            ZGrid[Index]=Land::Ground(Origin.X+I*Land::Grid,Origin.Y+J*Land::Grid)+
                (Offsets.IsEmpty()?0.:Offsets[Index]);
        }
        constexpr int Vertices=(N+1)*(N+1);
        Points.Reserve(Vertices);Normals.Reserve(Vertices);Tangents.Reserve(Vertices);
        UVs.Reserve(Vertices);Colors.Reserve(Vertices);Ids.Reserve(N*N*6);
        for(int J=0;J<=N;J++) for(int I=0;I<=N;I++){
            const int Index=(J+1)*Stride+I+1;
            const double Z=ZGrid[Index];
            const double Dx=(ZGrid[Index+1]-ZGrid[Index-1])/(2.*Land::Grid);
            const double Dy=(ZGrid[Index+Stride]-ZGrid[Index-Stride])/(2.*Land::Grid);
            Points.Add(V(I*Land::Grid,J*Land::Grid,Z-.5));
            Normals.Add(V(-Dx,-Dy,1).GetSafeNormal());Tangents.Emplace(V(1.,0.,Dx).GetSafeNormal(),false);
            UVs.Emplace(Land::Texture(Cell.X,I),Land::Texture(Cell.Y,J));
            const bool Clay=HasBank && Land::RedClay(Cell.X*N+I,Cell.Y*N+J) && !Spent.Contains(J*(N+1)+I);
            const float H=Offsets.IsEmpty()?0.f:Offsets[Index];
            Colors.Add((Clay?C(1.,.37,.106):C(.82,.88,.76))*FMath::Max(.42f,1.f+H*.059f));
            if(I<N && J<N){
                const int P=J*(N+1)+I;
                Ids.Append({P,P+N+1,P+1,P+1,P+N+1,P+N+2});
            }
        }
        const int Sides=Reduced?12:20,Branches=Reduced?9:15,Twigs=Reduced?3:5,Tufts=Reduced?7:14;
        const int Trees=FMath::CountBits(uint64(Standing));
        Trunks.Reserve(Trees*(Sides*6+Branches*Twigs*12));
        Leaves.Reserve(Trees*Branches*Tufts*3);
        for(int Slot=0;Slot<4;Slot++){
            if(!(Standing&(1<<Slot))) continue;
            const auto TreeSite=Land::Site(Cell.X,Cell.Y,Slot);
            const V P=V(TreeSite.X,TreeSite.Y,Land::Ground(TreeSite.X,TreeSite.Y))-Origin-Up*6;
            const double H=TreeSite.Height+6,R=TreeSite.Radius;
            const V Tip=P+Up*H;
            for(int J=0;J<Sides;J++){
                const double A=J*2.*PI/Sides,B=(J+1)*2.*PI/Sides;
                Trunks.Strip(P+Rad(A)*R,P+Rad(B)*R,Tip+Rad(A)*6,Tip+Rad(B)*6,
                    C::White,A/PI,B/PI,0,-H/104);
            }
            FRandomStream Rand(int32(Land::Sample(Cell.X,Cell.Y,Slot*8+5)));
            for(int B=0;B<Branches;B++){
                const int J=(B*14)/(Branches-1);
                const V Start=FMath::Lerp(P,Tip,.34+J*.044),D=Rad(J*2.4+Slot);
                const V End=Start+D*(138.-6.*J)+Up*32;
                Trunks.Tube(Start,End,R*.14,.7,C::White,Twigs);
                for(int L=0;L<Tufts;L++){
                    const int K=13*L/(Tufts-1);
                    const V Q=FMath::Lerp(Start,End,.15+.06*K),U=Rad(K*2.4+Slot);
                    Leaves.Tri(Q,Q+U*45+Up*24,Q+D*52-Up*20,C(.032,.072,.023)*Rand.FRandRange(.4,1.6));
                }
            }
        }
    }
    void Commit(UProceduralMeshComponent* Mesh,UMaterialInterface* SoilMat,UMaterialInterface* LeafMat){
        Mesh->SetCastShadow(!Reduced);
        Mesh->SetMaterial(0,SoilMat);
        Mesh->CreateMeshSection_LinearColor(0,Points,Ids,Normals,UVs,Colors,Tangents,false,false);
        if(Trunks.Indices.IsEmpty()){
            Mesh->ClearMeshSection(1);Mesh->ClearMeshSection(2);
        }else{
            Trunks.Push(Mesh,1,TEXT("pine_bark"));Mesh->SetMaterial(2,LeafMat);Leaves.Push(Mesh,2);
        }
    }
};
struct FOriginWorkQueue {
    struct Job {
        FIntPoint Key;
        TFuture<TUniquePtr<FOriginPatchMesh>> Result;
    };
    TArray<Job> Jobs;
    bool Queued(FIntPoint Key)const{
        return Jobs.ContainsByPredicate([&](const Job& Item){return Item.Key==Key;});
    }
};
TUniquePtr<FOriginPatchMesh> AOriginWalker::TileInput(FIntPoint Cell)const{
    auto Data=MakeUnique<FOriginPatchMesh>();
    Data->Cell=Cell;Data->Epoch=LandEpoch;Data->Reduced=Reduced;
    constexpr int N=Land::Count,Stride=N+3;
    const auto Bank=Land::Bank(Land::Region(Cell.X),Land::Region(Cell.Y));
    Data->HasBank=Bank.X==Cell.X*N+N/2 && Bank.Y==Cell.Y*N+N/2;
    if(Data->HasBank && !Quarried.IsEmpty())
        for(int J=N/2-5;J<=N/2+5;J++) for(int I=N/2-5;I<=N/2+5;I++)
            if(Quarried.Contains({Cell.X*N+I,Cell.Y*N+J})) Data->Spent.Add(J*(N+1)+I);
    if(AffectedCells.Contains(Cell)){
        Data->Offsets.Reserve(Stride*Stride);
        for(int J=-1;J<=N+1;J++) for(int I=-1;I<=N+1;I++)
            Data->Offsets.Add(Dents.FindRef({Cell.X*N+I,Cell.Y*N+J}));
    }
    if(const auto* Current=Tiles.Find(Cell)){
        for(int Id:Current->Slots){
            const auto& T=Stems[Id];
            if(T.State.Cuts==0) Data->Standing|=1<<T.Id.Z;
        }
    }else for(int K=0;K<4;K++){
        if(ChangedTrees.Contains(FIntVector(Cell.X,Cell.Y,K))) continue;
        const auto Site=Land::Site(Cell.X,Cell.Y,K);
        const V Base(Site.X,Site.Y,0.);
        if(Base.SizeSquared2D()<1900.*1900. &&
            Boulders.ContainsByPredicate([&](V P){return (P-Base).Size2D()<P.Z+Site.Radius+25.;})) continue;
        Data->Standing|=1<<K;
    }
    return Data;
}
void AOriginWalker::EnsureGround(V Next){
    const FIntPoint Cell=CellFor(Next);
    if(Core(Cell) || Tiles.Contains(Cell) || MissingRegions.Contains(OriginWorld::RegionOf(Cell))) return;
    // Slow storage, sudden turns or an unusually large step can beat a worker.
    // Build the destination before committing the move. A late job is discarded.
    const double Begin=FPlatformTime::Seconds();
    AddTile(Cell,nullptr);
    LastStreamTime+=(FPlatformTime::Seconds()-Begin)*1000.;
}
void AOriginWalker::DeviceSample(uint64 TotalMiB,uint64 FreeMiB,int Cores){
    Conserve=Land::NeedsLowMemory(TotalMiB,FreeMiB,Conserve);
    Critical=Land::CriticalMemory(TotalMiB,FreeMiB,Critical);
    Modest=Land::ModestDevice(TotalMiB,Cores);
}

void AOriginWalker::UpdateBudget(double Dt,bool Force){
    const double Now=FPlatformTime::Seconds();
    if(Now>=NextMemoryCheck){
        NextMemoryCheck=Now+1.;
        const auto RAM=FPlatformMemory::GetStats();
        DeviceSample(RAM.TotalPhysical>>20,RAM.AvailablePhysical>>20,FPlatformMisc::NumberOfCores());
    }
    const bool Auto=GameMenu.StreamMode==0;
    GameMenu.MemoryLimited=Critical || (Auto && Conserve);
    if(Critical || !Auto || Conserve){
        RadiusTiles=Critical?2:GameMenu.StreamMode==2?6:3;
        SlowSeconds=FastSeconds=0.;
    }else{
        const int Cap=Modest?3:6;
        RadiusTiles=FMath::Clamp(RadiusTiles,2,Cap);
        if(!Force && Dt>0. && Dt<.5){
            const double Limit=RadiusTiles<=3?.050:.032;
            SlowSeconds=Dt>Limit?SlowSeconds+Dt:FMath::Max(0.,SlowSeconds-Dt*.45);
            FastSeconds=Dt<(RadiusTiles<3?.032:.019)?FastSeconds+Dt:0.;
            if(SlowSeconds>=1.5){RadiusTiles=FMath::Max(2,RadiusTiles-1);SlowSeconds=FastSeconds=0.;}
            if(FastSeconds>=6.){RadiusTiles=FMath::Min(Cap,RadiusTiles+1);FastSeconds=SlowSeconds=0.;}
        }
    }
    Reduced=RadiusTiles<=3;
    GameMenu.LightFoliage=Reduced;
    GameMenu.DrawDistance=RadiusTiles*Land::Side/100;
}
void AOriginWalker::Stream(double Dt,bool Force){
    if(!Workers) Workers=MakeShared<FOriginWorkQueue>();
    auto& Jobs=Workers->Jobs;
    const double Begin=FPlatformTime::Seconds();
    const FIntPoint Centre=CellFor(MapPosition());
    const int OldR=RadiusTiles;
    const bool OldReduced=Reduced;
    UpdateBudget(Dt,Force);
    const bool Teleport=StreamCentre.X==INT_MAX || DistanceCells(Centre,StreamCentre)>1;
    const bool Moved=Centre!=StreamCentre || Force || OldR!=RadiusTiles || OldReduced!=Reduced || Revisit;
    Revisit=false;
    if(Moved){
        StreamCentre=Centre;
        TArray<FIntPoint> Old;
        Tiles.GetKeys(Old);
        const int Keep=RadiusTiles+int(!Reduced);
        for(FIntPoint Key:Old) if(DistanceCells(Key,Centre)>Keep) DropTile(Key);
        while(SpareMeshes.Num()>SpareLimit()) SpareMeshes.Pop(EAllowShrinking::No)->DestroyComponent();
    }
    UpdateRegions(Centre,Moved);
    if(Moved){
        SortStructures();
        const auto Where=Grove::ClayField::Snap(MapPosition().X,MapPosition().Y);
        if(!Masonry.Columns.empty() && (VisibleClayCentre.X==INT_MAX ||
            FMath::Abs(Where.X-VisibleClayCentre.X)>52 || FMath::Abs(Where.Y-VisibleClayCentre.Y)>52))
            UpdateClayMesh();
        LoadQueue.Reset();
        TArray<FIntPoint> Near;
        for(int I=-RadiusTiles;I<=RadiusTiles;I++) for(int J=-RadiusTiles;J<=RadiusTiles;J++){
            const FIntPoint Key=Centre+FIntPoint(I,J);
            if(Core(Key) || MissingRegions.Contains(OriginWorld::RegionOf(Key))) continue;
            if(const auto* Existing=Tiles.Find(Key)){
                if(Existing->Reduced!=Reduced && !Workers->Queued(Key)) LoadQueue.Add(Key);
                continue;
            }
            // A cold spawn or teleport must establish solid ground first.
            if(DistanceCells(Key,Centre)<=(Teleport?1:0)) Near.Add(Key);
            else if(!Workers->Queued(Key)) LoadQueue.Add(Key);
        }
        for(auto Key:Near) AddTile(Key,nullptr);
        const auto Heading=FRotator(0.,Yaw,0.).Vector();
        LoadQueue.Sort([this,Centre,Heading](FIntPoint A,FIntPoint B){
            auto Cost=[&](FIntPoint K){const double Refresh=Tiles.Contains(K)?128.:0.;K-=Centre;return Refresh+K.X*K.X+K.Y*K.Y-.6*(Heading.X*K.X+Heading.Y*K.Y);};
            return Cost(A)>Cost(B);
        });
    }
    DrawStructure();
    const bool Low=Reduced || Dt>.025;
    const int MaxJobs=Low?1:FMath::Clamp(FPlatformMisc::NumberOfCores()/2,1,3);
    const double Budget=Low?.0008:.002;
    int Count=0;
    for(int J=0;J<Jobs.Num();){
        auto& Job=Jobs[J];
        if(!Job.Result.IsReady()){++J;continue;}
        if(Count>=(Low?1:2) || (Count>0 && FPlatformTime::Seconds()-Begin>=Budget)) break;
        const FIntPoint Key=Job.Key;
        auto Mesh=Job.Result.Consume();
        Jobs.RemoveAt(J,1,EAllowShrinking::No);
        if(DistanceCells(Key,Centre)>RadiusTiles || MissingRegions.Contains(OriginWorld::RegionOf(Key))) continue;
        auto* Existing=Tiles.Find(Key);
        if(Existing && Existing->Reduced==Reduced) continue;
        if(Mesh->Epoch!=LandEpoch || Mesh->Reduced!=Reduced){LoadQueue.AddUnique(Key);continue;}
        // Replace render data in place. Never unregister interaction slots or
        // discard the notch, tree pieces or soil when changing quality.
        if(Existing){
            Mesh->Commit(Existing->Mesh,Forest->GetMaterial(1),Chips->GetMaterial(0));
            Existing->Reduced=Reduced;
        }else AddTile(Key,Mesh.Get());
        ++CommittedJobs;++Count;
    }
    while(Jobs.Num()<MaxJobs && !LoadQueue.IsEmpty()){
        const FIntPoint Key=LoadQueue.Pop(EAllowShrinking::No);
        const auto* Current=Tiles.Find(Key);
        if((Current && Current->Reduced==Reduced) || Workers->Queued(Key)) continue;
        auto Input=TileInput(Key);
        auto Task=Async(EAsyncExecution::ThreadPool,[Data=MoveTemp(Input)]()mutable{
            Data->Build();return MoveTemp(Data);
        });
        Jobs.Add(FOriginWorkQueue::Job{Key,MoveTemp(Task)});
    }
    LastStreamTime=(FPlatformTime::Seconds()-Begin)*1000.;
}
void AOriginWalker::AddTile(FIntPoint Cell,FOriginPatchMesh* Ready){
    PatchData& Entry=Tiles.Add(Cell);
    Entry.Mesh=SpareMeshes.IsEmpty()?StandMesh():SpareMeshes.Pop(EAllowShrinking::No).Get();
    Entry.Reduced=Reduced;
    Entry.Mesh->SetVisibility(true);
    Entry.Mesh->SetRelativeLocation(V(Cell.X*double(Land::Side),Cell.Y*double(Land::Side),0.));
    for(int K=0;K<4;K++){
        const auto Loc=Land::Site(Cell.X,Cell.Y,K);
        const V Base(Loc.X,Loc.Y,Land::Ground(Loc.X,Loc.Y));
        if(Base.SizeSquared2D()<1900.*1900. &&
            Boulders.ContainsByPredicate([&](V P){return (P-Base).Size2D()<P.Z+Loc.Radius+25.;})) continue;
        int Id;
        if(FreeStems.IsEmpty()){
            Id=Stems.AddDefaulted();Roots.Add(nullptr);Crowns.Add(nullptr);
        }else Id=FreeStems.Pop(EAllowShrinking::No);
        Entry.Slots.Add(Id);
        auto& T=Stems[Id];
        T=FOriginStem{};T.Id=FIntVector(Cell.X,Cell.Y,K);T.Base=Base;
        T.State.Pine.Height=Loc.Height;T.State.Pine.Radius=Loc.Radius;
        if(auto* Prior=ChangedTrees.Find(T.Id)){
            T=*Prior;
            RestoreStem(Id);
        }
    }
    if(Ready) Ready->Commit(Entry.Mesh,Forest->GetMaterial(1),Chips->GetMaterial(0));
    else DrawTile(Cell);
}
void AOriginWalker::DropTile(FIntPoint Cell){
    auto* Entry=Tiles.Find(Cell);
    if(!Entry) return;
    if(Entry->Slots.Contains(FocusTree) && (Stem().State.Age>=0 || (Stem().State.Cuts==5 && !Stem().Landed()))) return;
    for(int Id:Entry->Slots){
        auto& T=Stems[Id];
        if(T.State.Cuts>0) ChangedTrees.Add(T.Id,T);
        if(FocusTree==Id) FocusTree=0;
        if(NearbyTree==Id){NearbyTree=0;Nearby=-1;}
        if(Crowns[Id]) Crowns[Id]->DestroyComponent();
        if(Roots[Id]) Roots[Id]->DestroyComponent();
        Crowns[Id]=nullptr;Roots[Id]=nullptr;
        T=FOriginStem{};T.Live=false;FreeStems.Add(Id);
    }
    if(SpareMeshes.Num()<SpareLimit()){
        Entry->Mesh->SetVisibility(false);Entry->Mesh->ClearAllMeshSections();SpareMeshes.Add(Entry->Mesh);
    }else Entry->Mesh->DestroyComponent();
    Tiles.Remove(Cell);
}
void AOriginWalker::PullChanges(){
    for(const auto& T:Stems) if(T.Live && T.State.Cuts>0) ChangedTrees.Add(T.Id,T);
}
void AOriginWalker::ClearTiles(){
    ++LandEpoch;Workers.Reset();
    FocusTree=0;NearbyTree=0;Nearby=AimedLog=-1;
    TArray<FIntPoint> Keys;
    Tiles.GetKeys(Keys);
    for(auto Key:Keys) DropTile(Key);
    FreeStems.Reset();LoadQueue.Reset();StreamCentre={INT_MAX,INT_MAX};
    Stems.SetNum(1);Crowns.SetNum(1);Roots.SetNum(1);Crowns[0]=Tree;Roots[0]=Stump;
    ChangedTrees.Reset();
    Resident.Reset();Edits.Reset();MissingRegions.Reset();Inbox.Reset();Revisit=false;
}

double AOriginWalker::GroundSample(int X,int Y)const{
    const double U=X*double(Land::Grid),W=Y*double(Land::Grid);
    return Land::Ground(U,W)+Dents.FindRef(FIntPoint(X,Y));
}
void AOriginWalker::DrawTile(FIntPoint Cell){
    auto* Entry=Tiles.Find(Cell);
    if(!Entry) return;
    auto Data=TileInput(Cell);
    Data->Build();
    Data->Commit(Entry->Mesh,Forest->GetMaterial(1),Chips->GetMaterial(0));
    Entry->Reduced=Reduced;
}

double AOriginWalker::SoilOffset(V P)const{
    if(Land::Inner(P.X,P.Y)) return Soil.Height(P.X,P.Y);
    const int X=FMath::FloorToInt(P.X/Land::Grid),Y=FMath::FloorToInt(P.Y/Land::Grid);
    const double U=P.X/Land::Grid-X,W=P.Y/Land::Grid-Y;
    const double A=GroundSample(X+1,Y),B=GroundSample(X,Y+1);
    return U+W<=1.?GroundSample(X,Y)*(1.-U-W)+A*U+B*W:
        GroundSample(X+1,Y+1)*(U+W-1.)+A*(1.-W)+B*(1.-U);
}
void AOriginWalker::RefreshEdge(V Centre,double R){
    FIntPoint A=CellFor(Centre-V(R)),B=CellFor(Centre+V(R));
    for(int X=A.X;X<=B.X;X++) for(int Y=A.Y;Y<=B.Y;Y++) DrawTile({X,Y});
}
// A tile's vertex normals also sample the ring just outside its own edge.
void AOriginWalker::MarkDent(FIntPoint Key){
    for(int DX:{-1,1}) for(int DY:{-1,1}){
        const double X=(Key.X+1.5*DX)*Land::Grid,Y=(Key.Y+1.5*DY)*Land::Grid;
        AffectedCells.Add({Land::Cell(X),Land::Cell(Y)});
    }
}
void AOriginWalker::DentGround(){
    ++LandEpoch;
    const auto& T=Stem();
    const V D=T.Along(),P=T.Base+D*64,Q=P+D*T.Length();
    Soil.Fall(D.X,D.Y,T.Length(),T.State.Pine.Radius,T.State.Pine.TipRadius,T.Base.X,T.Base.Y);
    UpdateTerrain();
    const int X0=FMath::FloorToInt((FMath::Min(P.X,Q.X)-42)/Land::Grid);
    const int X1=FMath::CeilToInt((FMath::Max(P.X,Q.X)+42)/Land::Grid);
    const int Y0=FMath::FloorToInt((FMath::Min(P.Y,Q.Y)-42)/Land::Grid);
    const int Y1=FMath::CeilToInt((FMath::Max(P.Y,Q.Y)+42)/Land::Grid);
    TSet<FIntPoint> Redraw;
    for(int X=X0;X<=X1;X++) for(int Y=Y0;Y<=Y1;Y++){
        V Point(X*Land::Grid,Y*Land::Grid,0.);
        if(Land::Inner(Point.X,Point.Y)) continue;
        const double S=FMath::Clamp((Point-P)|D,0.,T.Length()),R=T.Radius(S);
        const double Distance=(Point-P-D*S).Size2D();
        if(Distance>R+8.) continue;
        const float Press=float(-.28*R*(1.-Distance/(R+8.)));
        float& Z=Dents.FindOrAdd(FIntPoint(X,Y));
        Z=FMath::Min(Z,Press);
        MarkDent({X,Y});MarkRegion(OriginWorld::SampleRegion({X,Y}));
        for(int A:{-1,1}) for(int B:{-1,1}) Redraw.Add(CellFor(Point+V(20.*A,20.*B,0.)));
    }
    for(auto Key:Redraw) DrawTile(Key);
    if(T.Base.Size2D()<2400.) BendPlants();
}
bool AOriginWalker::DigOut(V Where,bool Apply){
    const FIntPoint P(FMath::RoundToInt(Where.X/Land::Grid),FMath::RoundToInt(Where.Y/Land::Grid));
    if(!Land::RedClay(P.X,P.Y) || Quarried.Contains(P)) return false;
    const V Centre(P.X*Land::Grid,P.Y*Land::Grid,0.);
    if(Centre.GetAbsMax()>TravelLimit || SoilCovered(Where.X,Where.Y) || SoilCovered(Centre.X,Centre.Y)) return false;
    if(Apply){
        // One removed sample integrates to a full shovel load of 2,800 cm3.
        Dents.FindOrAdd(P)-=2800.f/(Land::Grid*Land::Grid);
        Quarried.Add(P);MarkDent(P);MarkRegion(OriginWorld::SampleRegion(P));++LandEpoch;
        RefreshEdge(Centre,Land::Grid);
    }
    return true;
}
bool AOriginWalker::NearestClay(V& Result)const{
    const V Here=MapPosition();
    const int U=Land::Region(Land::Cell(Here.X)),J=Land::Region(Land::Cell(Here.Y));
    double Best=1.e19;
    // Keep the original, denser deposit for the tutorial clearing.
    if(Here.Size2D()<5200.){
        using SoilType=Grove::Terrain;
        for(int X=SoilType::Index(SoilType::BankX)-25;X<=SoilType::Index(SoilType::BankX)+25;X+=3)
            for(int Y=SoilType::Index(SoilType::BankY)-21;Y<=SoilType::Index(SoilType::BankY)+21;Y+=3){
                if(Soil.ClayLeft(X,Y)<4.) continue;
                const V P(SoilType::World(X),SoilType::World(Y),0.);
                const double D=(Here-P).SizeSquared2D();
                if(D<Best){Best=D;Result=P;}
            }
    }
    for(int X=U-1;X<=U+1;X++) for(int Y=J-1;Y<=J+1;Y++){
        const auto B=Land::Bank(X,Y);
        for(int DX=-5;DX<=5;DX++) for(int DY=-5;DY<=5;DY++){
            const FIntPoint Key(B.X+DX,B.Y+DY);
            const V P(Key.X*Land::Grid,Key.Y*Land::Grid,0.);
            const double D=(P-Here).SizeSquared2D();
            if(D>=Best || P.GetAbsMax()>TravelLimit || Quarried.Contains(Key) || !Land::RedClay(Key.X,Key.Y)) continue;
            Best=D;Result=P;
        }
    }
    if(Best>=1.e19) return false;
    Result.Z=SoilOffset(Result);
    return true;
}
bool AOriginWalker::LevelOut(V Where,bool SpadeInHand,bool Apply){
    const int X0=FMath::RoundToInt(Where.X/Land::Grid),Y0=FMath::RoundToInt(Where.Y/Land::Grid);
    const double R=SpadeInHand?55.:36.;
    bool Changed=false;
    for(int X=X0-3;X<=X0+3;X++) for(int Y=Y0-3;Y<=Y0+3;Y++){
        auto* Depth=Dents.Find(FIntPoint(X,Y));
        if(!Depth) continue;
        V P(X*Land::Grid,Y*Land::Grid,0.);
        double D=(Where-P).Size2D();
        if(D>=R || SoilCovered(P.X,P.Y)) continue;
        if(!Apply) return true;
        MarkRegion(OriginWorld::SampleRegion({X,Y}));
        *Depth+=float((SpadeInHand?5.8:2.65)*FMath::Min(1.,2.*(1.-D/R)));
        if(*Depth>=-.05f) Dents.Remove(FIntPoint(X,Y));
        Changed=true;
    }
    if(Changed){++LandEpoch;RefreshEdge(Where,R+Land::Grid);}
    return Changed;
}
void AOriginWalker::RevealStem(int Index){
    if(Index==0 || Crowns[Index]) return;
    Crowns[Index]=StandMesh();
    Roots[Index]=StandMesh();
    Roots[Index]->SetRelativeLocation(Stems[Index].Base);
    Crowns[Index]->SetRelativeLocation(Stems[Index].Base+Up*114.);
}
void AOriginWalker::RestoreStem(int Index){
    const int Prior=FocusTree;
    FocusTree=Index;
    RevealStem(Index);
    BuildTree();
    if(Stem().Landed()) BuildLogs();
    StandPose(Index);
    FocusTree=Prior;
}
void AOriginWalker::ResetStand(){
    ClearTiles();
    Stems[0].RestoreStanding();
    Crowns[0]->ClearAllMeshSections();
    BuildTree();StandPose(0);
    BurstAge=1.;Flash=0.;HitAzimuth=0.;
    Stream(0.,true);
}

void AOriginWalker::StandPose(int Index){
    const auto& T=Stems[Index];
    const auto& S=T.State;
    auto* Mesh=Crowns[Index].Get();
    const V Away=T.Along();
    if(T.Landed()){
        Mesh->SetRelativeLocationAndRotation(T.Base+Away*64,FQuat(Up^Away,PI/2));
        return;
    }
    const double Slide=FMath::Clamp((S.Fall-.58)/.42,0.,1.);
    const double Drop=FMath::Clamp((S.Fall-.75)/.25,0.,1.);
    Mesh->SetRelativeLocationAndRotation(T.Base+Up*(114-91*Drop*Drop)+Away*64*Slide*Slide*(3-2*Slide),
        FQuat(V::CrossProduct(Up,Away),S.Fall*S.Fall*1.598));
}
void AOriginWalker::UpdateFall(){
    if(Stem().State.Cuts<5 || Stem().Landed()) return;
    MarkTree(Stem());
    if(Stem().State.Fall>=1.){
        Stem().GroundSince=Clock.Seconds;
        DentGround();BuildLogs();TrunkImpact();FreeTimber();
    }
    StandPose(FocusTree);
}
int AOriginWalker::FindWood(V From,double Reach,int* TreeIdOut)const{
    int Found=-1;
    for(int Id=0;Id<Stems.Num();Id++){
        const auto& T=Stems[Id];
        if(!T.Live || !T.Landed() || (T.Base-From).SizeSquared2D()>FMath::Square(T.Length()+64.+Reach)) continue;
        for(int I=0;I<T.Pieces.Num();I++){
            if(T.Pieces[I].Taken) continue;
            double S;
            const double Range=T.Range(From,T.Pieces[I],S);
            if(Range<Reach){
                Found=I;Reach=Range;
                if(TreeIdOut) *TreeIdOut=Id;
            }
        }
    }
    return Found;
}
void AOriginWalker::SelectStem(V From,V Ray){
    const auto& Old=Stem();
    if(Old.State.Age>=0 || (Old.State.Cuts==5 && !Old.Landed())) return;
    double Best=2.;
    int Pick=INDEX_NONE;
    for(int Id=0;Id<Stems.Num();Id++){
        const auto& T=Stems[Id];
        if(!T.Live) continue;
        V P=From-T.Base;
        if(T.Landed()){
            if(P.SizeSquared2D()>FMath::Square(T.Length()+64.+Ray.Size())) continue;
            V Point;double Along;
            if(ContactOn(T,From,Ray,Along,Point)<0) continue;
            double F=(Point-From).Size()/FMath::Max(.01,Ray.Size());
            if(F<Best){Best=F;Pick=Id;}
        }else if(P.SizeSquared2D()<FMath::Square(T.State.Pine.Radius+Ray.Size())){
            auto Probe=T.State;
            const double F=Probe.Strike(P.X,P.Y,P.Z,Ray.X,Ray.Y,Ray.Z);
            if(F>=0. && F<Best && (Intent.Motion || Ray.Size()*F<=Probe.Reach)){
                Best=F;Pick=Id;
            }
        }
    }
    if(Pick!=INDEX_NONE) FocusTree=Pick;
}
bool AOriginWalker::TreeNear(V P,double Padding)const{
    for(const auto& T:Stems)
        if(T.Live && (T.Base-P).SizeSquared2D()<FMath::Square(T.State.Pine.Radius+Padding)) return true;
    return false;
}
bool AOriginWalker::CanFall(const FOriginStem& S,double Direction)const{
    const V Axis=-Rad(Direction);
    const V From=S.Base+Axis*64.;
    for(const auto& Other:Stems){
        if(!Other.Live || Other.Id==S.Id) continue;
        const double Along=FMath::Clamp((Other.Base-From)|Axis,0.,S.Length());
        if((Other.Base-From-Axis*Along).Size2D()<Other.State.Pine.Radius+S.Radius(Along)+2.) return false;
    }
    for(double D=0.;D<=S.Length()+9.;D+=12.){
        const V P=From+Axis*D;
        const double R=S.Radius(D);
        if(BenchCovers(P,R+3.) || CargoNear(P,R+3.)) return false;
        if(LooseNear(P,R+5.)) return false;
        // Ordinary mud is breakable at impact. Keep a loaded/sealed kiln
        // out of the fall path, including when its rim is shared.
        if(!Masonry.Chambers.empty()){
            bool Protected=false;
            Masonry.Nearby(Grove::ClayField::Snap(P.X,P.Y),1+FMath::CeilToInt((R+18.)/Grove::ClayField::Step),
                [&](Grove::Spot Cell,int){
                    if((SpotPosition(Cell)-P).Size2D()<R+18. && Masonry.Locked(Cell)) Protected=true;
                });
            if(Protected) return false;
        }
        for(const auto& T:Stems) if(T.Live && T.Landed()){
            for(const auto& PiecePart:T.Pieces) if(!PiecePart.Taken){
                double A;
                const double Range=T.Range(P,PiecePart,A);
                if(Range<R+T.Radius(A)) return false;
            }
        }
    }
    return true;
}
void AOriginWalker::HitStem(V From,V Ray){
    auto& T=Stem();
    auto& State=T.State;
    const V P=From-T.Base;
    const double F=State.Strike(P.X,P.Y,P.Z,Ray.X,Ray.Y,Ray.Z);
    if(F<0.) return;
    T.Face=State.CutSide();
    if(State.Cuts==5){
        bool Clear=false;
        for(int I=0;I<=24 && !Clear;I++) for(int Sign:{1,-1}){
            const double Trial=T.Face+I*Sign*PI/36.;
            if(CanFall(T,Trial)){T.Face=Trial;Clear=true;break;}
        }
        if(!Clear){
            --State.Cuts;T.Face=State.CutSide();
            Say(TEXT("树旁没有安全倒向，先移走木段或换一侧砍"));return;
        }
    }
    MarkTree(T);
    if(State.Cuts==1 && FocusTree!=0){
        ++LandEpoch;
        RevealStem(FocusTree);
        DrawTile({T.Id.X,T.Id.Y});
    }
    HitAzimuth=State.Angles[State.Cuts-1];
    MarkHit(From+Ray*F);
}
