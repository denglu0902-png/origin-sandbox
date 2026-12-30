// SPDX-License-Identifier: MPL-2.0
#pragma once
#if !UE_BUILD_SHIPPING
#include "TravelTrial.h"
#include "StructureTrial.h"
#include "MotionTrial.h"
#include "ProductionTrial.h"
#include "CargoTrial.h"
#include "WorkshopTrial.h"
// Runs in a separate process and an isolated, GUID-named directory. World
// mutation for fixture setup is limited to these explicit test launches.
struct FOriginWorldTrial {
    using V=FVector;
    // Validate submitted triangles, not just the presence of a component.
    // The walker's height interpolator uses the same diagonal as this grid.
    static bool Solid(const AOriginWalker& W,FIntPoint Cell){
        const auto* Entry=W.Tiles.Find(Cell);
        const auto* Section=Entry && Entry->Mesh?Entry->Mesh->GetProcMeshSection(0):nullptr;
        constexpr int N=Grove::Land::Count;
        if(!Section || Section->ProcIndexBuffer.Num()!=6*N*N ||
           Section->ProcVertexBuffer.Num()!=(N+1)*(N+1)) return false;
        const auto& Tri=Section->ProcIndexBuffer;
        for(int Y=0;Y<N;Y++) for(int X=0;X<N;X++){
            const uint32 A=Y*(N+1)+X,B=A+N+1;
            const int I=6*(Y*N+X);
            if(Tri[I]!=A || Tri[I+1]!=B || Tri[I+2]!=A+1 ||
               Tri[I+3]!=A+1 || Tri[I+4]!=B || Tri[I+5]!=B+1) return false;
        }
        for(int Y:{0,N/2,N}) for(int X:{0,N/2,N}){
            const auto& Sample=Section->ProcVertexBuffer[Y*(N+1)+X];
            if(FMath::Abs(Sample.UV0.X)>4. || FMath::Abs(Sample.UV0.Y)>4.) return false;
            const auto& Vertex=Sample.Position;
            const V Point=Entry->Mesh->GetComponentLocation()+W.SceneOrigin+Vertex;
            if(FMath::Abs(Point.Z+.5-W.SoilOffset(Point))>.01) return false;
        }
        return true;
    }
    static int At(const AOriginWalker& W,FIntVector Key){
        return W.Stems.IndexOfByPredicate([&](const auto& T){return T.Live && T.Id==Key;});
    }
    static V Place(FIntVector Key){
        auto R=Grove::Land::Site(Key.X,Key.Y,Key.Z);
        return V(R.X,R.Y,Grove::Land::Ground(R.X,R.Y));
    }
    static void Goto(AOriginWalker& W,V P){
        W.MoveOnMap(P);
        W.Stream(.016,true);
        P.Z=164.+W.SoilOffset(P);
        W.MoveOnMap(P);
    }
    static V ClaySite(){
        const auto B=Grove::Land::Bank(-14,22);
        return V(B.X*Grove::Land::Grid,B.Y*Grove::Land::Grid,0.);
    }
    static bool RemoteKiln(AOriginWalker& W){
        using namespace Grove;
        for(int I=32;I<60;I++){
            const V Home(I*800.+400.,-26000.,0.);
            Goto(W,Home+V(0.,-129.,0.));
            const Spot Centre=ClayField::Snap(Home.X,Home.Y);
            std::vector<Spot> Rim;
            for(int X=-1;X<=1;X++) for(int Y=-1;Y<=1;Y++){
                Spot P{Centre.X+X,Centre.Y+Y};
                if((X || Y) && W.CanBuildHere(P)) Rim.push_back(P);
            }
            if(Rim.size()!=8) continue;
            Inventory Builder;Builder.Stow(Builder.Left);Builder.Bag[Clay]=16;
            for(int N=0;N<2;N++) for(auto P:Rim) if(!W.Masonry.Deposit(P,Builder)) return false;
            auto It=W.Masonry.Chambers.find(Centre);
            if(It==W.Masonry.Chambers.end() || Builder.Bag[Clay]) return false;
            auto& Oven=It->second.Oven;
            Oven.Load=Dry;Oven.Pending=Brick;Oven.Fuel=Log;Oven.Duration=4.;Oven.Elapsed=1.;
            W.UpdateClayMesh();
            if(!W.HasClayMesh()) return false;
            Goto(W,V(-150.,40.,0.));
            if(W.HasClayMesh()) return false;
            W.AdvanceJobs(3.5);
            return Oven.Load==Brick && !Oven.Burning();
        }
        return false;
    }
    static bool SetCamp(AOriginWalker& W){
        using namespace Grove;
        W.Body.Grime[1]=.5;
        W.TableBuild.Progress=Workbench::Stage::Finished;
        W.TableBuild.Mill=true;
        W.Station=GroveArt::BenchClearing;
        W.Bench->SetRelativeLocationAndRotation(W.Station,FRotator(0,32,0));
        W.Pack.Bag[BrickMold]=1;
        W.Forms.Board=Wet;W.Forms.Pending=Dry;W.Forms.Left=70.;
        W.Pack.Store(Carver);
        W.Pack.Bag[Ash]=3;
        WoodObject Scraps;
        Scraps.Size=StockSize::FromLog(101.,23.);
        WoodPlan Notch;
        Notch.Base=Shape::Rect(20,160,600,80);
        Notch.Thickness=35;
        if(!Scraps.Extract(Notch,200)) return false;
        W.Pack.Store(Offcut,Scraps);
        W.Pack.Table[0]=Part;W.Pack.OnTable=1;
        W.Pack.TableWood[0].Plan=Notch;
        if(!W.Soil.Dig(Terrain::BankX,Terrain::BankY,true,[](double,double){return false;})) return false;
        for(int Y=-13;Y<=-11;Y++)for(int X=3;X<=5;X++)
            if(X!=4 || Y!=-12) W.Masonry.Columns[{X,Y}]=2;
        W.Masonry.Rebuild();
        if(W.Masonry.Chambers.size()!=2) return false;
        auto& K=W.Masonry.Chambers.begin()->second.Oven;
        K.Load=Dry;K.Pending=Brick;K.Fuel=Log;K.Elapsed=3.;K.Duration=120.;
        W.UpdateTerrain();W.UpdateClayMesh();W.ShowItems();
        Grove::Pile Data;
        Data.Kind=Part;Data.Count=2;
        Data.Example.Plan.Base=Shape::Rect(0,0,150,80);Data.Example.Plan.Thickness=40;
        Data.Key=GeometryKey(Data.Example.Plan);
        Mating::Studio Studio;
        if(!Studio.Add(Data) || !Studio.Add(Data)) return false;
        Studio.Parts[1].Position=V(0,0,40.);
        Studio.Parts[1].Mate.Fixed={0,0};Studio.Parts[1].Mate.Moving=1;
        Studio.Page=Mating::Step::Ready;Studio.Measure();
        if(!Studio.Stable) return false;
        auto& Object=W.Objects.AddDefaulted_GetRef();
        Object.Model=static_cast<const Mating::Build&>(Studio);
        Object.Site=V(460.,300.,0.);
        Object.Axes=FRotator(0.,-28.,0.).Quaternion();
        W.MarkRegion(OriginWorld::SiteRegion(Object.Site));W.SortStructures();
        return true;
    }
    template<class TKey,class TShot>
    static bool Step(AOriginWalker& W,TKey Key,TShot Shot,double& Wait,bool& Good){
        using namespace Grove;
        static int N=0,Peak=0,PeakTrees=0;
        static double MaxLoad=0.;
        static const int WorkshopStage=[](){
            int I=0;
            for(const auto* Mode:{TEXT("WorkshopWrite"),TEXT("WorkshopFeed"),TEXT("WorkshopFire"),TEXT("WorkshopShip"),TEXT("WorkshopCheck")}){
                if(FParse::Param(FCommandLine::Get(),Mode)) return I;
                ++I;
            }
            return -1;
        }();
        static const int CargoStage=[](){
            int I=0;
            for(const auto* Mode:{TEXT("CargoWrite"),TEXT("CargoLift"),TEXT("CargoPark"),TEXT("CargoUnload"),TEXT("CargoCheck")}){
                if(FParse::Param(FCommandLine::Get(),Mode)) return I;
                ++I;
            }
            return -1;
        }();
        static const bool ProductionRead=FParse::Param(FCommandLine::Get(),TEXT("ProductionRead"));
        static const bool ProductionCheck=FParse::Param(FCommandLine::Get(),TEXT("ProductionCheck"));
        static const bool Production=ProductionRead || ProductionCheck || FParse::Param(FCommandLine::Get(),TEXT("ProductionWrite"));
        static const bool MotionRead=FParse::Param(FCommandLine::Get(),TEXT("MotionRead"));
        static const bool MotionCheck=FParse::Param(FCommandLine::Get(),TEXT("MotionVerify"));
        static const bool Motion=MotionRead || MotionCheck || FParse::Param(FCommandLine::Get(),TEXT("MotionWrite"));
        static const bool InspectStack=FParse::Param(FCommandLine::Get(),TEXT("StructureRead"));
        static const bool ReviewStack=FParse::Param(FCommandLine::Get(),TEXT("StructureVerify"));
        static const bool Structures=FParse::Param(FCommandLine::Get(),TEXT("StructureCheck")) || InspectStack || ReviewStack || FParse::Param(FCommandLine::Get(),TEXT("StructureWrite"));
        static const bool Read=FParse::Param(FCommandLine::Get(),TEXT("WorldRead"));
        static const bool Backup=FParse::Param(FCommandLine::Get(),TEXT("WorldBackup"));
        static const bool Stress=FParse::Param(FCommandLine::Get(),TEXT("WorldStress"));
        static const bool Travel=FParse::Param(FCommandLine::Get(),TEXT("TravelTrial"));
        static const bool RegionalTest=FParse::Param(FCommandLine::Get(),TEXT("RegionRun"));
        static const bool Broken=FParse::Param(FCommandLine::Get(),TEXT("WorldDamaged"));
        if(!FParse::Param(FCommandLine::Get(),TEXT("WorldRun"))) return false;
        const FIntVector First(2,1,0),Second(-4,-2,1);
        const V A=Place(First),B=Place(Second);
        auto Verify=[&](bool OK,const TCHAR* Name){
            UE_LOG(LogTemp,Display,TEXT("World %s %s n=%d live=%d pool=%d saved=%lld"),
                OK?TEXT("PASS"):TEXT("FAIL"),Name,N,W.Tiles.Num(),W.Stems.Num(),W.Saves.Revision);
            Good&=OK;
        };
        auto Finish=[&](){
            UE_LOG(LogTemp,Display,TEXT("OriginSmoke world=%s peakTiles=%d peakSlots=%d maxBatchMs=%.3f"),
                Good?TEXT("PASS"):TEXT("FAIL"),Peak,PeakTrees,MaxLoad);
            if(Read || Backup || Broken || Stress || RegionalTest || Travel || Structures || Motion || Production || CargoStage>=0 || WorkshopStage>=0 || !Good) W.Saves.Path.Reset();
            ExitStep=0;
        };
        Wait=.08;
        if(W.Saves.Path.IsEmpty()){
            Verify(false,TEXT("sandbox missing"));Finish();return true;
        }
        if(WorkshopStage>=0){
            if(N++==0){
                FOriginWorkshopTrial::Run<FOriginWorldTrial>(W,Verify,WorkshopStage);
                if(W.Shop.Open){Key(EKeys::Escape,true);return true;}
            }else{
                Key(EKeys::Escape,false);
                Verify(!W.Shop.Open && !W.GameMenu.Open,TEXT("leave workshop before exit menu"));
            }
            Finish();return true;
        }
        if(CargoStage>=0){
            FOriginCargoTrial::Run<FOriginWorldTrial>(W,Verify,CargoStage);
            Finish();return true;
        }
        if(Production){
            FOriginProductionTrial::Run<FOriginWorldTrial>(W,Verify,ProductionRead,ProductionCheck);
            Finish();return true;
        }
        if(Motion){
            const bool Done=FOriginMotionTrial::Run<FOriginWorldTrial>(W,Key,Verify,N,Wait,MotionRead,MotionCheck);
            if(Done || !Good) Finish();
            ++N;return true;
        }
        if(Structures){
            const bool Done=FOriginStructureTrial::Run<FOriginWorldTrial>(W,Key,Shot,Verify,N,Wait,InspectStack,ReviewStack);
            if(Done || !Good) Finish();
            ++N;return true;
        }
        if(Travel){
            const bool Device=FParse::Param(FCommandLine::Get(),TEXT("TravelDevice"));
            const bool Reload=FParse::Param(FCommandLine::Get(),TEXT("TravelRead"));
            const bool Done=Device?FOriginTravelTrial::Device<FOriginWorldTrial>(W,Verify,N,Wait):
                FOriginTravelTrial::Far<FOriginWorldTrial>(W,Key,Verify,N,Wait,Reload);
            if(Done || !Good) Finish();
            ++N;return true;
        }
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("RegionDense"))){
            using namespace OriginWorld;
            // Probe both sides of the reduced prefetch window. The previous
            // probe alone sits 12 cells away, outside the new 11-cell window.
            const V Here(67200.,67200.,0.),Outside(54400.,67200.,0.),Edge(55200.,67200.,0.),Home(-120.,0.,0.);
            const FIntPoint Sample(3264,3264);
            const V Point(Sample.X*Land::Grid,Sample.Y*Land::Grid,0.);
            const auto Cluster=SiteRegion(Here);
            W.GameMenu.StreamMode=1;W.SaveClock=-10000.;Wait=0.;
            if(N==0){
                Verify(W.Saves.Legacy && W.Objects.Num()==1 && W.SaveWorld(),TEXT("dense fixture migrated"));
                if(!Good){Finish();return true;}
                const auto Prototype=W.Objects[0];
                for(int Y=0;Y<16;++Y) for(int X=0;X<16;++X){
                    auto Object=Prototype;
                    Object.Site=Here+V((X-7.5)*100.,(Y-7.5)*100.,0.);
                    Object.Site.Z=W.SoilOffset(Object.Site);
                    W.Objects.Add(MoveTemp(Object));
                }
                for(int Y=0;Y<40;++Y) for(int X=0;X<40;++X){
                    auto GridPoint=Sample+FIntPoint(X,Y);
                    W.Dents.Add(GridPoint,-7.f);W.MarkDent(GridPoint);
                }
                W.MarkRegion(Cluster);W.SortStructures();
                // A deliberately invalid sample makes the inactive write fail.
                W.Dents[Sample]=-200.f;
                Verify(!W.SaveWorld() && W.Edits.Contains(Cluster) && W.Saves.Revision==3 && !W.Saves.Index.Contains(Cluster),
                    TEXT("failed region write retained last generation and pending changes"));
                W.Dents[Sample]=-7.f;
                Verify(W.SaveWorld() && W.Saves.Written==1 && W.Saves.Revision==4,TEXT("retry committed after failed save"));
                Goto(W,Home);
                Verify(W.Objects.Num()==1 && !W.Dents.Contains(Sample),TEXT("large cluster retired"));
                Goto(W,Outside);
                Verify(!W.Resident.Contains(Cluster) && !W.TrialRegionQueued(Cluster),TEXT("skip distant cluster outside reduced window"));
                Goto(W,Edge);
                Verify(!W.Resident.Contains(Cluster) && W.TrialRegionQueued(Cluster),TEXT("delayed prefetch outstanding"));
                Goto(W,Here);
                Verify(W.Objects.Num()==256 && W.Dents.Num()==1600 && W.LocalProps.Num()==256 &&
                    W.LevelOut(Point,true,true) && W.Dents.FindRef(Sample)>-2.f,TEXT("outran read and safely edited cluster"));
                Wait=.35;
            }else if(N==1){
                Verify(W.Objects.Num()==256 && W.Dents.FindRef(Sample)>-2.f && W.Edits.Contains(Cluster),
                    TEXT("late prefetch did not overwrite local edit"));
            }else if(N==270){
                int Drawn=0;
                for(auto& Mesh:W.Props) if(Mesh && Mesh->GetProcMeshSection(0)) ++Drawn;
                Verify(Drawn==256 && W.PendingProps.IsEmpty() && W.SaveWorld() && W.Saves.Written==1,
                    TEXT("256 assembled models submitted and saved"));
                Goto(W,Home);
                Verify(W.Objects.Num()==1 && W.Props.Num()==1 && !W.Dents.Contains(Sample),TEXT("cluster released after second departure"));
                Goto(W,Outside);
                Verify(!W.Resident.Contains(Cluster) && !W.TrialRegionQueued(Cluster),TEXT("distant cluster remains evicted"));
                Goto(W,Edge);
                Verify(W.TrialRegionQueued(Cluster),TEXT("read requested when approaching again"));
                Wait=.45;
            }else if(N>270 && (W.Resident.Contains(Cluster) || N>540)){
                Verify(W.Resident.Contains(Cluster) && W.Prefetched>0 && W.LocalProps.IsEmpty(),
                    TEXT("slow prefetch ready before sight"));
                Goto(W,Here);
                Verify(W.Objects.Num()==256 && W.Dents.Num()==1600 && W.Dents.FindRef(Sample)>-2.f &&
                    W.Dents.FindRef(Sample)<0.f,TEXT("cluster returns with latest edit"));
                UE_LOG(LogTemp,Display,TEXT("World dense objects=%d samples=%d delayMs=125 prefetched=%d"),
                    W.Objects.Num(),W.Dents.Num(),W.Prefetched);
                Finish();return true;
            }
            ++N;return true;
        }
#endif
        if(RegionalTest){
            using namespace OriginWorld;
            const bool Upgrade=FParse::Param(FCommandLine::Get(),TEXT("RegionUpgrade"));
            const bool Many=FParse::Param(FCommandLine::Get(),TEXT("RegionMany"));
            const bool Cold=FParse::Param(FCommandLine::Get(),TEXT("RegionCold"));
            const bool Recover=FParse::Param(FCommandLine::Get(),TEXT("RegionFallback"));
            const V Home(-120.,0.,0.);
            const FIntPoint Left(-1,3200),Right(0,3200),Extra(3200,6400);
            auto Dent=[&](FIntPoint Point,float Z){
                W.Dents.Add(Point,Z);W.MarkDent(Point);W.MarkRegion(SampleRegion(Point));
            };
            W.SaveClock=-10000.;
            if(Upgrade){
                Verify(W.Saves.Legacy && W.Saves.Revision==2 && !W.ReadOnlyWorld && W.Pack.Bag[Ash]==4 &&
                    W.Objects.Num()==1 && W.Quarried.Num()==1 && W.ChangedTrees.Num()==2 && W.Logs==1,
                    TEXT("legacy fixture imported"));
                Verify(W.Edits.Num()>=3 && W.SaveWorld() && !W.Saves.Legacy && W.Saves.Revision==3 &&
                    W.Saves.Written==W.Saves.Index.Num(),TEXT("write all legacy regions once"));
            }else if(Many && N==0){
                Verify(!W.Saves.Legacy && W.Saves.Revision==3 && W.Edits.IsEmpty() &&
                    W.Quarried.IsEmpty() && W.Objects.Num()==1 && W.Logs==1,TEXT("distant legacy data on disk"));
                if(!Good){Finish();return true;}
                const auto Prototype=W.Objects[0];
                Goto(W,ClaySite());
                Verify(W.Quarried.Num()==1 && !W.DigOut(ClaySite(),false),TEXT("legacy clay exhausted"));
                Goto(W,A);
                int I=At(W,First);
                Verify(I>0 && W.Stems[I].Pieces.Num()==2 && W.Stems[I].Pieces[0].Taken &&
                    !W.Stems[I].Pieces[1].Taken,TEXT("legacy timber recovered exactly once"));
                Goto(W,Home);
                Verify(W.SaveWorld() && W.Saves.Written==0 && W.Saves.Mirrored==W.Saves.Index.Num() &&
                    W.SaveWorld() && W.Saves.Written==0 && W.Saves.Mirrored==0,TEXT("no repeated region writes"));
                for(int J=1;J<=96;++J){
                    auto Item=Prototype;
                    Item.Site=V(J*6400.+200.,64200.,0.);
                    W.MarkRegion(SiteRegion(Item.Site));W.Objects.Add(MoveTemp(Item));
                }
                W.SortStructures();
                Dent(Left,-3.f);Dent(Right,-5.f);Dent(Extra,-1.f);
                Verify(SampleRegion(Left)==FIntPoint(-1,10) && SampleRegion(Right)==FIntPoint(0,10) &&
                    W.Edits.Num()==99 && W.SaveWorld(true),TEXT("negative boundary and async save"));
                Dent(Left,-7.f);
                W.FinishSave(true);
                Verify(W.Saves.Written==99 && W.Edits.Num()==1 && W.Edits.Contains(SampleRegion(Left)),
                    TEXT("change during async write retained"));
                W.Stream(.016,true);
                Verify(W.Objects.Num()==1 && W.Dents.FindRef(Left)==-7.f && !W.Dents.Contains(Right),
                    TEXT("only pending changes pinned"));
                Verify(W.SaveWorld() && W.Saves.Written==1 && W.Edits.IsEmpty(),TEXT("only one changed region rewritten"));
                Goto(W,V(64000.,128000.,0.));
                Verify(W.LevelOut(V(64000.,128000.,0.),true,true) && !W.Dents.Contains(Extra),
                    TEXT("last dent refilled"));
                Goto(W,Home);
                Verify(W.SaveWorld() && W.Saves.Revision==8 && !W.Saves.Index.Contains(SampleRegion(Extra)),
                    TEXT("empty region removed from index"));
                Goto(W,V(-100.,64000.,0.));
                Verify(W.Dents.FindRef(Left)==-7.f && W.Dents.FindRef(Right)==-5.f &&
                    Solid(W,{-1,80}) && Solid(W,{0,80}),TEXT("two adjacent meshes restored at seam"));
                // Move one tile at a time so the prefetcher can run between steps.
                ++N;Wait=0.;return true;
            }else if(Many){
                Wait=0.;
                Goto(W,V(N*800.+100.,64200.,0.));
                Peak=FMath::Max(Peak,W.Resident.Num());
                if(N%8==0){
                    const double Target=N*800.+200.;
                    int Found=0;
                    for(auto& Item:W.Objects) if(Item.Site.X==Target) ++Found;
                    if(Found!=1 || W.Objects.Num()>6 || W.Resident.Num()>8){
                        Verify(false,TEXT("active window missing, duplicated or oversized"));Finish();return true;
                    }
                }
                if(++N<=96*8) return true;
                UE_LOG(LogTemp,Display,TEXT("World regions total=%d peakResident=%d prefetched=%d"),
                    W.Saves.Index.Num(),Peak,W.Prefetched);
                Verify(W.Prefetched>=1 && W.Saves.Index.Num()>=101,TEXT("prefetch through 96 occupied areas"));
                Goto(W,Home);
                Verify(W.Objects.Num()==1 && W.Logs==1 && W.Resident.Num()<8,TEXT("no duplicate assemblies on return"));
            }else if(Cold){
                Verify(!W.ReadOnlyWorld && W.Objects.Num()==1,TEXT("damaged distant page not accessed on startup"));
                Goto(W,V(55.*6400.+200.,64200.,0.));
                Verify(W.ReadOnlyWorld && W.BlockedRegion(W.MapPosition()) &&
                    !W.Tiles.Contains({440,80}) && !W.SaveWorld(),TEXT("protect unreadable distant region"));
            }else{
                Verify(W.Saves.Recovered==Recover && !W.ReadOnlyWorld && W.Saves.Revision==(Recover?7:8) &&
                    W.Pack.Bag[Ash]==4 && W.ChangedTrees.Num()==2 && W.Objects.Num()==1 &&
                    W.Saves.Index.Contains(SampleRegion(Extra))==Recover,TEXT("manifest and page generations agree"));
                Goto(W,V(-100.,64000.,0.));
                Verify(W.Dents.FindRef(Left)==-7.f && W.Dents.FindRef(Right)==-5.f && W.ChangedTrees.IsEmpty(),
                    TEXT("persisted border after process restart"));
                Goto(W,V(96.*6400.+200.,64200.,0.));
                Verify(W.Objects.Num()<4 && W.Props.Num()==W.Objects.Num() && W.LocalProps.Num()==1,
                    TEXT("only last assemblies restored"));
                Goto(W,Home);
                if(Recover){
                    Verify(W.SaveWorld() && W.Saves.Mirrored==W.Saves.Index.Num() && !W.Saves.Recovered,
                        TEXT("repaired incomplete generation"));
                }
            }
            Finish();return true;
        }
        if(Stress){
            // A rapid traverse in a fresh, unmodified area, followed by the
            // reverse path. One tile every five real frames, at low preset.
            static TArray<double> Batches;
            static int Missing=0,Loaded=0;
            static double FirstMemory=0.,PeakMemory=0.,PeakDelta=0.;
            auto MiB=[](){return FPlatformMemory::GetStats().UsedPhysical/1048576.;};
            Wait=0.;
            if(N==0){
                W.GameMenu.StreamMode=1;W.SaveClock=90.;
                W.Pack.Bag[Clay]=7;Key(EKeys::R,true);
            }else if(N==1){
                Key(EKeys::R,false);
                // Handling R can skip one smoke callback. By the next one a
                // small background save may have committed on a slower frame.
                const bool Writing=W.Saves.Revision==0 && !!W.PendingSave;
                const bool Committed=W.Saves.Revision==1 && !W.PendingSave;
                Verify(W.Pack.Bag[Clay]==7 && (Writing || Committed),TEXT("R keeps inventory and exactly one autosave"));
                UE_LOG(LogTemp,Display,TEXT("World autosave observed=%s"),Writing?TEXT("pending"):TEXT("committed"));
                W.Pack.Bag[Clay]=11;
            }else if(N==4){
                W.FinishSave(true);
                OriginWorld::Slots Test=W.Saves;
                OriginWorld::Record Earlier;
                Verify(Test.Read(Earlier) && Test.Revision==1 && Earlier.Pack.Bag[Clay]==7 && W.Pack.Bag[Clay]==11,
                       TEXT("autosave is an isolated snapshot"));
                W.Pack.Bag[Clay]=13;
                Verify(W.SaveWorld(true) && !!W.PendingSave && W.Saves.Revision==1,TEXT("explicit background write queued"));
                W.Pack.Bag[Clay]=17;
                Verify(W.SaveWorld() && Test.Read(Earlier) && Test.Revision==3 && Earlier.Pack.Bag[Clay]==17,
                       TEXT("manual save follows queued write"));
                W.SaveClock=-10000.;
            }else if(N==5 || N==10){
                const double Side=N==5?1.:-1.;
                const V Edge(7999600.*Side,-7999600.*Side,0.);
                Goto(W,Edge);
                const FIntPoint AtCell(Land::Cell(Edge.X),Land::Cell(Edge.Y));
                Verify(Solid(W,AtCell) && W.Tiles[AtCell].Slots.Num()==4 &&
                    FMath::Abs(W.SoilOffset(Edge)-Land::Ground(Edge.X,Edge.Y))<.01,TEXT("far coordinates"));
            }else if(N==16){
                Goto(W,V(-409200.,4180.,0.));
            }else if(N>=128 && N<10368){
                if(N==128) FirstMemory=PeakMemory=MiB();
                if((N-128)%5==0){
                    const int TickId=(N-128)/5;
                    const int X=TickId<1024?TickId-511:1535-TickId;
                    const FIntPoint Id(X,5);
                    if(!W.Tiles.Contains(Id)) ++Loaded;
                    const V P(X*800.+400.,4180.,180.);
                    W.EnsureGround(P);
                    W.MoveOnMap(P);
                    if(!Solid(W,Id)) ++Missing;
                    if(TickId%256==255){
                        const double Memory=MiB();
                        PeakMemory=FMath::Max(PeakMemory,Memory);
                        UE_LOG(LogTemp,Display,TEXT("World travel step=%d residentMiB=%.1f live=%d slots=%d spare=%d"),
                            TickId+1,Memory,W.Tiles.Num(),W.Stems.Num(),W.SpareMeshes.Num());
                    }
                }
                Peak=FMath::Max(Peak,W.Tiles.Num());
                PeakTrees=FMath::Max(PeakTrees,W.Stems.Num());
                MaxLoad=FMath::Max(MaxLoad,W.LastStreamTime);
                PeakDelta=FMath::Max(PeakDelta,double(W.Tiles.Num()+W.SpareMeshes.Num()));
                Batches.Add(W.LastStreamTime);
            }else if(N==10400){
                Batches.Sort();
                Verify(Peak<=81 && PeakTrees<=325 && PeakDelta<=105. && W.ChangedTrees.IsEmpty() && !Missing &&
                    Batches.Num()==10240 && W.CommittedJobs>4096,TEXT("2048 crossings with a bounded pool"));
                UE_LOG(LogTemp,Display,TEXT("World stress steps=2048 samples=%d background=%d missing=%d cold=%d tilesPlusSpare=%.0f startMiB=%.1f peakSampleMiB=%.1f endMiB=%.1f p95ms=%.3f p99ms=%.3f"),
                    Batches.Num(),W.CommittedJobs,Missing,Loaded,PeakDelta,FirstMemory,PeakMemory,MiB(),
                    Batches[int(Batches.Num()*.95)],Batches[int(Batches.Num()*.99)]);
                Finish();return true;
            }
            ++N;return true;
        }
        if(Broken){
            Verify(W.ReadOnlyWorld && !W.SaveWorld() && W.Saves.Revision==0,TEXT("protect both damaged slots"));
            Finish();return true;
        }
        if(Read || Backup){
            if(N==0){
                Verify(!W.ReadOnlyWorld && W.Saves.Revision==(Backup?1:2) && W.Saves.Recovered==Backup &&
                    W.Pack.Bag[Ash]==(Backup?3:4),TEXT("generation"));
                Verify(W.TableBuild.Ready() && W.TableBuild.Mill && W.Pack.Bag[BrickMold]==1 &&
                    W.Pack.Table[0]==Part && W.Pack.TableWood[0].Plan.Base.W==600 &&
                    W.Forms.Board==Wet && W.Forms.Left>1. && W.Forms.Left<70.,TEXT("bench and drying"));
                Verify(W.Soil.Height(Terrain::BankX,Terrain::BankY)<0. && W.Body.Grime[1]==.5 &&
                    !W.Dents.IsEmpty(),TEXT("ground, clay and grime"));
                Verify(W.Masonry.Chambers.size()==2 && W.Masonry.Chambers.rbegin()->second.Oven.Load==Brick,
                       TEXT("far kiln output recovered"));
                const auto* C=W.Masonry.Chambers.empty()?nullptr:&W.Masonry.Chambers.begin()->second.Oven;
                Verify(C && C->Load==Dry && C->Pending==Brick && C->Elapsed>=3. && C->Elapsed<60.,TEXT("kiln clock"));
                Verify(W.Pack.Lumber[Offcut].size()==1 && W.Pack.Lumber[Offcut][0].Pockets.size()==1 &&
                    W.Pack.Lumber[Offcut][0].Pockets[0].Top==200 && W.Pack.Right==Log &&
                    W.Pack.HandWood[1].Size.Length>=1150 && W.Pack.HandWood[1].Size.Length<=1250,TEXT("cutout and hands"));
                Verify(W.Objects.Num()==1 && W.Objects[0].Model.Stable && W.Props.Num()==1 && W.Props[0] &&
                    W.Objects[0].Model.Parts.Num()==2 && W.Objects[0].Site.X==460.,TEXT("installed assembly"));
                Verify(W.Quarried.IsEmpty() && W.Saves.Index.Contains(OriginWorld::SiteRegion(ClaySite())),TEXT("distant clay stays on disk"));
                Verify(W.SafeFeet(W.MapPosition()) && (W.MapPosition()-W.Station).Size2D()>51. &&
                    (W.MapPosition()-W.Station).Size2D()<250.,TEXT("unstuck on load"));
                Goto(W,ClaySite()+V(0,-100,0));
                Verify(W.Quarried.Num()==1 && !W.DigOut(ClaySite(),false),TEXT("mined clay remains spent"));
                Goto(W,A-V(110,0,0));
            }else if(N==1){
                int I=At(W,First);
                Verify(I>0 && W.Stems[I].Pieces.Num()==2 && W.Stems[I].Pieces[0].Taken &&
                    !W.Stems[I].Pieces[1].Taken && (!W.Crowns[I]->GetProcMeshSection(1) || W.Crowns[I]->GetProcMeshSection(1)->ProcVertexBuffer.IsEmpty()) &&
                    W.Crowns[I]->IsMeshSectionVisible(3),TEXT("no log duplication"));
                Goto(W,V(75000.,80100.,0.));
                Verify(W.Props.IsEmpty() && W.Objects.IsEmpty() && W.ChangedTrees.IsEmpty() && W.Dents.IsEmpty() && W.LocalProps.IsEmpty() && !W.HasClayMesh(),TEXT("distant records retired"));
                Goto(W,V(-120,0,0));
                Verify(W.Props.Num()==1 && W.Props[0] && W.LocalProps.Num()==1 && W.HasClayMesh(),TEXT("nearby geometry restored"));
                Goto(W,B-V(110,0,0));
            }else{
                int I=At(W,Second);
                Verify(I>0 && W.Stems[I].State.Cuts==1 && W.Stems[0].State.Cuts==0,TEXT("second notch"));
                Finish();
            }
            ++N;return true;
        }
        if(N==0){
            Verify(W.Saves.Current==-1 && !W.ReadOnlyWorld,TEXT("clean isolated world"));
            W.GameMenu.StreamMode=0;W.RadiusTiles=5;
            W.NextMemoryCheck=FPlatformTime::Seconds()+1.;
            W.DeviceSample(16384,8192,8);
            W.Conserve=true;W.Stream(.01);
            Verify(W.GameMenu.MemoryLimited && W.RadiusTiles==3,TEXT("memory pressure shortens range"));
            W.Conserve=false;W.RadiusTiles=4;
            for(int I=0;I<32;I++) W.Stream(.055);
            Verify(W.RadiusTiles==3,TEXT("slow frame budget"));
            for(int I=0;I<604;I++) W.Stream(.010);
            Verify(W.RadiusTiles>=4,TEXT("fast frame recovery"));
            Goto(W,A-V(104,0,0));W.TestAim(A+V(0,0,107));
            Verify(At(W,First)>0,TEXT("neighbour loaded"));
        }else if(N<=10){
            Key(EKeys::LeftMouseButton,N%2==1);
            Wait=N==10?2.35:N%2?.11:.62;
        }else if(N==11){
            const int Id=At(W,First);
            Verify(Id>0 && W.Stems[Id].Landed() && W.Stems[Id].Pieces.Num()==1 && !W.Dents.IsEmpty(),TEXT("remote tree fell"));
            if(!Good){Finish();return true;}
            const auto& T=W.Stems[Id];
            const V Axis=T.Along(),Side=V::UpVector^Axis;
            V Target=A+Axis*184.;
            Target.Z=W.SoilOffset(Target)+T.Radius(120.);
            Goto(W,Target-Side*67.);
            W.TestAim(Target);
        }else if(N<=13){
            Key(EKeys::LeftMouseButton,N==12);
            Wait=N==12?.11:.72;
        }else if(N==14){
            Verify(W.Stem().Pieces.Num()==2 && FMath::Abs(W.Stem().Pieces[0].Length-120.)<1.,
                TEXT("split at local station"));
            Verify(Solid(W,{First.X,First.Y}),TEXT("ground topology at fallen tree"));
            Shot(TEXT("OuterForest.png"));
        }else if(N==15){
            Goto(W,B-V(104,0,0));W.TestAim(B+V(0,0,107));
        }else if(N<=17){
            Key(EKeys::LeftMouseButton,N==16);Wait=N==16?.11:.64;
        }else if(N==18){
            Verify(At(W,Second)>0 && W.Stem().Id==Second && W.Stem().State.Cuts==1,TEXT("independent tree"));
            Goto(W,A);
            const int Id=At(W,First);
            if(Id<=0){Verify(false,TEXT("missing reloaded tree"));Finish();return true;}
            const auto Axis=W.Stems[Id].Along();
            Goto(W,A+Axis*124.+(V::UpVector^Axis)*56.);
            W.TestLook(-60.);
        }else if(N<=22) Key(EKeys::E,N%2==1);
        else if(N==23){
            int I=At(W,First);
            Verify(I>0 && W.Pack.Right==Log && W.Stems[I].Pieces.Num()==2 && W.Stems[I].Pieces[0].Taken && W.Pace()<1.,
                TEXT("picked once and slowed"));
        }else if(N<=103){
            // Accelerate travel but keep the real frame scheduler between jumps.
            const int K=N-24;
            const V P((K<40?K-20:59-K)*800.+54.,-1821.,164.);
            W.EnsureGround(P);
            W.MoveOnMap(P);
            const auto Underfoot=W.MapPosition();
            if(!Solid(W,{Land::Cell(Underfoot.X),Land::Cell(Underfoot.Y)})) Verify(false,TEXT("missing ground triangles"));
            Peak=FMath::Max(Peak,W.Tiles.Num());
            PeakTrees=FMath::Max(PeakTrees,W.Stems.Num());
            MaxLoad=FMath::Max(W.LastStreamTime,MaxLoad);
            Wait=.018;
        }else if(N==104){
            Verify(Peak<=225 && PeakTrees<=921 && W.ChangedTrees.Num()==2 && W.CommittedJobs>0,TEXT("bounded travel pool"));
            UE_LOG(LogTemp,Display,TEXT("World background=%d reusedPool=%d"),W.CommittedJobs,W.SpareMeshes.Num());
            Goto(W,A);
            const int I=At(W,First);
            Verify(I>0 && W.Stems[I].Pieces.Num()==2 && W.Stems[I].Pieces[0].Taken,TEXT("eviction retained interval"));
        }else if(N==105){
            const V P=ClaySite();
            Goto(W,P+V(0.,-125.,0.));
            W.TestAim(P+V(0.,0.,W.SoilOffset(P)));
            Wait=.4;
        }else if(N==106){
            Shot(TEXT("RedBank.png"));
            Wait=.4;
        }else if(N==107){
            const V P=ClaySite();
            V Mark;
            Verify(W.NearestClay(Mark) && (Mark-P).Size2D()<105.,TEXT("remote clay direction"));
            const double Initial=W.SoilOffset(P);
            Verify(W.DigOut(P,true) && W.SoilOffset(P)<Initial-6.9 && !W.DigOut(P,true),TEXT("remote clay is finite"));
            Verify(W.LevelOut(P,true,true) && W.LevelOut(P,true,true) && !W.DigOut(P,false) &&
                FMath::Abs(W.SoilOffset(P)-Initial)<.001,TEXT("backfill without new clay"));
            Goto(W,V(-150.,40.,0.));
            Verify(RemoteKiln(W),TEXT("kiln fires without distant geometry"));
            Verify(SetCamp(W),TEXT("workshop fixtures"));
            W.MoveOnMap(W.Station+V(0,0,164));
        }else if(N<=109) Key(EKeys::Escape,N==108);
        else if(N<=111){
            W.GameMenu.Pointer=FVector2D(720,360);Key(EKeys::LeftMouseButton,N==110);
            if(N==111) Shot(TEXT("WorldSaved.png"));
        }else if(N==112){
            Verify(W.Saves.Revision==1 && W.GameMenu.Open,TEXT("manual save"));
            W.Pack.Bag[Ash]=4;
        }else if(N<=114) Key(EKeys::Escape,N==113);
        else Finish();
        ++N;return true;
    }
};
#endif
