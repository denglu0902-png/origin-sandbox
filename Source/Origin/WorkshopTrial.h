// SPDX-License-Identifier: MPL-2.0
#pragma once
#if !UE_BUILD_SHIPPING
struct FOriginWorkshopTrial {
    using V=FVector;
    template<class TKey,class TShot>
    static bool Simple(AOriginWalker& W,TKey Key,TShot Shot,double& Wait,bool& Good){
        using namespace Grove;
        using Workshop::Stock;
        static int Step=0;
        auto& D=W.Shop;
        auto& P=W.Pack;
        auto& B=W.Pocket;
        auto& S=W.Sketch;
        const int At=Step/2;
        const bool Down=(Step++%2)==0;
        Wait=.075;
        int I=0;
        auto Here=[&](){return I++==At;};
        auto Tap=[&](FKey K){if(Here()) Key(K,Down);};
        auto Click=[&](FVector2D& Pointer,double X,double Y){
            if(Here()){Pointer={X,Y};Key(EKeys::LeftMouseButton,Down);}
        };
        auto Check=[&](bool OK,const TCHAR* Name,const TCHAR* File=nullptr){
            if(!Here() || !Down) return;
            Good&=OK;
            UE_LOG(LogTemp,Display,TEXT("Simplify %d %s %s message=%s"),At,Name,OK?TEXT("PASS"):TEXT("FAIL"),*D.Note);
            if(File) Shot(File);
        };
        auto Aim=[&](Spot Cell){
            W.TestAim(W.SpotPosition(Cell)+V(0,0,W.Masonry.Height(Cell)*ClayField::Rise));
        };
        if(!Good) return true;
        Tap(EKeys::L);
        Check(D.Open && W.Racks.Num()==2 && W.Cargo.Num()==2,TEXT("workshop"),TEXT("SimplePress.png"));
        Click(D.Pointer,620,511);
        Click(D.Pointer,182,299);
        Click(D.Pointer,620,511);
        Check(W.DryingRacks.Num()==2 && Stock(W.Cargo[0].Box).Count(Clay)==6,TEXT("two presses"),TEXT("SimpleDry.png"));
        if(Here() && Down) W.AdvanceJobs(10.);
        Check(W.DryingRacks.IsEmpty(),TEXT("dry"),TEXT("SimpleSend.png"));
        Click(D.Pointer,620,511);
        Click(D.Pointer,180,213);
        Click(D.Pointer,1210,514);
        Check(W.ActiveOvens.size()==2 && W.Cargo.IsValidIndex(0) && Stock(W.Cargo[0].Box).Count(Log)==3 && Stock(W.Cargo[0].Box).Count(Charcoal)==2,TEXT("two shipments"));
        if(Here() && Down) W.AdvanceJobs(23.);
        Click(D.Pointer,160,380);Click(D.Pointer,600,512);
        Click(D.Pointer,160,465);Click(D.Pointer,600,512);
        Check(W.Cargo.IsValidIndex(1) && Stock(W.Cargo[1].Box).Count(Brick)==2 && !P.Bag[Brick],TEXT("six processing clicks"),TEXT("SimpleDispatch.png"));
        Tap(EKeys::Escape);
        if(Here() && Down){W.TestAim(W.Cargo[1].Site+V(0,0,40.));Wait=.32;}
        if(Here()){Key(EKeys::F,Down);if(Down) Wait=.55;}
        Check(W.Options.Open() && W.OpenBox<0 && !W.Hauling,TEXT("long F has no side effects"),TEXT("SimpleActions.png"));
        Tap(EKeys::Escape);
        Tap(EKeys::F);
        Check(W.OpenBox==1 && !W.Options.Open() && !W.WholeGroup,TEXT("tap F opens cart"),TEXT("SimpleCart.png"));
        Click(W.CargoPointer,900,697);Click(W.CargoPointer,881,250);
        Check(P.Bag[Brick]==2 && W.WholeGroup,TEXT("unload group"));
        Click(W.CargoPointer,800,697);Click(W.CargoPointer,182,250);
        Check(P.Bag[Brick]==1 && !W.WholeGroup,TEXT("one item"));
        if(Here() && Down){
            P.Right=Hatchet;P.Bag[Hatchet]=1000000;
            Good&=!W.StowAndHaul(W.OpenBox) && P.Right==Hatchet && W.OpenBox==1 && !W.Hauling;
            P.Bag[Hatchet]=0;W.ShowItems();
        }
        Click(W.CargoPointer,1160,705);
        Check(W.Hauling && P.Bare() && P.Bag[Hatchet]==1 && W.Transit.Box.Count()==1,TEXT("stow and haul"));
        Tap(EKeys::X);
        if(Here() && Down){
            W.MoveOnMap(V(383,-288,164));W.TestLook(-46);Wait=.28;P.Bag[Clay]=4;
        }
        Tap(EKeys::J);
        Check(W.Options.Open(),TEXT("build choices"),TEXT("SimpleBuild.png"));
        Click(W.Options.Pointer,589,311);
        Check(W.Planning && !W.CanBuildHere({5,-11}) && W.CanBuildHere({9,-11}) && W.CanBuildHere({9,-12}),TEXT("bench protected and site clear"));
        if(Here() && Down){Aim({9,-11});Key(EKeys::LeftMouseButton,true);Wait=.74;}
        if(Here() && Down){Aim({9,-12});Wait=.74;}
        if(Here() && Down){Aim({9,-11});Wait=.7;}
        if(At==43 && Down) UE_LOG(LogTemp,Display,TEXT("Stroke clay=%d first=%d second=%d target=%d/%d"),P.Bag[Clay],W.Masonry.Height({9,-11}),W.Masonry.Height({9,-12}),W.Target.X,W.Target.Y);
        Check(W.Masonry.Height({9,-11})==1 && W.Masonry.Height({9,-12})==1 && P.Bag[Clay]==2,TEXT("adjacent once per hold"));
        if(Here() && Down){Key(EKeys::LeftMouseButton,false);Aim({9,-13});Wait=.6;}
        Check(!W.Masonry.Height({9,-13}) && P.Bag[Clay]==2,TEXT("release stops stroke"));
        Tap(EKeys::Escape);
        if(Here() && Down) P.Store(Log,WoodObject{StockSize::FromLog(80.,14.),{}});
        Tap(EKeys::B);
        Check(B.Open && !B.Assembly,TEXT("inventory"),TEXT("SimpleBag.png"));
        if(Here()){
            for(int N=0;N<int(B.Rows.size());++N) if(B.Rows[N].Kind==Log) B.Pointer=Satchel::Slot(N).Mid();
            Key(EKeys::LeftMouseButton,Down);
        }
        Click(B.Pointer,924,60);
        Check(S.Open && !B.Open && S.Page==Joinery::Mode::Start,TEXT("from inventory"),TEXT("SimpleBoard.png"));
        Click(S.Pointer,52,515);Tap(EKeys::Four);Tap(EKeys::Zero);Tap(EKeys::Zero);Tap(EKeys::Enter);
        Click(S.Pointer,91,581);
        Check(S.Layout() && S.Room() && S.Plan.Base.W==400 && !S.Detailed && P.Bag[Log]==1 && P.Bag[Part]==0,TEXT("quick board no debit"),TEXT("SimpleStock.png"));
        Click(S.Pointer,184,196);
        Check(S.Detailed,TEXT("precise position"));
        Click(S.Pointer,65,730);
        Check(!S.Open && B.Open && P.Bag[Log]==0 && P.Bag[Part]==1 && P.Bag[Offcut]==1,TEXT("cut returns to pack"),TEXT("SimpleCut.png"));
        Tap(EKeys::Escape);
        Tap(EKeys::Escape);
        Check(W.GameMenu.Open && W.GameMenu.PracticeName==TEXT("工坊练习场"),TEXT("practice menu"),TEXT("SimpleMenu.png"));
        Click(W.GameMenu.Pointer,720,360);
        Check(W.GameMenu.Settings,TEXT("settings"),TEXT("SimpleSettings.png"));
        Tap(EKeys::Escape);
        Check(!W.GameMenu.Settings && W.GameMenu.Open,TEXT("back one layer"));
        Tap(EKeys::Escape);
        if(At<I) return false;
        Good&=!W.GameMenu.Open && !B.Open && !S.Open;
        UE_LOG(LogTemp,Display,TEXT("OriginSmoke practice=%s simple"),Good?TEXT("PASS"):TEXT("FAIL"));
        return true;
    }
    template<class TKey,class TShot>
    static bool Practice(AOriginWalker& W,TKey Key,TShot Shot,double& Wait,bool& Good){
        using namespace Grove;
        using Workshop::Stock;
        static int N=0;
        static V Start;
        static int Fired=0;
        static double SavedAt=0.;
        auto& D=W.Shop;
        auto Target=[&](){return W.InspectUnit(D.Selected);};
        UE_LOG(LogTemp,Display,TEXT("Workshop step=%d active=%d selected=%d cargo=%d moving=%d at=%s note=%s"),
            N,D.Open,D.Selected,W.Cargo.Num(),W.Hauling,*W.MapPosition().ToString(),*D.Note);
        if(!Good) return true;
        switch(N++){
        case 0:
            Good&=W.GameMenu.Practice && W.Saves.Path.IsEmpty() && !W.WriterLease && !W.SaveWorld() &&
                W.Racks.Num()==2 && W.Masonry.Chambers.size()==2 && W.Cargo.Num()==2;
            Shot(TEXT("WorkshopYard.png"));break;
        case 1:Key(EKeys::L,true);break;
        case 2:
            Key(EKeys::L,false);
            Good&=D.Open && D.Units.Num()==4 && W.SupplyBox(D.From)==0 && W.SupplyBox(D.To)==1 && Target().Rack==0;break;
        case 3:Key(EKeys::T,true);break;
        case 4:Key(EKeys::T,false);Good&=W.Racks[0].Job.Form.InFrame==Clay;break;
        case 5:Key(EKeys::F,true);break;
        case 6:Key(EKeys::F,false);Good&=W.Racks[0].Job.Form.Board==Wet;break;
        case 7:D.Pointer={176.,300.};Key(EKeys::LeftMouseButton,true);break;
        case 8:Key(EKeys::LeftMouseButton,false);Good&=Target().Rack==1;break;
        case 9:D.Pointer={1200.,661.};Key(EKeys::LeftMouseButton,true);break;
        case 10:Key(EKeys::LeftMouseButton,false);Good&=D.More;Key(EKeys::T,true);break;
        case 11:Key(EKeys::T,false);Good&=Target().Tray && Target().Tray->InFrame==Clay;D.Pointer={1198.,512.};Key(EKeys::LeftMouseButton,true);break;
        case 12:
            Key(EKeys::LeftMouseButton,false);D.Pointer={399.,113.};
            D.More=false;Good&=W.DryingRacks.Num()==2 && Stock(W.Cargo[0].Box).Count(Clay)==6 && !W.Pack.Bag[Clay];Wait=.62;break;
        case 13:Shot(TEXT("WorkshopParallel.png"));break;
        case 14:
            W.AdvanceJobs(10.);
            Good&=W.DryingRacks.IsEmpty() && W.Racks[0].Job.Form.Board==Dry && W.Racks[1].Job.Form.Board==Dry;
            Key(EKeys::Enter,true);break;
        case 15:
            Key(EKeys::Enter,false);Fired=D.Selected;
            Good&=Target().Room && Target().Room->Oven.Load==Dry && W.Racks[1].Job.Form.Board==Empty;break;
        case 16:Key(EKeys::F,true);break;
        case 17:Key(EKeys::F,false);Good&=W.ActiveOvens.size()==1;break;
        case 18:D.Pointer={175.,210.};Key(EKeys::LeftMouseButton,true);break;
        case 19:Key(EKeys::LeftMouseButton,false);break;
        case 20:D.Pointer={642.,582.};Key(EKeys::LeftMouseButton,true);break;
        case 21:Key(EKeys::LeftMouseButton,false);Key(EKeys::LeftShift,true);
            Good&=D.Selected!=Fired && Target().Room && Target().Room->Oven.Load==Dry;break;
        case 22:Key(EKeys::F,true);break;
        case 23:
            Key(EKeys::F,false);Key(EKeys::LeftShift,false);D.Pointer={399.,113.};
            Good&=W.ActiveOvens.size()==2 && Stock(W.Cargo[0].Box).Count(Charcoal)==2 &&
                Stock(W.Cargo[0].Box).Count(Log)==3 && !W.Pack.Bag[Charcoal];
            W.AdvanceJobs(5.);Wait=.42;break;
        case 24:Shot(TEXT("WorkshopKilns.png"));break;
        case 25:W.AdvanceJobs(18.);Key(EKeys::G,true);break;
        case 26:Key(EKeys::G,false);Good&=Stock(W.Cargo[1].Box).Count(Brick)==1;break;
        case 27:D.Pointer={166.,215.+85.*Fired};Key(EKeys::LeftMouseButton,true);break;
        case 28:Key(EKeys::LeftMouseButton,false);Good&=D.Selected==Fired;break;
        case 29:Key(EKeys::G,true);break;
        case 30:Key(EKeys::G,false);Good&=Stock(W.Cargo[1].Box).Count(Brick)==2 && !W.Pack.Bag[Brick];break;
        case 31:Shot(TEXT("WorkshopDispatch.png"));break;
        case 32:Key(EKeys::Escape,true);break;
        case 33:
            Key(EKeys::Escape,false);Good&=!W.GameMenu.Open && !D.Open;
            W.TestAim(W.Cargo[1].Site+V(0,0,40.));Wait=.3;break;
        case 34:Good&=W.CargoTarget()==1;Key(EKeys::E,true);break;
        case 35:
            Key(EKeys::E,false);Good&=W.Hauling && W.Transit.Box.Wheels && W.Transit.Box.Count()==2;
            Start=W.MapPosition();Key(EKeys::W,true);Wait=.26;break;
        case 36:
            Key(EKeys::W,false);Good&=(Start-W.MapPosition()).Size2D()>10.;
            Key(EKeys::Escape,true);break;
        case 37:Key(EKeys::Escape,false);Good&=W.GameMenu.Open;SavedAt=W.Clock.Seconds;Wait=.36;break;
        case 38:Good&=W.Clock.Seconds==SavedAt;Key(EKeys::Escape,true);break;
        case 39:Key(EKeys::Escape,false);break;
        case 40:Key(EKeys::X,true);break;
        case 41:Key(EKeys::X,false);Good&=!W.Hauling && W.Cargo.Num()==2 && W.CargoTarget()==1;break;
        case 42:Key(EKeys::G,true);break;
        case 43:Key(EKeys::G,false);break;
        default:
            Good&=W.Pack.Bag[Brick]==1 && Stock(W.Cargo[1].Box).Count(Brick)==1;
            UE_LOG(LogTemp,Display,TEXT("OriginSmoke practice=%s workshop bricks=%d"),Good?TEXT("PASS"):TEXT("FAIL"),W.Pack.Bag[Brick]);
            return true;
        }
        return false;
    }
    template<class Driver,class Test>
    static void Run(AOriginWalker& W,Test Verify,int Stage){
        using namespace Grove;
        using Workshop::Stock;
        using A=Workshop::Action;
        auto& D=W.Shop;
        const V Home(-55.,292.,0.);
        UE_LOG(LogTemp,Display,TEXT("Workshop resume stage=%d racks=%d kilns=%d boxes=%d transit=%d time=%.2f"),
            Stage,W.Racks.Num(),int(W.Masonry.Chambers.size()),W.Cargo.Num(),W.Hauling,W.Clock.Seconds);
        if(Stage==0){
            W.Clock.Seconds=120.;
            W.StartWorkshopPractice();
            W.OpenWorkshop();
            W.DismantleRack();
            Verify(D.Confirm && W.Racks.Num()==2,TEXT("dismantle asks once"));
            W.DismantleRack();
            Verify(W.Racks.Num()==1 && W.Pack.Bag[Slat]==8,TEXT("recover mould and rack materials"));
            D={};
            W.TestAim(V(85.,232.,0.));
            W.View->SetRelativeRotation(FRotator(W.Pitch,W.Yaw,0.));
            Verify(W.BuildRack() && !W.Pack.Bag[Slat] && W.Racks.Num()==2,TEXT("rebuild from eight slats on clear ground"));
        }else if(Stage==1){
            Driver::Goto(W,V(-84000.,92000.,0.));
            Verify(W.Racks.IsEmpty() && W.RackMeshes.IsEmpty() && W.DryingRacks.IsEmpty() &&
                W.Cargo.IsEmpty(),TEXT("retire both rack regions without resident drying work"));
            W.AdvanceJobs(12.);
            Driver::Goto(W,Home);
        }else if(Stage==3){
            Verify(W.Hauling && W.Cargo.Num()==1 && Stock(W.Transit.Box).Count(Brick)==2,
                TEXT("loaded cart resumes with sole ownership"));
            if(!W.Hauling) return;
            const V Next=W.MapPosition()+V(32.,15.,0.);
            const bool Moved=W.MoveCargo(Next,25.);
            if(Moved) W.MoveOnMap(Next);
            Verify(Moved && W.ParkCargo() && !W.Hauling,TEXT("push and park loaded cart"));
        }
        W.OpenWorkshop();
        const int In=W.SupplyBox(D.From),Out=W.SupplyBox(D.To);
        auto Ready=[&](){
            return W.Racks.Num()==2 && W.RackMeshes.Num()==2 && D.Units.Num()==4 &&
                W.InspectUnit(0).Tray && W.InspectUnit(1).Tray &&
                W.InspectUnit(2).Room && W.InspectUnit(3).Room &&
                W.Cargo.Num()==2 && In>=0 && Out>=0 && In!=Out && W.Cargo[Out].Box.Wheels;
        };
        if(!Ready()){Verify(false,TEXT("two trays, two kilns, supply and dispatch reachable"));return;}
        Stock Raw(W.Cargo[In].Box),Goods(W.Cargo[Out].Box);
        auto& First=*W.InspectUnit(0).Tray;
        auto& Second=*W.InspectUnit(1).Tray;
        auto Do=[&](int I,A Cmd){D.Selected=I;return W.RunWork(Cmd);};
        if(Stage==0){
            Verify(Do(0,A::Feed) && Do(0,A::Start) && Do(1,A::Cover) &&
                Do(1,A::Feed) && Do(1,A::Start) && W.DryingRacks.Num()==2,
                TEXT("two racks share one crate and one gets a roof"));
            Verify(Do(0,A::Feed) && !Do(0,A::Start) && Raw.Count(Clay)==5 && First.InFrame==Clay,
                TEXT("stage raw clay safely while first board is busy"));
            W.DismantleRack();
            Verify(!D.Confirm && W.Racks.Num()==2 && !W.Pack.Bag[Slat],TEXT("loaded tray cannot be dismantled"));
            Verify(W.SaveWorld(),TEXT("commit both regions with rain, staged clay and wet blanks"));
            return;
        }
        if(Stage==1){
            Verify(W.Clock.Current()==Weather::Rain && First.Board==Wet && First.Left==8. &&
                Second.Covered && Second.Board==Dry && W.DryingRacks.Num()==1,
                TEXT("only sheltered rack dries in unloaded region during rain"));
            Verify(First.InFrame==Clay && Do(0,A::Refund) && !Do(0,A::Refund) &&
                Raw.Count(Clay)==6,TEXT("staged clay survives reload and is refundable once"));
            W.AdvanceJobs(160.-W.Clock.Seconds);
            Verify(First.Board==Dry && W.DryingRacks.IsEmpty(),TEXT("wind finishes outdoor rack"));
            Verify(Do(0,A::Pass) && W.RunWork(A::Start) && Do(1,A::Pass) && W.RunWork(A::Coal) &&
                W.ActiveOvens.size()==2 && First.Board==Empty && Second.Board==Empty,
                TEXT("each blank assigned to a different kiln with its own fuel"));
            Verify(!Do(0,A::Pass) && !Do(2,A::Unload) && !Do(3,A::Refund),TEXT("reject repeats and hot unload"));
            Verify(W.SaveWorld(),TEXT("save both firings"));
            return;
        }
        Verify(Raw.Count(Clay)==6 && Raw.Count(Slat)==2 && Raw.Count(Log)==3 && Raw.Count(Charcoal)==2 &&
            !W.Pack.Bag[Clay] && !W.Pack.Bag[Slat],TEXT("source debited once and no implicit bag use"));
        if(Stage==2){
            auto& K1=W.InspectUnit(2).Room->Oven;
            auto& K2=W.InspectUnit(3).Room->Oven;
            Verify(W.ActiveOvens.size()==2 && K1.Busy() && K2.Busy() && K1.Fuel!=K2.Fuel,
                TEXT("restore concurrent firings and fuel choice"));
            W.AdvanceJobs(18.);
            Verify(W.ActiveOvens.empty() && K1.Load==Brick && K2.Load==Brick,TEXT("cool both kilns"));
            Verify(Goods.Put(Ash,Freight::Slots) && !Do(2,A::Unload) && K1.Load==Brick &&
                Goods.Count(Brick)==0 && !W.Pack.Bag[Brick] && Goods.Draw(Ash,Freight::Slots),
                TEXT("full cart retains finished brick in kiln"));
            Verify(Do(2,A::Unload) && !Do(2,A::Unload) && W.SaveWorld(true),
                TEXT("begin background save with one brick loaded"));
            Verify(Do(3,A::Unload) && Goods.Count(Brick)==2 && K2.Load==Empty,TEXT("finish dispatch during snapshot"));
            W.FinishSave(true);
            D={};
            Verify(W.LiftCargo(Out) && W.Transit.Box.Count()==2 && W.Cargo.Num()==1 && W.SaveWorld(),
                TEXT("commit two bricks in transit, remove parked owner"));
            return;
        }
        Verify(Goods.Count(Brick)==2 && W.Cargo[Out].Box.Count()==2 && W.Pack.Bag[Brick]==0 &&
            W.Cargo[Out].Site.X>95. && W.InspectUnit(2).Room->Oven.Load==Empty &&
            W.InspectUnit(3).Room->Oven.Load==Empty,TEXT("delivery has both bricks, no duplicate product"));
        if(Stage==3){
            D.From=D.To;
            Verify(!Do(0,A::Feed) && Raw.Count(Clay)==6 && First.InFrame==Empty,TEXT("empty source does not pull from other crate"));
            Verify(W.SaveWorld(),TEXT("commit parked delivery"));
            return;
        }
        Verify(W.Cargo[Out].Box.ToBag(W.Pack,0)==Freight::Result::Ok && W.Pack.Bag[Brick]==1 &&
            Goods.Count(Brick)==1,TEXT("collect one brick at destination, leave one on cart"));
    }
};
#endif
