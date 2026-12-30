// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Async/Async.h"
#include "HAL/PlatformMutex.h"
#include "Misc/Crc.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"

using namespace GroveArt;

// Hold the writer lease on the game thread from startup through EndPlay.
// A second window can view the same world but cannot replace the first one's changes.
struct FOriginWorldLease {
    UE::FPlatformSystemWideMutex Guard;
    explicit FOriginWorldLease(const FString& Folder)
        :Guard(FString::Printf(TEXT("OriginWorld_%08X"),FCrc::StrCrc32(*FPaths::ConvertRelativePathToFull(Folder).ToLower()))){}
};
struct FOriginSaveJob {
    TFuture<OriginWorld::Slots> Result;
    TMap<FIntPoint,uint64> Revisions;
    int Trees=0,Objects=0;
};

bool AOriginWalker::ReportSave(bool Ok,int Trees,int PropsCount){
    if(!Ok){
        UE_LOG(LogTemp,Warning,TEXT("Origin save declined, previous generation retained"));
        GameMenu.LastSave=TEXT("保存失败，上一份记录未替换");
        return false;
    }
    GameMenu.LastSave=TEXT("世界已保存   ")+FDateTime::Now().ToString(TEXT("%H:%M:%S"));
    UE_LOG(LogTemp,Display,TEXT("Origin world saved generation=%lld trees=%d assemblies=%d regions=%d written=%d mirrored=%d"),
        Saves.Revision,Trees,PropsCount,Saves.Index.Num(),Saves.Written,Saves.Mirrored);
    return true;
}
void AOriginWalker::FinishSave(bool Wait){
    if(!PendingSave || (!Wait && !PendingSave->Result.IsReady())) return;
    OriginWorld::Slots Done=PendingSave->Result.Consume();
    const bool Ok=Done.Revision==Saves.Revision+1;
    if(Ok){Saves=MoveTemp(Done);AcceptRegions(PendingSave->Revisions);}
    if(!ReportSave(Ok,PendingSave->Trees,PendingSave->Objects)) Say(TEXT("自动保存失败，请在 Esc 菜单重试"));
    if(!MissingRegions.IsEmpty()){Saves.Protected=true;GameMenu.LastSave=TEXT("附近存档异常，已暂停写入");}
    PendingSave.Reset();
}
bool AOriginWalker::SaveWorld(bool Background){
    if(GameMenu.Practice) return false;
    if(Background && (PendingSave || InFlight || FlyingDrops)) return true;
    FinishSave(true);
    if(Saves.Path.IsEmpty()) return IsTestSession;
    if(ReadOnlyWorld || Saves.Protected) return false;
    // Only settled poses are durable. Finish the same impacts on a manual
    // save or exit, including any chain of newly unsupported courses.
    int Budget=4;
    for(const auto& O:Objects) Budget+=O.Model.Parts.Num()*3;
    for(int I=0;InFlight && I<Budget;++I) GravityStep(60.);
    if(InFlight) return false;
    if(FlyingDrops) DropStep(90.);
    if(FlyingDrops) return false;
    PullChanges();
    OriginWorld::Record Record;
    Record.Eye=MapPosition();
    Record.Yaw=FRotator::NormalizeAxis(Yaw);Record.Pitch=Pitch;
    Record.Body=Body;Record.Soil=Soil;
    Record.Clock=Clock;
    Record.Hauling=Hauling;
    if(Hauling) Record.Transit=Transit;
    Record.Pack=Pack;Record.Clay=Masonry;Record.Forms=Forms;
    Record.Table=TableBuild;Record.BuiltSet=BuiltSet;
    CaptureRegions(Record);
    if(TableBuild.Started()){
        Record.Station=Station;
        Record.TableAngle=Bench->GetComponentRotation().Yaw;
        if(BuiltSet){
            Record.Furniture=Furniture;
            // A free assembly stores its geometry with the installed objects.
            if(Objects.ContainsByPredicate([](const auto& O){return O.Desk;})) Record.Furniture.Ready=false;
        }
    }
    SaveClock=0.;
    if(Background){
        // The immutable copy holds only gameplay data. No actor pointers, UI,
        // component creation or shared mutable world state on the worker.
        PendingSave=MakeShared<FOriginSaveJob>();
        PendingSave->Trees=ChangedTrees.Num();
        PendingSave->Objects=Objects.Num();
        PendingSave->Revisions=Edits;
        PendingSave->Result=Async(EAsyncExecution::ThreadPool,
            [Slots=Saves,Snapshot=MoveTemp(Record)]()mutable{
                Slots.Store(Snapshot);
                return MoveTemp(Slots);
            });
        GameMenu.LastSave=TEXT("正在自动保存…");
        return true;
    }
    const bool Ok=Saves.Store(Record);
    if(Ok){Edits.Reset();Revisit=true;}
    return ReportSave(Ok,ChangedTrees.Num(),Objects.Num());
}

void AOriginWalker::StartWorld(){
    IsTestSession=FParse::Param(FCommandLine::Get(),TEXT("OriginSmoke"));
    // The practice process has no world path, writer lease or save job.
    if(FParse::Param(FCommandLine::Get(),TEXT("OriginStructureLab"))){
        GameMenu.Practice=true;
        StartStructurePractice();
        return;
    }
    if(IsTestSession){
#if !UE_BUILD_SHIPPING
        FString Run;
        FGuid Id;
        if(FParse::Value(FCommandLine::Get(),TEXT("OriginWorldTest="),Run) && FGuid::ParseExact(Run,EGuidFormats::Digits,Id))
            Saves.Path=FPaths::ProjectSavedDir()/TEXT("Automation/Worlds")/Id.ToString(EGuidFormats::Digits);
#endif
        if(Saves.Path.IsEmpty()){Stream(0.,true);return;}
    }else Saves.Path=FPaths::ProjectSavedDir()/TEXT("Worlds/Main");
    WriterLease=MakeShared<FOriginWorldLease>(Saves.Path);
    const bool OtherWindow=!WriterLease->Guard.IsValid();
    OriginWorld::Record Saved;
    const bool Loaded=Saves.Read(Saved);
    ReadOnlyWorld=Saves.Protected || OtherWindow;
    if(OtherWindow){
        Saves.Protected=true;
        Say(TEXT("另一个窗口正在使用这个世界，本窗口只读"));HintTime=10.;
        GameMenu.LastSave=TEXT("另一窗口正在游玩，本次只读");
    }else if(ReadOnlyWorld){
        Say(TEXT("存档损坏或版本不兼容，已保护原文件，本次不写入"));HintTime=10.;
        GameMenu.LastSave=TEXT("只读模式，已保护原存档");
    }
    if(!Loaded){Stream(0.,true);return;}

    Clock=Saved.Clock;
    Hauling=Saved.Hauling;Transit=MoveTemp(Saved.Transit);
    Pack=MoveTemp(Saved.Pack);Forms=Saved.Forms;TableBuild=Saved.Table;
    Body.Energy=FMath::Min(Body.Capacity,Saved.Body.Energy);Body.Wait=Saved.Body.Wait;
    Body.Grime[0]=Saved.Body.Grime[0];Body.Grime[1]=Saved.Body.Grime[1];
    Masonry=MoveTemp(Saved.Clay);Soil=MoveTemp(Saved.Soil);
    Dents=MoveTemp(Saved.Dents);Quarried=MoveTemp(Saved.Quarried);ChangedTrees=MoveTemp(Saved.Trees);
    Objects=MoveTemp(Saved.Objects);
    for(const auto& Pair:Dents) MarkDent(Pair.Key);
    if(Saves.Legacy){
        // Preserve the complete old world until the first new manifest commits.
        for(const auto& Pair:ChangedTrees) MarkTree(Pair.Value);
        for(const auto& Pair:Dents) MarkRegion(OriginWorld::SampleRegion(Pair.Key));
        for(const auto& Key:Quarried) MarkRegion(OriginWorld::SampleRegion(Key));
        for(const auto& Item:Objects) if(OriginWorld::Regional(Item)) MarkRegion(OriginWorld::SiteRegion(Item.Site));
    }else{
        for(const auto& Pair:Saves.Index) Logs+=Pair.Value.Taken;
        for(auto& Pair:Saved.Updates) MergeRegion(Pair.Key,MoveTemp(Pair.Value));
    }
    Yaw=Saved.Yaw;Pitch=Saved.Pitch;
    MoveOnMap(Saved.Eye);View->SetRelativeRotation(FRotator(Pitch,Yaw,0.));
    UpdateTerrain();
    if(const auto* Prior=ChangedTrees.Find(FIntVector::ZeroValue)){
        Stems[0]=*Prior;RestoreStem(0);
        if(Stem().Landed()) BendPlants();
    }
    Stream(0.,true);
    for(int I=0;I<Stems.Num();I++){
        const auto& T=Stems[I];
        if(T.State.Cuts==5 && !T.Landed()) FocusTree=I;
    }
    for(const auto& Pair:ChangedTrees)
        if(Saves.Legacy || Pair.Key==FIntVector::ZeroValue)
            for(const auto& PieceData:Pair.Value.Pieces) if(PieceData.Taken) ++Logs;
    Station=Saved.Station;
    BuiltSet=Saved.BuiltSet;
    Furniture=MoveTemp(Saved.Furniture);
    if(TableBuild.Started()){
        const FRotator Rotation(0.,Saved.TableAngle,0.);
        Bench->SetRelativeLocationAndRotation(Station,Rotation);
        if(BuiltSet){
            const double Scale=FMath::Min(Furniture.Length/1240.,Furniture.Breadth/800.);
            Bench->SetWorldScale3D(V(Scale));
            Bench->SetRelativeLocation(Station+Up*(Furniture.Height*.1-85.*Scale));
            if(Furniture.Ready){
                Assembled->SetRelativeLocationAndRotation(Station,Rotation);
                if(DrawSet(Assembled,4,.1)) Assembled->SetVisibility(true);
                else{ReadOnlyWorld=true;GameMenu.LastSave=TEXT("工作桌恢复异常，暂时只读");}
            }
        }
    }
    AtTable=TableBuild.Ready() && (Station-MapPosition()).Size2D()<178.;
    ShowItems();UpdateClayMesh();
    const FVector Safe=SafeStart(Saved.Eye);
    MoveOnMap(Safe);
    RefreshCargo();
    if(!ReadOnlyWorld){
        GameMenu.LastSave=Saves.Recovered?TEXT("已从上一份有效存档恢复"):TEXT("已载入上次保存的世界");
        Say(Saves.Recovered?TEXT("最近存档未通过校验，已恢复上一份记录"):
            (Safe-Saved.Eye).Size2D()>1.?TEXT("原位置受阻，已移到附近的空地"):TEXT("已回到上次的世界    Esc 保存或退出"));
        HintTime=4.;
    }
    UE_LOG(LogTemp,Display,TEXT("Origin world loaded generation=%lld fallback=%d trees=%d assemblies=%d"),
        Saves.Revision,Saves.Recovered?1:0,ChangedTrees.Num(),Objects.Num());
}

void AOriginWalker::EndPlay(const EEndPlayReason::Type Reason){
    FinishSave(true);
    if(!SkipEndSave && !IsTestSession && !ReadOnlyWorld && !Saves.Path.IsEmpty() && IsValid(Bench))
        SaveWorld();
    WriterLease.Reset();
    Super::EndPlay(Reason);
}
