// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Camera/CameraComponent.h"
#include "StructureSamples.h"

void AOriginWalker::StartStructurePractice(){
    using SampleSet=FOriginStructureSamples;
    // This argument is handled before any world path is selected.
    check(GameMenu.Practice && Saves.Path.IsEmpty() && !WriterLease);
    if(FParse::Param(FCommandLine::Get(),TEXT("OriginWorkshopLab"))){StartWorkshopPractice();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("OriginCargoLab"))){StartCargoPractice();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("OriginProductionLab"))){StartProductionPractice();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("OriginRollLab"))){StartRollPractice();return;}
    const FVector Home=GroveArt::BenchClearing;
    MoveOnMap(Home+FVector(-158.,0.,164.));
    Yaw=0.;Pitch=-42.;View->SetRelativeRotation(FRotator(Pitch,Yaw,0.));
    Stream(0.,true);
    Objects.Add(SampleSet::Pair(720,260,75,Home+FVector(0.,-53.,0.)));
    Objects.Add(SampleSet::Pair(720,260,75,Home+FVector(0.,53.,0.)));
    Objects.Add(SampleSet::Pair(720,1440,35,Home+FVector(0.,0.,15.)));
    for(int X=2;X<=5;++X) Masonry.Columns[{X,17}]=4;
    Masonry.Columns[{3,17}]=7;
    Masonry.Rebuild();UpdateClayMesh();
    SortStructures();
    for(int I=0;I<3;++I) DrawStructure();
    static_cast<Mating::Build&>(Rig)=SampleSet::Stand(0.).Model;
    for(const auto& M:Rig.Parts){
        const auto& P=M.Data->Plan;
        Pack.Store(Grove::Part,{{P.Base.W,P.Base.H,P.Thickness},P});
    }
    Pack.Stow(Pack.Left);ShowItems();
    Rig.ResetView();Rig.ShowLoad=true;
    Rig.TestPoint(1,FVector(0.,0.,80.),10.);
    Rig.Say(TEXT("承重练习    点长板两端移动 10 kg 试重    按两次 Esc 去试走木桥"));
    Rig.Time=14.;
    OpenAssembly(false);
    GameMenu.LastSave=TEXT("练习场退出后重置，正常世界独立保存");
    Say(TEXT("桥墩 Shift + G 拆除    右侧泥墙 K 后按 Shift + 右键敲底层    空手 Q / E 捡回"));
    HintTime=8.;
}

void AOriginWalker::StartRollPractice(){
    // Actual editable terrain samples. The apron below the slope has a
    // second log and a low mud stop, all isolated from the main save.
    using Surface=Grove::Terrain;
    for(int Y=0;Y<Surface::Width;++Y){
        const double Side=FMath::Clamp((180.-FMath::Abs(Surface::World(Y)-292.))/70.,0.,1.);
        if(!Side) continue;
        for(int X=0;X<Surface::Width;++X){
            const double P=Surface::World(X)+48.;
            const double Z=FMath::Clamp(48.-.28*P,0.,78.)*FMath::Clamp((P+262.)/132.,0.,1.);
            if(Z>0.) Soil.Set(X,Y,Z*Side);
        }
    }
    UpdateTerrain();BendPlants();
    const FVector P(-138.,292.,0.);
    MoveOnMap(P+FVector::UpVector*(164.+SoilOffset(P)));
    Yaw=0.;Pitch=-38.;View->SetRelativeRotation(FRotator(Pitch,Yaw,0.));
    Stream(0.,true);
    for(int Y=9;Y<=15;++Y) Masonry.Columns[{9,Y}]=2;
    Masonry.Rebuild();UpdateClayMesh();
    OriginWorld::Loose Log;
    Log.Length=780;Log.Diameter=Log.Tip=200;
    Log.Site=FVector(151.,292.,10.025);Log.Yaw=UE_DOUBLE_PI*.5;
    Drops.Add(Log);MarkRegion(OriginWorld::SiteRegion(Log.Site));
    SortDrops();
    Pack.Stow(Pack.Left);
    Pack.Right=Grove::Log;Pack.InHand(Pack.Right)={{840,220,220,true},{}};
    auto Board=FOriginStructureSamples::Slab(760,160,35,FVector::ZeroVector);
    Pack.Left=Grove::Part;Pack.InHand(Pack.Left)={{760,160,35},Board.Data->Plan};
    ShowItems();
    GameMenu.LastSave=TEXT("滚木练习场退出后重置，正常世界独立保存");
    Say(TEXT("按 X 放下右手圆木    再按 Shift + X 放下左手板材    对比滚动距离"));
    HintTime=12.;
}

// A disposable production lesson. Set up normal stock, table and clay
// columns so all work and resource changes go through the live game rules.
void AOriginWalker::StartProductionPractice(){
    using namespace Grove;
    Clock.Seconds=120.;
    TableBuild.Progress=Workbench::Stage::Finished;
    Station=GroveArt::BenchClearing;
    Bench->SetRelativeLocationAndRotation(Station,FRotator::ZeroRotator);
    Pack.Stow(Pack.Left);
    Pack.Bag[BrickMold]=1;Pack.Bag[Slat]=2;Pack.Bag[Clay]=4;
    Pack.Bag[Charcoal]=1;Pack.Bag[Dry]=1;
    Pack.Store(Log,WoodObject{StockSize::FromLog(85.,10.),{}});
    Pack.Store(Log,WoodObject{StockSize::FromLog(90.,12.),{}});
    Forms.Press(Recipes,Pack);Forms.Press(Recipes,Pack);
    for(int X=3;X<=5;X++) for(int Y=6;Y<=8;Y++)
        if(X!=4 || Y!=7) Masonry.Columns[{X,Y}]=2;
    Masonry.Rebuild();
    MoveOnMap(FVector(-48.,258.,164.));
    Yaw=0.;Pitch=-33.;View->SetRelativeRotation(FRotator(Pitch,Yaw,0.));
    Stream(0.,true);UpdateClayMesh();ShowItems();
    GameMenu.LastSave=TEXT("生产练习场退出后重置，正常世界独立保存");
    Say(TEXT("雨中晾坯已暂停    朝工作桌按 V 搭棚    按住 Tab 查看进度"));
    HintTime=11.;
}
