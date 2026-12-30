// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Async/Async.h"
#include "ProceduralMeshComponent.h"
#if WITH_EDITOR
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

using namespace OriginWorld;

namespace {
constexpr int PrefetchCells=14,KeepCells=16;

template<class Visitor>
void ForNearby(FIntPoint Cell,int Range,Visitor Visit){
    const auto Offset=FIntPoint(Range,Range);
    const auto First=RegionOf(Cell-Offset),Last=RegionOf(Cell+Offset);
    for(int X=First.X;X<=Last.X;++X) for(int Y=First.Y;Y<=Last.Y;++Y)
        Visit(FIntPoint(X,Y));
}
}

struct FOriginRegionInbox {
    struct Job {
        FIntPoint Key;
        int64 Modified;
        TFuture<TUniquePtr<Area>> Result;
    };
    TArray<Job> Jobs;
    TSet<FIntPoint> RetryOnApproach;
};

#if WITH_EDITOR
bool AOriginWalker::TrialRegionQueued(FIntPoint Key)const{
    return Inbox && Inbox->Jobs.ContainsByPredicate([&](const auto& J){return J.Key==Key;});
}
#endif

void AOriginWalker::MarkRegion(FIntPoint Key){
    Resident.Add(Key);
    Edits.Add(Key,++EditSerial);
}
void AOriginWalker::MarkTree(const FOriginStem& TreeState){
    if(TreeState.Id!=FIntVector::ZeroValue) MarkRegion(TreeRegion(TreeState.Id));
}
void AOriginWalker::CaptureRegions(Record& Snapshot){
    // Empty records are real updates too (e.g. refilling the last dent).
    for(const auto& Pair:Edits) Snapshot.Updates.Add(Pair.Key);
    for(const auto& Pair:ChangedTrees){
        if(Pair.Key==FIntVector::ZeroValue) Snapshot.Trees.Add(Pair.Key,Pair.Value);
        else if(auto* Part=Snapshot.Updates.Find(TreeRegion(Pair.Key))) Part->Trees.Add(Pair.Key,Pair.Value);
    }
    for(const auto& Pair:Dents)
        if(auto* Part=Snapshot.Updates.Find(SampleRegion(Pair.Key))) Part->Dents.Add(Pair.Key,Pair.Value);
    for(const auto& Key:Quarried)
        if(auto* Part=Snapshot.Updates.Find(SampleRegion(Key))) Part->Quarried.Add(Key);
    for(const auto& R:Racks) if(auto* Part=Snapshot.Updates.Find(SiteRegion(R.Site))) Part->Racks.Add(R);
    for(const auto& C:Cargo) if(auto* Part=Snapshot.Updates.Find(SiteRegion(C.Site))) Part->Cargo.Add(C);
    for(const auto& D:Drops) if(auto* Part=Snapshot.Updates.Find(SiteRegion(D.Site))) Part->Drops.Add(D);
    for(const auto& Item:Objects){
        if(!Regional(Item)) Snapshot.Objects.Add(Item);
        else if(auto* Part=Snapshot.Updates.Find(SiteRegion(Item.Site))) Part->Objects.Add(Item);
    }
}
void AOriginWalker::AcceptRegions(const TMap<FIntPoint,uint64>& Revisions){
    // An edit made after the snapshot must survive async completion.
    for(const auto& Pair:Revisions)
        if(Edits.FindRef(Pair.Key)==Pair.Value) Edits.Remove(Pair.Key);
    Revisit=true;
}
void AOriginWalker::MergeRegion(FIntPoint Key,Area&& Region){
    if(Resident.Contains(Key)) return;
    Resident.Add(Key);
    for(const auto& Pair:Region.Dents) MarkDent(Pair.Key);
    Dents.Append(MoveTemp(Region.Dents));
    Quarried.Append(MoveTemp(Region.Quarried));
    ChangedTrees.Append(MoveTemp(Region.Trees));
    Drops.Append(MoveTemp(Region.Drops));
    for(auto& R:Region.Racks){
        R.Job.AdvanceTo(Clock.Seconds);
        const int I=Racks.Add(MoveTemp(R));
        RackMeshes.Add(nullptr);
        DrawRack(I);
    }
    if(!Region.Cargo.IsEmpty()){
        Cargo.Append(MoveTemp(Region.Cargo));
        RefreshCargo();
    }
    Objects.Append(MoveTemp(Region.Objects));
}
void AOriginWalker::RetireRegions(FIntPoint Cell){
    if(InFlight || FlyingDrops) return;
    const int Keep=Critical?10:Reduced?12:KeepCells;
    TSet<FIntPoint> Gone;
    for(const auto& Key:Resident)
        if(RadiusTo(Cell,Key)>Keep && !Edits.Contains(Key)) Gone.Add(Key);
    if(Gone.IsEmpty()) return;
    // A legacy import can be much bigger than a normal walking window.
    // Give back large, mostly empty allocations after removing those records.
    const int PrevTrees=ChangedTrees.Num(),PrevClay=Quarried.Num(),PrevDents=Dents.Num();
    for(const auto& Key:Gone) Resident.Remove(Key);
    for(auto It=ChangedTrees.CreateIterator();It;++It)
        if(It.Key()!=FIntVector::ZeroValue && Gone.Contains(TreeRegion(It.Key()))) It.RemoveCurrent();
    for(auto It=Quarried.CreateIterator();It;++It)
        if(Gone.Contains(SampleRegion(*It))) It.RemoveCurrent();
    bool Rebuild=false;
    for(auto It=Dents.CreateIterator();It;++It)
        if(Gone.Contains(SampleRegion(It.Key()))){It.RemoveCurrent();Rebuild=true;}
    if(Rebuild){
        AffectedCells.Reset();
        for(const auto& Pair:Dents) MarkDent(Pair.Key);
    }
    auto Trim=[](auto& Set,int OldSize){
        if(OldSize>=256 && Set.Num()*2<OldSize){Set.Compact();Set.Shrink();}
    };
    Trim(ChangedTrees,PrevTrees);Trim(Quarried,PrevClay);Trim(Dents,PrevDents);
    if(Rebuild && PrevDents>=256 && Dents.Num()*2<PrevDents) AffectedCells.Shrink();
    for(int I=Racks.Num()-1;I>=0;--I)
        if(Gone.Contains(SiteRegion(Racks[I].Site))) RemoveRack(I);
    for(int I=Cargo.Num()-1;I>=0;--I)
        if(Gone.Contains(SiteRegion(Cargo[I].Site))) RemoveCargo(I);
    DropMeshes.SetNum(Drops.Num());
    for(int I=Drops.Num()-1;I>=0;--I)
        if(Gone.Contains(SiteRegion(Drops[I].Site))) RemoveDrop(I);
    Props.SetNum(Objects.Num());
    for(int I=Objects.Num()-1;I>=0;--I){
        if(!Regional(Objects[I]) || !Gone.Contains(SiteRegion(Objects[I].Site))) continue;
        if(Props[I]) Props[I]->DestroyComponent();
        Props.RemoveAtSwap(I,1,EAllowShrinking::No);
        Objects.RemoveAtSwap(I,1,EAllowShrinking::No);
    }
    if(Objects.Max()>64 && Objects.Num()*3<Objects.Max()){Objects.Shrink();Props.Shrink();}
}
bool AOriginWalker::BlockedRegion(FVector Position)const{
    if(MissingRegions.IsEmpty()) return false;
    const FIntPoint Cell(Grove::Land::Cell(Position.X),Grove::Land::Cell(Position.Y));
    for(auto Key:MissingRegions) if(RadiusTo(Cell,Key)<=3) return true;
    return false;
}
void AOriginWalker::LoadSurroundings(FIntPoint Cell){
    ForNearby(Cell,RequiredCells,[&](FIntPoint Key){
        if(Resident.Contains(Key) || MissingRegions.Contains(Key)) return;
        const auto* Info=Saves.Index.Find(Key);
        if(!Info) return;
        // Spawn / teleport or a disk that fell behind. Never generate
        // pristine trees or clay over an unreadable existing region.
        Area Data;
        if(Slots::Fetch(Saves.Path,Saves.Current,Key,*Info,Data)){
            MergeRegion(Key,MoveTemp(Data));
            return;
        }
        MissingRegions.Add(Key);
        ReadOnlyWorld=true;
        Saves.Protected=true;
        GameMenu.LastSave=TEXT("附近存档异常，已暂停写入");
        Say(TEXT("附近区域无法读取，已阻止进入并保护原存档"));HintTime=10.;
        UE_LOG(LogTemp,Warning,TEXT("Origin protected unreadable region %d %d"),Key.X,Key.Y);
    });
}
void AOriginWalker::UpdateRegions(FIntPoint Cell,bool Moved){
    if(Moved) RetireRegions(Cell);
    if(Saves.Index.IsEmpty() && !Inbox) return;
    if(!Inbox) Inbox=MakeShared<FOriginRegionInbox>();
    auto& Jobs=Inbox->Jobs;
    const int Keep=Critical?10:Reduced?12:KeepCells;
    bool Finished=false;
    if(Moved) Inbox->RetryOnApproach.Reset();
    for(int I=Jobs.Num()-1;I>=0;--I){
        auto& Job=Jobs[I];
        if(!Job.Result.IsReady()) continue;
        const auto Key=Job.Key;
        auto Loaded=Job.Result.Consume();
        const auto* Entry=Saves.Index.Find(Key);
        if(!Loaded) Inbox->RetryOnApproach.Add(Key);
        if(Loaded && Entry && Entry->Modified==Job.Modified && RadiusTo(Cell,Key)<=Keep &&
            !Resident.Contains(Key) && !MissingRegions.Contains(Key)){
            MergeRegion(Key,MoveTemp(*Loaded));++Prefetched;
            if(!Moved) SortStructures();
        }
        Jobs.RemoveAtSwap(I,1,EAllowShrinking::No);
        Finished=true;
    }
    if(Moved) LoadSurroundings(Cell);
    if(!Moved && !Finished) return;
    // Bound both lookup cost and pending buffers, even if the player
    // has already travelled through thousands of other regions.
    ForNearby(Cell,Critical?10:Reduced?11:PrefetchCells,[&](FIntPoint Key){
        if(Jobs.Num()>=(Reduced?1:2) || Inbox->RetryOnApproach.Contains(Key) || Resident.Contains(Key) || MissingRegions.Contains(Key)) return;
        const auto* Info=Saves.Index.Find(Key);
        if(!Info || Jobs.ContainsByPredicate([&](const auto& J){return J.Key==Key;})) return;
        auto Result=Async(EAsyncExecution::ThreadPool,[Path=Saves.Path,Side=Saves.Current,Key,Expected=*Info](){
#if WITH_EDITOR
            if(FParse::Param(FCommandLine::Get(),TEXT("OriginSmoke")) && FParse::Param(FCommandLine::Get(),TEXT("RegionDense")))
                FPlatformProcess::SleepNoStats(.125f);
#endif
            auto Data=MakeUnique<Area>();
            if(!Slots::Fetch(Path,Side,Key,Expected,*Data)) Data.Reset();
            return Data;
        });
        Jobs.Add(FOriginRegionInbox::Job{Key,Info->Modified,MoveTemp(Result)});
    });
}
