// SPDX-License-Identifier: MPL-2.0
#pragma once
#if !UE_BUILD_SHIPPING
#include "StructureSamples.h"
struct FOriginStructureTrial : FOriginStructureSamples {
    template<class Verify>
    static void Mechanics(AOriginWalker& W,Verify Test){
        using namespace Mating;
        auto Table=Stand(0.);
        Weight Central{1,10.,V(0.,0.,80.)},End{1,10.,V(220.,0.,80.)};
        auto& B=Table.Model;
        const double EdgeLimit=B.Limit(End);
        Test(B.Press(Central).Safe() && B.Press(End).Fault==Risk::Tipping &&
            FMath::Abs(EdgeLimit-B.Kg*80./140.)<.01 && B.Limit(Central)>40.,TEXT("eccentric vs centered load threshold"));
        auto Gap=Pair(120,110,80);
        Gap.Model.Parts[1].Position.Z+=.2;Gap.Model.Measure();
        Test(Gap.Model.EmptyLoad.Fault==Risk::Detached && !Gap.Model.Stable,TEXT("air gap cannot transfer stress"));
        auto Weak=Pair(20,20,30);
        Test(Weak.Model.Press({1,60.,V(0,0,45)}).Fault==Risk::Joint &&
            Pair(80,80,30).Model.Press({1,60.,V(0,0,45)}).Safe(),TEXT("joint cross-section capacity"));
        auto Pin=Pair(220,220,20);
        Pin.Model.Parts[1]=Slab(900,12,12,V(0,0,460.),0);
        Pin.Model.Parts[1].Rotation=FQuat(V::RightVector,-UE_DOUBLE_PI*.5);
        Pin.Model.Measure();
        Test(Pin.Model.Press({1,24.,V(0,0,910)}).Fault==Risk::Column,TEXT("slender support buckles"));
        TArray<Bearing> Patches;
        auto Beam=Pair(800,200,30,V(7998000.,-7998000.,20.));
        auto Pier=Pair(140,200,100,Beam.Site+V(-28.,0.,-20.));
        Contact(Beam,Pier,0,Patches);
        Test(Beam.Model.Test(Patches,{}).Fault==Risk::Tipping,TEXT("one pier tips far bridge"));
        Pier.Site.X+=56.;Contact(Beam,Pier,1,Patches);
        TArray<double> Reactions;
        auto Bridge=Beam.Model.Test(Patches,{{1,25.,V(160.,0.,45.)}},&Reactions);
        double Total=0.,Right=0.;FVector2D Moment{};
        for(int I=0;I<Patches.Num();++I){
            Total+=Reactions[I];Moment+=Patches[I].Point*Reactions[I];
            if(Patches[I].Base==1) Right+=Reactions[I];
        }
        Test(Bridge.Safe() && FMath::Abs(Total-Bridge.Mass)<1.e-6 && Right>Total*.5 &&
            (Moment-FVector2D(4000.,0.)).Size()<1.e-5,TEXT("two supports conserve forces and moments at 80 km"));
        auto Thin=Pair(800,200,4,Beam.Site);
        const auto Bent=Thin.Model.Test(Patches,{{1,25.,V(0.,0.,6.)}});
        Test(Bent.Fault==Risk::Bending && Beam.Model.Test(Patches,{{1,25.,V(0.,0.,45.)}}).Safe(),
            TEXT("thin beam bends while thick beam spans both piers"));
        double Error=0.;
        for(int Hz:{15,30,60,120}){
            Flight Drop;double Z=100.;
            for(int N=0;N<Hz/5;++N) Drop.Fall(Z,1./Hz);
            Error=FMath::Max(Error,FMath::Abs(Z-80.3867));
            Test(!Drop.Fall(Z,.25) && Drop.Fall(Z,.002) && Z==0.,TEXT("one metre impact at 0.452 s"));
        }
        Test(Error<1.e-8,TEXT("frame rate independent gravitational flight"));
        // A real lower joint fails under an upper load even when both
        // assemblies would be stable in isolation.
        Body Base=Pair(10,10,30,V(85.,292.,0.));
        Base.Model.Parts[1]=Slab(300,300,20,V(0.,0.,25.),0);
        Base.Model.Measure();
        W.Objects.Add(Base);W.SortStructures();
        W.Candidate=Pair(290,290,140,V(85.,292.,5.));
        const auto Why=W.CheckSeat();
        Test(Base.Model.Stable && W.Candidate.Model.Stable && Why.Contains(TEXT("下层")) && W.ReleaseRisk,
             TEXT("loads propagate to lower joint before placement"));
        W.Objects.Add(W.Candidate);W.Candidate={};W.SortStructures();
        W.ReleaseStructure(1,20.);
        W.GravityStep(1.);W.GravityStep(1.);
        Test(!W.InFlight && W.Objects.Num()==1 && W.Objects[0].Site.Z==0. && W.Drops.Num()==2 && !W.Pack.Bag[Grove::Part],
            TEXT("overload opens weak connection and upper part falls"));
        W.ResetAssembly();W.Pack={};
        auto Lean=Stand(160.);
        Lean.Site=V(85.,292.,0.);
        W.Objects.Add(Lean);W.SortStructures();W.ReleaseStructure(0,0.);
        W.GravityStep(.05);
        Test(W.InFlight && W.Objects[0].Motion.Angle>0. && W.Objects[0].Motion.Omega>0.,TEXT("rotational acceleration at unsupported edge"));
        W.GravityStep(3.);
        Test(!W.InFlight && W.Objects.Num()==1 && W.Objects[0].Model.Stable && W.Pack.Bag[Grove::Part]==0 &&
            W.Objects[0].Model.Parts[0].Dir(V::UpVector).Z<.999,TEXT("tip settles on a new footprint with pieces intact"));
        W.ResetAssembly();W.Pack={};
        auto Landing=Pair(360,260,100,V(85.,292.,0.));
        W.Objects.Add(Landing);W.SortStructures();
        V Feet(85.,292.,0.);W.FootPlane=0.;W.Vertical=0.;W.Airborne=false;
        W.GravityWalk(Feet,.016,false,false);
        Test(W.FootPlane==20. && W.FootMass>=70. && !W.InFlight && Feet.Z==184.,TEXT("player stands and loads top"));
        Test(W.SafeStart(Feet).Equals(Feet,.01),TEXT("safe reload at deck height"));
        Feet.X+=42.;W.GravityWalk(Feet,.1,false,false);
        Test(W.Airborne && FMath::Abs(W.FootPlane-15.096675)<.001 && W.FootMass==0.,TEXT("walk off deck starts ballistic fall"));
        W.GravityWalk(Feet,.15,false,false);
        Test(!W.Airborne && W.FootPlane==0.,TEXT("terrain stops player"));
        W.GravityWalk(Feet,.1,true,false);
        Test(W.Airborne && FMath::Abs(W.FootPlane-27.096675)<.001,TEXT("jump follows gravity"));
        W.GravityWalk(Feet,.25,false,false);W.GravityWalk(Feet,.25,false,false);W.GravityWalk(Feet,.1,false,false);
        Test(!W.Airborne && W.FootPlane==0.,TEXT("jump lands on terrain"));
        W.ResetAssembly();
        W.Objects.Add(Pair(25,25,40,V(85.,292.,0.)));W.SortStructures();
        Feet.X=85.;W.GravityWalk(Feet,.01,false,false);
        Test(!W.InFlight && W.FootMass>=70.,TEXT("light pack supported"));
        W.Pack.Bag[Grove::Clay]=1;
        W.GravityWalk(Feet,.01,false,false);
        Test(W.InFlight,TEXT("heavy pack changes joint outcome"));
        W.GravityStep(.45);
        Test(W.Objects.IsEmpty() && W.Drops.Num()==2 && !W.Pack.Bag[Grove::Part],TEXT("underfoot failure leaves two pieces"));
        W.ResetAssembly();W.Pack={};W.FootPlane=0.;W.Vertical=0.;W.Airborne=false;
        // The same structure holds a stationary player yet fails on touchdown.
        const V Centre(85.,292.,0.);
        W.Objects.Add(Pair(25,25,40,Centre));W.SortStructures();
        Feet=Centre;W.GravityWalk(Feet,.016,false,false);
        Test(!W.InFlight && W.FootMass>=70.,TEXT("impact fixture safe at rest"));
        W.GravityWalk(Feet,.1,true,false);
        for(int I=0;I<6;I++) W.GravityWalk(Feet,.1,false,false);
        Test(W.InFlight && !W.Airborne,TEXT("jump impulse opens otherwise sound joint"));
        W.GravityStep(.02);W.DropStep(1.);
        Test(W.Objects.IsEmpty() && W.Drops.Num()==2 && !W.Drops[0].Snapped && !W.Drops[1].Snapped &&
            !W.Pack.Bag[Grove::Part],TEXT("joint separation leaves both profiles intact on soil"));
        W.ResetAssembly();W.FootPlane=0.;
        for(double Height:{20.,40.}){
            auto Lower=Pair(12,12,30,Centre);
            Lower.Model.Parts[1]=Slab(230,230,20,V(0.,0.,25.),0);Lower.Model.Measure();
            W.Objects.Add(Lower);W.Objects.Add(Pair(200,200,140,Centre+V(0.,0.,5.)));W.SortStructures();
            W.ReleaseStructure(1,Height);W.GravityStep(.5);
            for(int I=0;I<6 && W.InFlight;I++) W.GravityStep(.5);
            Test(!W.InFlight && (Height==20.?(W.Objects.Num()==2 && W.Drops.IsEmpty()):
                (W.Objects.Num()==1 && W.Drops.Num()==2 && W.Objects[0].Site.Z==0.)),TEXT("guided placement and accidental fall differ"));
            W.ResetAssembly();
        }
        W.Objects.Add(Pair(140,200,100,Centre+V(-28.,0.,0.)));
        W.Objects.Add(Pair(140,200,100,Centre+V(28.,0.,0.)));
        W.Objects.Add(Pair(800,200,4,Centre+V(0.,0.,20.)));W.SortStructures();
        Feet=Centre;W.GravityWalk(Feet,.016,false,false);
        Test(W.InFlight && W.Objects[2].Motion.Failure.Fault==Risk::Bending,TEXT("real tread overload on two piers starts beam fracture"));
        while(!W.PendingProps.IsEmpty()) W.DrawStructure();
        W.GravityStep(.022);
        const auto* Torn=W.Props.Num()==3 && W.Props[2]?W.Props[2]->GetProcMeshSection(1):nullptr;
        Test(Torn && Torn->ProcIndexBuffer.Num()>0 && W.InFlight && W.Drops.IsEmpty(),TEXT("fibre cracks grow on the loaded beam before separation"));
        W.GravityStep(.3);W.DropStep(1.);
        Test(W.Drops.Num()==3 && W.Drops[0].Snapped && W.Drops[1].Snapped && W.Objects.Num()==2 &&
            !W.InFlight && !W.Pack.Bag[Grove::Part],TEXT("broken span leaves two independent piers and three drops"));
        W.ResetAssembly();W.FootPlane=0.;
        auto Frame=Pair(200,200,20,Centre);
        Frame.Model.Parts.Add(Slab(800,140,20,V(0,0,40.),1));
        Frame.Model.Parts.Add(Slab(100,100,20,V(0,0,60.),2));
        Frame.Model.Measure();
        Frame.Motion.Failure.Fault=Risk::Bending;Frame.Motion.Failure.Weak=2;Frame.Motion.Failure.Fracture=.65;
        W.Objects.Add(Frame);W.SortStructures();
        Test(W.Dismantle(0,true) && W.Objects.Num()==1 && W.Objects[0].Model.Parts.Num()==2 &&
             W.Objects[0].Model.Stable && W.Drops.Num()==3 && !W.Pack.Bag[Grove::Part],TEXT("only failed member splits and attached base survives"));
        if(W.Drops.Num()==3){
            const auto& A=W.Drops[0];const auto& C=W.Drops[1];
            Test(A.Snapped && C.Snapped && !W.Drops[2].Snapped && A.Plan.Base.W>C.Plan.Base.W &&
                Grove::WoodObject::AreaTwice(A.Plan.Base)+Grove::WoodObject::AreaTwice(C.Plan.Base)==2*800*140,
                TEXT("asymmetric fracture conserves both sides of the seam"));
            W.DropStep(.01);Test(W.FlyingDrops && !W.CollectDrop(0,false),TEXT("cannot pocket midflight"));
            W.DropStep(1.);
            Test(!W.FlyingDrops && W.DropMeshes[0] && W.DropMeshes[0]->GetRelativeLocation().Equals(A.Site,.001) &&
                 A.Site.Z>=W.SoilOffset(A.Site)+A.Half().Z,TEXT("debris mesh rests above terrain"));
        }
        W.ResetAssembly();
        const Grove::Spot Cell{4,12},Next{5,12};
        W.Masonry.Columns[Cell]=5;
        auto Lost=W.Masonry.CheckBraces(Cell);
        Test(Lost.size()==3 && W.Masonry.Height(Cell)==2,TEXT("unbraced lifts slump"));
        W.Masonry.Columns[Cell]=4;W.Masonry.Columns[Next]=6;
        Test(W.BreakWall(Cell,0) && W.Masonry.Height(Next)==2 && W.Drops.Num()==8 && !W.Pack.Bag[Grove::Clay],
            TEXT("loss of neighbour cascades without awarding clay"));
        W.DropStep(1.);
        Test(W.CollectDrop(0,false) && W.Pack.Right==Grove::Clay && !W.Pack.Bag[Grove::Clay] &&
            W.Drops.Num()==7,TEXT("one clod per hand pickup"));
        W.ResetAssembly();W.Pack={};W.Masonry={};
        for(int X=-1;X<=1;++X) for(int Y=-1;Y<=1;++Y) if(X || Y) W.Masonry.Columns[{Cell.X+X,Cell.Y+Y}]=2;
        W.Masonry.Rebuild();
        W.Masonry.Chambers.at(Cell).Oven.Load=Grove::Log;
        Test(!W.BreakWall(Next,0) && W.Masonry.Height(Next)==2 && W.Drops.IsEmpty() &&
            W.Masonry.Chambers.at(Cell).Oven.Load==Grove::Log,TEXT("occupied kiln rim protected"));
        W.Masonry={};W.Masonry.Columns[Cell]=1;
        Feet=W.SpotPosition(Cell);W.FootPlane=Feet.Z;
        W.GravityWalk(Feet,.01,false,false);Test(W.FootPlane==14.,TEXT("low course supports ordinary step"));
        W.GravityWalk(Feet,.1,true,false);
        for(int I=0;I<8;I++) W.GravityWalk(Feet,.1,false,false);
        Test(W.Masonry.Columns.empty() && W.Drops.Num()==1 && !W.Airborne && W.FootPlane==0.,TEXT("landing crushes mud then reaches ground"));
        W.ResetAssembly();
        const V Trunk=W.Stem().Base+W.Stem().Along()*160.;
        const auto Struck=Grove::ClayField::Snap(Trunk.X,Trunk.Y);
        W.Masonry.Columns[Struck]=3;W.Masonry.Columns[{Struck.X,Struck.Y+80}]=2;
        W.TrunkImpact();
        Test(W.Masonry.Columns.size()==1 && W.Drops.Num()==3,TEXT("falling trunk strikes only swept wall"));
        W.ResetAssembly();W.Masonry={};W.UpdateClayMesh();
        UE_LOG(LogTemp,Display,TEXT("World structure edgeKg=%.3f centralKg=%.2f bridgeKg=%.3f rightKg=%.3f dropErrorCm=%.10f"),
            EdgeLimit,B.Limit(Central),Total,Right,Error);
    }
    template<class Driver,class Send,class Capture,class Verify>
    static bool Run(AOriginWalker& W,Send Key,Capture Shot,Verify Test,int N,double& Wait,bool Read,bool Reload){
        const V Home(-8.,292.,164.);
        auto& D=W.Rig;
        auto& Items=W.Objects;
        auto Supply=[&](const Body& B){
            D={};static_cast<Mating::Build&>(D)=B.Model;
            for(const auto& Member:B.Model.Parts){
                const auto& Plan=Member.Data->Plan;
                W.Pack.Store(Grove::Part,{{Plan.Base.W,Plan.Base.H,Plan.Thickness},Plan});
            }
            D.ResetView();
        };
        if(FParse::Param(FCommandLine::Get(),TEXT("StructureCheck"))){
            if(!N){
                Test(W.Drops.Num()==4 && W.Pack.Bag[Grove::Part]==1 && W.Pack.Lumber[Grove::Part].size()==1 &&
                     W.Pack.Lumber[Grove::Part][0].Plan.Base.W<300 && W.Pack.Bare(),TEXT("picked shard stays picked after restart"));
                Driver::Goto(W,V(-120.,0.,164.));W.TestLook(-28.);
                const Grove::Spot Ring{9,0};
                for(int X=-1;X<=1;X++) for(int Y=-1;Y<=1;Y++) if(X || Y)
                    W.Masonry.Columns[{Ring.X+X,Ring.Y+Y}]=2;
                W.Masonry.Rebuild();W.Masonry.Chambers.at(Ring).Oven.Limited=true;
                Test(!W.CanFall(W.Stems[0],UE_DOUBLE_PI),TEXT("tree steers clear of sealed kiln"));
                W.Masonry={};W.Masonry.Columns[Ring]=3;W.Masonry.Rebuild();W.UpdateClayMesh();
                Test(W.CanFall(W.Stems[0],UE_DOUBLE_PI),TEXT("ordinary mud stays in real fall path"));
                Key(EKeys::One,true);Wait=.3;
            }else if(N==1) Key(EKeys::One,false);
            else if(N<=11){
                const bool Hit=N%2==0;
                Key(EKeys::LeftMouseButton,Hit);
                Wait=Hit?.16:N==11?2.8:.55;
            }else{
                Test(W.Stems[0].Landed() && W.Masonry.Height({9,0})==0 && W.Drops.Num()==7 &&
                    !W.FlyingDrops && !W.Pack.Bag[Grove::Clay],TEXT("five axe strikes fell the tree, flatten wall and scatter three clods"));
                bool Clear=true;
                for(const auto& Drop:W.Drops) if(Drop.Mud && W.FindWood(Drop.Site,36.)>=0) Clear=false;
                Test(Clear,TEXT("clods land clear of fallen trunk"));
                return true;
            }
            return false;
        }
        if(Reload){
            if(N==0){
                Test(Items.Num()==1 && Items[0].Model.Stable && Items[0].Site.Z==0. &&
                    !W.Pack.Bag[Grove::Part] && W.Drops.Num()==5 && !W.InFlight && !W.FlyingDrops,TEXT("settled upper course and all drops persisted"));
                Driver::Goto(W,V(75000.,-1440.,164.));
                Test(W.Drops.IsEmpty(),TEXT("distant debris retired"));
                Driver::Goto(W,Home);W.SortStructures();W.DropStep(1.);W.DropStep(1.);
                int Shards=0,Boards=0,Clods=0;V At;
                for(auto& Drop:W.Drops){
                    if(Drop.Mud) ++Clods;
                    else if(Drop.Snapped){++Shards;At=Drop.Site;}
                    else if(Drop.Plan.Base.W==360) ++Boards;
                }
                Test(Shards==2 && Boards==2 && Clods==1,TEXT("region return restores broken and intact geometry once"));
                if(!Shards) return true;
                W.Pack.Stow(W.Pack.Left);W.ShowItems();
                Driver::Goto(W,At+V(0.,-98.,0.));W.TestAim(At);Wait=.38;
            }else if(N==1){
                int Hit=W.GroundTarget();
                Test(Hit>=0 && W.Drops[Hit].Snapped,TEXT("ray finds loose shard"));
                Shot(TEXT("GroundPick.png"));Key(EKeys::Q,true);
            }else if(N==2){
                Key(EKeys::Q,false);
                Test(W.Pack.Left==Grove::Part && W.Drops.Num()==4 && !W.Pack.Bag[Grove::Part],TEXT("Q retrieves into hand only"));
                Key(EKeys::E,true);
            }else{
                Key(EKeys::E,false);
                Test(W.Pack.Bare() && W.Pack.Bag[Grove::Part]==1 && W.SaveWorld(),TEXT("E stows recovered shard explicitly"));
                return true;
            }
            return false;
        }
        if(Read){
            if(N==0){
                Test(Items.Num()==2 && W.Pack.Bag[Grove::Part]==0 && !W.InFlight,TEXT("stack preserved across restart"));
                if(Items.Num()!=2) return true;
                const int Base=Items[0].Site.Z<Items[1].Site.Z?0:1;
                Test(FMath::Abs(Items[1-Base].Site.Z-20.)<.001 && W.StructureDetails(Base).Contains(TEXT("上方 3.0")),TEXT("recomputed upper load after streaming"));
                W.TestAim(Items[Base].Site+V(-18.,0.,7.));
                Key(EKeys::Tab,true);Wait=.24;
            }else if(N==1){
                int I=W.AimedStructure();
                Test(I>=0 && Items[I].Site.Z==0.,TEXT("aim selects lower member"));Shot(TEXT("StructureStack.png"));
            }else if(N==2){
                Key(EKeys::Tab,false);Key(EKeys::LeftShift,true);Key(EKeys::G,true);
                Wait=.001;
            }else{
                Key(EKeys::LeftShift,false);Key(EKeys::G,false);
                Test(Items.Num()==1 && W.Drops.Num()==5 && !W.Pack.Bag[Grove::Part] && W.InFlight,TEXT("remove lower support with shift G"));
                if(Items.Num()!=1) return true;
                W.GravityStep(.1);
                Test(Items[0].Site.Z>0. && Items[0].Site.Z<20. && W.Props[0] &&
                    FMath::Abs(W.Props[0]->GetRelativeLocation().Z-Items[0].Site.Z)<.002,TEXT("moving mesh follows physical descent"));
                Test(W.SaveWorld() && !W.InFlight && Items[0].Site.Z==0.,TEXT("save during fall resolves collision"));
                return true;
            }
            return false;
        }
        if(N==0){
            Driver::Goto(W,Home);W.TestLook(-48);
            Mechanics(W,Test);
            Supply(Stand(0.));W.OpenAssembly(false);
            D.Pointer=Mating::LoadButton.Mid();Key(EKeys::LeftMouseButton,true);
        }else if(N==1){
            Key(EKeys::LeftMouseButton,false);Test(D.ShowLoad,TEXT("load tools visible"));
        }else if(N==2){
            D.Pointer=D.Project(V(196.,0.,80.));Key(EKeys::LeftMouseButton,true);
        }else if(N==3){
            Key(EKeys::LeftMouseButton,false);
            Test(D.Probe.Piece==1 && D.Probe.Kg==10. && D.Reading.Fault==Mating::Risk::Tipping,TEXT("mouse click near edge predicts tipping"));
            Shot(TEXT("StructureEdge.png"));
        }else if(N==4){
            D.Pointer=D.Project(V(0.,0.,80.));Key(EKeys::LeftMouseButton,true);
        }else if(N==5){
            Key(EKeys::LeftMouseButton,false);
            Test(D.Reading.Safe() && D.Probe.Kg==10. && D.Capacity>10.,TEXT("move weight to center restores stability"));
            Shot(TEXT("StructureCenter.png"));
        }else if(N==6){
            D.Pointer=Mating::Increase.Mid();Key(EKeys::LeftMouseButton,true);
        }else if(N==7){
            Key(EKeys::LeftMouseButton,false);Test(D.Probe.Kg==15. && W.Pack.Bag[Grove::Part]==2,TEXT("test load costs nothing"));
        }else if(N==8){
            W.ResetAssembly();W.Pack={};Supply(Stand(160.));W.BeginPlacement();
            Test(!W.BenchSite && W.ReleaseRisk,TEXT("unstable preview warns before spending"));
            Key(EKeys::LeftMouseButton,true);Wait=.8;
        }else if(N==9){
            Key(EKeys::LeftMouseButton,false);
            Test(Items.IsEmpty() && W.Pack.Bag[Grove::Part]==2,TEXT("unsafe normal release costs nothing"));
        }else if(N==10){
            Key(EKeys::LeftShift,true);Key(EKeys::LeftMouseButton,true);Wait=2.3;
        }else if(N==11){
            Key(EKeys::LeftMouseButton,false);Key(EKeys::LeftShift,false);
            Test(!W.InFlight && Items.Num()==1 && Items[0].Model.Stable && W.Pack.Bag[Grove::Part]==0,
                TEXT("deliberate shift release tips then settles"));
            Shot(TEXT("StructureTipped.png"));
        }else if(N==12){
            W.ResetAssembly();W.Pack={};Supply(Pair(360,260,100));W.BeginPlacement();
            Test(W.BenchSite,TEXT("foundation preview"));
            Key(EKeys::LeftMouseButton,true);Wait=1.12;
        }else if(N==13){
            Key(EKeys::LeftMouseButton,false);
            Test(Items.Num()==1 && !W.InFlight && W.Pack.Bag[Grove::Part]==0,TEXT("first course grounded"));
        }else if(N==14){
            Supply(Pair(220,160,70));W.BeginPlacement();
            Test(W.BenchSite && FMath::Abs(W.Candidate.Site.Z-20.)<.001,TEXT("second course seats on top surface"));
            Key(EKeys::LeftMouseButton,true);Wait=1.12;
        }else{
            Key(EKeys::LeftMouseButton,false);
            W.DropBoard(Slab(300,120,25,V::ZeroVector),V(85.,-292.,50.),FQuat::Identity,true,.55);
            W.Masonry.Columns[{10,-12}]=1;W.BreakWall({10,-12},0);
            Test(W.FlyingDrops && W.Drops.Num()==3,TEXT("mixed debris in flight before save"));
            Test(Items.Num()==2 && W.Pack.Bag[Grove::Part]==0 && !W.InFlight && W.SaveWorld() && !W.FlyingDrops,TEXT("stack committed exactly once"));
            return true;
        }
        return false;
    }
};
#endif
