// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "StandingWood.h"
#include "Ground.h"
#include "ClayField.h"
#include "OriginInput.h"
#include "OriginMenu.h"
#include "Joinery.h"
#include "Satchel.h"
#include "Mating.h"
#include "MotorDesk.h"
#include "WorldRecord.h"
#include "WorkshopUI.h"
#include "Origin.generated.h"

class UProceduralMeshComponent;
class UCameraComponent;
class UPointLightComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class AOriginWalker;
struct FOriginPatchMesh;
struct FOriginWorkQueue;
struct FOriginSaveJob;
struct FOriginRegionInbox;
struct FOriginWorldLease;
UCLASS()
class AOriginMode : public AGameModeBase {
    GENERATED_BODY()
public:
    AOriginMode();
};

UCLASS()
class AOriginHUD : public AHUD {
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    void DrawOptions(AOriginWalker& Walker);
    void DrawMenu(AOriginWalker& Walker);
    void DrawDraft(AOriginWalker& Walker);
    void DrawPack(AOriginWalker& Walker);
    void DrawCargo(AOriginWalker& Walker);
    void DrawWorkshop(AOriginWalker& Walker);
    void DrawAssembly(AOriginWalker& Walker);
};

UCLASS()
class AOriginWalker : public APawn {
    GENERATED_BODY()
public:
    AOriginWalker();
    // All gameplay, tracking and persistence use absolute map coordinates.
    FVector MapPosition()const{return GetActorLocation()+SceneOrigin;}
    FVector ScenePoint(FVector Point)const{return Point-SceneOrigin;}
    void MoveOnMap(FVector Position);
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    OriginWorld::Slots Saves;
    TSharedPtr<FOriginWorldLease> WriterLease;
    TSharedPtr<FOriginSaveJob> PendingSave;
    void FinishSave(bool Wait);
    bool ReportSave(bool Ok,int Trees,int PropsCount);
    bool SaveWorld(bool Background=false);
    void StartWorld();
    void StartStructurePractice();
    void StartRollPractice();
    void StartProductionPractice();
    void StartCargoPractice();
    void StartWorkshopPractice();
    bool ReadOnlyWorld=false,SkipEndSave=false;
    double SaveClock=0.;
    bool IsTestSession=false;
    virtual void Tick(float Dt) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Origin") TObjectPtr<UOriginInput> Controls;
    static const TCHAR* ItemLabel(Grove::Item I);
    FOriginControls Intent;
    FOriginMenu GameMenu;
    FOriginOptions Options;
    bool EditOptions(double Dt);
    void UpdateCue(double Dt);
    bool StowAndHaul(int Index);
    Joinery::Draft Sketch;
    Satchel::Page Pocket;
    Mating::Studio Rig;
    MotorLab::Desk Motor;
    TArray<Mating::Installed> Objects;
    Grove::MortiseSet Furniture;
    bool PlacingSet=false,BuiltSet=false;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> IconSheet;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> PreviewTexture;
    UPROPERTY() TObjectPtr<UTexture2D> DrawingTexture;
    TArray<FOriginStem> Stems{FOriginStem{}};
    int FocusTree=0,NearbyTree=0;
    FOriginStem& Stem(){return Stems[FocusTree];}
    const FOriginStem& Stem()const{return Stems[FocusTree];}
    double CarryKg()const;
    double Pace()const;
    float Flash = 0;
    bool InReach = false;
    int Logs = 0, Nearby = -1;
    Grove::Inventory Pack;
    Grove::WorldTime Clock;
    Grove::BrickBench Forms;
    Grove::Workbench TableBuild;
    FVector Station=FVector::ZeroVector;
    bool Building=false,BenchSite=false;
    bool BenchVisible()const;
    bool FacingFrame()const;
    Grove::ClayField Masonry;
    Grove::Spot Target{},Selected{};
    Grove::Chamber* ActiveChamber();
    bool NearestClay(FVector& Result)const;
    Grove::Book Recipes;
    Grove::Terrain Soil;
    Grove::Effort Body;
    bool AtTable=false,AtKiln=false,CanWork=false,Working=false;
    bool SoilCovered(double X,double Y)const;
#if !UE_BUILD_SHIPPING
    int TestDropped(bool Snapped=false)const{
        int Count=0;
        for(const auto& D:Drops) if(!Snapped || D.Snapped) ++Count;
        return Count;
    }
    void TestStone(){
        for(auto P:Boulders) if(P.Size2D()>110. && P.Size2D()<650.){
            MoveOnMap(FVector(P.X,P.Y,164)); return;
        }
    }
    void TestLook(double Angle){Yaw=0; Pitch=Angle;}
    void TestAim(FVector TargetPoint){
        FRotator Look=(TargetPoint-MapPosition()).Rotation();
        Yaw=Look.Yaw; Pitch=Look.Pitch;
    }
#endif
    double Pass=0;
    bool Planning=false,SiteValid=false,CanDig=false;
    FVector SpotPosition(Grove::Spot Cell)const;
    bool HasClayMesh()const;
    FString Hint;
    float HintTime=0;
    using Piece=FOriginStem::Piece;
    static constexpr double CarryLimit=180,MinCutLength=40;
    int AimedLog=-1;
    double AimedDistance=0;
    double SoilOffset(FVector P) const;
private:
    friend struct FOriginWorldTrial;
    friend struct FOriginStructureTrial;
    friend class AOriginHUD;
    friend struct FOriginStack;
    friend struct FOriginTravelTrial;
    bool LoadRules();
    bool EditMenu();
    bool LeaveMode();
    bool EditWood(double Dt);
    void RefreshPreview(bool NewGeometry);
    void ShadePart();
    FVector2D CursorMotion()const;
    void PrepareCapture();
    void CaptureIcons();
    void InspectSet(bool Rebuild);
    bool DrawSet(UProceduralMeshComponent* Mesh,int Joined,double Units)const;
    void SelectPile(bool Suggest);
    void OpenAssembly(bool AddSelected);
    void InspectAssembly(bool Geometry);
    bool EditAssembly(double Dt);
    void BeginPlacement();
    void ReturnAssembly();
    void FitAssembly(double Dt);
    Mating::Installed Candidate;
    bool InFlight=false,ReleaseRisk=false;
    static constexpr double StepHeight=22.,PlayerKg=70.;
    double FootPlane=0.,Vertical=0.,FootMass=0.;
    bool Airborne=false,Walking=false;
    FVector LastWalk{},FootPoint{};
    int PlatformAt(FVector P,double MaxZ,double& SurfaceZ)const;
    void GravityWalk(FVector& P,double Seconds,bool Jump,bool Crouch);
    double SupportLevel(const Mating::Installed& Item)const;
    FString CheckSeat();
    int AimedStructure()const;
    FString StructureDetails(int Id)const;
    void ReleaseStructure(int Id,double Drop);
    bool Dismantle(int Id,bool Broken=false);
    void SeparateMember(const Mating::Installed& Old,bool Broken);
    void DropBoard(const Mating::Member& Board,FVector From,FQuat Rotation,bool Snap,double Fraction=.5,double Overload=1.);
    void Toss(OriginWorld::Loose Loose,FVector From,FQuat Rotation,FVector Kick=FVector::ZeroVector);
    void ReleaseWood(bool Left);
    void FreeTimber();
    int LooseTimberContact(FVector From,FVector Ray,double& Along)const;
    bool CutTimber(FVector From,FVector Ray);
    void SimulateDebris(double Dt);
    double DropClock=0.,KnockDelay=0.;
    int DropImpacts=0;
    friend struct FOriginDebris;
    friend struct FOriginMotionTrial;
    friend struct FOriginProductionTrial;
    friend struct FOriginWorkshopTrial;
    TArray<OriginWorld::FormingRack> Racks;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> RackMeshes;
    TSet<int> DryingRacks;
    FWorkshopPage Shop;
    bool BuildRack();
    void RemoveRack(int I);
    void DrawRack(int I);
    void AdvanceRacks();
    void OpenWorkshop();
    bool EditWorkshop();
    int RackAt(FVector P)const;
    int SupplyBox(int Slot)const;
    FWorkshopUnit InspectUnit(int Index);
    int NextOven(FVector From);
    bool RunWork(Grove::Workshop::Action Action);
    void DismantleRack();
    friend struct FOriginCargoTrial;
    friend class FOriginPanel;
    // A parked carrier is regional. The one in transit belongs only to the player.
    TArray<OriginWorld::Carrier> Cargo;
    OriginWorld::Carrier Transit;
    bool Hauling=false;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> CargoMeshes;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> MobileMesh;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> CartWheels;
    bool WholeGroup=false;
    int OpenBox=-1;
    int CargoPage[2]={};
    FVector2D CargoPointer{720.,404.};
    FString CargoNote;
    double WheelTurn=0.;
    void RefreshCargo(int Rebuild=-1);
    void PoseCargo();
    void RemoveCargo(int Index);
    void ResetCargo();
    int CargoTarget()const;
    bool CargoNear(FVector P,double Margin,int Ignore=-1)const;
    bool CargoRoom(FVector& Site,double Radius,int Ignore=-1)const;
    bool PlaceCrate(bool Left);
    bool LiftCargo(int Index);
    bool ParkCargo();
    bool MoveCargo(FVector Player,double Heading);
    bool ManageCargo();
    bool CargoWindow();
    void CargoChanged(int Index);
    FString CargoHelp()const;
    void SortDrops();
    void RemoveDrop(int Id,bool WakeAbove=false);
    void DropStep(double Dt);
    void DisplayDrop(int Id);
    int GroundTarget(const FVector* Palm=nullptr)const;
    bool CollectDrop(int Id,bool Left);
    bool LooseNear(FVector P,double Radius)const;
    TArray<OriginWorld::Loose> Drops;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> DropMeshes;
    TArray<int> MovingDrops,PendingDrops,LocalDrops;
    bool FlyingDrops=false;
    bool BreakWall(Grove::Spot Cell,int Keep);
    void ScatterClay(const std::vector<Grove::ClayField::Fallen>& Loss);
    void TrunkImpact();
    void LandingWave(int Id,double Factor);
    void GravityStep(double Seconds);
    bool RestOnSide(int Id);
    bool TableCovers(FVector P,double Margin)const;
    void ResetAssembly();
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Ghost;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Props;
    bool OpenPack(double Dt);
    void EditMotor(double Dt);
    void DisplayMotor(bool Reload);
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> MotorCase;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> MotorShaft;
    void EvaluateSet();
    void PlaceSet();
    void EndSetup(bool Keep);
    bool FitOnGround(double Dt);
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> IconCamera;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Album;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Assembled;
    void MakeOffcut(UProceduralMeshComponent* Destination,int Slot,const Grove::WoodObject& Data);
    void MakePart(UProceduralMeshComponent* Destination,int Slot,const Grove::WoodPlan& Plan,double Units,FVector Offset);
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Lens;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Sample;
    void UpdateTerrain();
    void BendPlants();
    void BuildEquipment();
    void UpdateClayMesh();
    void UpdateKiln();
    void BuildClayTools();
    void BuildBenchParts();
    void UpdateBench();
    void ToggleBench();
    bool WorkBench(double Dt);
    bool RoomForBench(FVector Site)const;
    bool BenchCovers(FVector P,double Margin)const;
    void AvoidBench(FVector& P)const;
    void WoodSound(bool FinalCut);
    void AdvanceJobs(double Dt);
    void SelectChamber();
    bool CanBuildHere(Grove::Spot Cell)const;
    bool WorkClay(double Dt);
    bool PointAtClay(Grove::Spot& Point,int* Level=nullptr)const;
    TArray<FVector> Boulders; // XY centre, Z radius
    bool Laying=false,Digging=false,WaitRelease=false;
    Grove::Spot StrokeCell{},LastClay{};
    std::set<Grove::Spot> ClayStroke;
    int StrokeHeight=0;
    void WorkGround(double Dt);
    void AnimateTools(double Dt);
    void MarkHit(FVector Where);
    void Swing(double Dt);
    int WoodContact(FVector From,FVector Ray,double& Along,FVector& Point)const;
    bool StrikeWood(FVector From,FVector Ray);
    void Say(FString Message);
    int FindWood(FVector From,double Reach,int* TreeIdOut=nullptr)const;
    bool LastTracked[2]={};
    FVector LastPoint[2]={};
    double TrackedTravel[2]={};
    double LastContact[2]={};
    bool Armed[2]={};
    double PullBack=0,HandLinger=0;
    double SplitReach=0.;
    FVector StrokeBase=FVector::ZeroVector,StrokeAxis=FVector::ZeroVector;
    FVector Patch=FVector::ZeroVector;
    int WorkSide=0;
    bool WorkWithShovel=false;
    double CrumbAge=1;
    FVector CrumbOrigin=FVector::ZeroVector;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Earth;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> WorkingClay;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Spade;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> LeftPalm;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> RightPalm;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Crumbs;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Furnace;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> ClayCursor;
    UPROPERTY() TObjectPtr<UPointLightComponent> Firelight;
    TArray<FVector> OriginalLeaves;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Bench;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> HeldLeft;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> HeldRight;
    void Inventory();
    void ShowItems();
    struct PatchData {
        TArray<int> Slots;
        UProceduralMeshComponent* Mesh=nullptr;
        bool Reduced=false;
    };
    TMap<FIntPoint,PatchData> Tiles;
    TSharedPtr<FOriginRegionInbox> Inbox;
    TSet<FIntPoint> Resident,MissingRegions;
    TMap<FIntPoint,uint64> Edits;
    uint64 EditSerial=0;
    int Prefetched=0;
    bool Revisit=false;
    void MarkRegion(FIntPoint Key);
    void MarkTree(const FOriginStem& TreeState);
    void MergeRegion(FIntPoint Key,OriginWorld::Area&& Region);
    void CaptureRegions(OriginWorld::Record& Snapshot);
    void AcceptRegions(const TMap<FIntPoint,uint64>& Revisions);
    void UpdateRegions(FIntPoint Cell,bool Force);
    void RetireRegions(FIntPoint Cell);
    void LoadSurroundings(FIntPoint Cell);
    bool BlockedRegion(FVector Position)const;
#if WITH_EDITOR
    bool TrialRegionQueued(FIntPoint Key)const;
#endif
    TMap<FIntVector,FOriginStem> ChangedTrees;
    TMap<FIntPoint,float> Dents;
    TSet<FIntPoint> AffectedCells;
    void MarkDent(FIntPoint Key);
    double NextMemoryCheck=0.;
    bool Conserve=false,Critical=false,Modest=false,Reduced=false;
    void DeviceSample(uint64 TotalMiB,uint64 FreeMiB,int Cores);
    void UpdateBudget(double Dt,bool Force);
    int SpareLimit()const{return Critical?4:Reduced?10:24;}
    TSet<FIntPoint> Quarried;
    bool DigOut(FVector Where,bool Apply);
    bool WallNear(FVector Where,double Radius)const;
    Grove::Spot VisibleClayCentre{INT_MAX,INT_MAX};
    std::vector<Grove::Spot> ActiveOvens;
    TArray<int> FreeStems;
    TArray<FIntPoint> LoadQueue;
    FIntPoint StreamCentre=FIntPoint(INT_MAX,INT_MAX);
    int RadiusTiles=4;
    double LastStreamTime=0.,FastSeconds=0.,SlowSeconds=0.;
    void Stream(double Dt,bool Force=false);
    void EnsureGround(FVector Next);
    void SortStructures();
    void DrawStructure();
    TArray<int> LocalProps,PendingProps;
    TSharedPtr<FOriginWorkQueue> Workers;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> SpareMeshes;
    uint32 LandEpoch=0;
    int CommittedJobs=0;
    TUniquePtr<FOriginPatchMesh> TileInput(FIntPoint Cell)const;
    void AddTile(FIntPoint Cell,FOriginPatchMesh* Ready);
    void DropTile(FIntPoint Cell);
    void DrawTile(FIntPoint Cell);
    void ClearTiles();
    void DentGround();
    bool LevelOut(FVector Where,bool SpadeInHand,bool Apply);
    void RefreshEdge(FVector Centre,double R);
    double GroundSample(int X,int Y)const;
    void PullChanges();
    void RestoreStem(int Index);
    bool CanFall(const FOriginStem& S,double Direction)const;
    void StandPose(int Index);
    static constexpr double TravelLimit=8000000.;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Crowns;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Roots;
    UProceduralMeshComponent* StandMesh();
    void ResetStand();
    void RevealStem(int Index);
    void UpdateFall();
    void SelectStem(FVector From,FVector Ray);
    void HitStem(FVector From,FVector Ray);
    bool TreeNear(FVector P,double Padding)const;
    void WalkAround(FVector& P,FVector From)const;
    bool SafeFeet(FVector P,double TopLimit=-1.e12)const;
    FVector SafeStart(FVector P)const;
    int ContactOn(const FOriginStem& TargetStem,FVector From,FVector Ray,double& Along,FVector& Point)const;
    void Footfall(FVector P,double Distance);
    double StepTravel=0.;
    int StepIndex=0;
    double HitAzimuth=0.;
    void SwingSound();
    void BuildLogs();
    UPROPERTY() TObjectPtr<USceneComponent> MapLayer;
    FVector SceneOrigin=FVector::ZeroVector;
    FVector ClayPivot=FVector::ZeroVector;
    FVector EyesOnMap()const;
    int AnchorChanges=0;
    UPROPERTY() TObjectPtr<UCameraComponent> View;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Axe;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Tree;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Stump;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Forest;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Chips;
    double Yaw = 0, Pitch = -28, BurstAge = 1;
    FVector Impact = FVector::ZeroVector;
    void BuildTree();
};
