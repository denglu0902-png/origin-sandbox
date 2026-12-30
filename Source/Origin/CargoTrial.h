// SPDX-License-Identifier: MPL-2.0
#pragma once
#if !UE_BUILD_SHIPPING
struct FOriginCargoTrial {
    using V=FVector;
    template<class TKey,class TShot>
    static bool Practice(AOriginWalker& W,TKey Key,TShot Shot,double& Wait,bool& Good){
        using namespace Grove;
        static int Step=0;
        static V Start;
        static double Initial=0.;
        UE_LOG(LogTemp,Display,TEXT("Cargo step=%d boxes=%d aim=%d open=%d hauling=%d bricks=%d logs=%d at=%s hint=%s"),
            Step,W.Cargo.Num(),W.CargoTarget(),W.OpenBox,W.Hauling,W.Pack.Bag[Brick],W.Pack.Bag[Log],*W.MapPosition().ToString(),*W.Hint);
        if(!Good) return true;
        switch(Step++){
        case 0:
            Good&=W.GameMenu.Practice && W.Saves.Path.IsEmpty() && !W.WriterLease && !W.SaveWorld();
            Key(EKeys::Four,true);break;
        case 1:Key(EKeys::Four,false);Good&=W.Pack.Right==Crate;break;
        case 2:Key(EKeys::X,true);break;
        case 3:
            Key(EKeys::X,false);
            Good&=W.Cargo.Num()==1 && W.Pack.Bare() && W.Pack.Bag[Crate]==0 && W.CargoTarget()==0;
            Key(EKeys::Tab,true);Wait=.42;break;
        case 4:Shot(TEXT("CargoPlace.png"));break;
        case 5:Key(EKeys::Tab,false);Key(EKeys::F,true);break;
        case 6:Key(EKeys::F,false);Good&=W.OpenBox==0;break;
        case 7:W.CargoPointer={331.,245.};Key(EKeys::LeftMouseButton,true);break;
        case 8:Key(EKeys::LeftMouseButton,false);Good&=W.Pack.Bag[Brick]==11 && W.Cargo[0].Box.Count()==1;break;
        case 9:Key(EKeys::Escape,true);break;
        case 10:Key(EKeys::Escape,false);Good&=W.OpenBox<0 && !W.GameMenu.Open;break;
        case 11:Key(EKeys::E,true);break;
        case 12:
            Key(EKeys::E,false);Good&=W.Hauling && W.Transit.Box.Count()==1 && !W.Transit.Box.Wheels && W.Cargo.IsEmpty();
            Start=W.MapPosition();Key(EKeys::W,true);Wait=.28;break;
        case 13:
            Key(EKeys::W,false);Good&=(W.MapPosition()-Start).Size2D()>5.;
            Key(EKeys::B,true);break;
        case 14:Key(EKeys::B,false);Good&=!W.Pocket.Open;Key(EKeys::X,true);break;
        case 15:Key(EKeys::X,false);Good&=!W.Hauling && W.CargoTarget()==0;break;
        case 16:Key(EKeys::V,true);break;
        case 17:Key(EKeys::V,false);Good&=W.Cargo[0].Box.Wheels && W.Pack.Bag[Slat]==0;break;
        case 18:Key(EKeys::F,true);break;
        case 19:Key(EKeys::F,false);Good&=W.OpenBox==0;Key(EKeys::LeftShift,true);break;
        case 20:W.CargoPointer={280.,245.};Key(EKeys::LeftMouseButton,true);break;
        case 21:
            Key(EKeys::LeftMouseButton,false);Key(EKeys::LeftShift,false);
            Good&=W.Pack.Bag[Brick]==0 && W.Cargo[0].Box.Count()==12;break;
        // Charcoal first, then the dry log, then the wet one.
        case 22:W.CargoPointer={295.,309.};Key(EKeys::LeftMouseButton,true);break;
        case 23:
            Key(EKeys::LeftMouseButton,false);
            Good&=W.Pack.Bag[Log]==1 && W.Pack.Lumber[Log][0].Moisture==47. &&
                W.Cargo[0].Box.Goods.back().Data.Moisture==28.5;break;
        case 24:Shot(TEXT("CargoManifest.png"));break;
        case 25:W.CargoPointer={987.,245.};Key(EKeys::LeftMouseButton,true);break;
        case 26:Key(EKeys::LeftMouseButton,false);Good&=W.Pack.Bag[Brick]==1 && W.Cargo[0].Box.Count()==12;break;
        case 27:Key(EKeys::Escape,true);break;
        case 28:Key(EKeys::Escape,false);Start=W.MapPosition();Initial=W.Pace();break;
        case 29:Key(EKeys::E,true);break;
        case 30:
            Key(EKeys::E,false);
            Good&=W.Hauling && W.CartWheels && W.Transit.Box.Gross()>50. && W.Pace()<Initial;
            Key(EKeys::D,true);Wait=.35;break;
        case 31:Key(EKeys::D,false);Key(EKeys::W,true);Wait=.35;break;
        case 32:
            Key(EKeys::W,false);Key(EKeys::Tab,true);
            Good&=(Start-W.MapPosition()).Size2D()>10. && !FMath::IsNearlyZero(W.WheelTurn);
            Wait=.36;break;
        case 33:Shot(TEXT("CargoCart.png"));break;
        case 34:Key(EKeys::Tab,false);Key(EKeys::X,true);break;
        case 35:Key(EKeys::X,false);Good&=!W.Hauling && W.CargoTarget()==0;break;
        case 36:Key(EKeys::G,true);break;
        case 37:Key(EKeys::G,false);Good&=W.Pack.Bag[Log]==2 && W.Pack.Lumber[Log].back().Moisture==28.5;break;
        case 38:Key(EKeys::Two,true);break;
        case 39:Key(EKeys::Two,false);Key(EKeys::T,true);break;
        case 40:Key(EKeys::T,false);Good&=W.Pack.Bare() && W.Pack.Bag[Log]==1 && W.Cargo[0].Box.Count()==12;break;
        default:
            UE_LOG(LogTemp,Display,TEXT("OriginSmoke practice=%s cargo items=%d"),Good?TEXT("PASS"):TEXT("FAIL"),W.Cargo[0].Box.Count());
            return true;
        }
        return false;
    }
    template<class Driver,class Test>
    static void Run(AOriginWalker& W,Test Verify,int Stage){
        using namespace Grove;
        using Status=Freight::Result;
        const auto Home=GroveArt::BenchClearing;
        const V Far(-84000.,92000.,0.);
        const FIntPoint Source(0,0),Destination(-1,0);
        const WoodPlan Piece{Shape::Rect(100,15,300,270),100,{}};
        UE_LOG(LogTemp,Display,TEXT("Cargo resume stage=%d placed=%d moving=%d totals=%d hands=%d owner=%s"),
            Stage,W.Cargo.Num(),W.Hauling,W.Transit.Box.Count(),W.Pack.Bare(),*W.MapPosition().ToString());
        if(Stage==0){
            W.StartCargoPractice();
            Verify(W.Pack.Equip(Crate,W.Pack.Right) && W.PlaceCrate(false) && W.Pack.Bare(),TEXT("place one crate"));
            if(W.Cargo.Num()!=1) return;
            auto& Box=W.Cargo[0].Box;
            WoodObject Blank{StockSize::FromLog(50,15),{}};
            if(!Blank.Extract(Piece)){Verify(false,TEXT("cut test stock"));return;}
            W.Pack.Store(Offcut,Blank);
            W.Pack.Store(Part,WoodObject{Blank.Size,Piece});
            Verify(Box.FromBag(W.Pack,Log,1)==Status::Ok && Box.FromBag(W.Pack,Offcut)==Status::Ok &&
                Box.FromBag(W.Pack,Part)==Status::Ok && Box.FromBag(W.Pack,Charcoal)==Status::Ok &&
                Box.FromBag(W.Pack,Brick)==Status::Ok,TEXT("pack wet log, milled stock, workpiece, fuel, brick"));
            Verify(Box.Gross()>Freight::LiftKg && !W.LiftCargo(0) && !W.Hauling && !Box.CanRecover(W.Pack),
                TEXT("reject heavy lift and nonempty recovery"));
            Verify(Box.Kit(W.Pack) && !W.Pack.Bag[Slat] && Box.CanMove(),TEXT("six slats convert crate to cart"));
            W.CargoChanged(0);
            W.Pack.Store(Crate);W.Pack.Equip(Crate,W.Pack.Right);
            Verify(!W.PlaceCrate(false) && W.Pack.Right==Crate && W.Cargo.Num()==1,TEXT("overlap leaves second crate in hand"));
            W.Pack.Stow(W.Pack.Right);
            Verify(W.SaveWorld() && W.Saves.Index.Contains(Source),TEXT("commit region with loaded cart"));
            return;
        }
        if(Stage==1){
            Verify(!W.Hauling && W.Cargo.Num()==1 && W.CargoMeshes.Num()==1 && W.CargoMeshes[0]!=nullptr,
                TEXT("restore cart mesh and inventory"));
            Driver::Goto(W,Far);
            Verify(W.Cargo.IsEmpty() && W.CargoMeshes.IsEmpty(),TEXT("unload inactive carrier region"));
            Driver::Goto(W,Home-V(140.,0.,0.));
            if(W.Cargo.Num()!=1){Verify(false,TEXT("source reloaded"));return;}
            Verify(W.Cargo[0].Box.Count()==5 && W.Cargo[0].Box.Wheels && W.Pack.Bag[Crate]==1,
                TEXT("return to five units and one spare empty crate"));
            Verify(W.LiftCargo(0) && W.Transit.Box.Count()==5 && W.Cargo.IsEmpty() && W.MobileMesh && W.CartWheels,
                TEXT("one owner after picking up"));
            const V Before=W.Transit.Site;
            // Temporary obstacle, removed before the next commit.
            W.Cargo.AddDefaulted_GetRef().Site=Home-V(140.,140.,0.);
            W.RefreshCargo();
            Verify(!W.MoveCargo(W.MapPosition(),-90.) && W.Transit.Site==Before,TEXT("blocked route cannot move cargo"));
            W.RemoveCargo(0);
            // The rock beside the clearing blocks a direct right turn. Reverse
            // on the clear strip instead, in steps shorter than a normal frame.
            Verify(!W.MoveCargo(W.MapPosition(),90.) && W.Transit.Site==Before,TEXT("boulder rejects sharp turn"));
            bool Moved=true;
            for(int I=0;I<10;I++){
                V Next=W.MapPosition()-V(10.,0.,0.);
                if(!W.MoveCargo(Next,0.)){Moved=false;break;}
                W.MoveOnMap(Next);
            }
            Verify(Moved && OriginWorld::SiteRegion(W.Transit.Site)==Destination,
                TEXT("push loaded cart across region zero into negative X"));
            Verify(W.SaveWorld() && !W.Saves.Index.Contains(Source) && !W.Saves.Index.Contains(Destination),
                TEXT("save moving load only in player record"));
            return;
        }
        if(Stage==2){
            Verify(W.Hauling && W.Transit.Box.Wheels && W.Transit.Box.Count()==5 && W.Cargo.IsEmpty() &&
                W.MobileMesh && W.CartWheels && OriginWorld::SiteRegion(W.Transit.Site)==Destination,
                TEXT("resume in transit without a second copy"));
            Verify(W.ParkCargo() && !W.Hauling && !W.MobileMesh && !W.CartWheels && W.Cargo.Num()==1,
                TEXT("park in destination and detach player"));
            Verify(!W.ParkCargo() && W.Cargo.Num()==1,TEXT("repeated parking cannot duplicate crate"));
            Verify(W.SaveWorld(true),TEXT("queue parked cargo snapshot"));
            if(W.Cargo.Num()!=1) return;
            auto& Box=W.Cargo[0].Box;
            Verify(Box.ToBag(W.Pack,4)==Status::Ok && W.Pack.Bag[Brick]==12,TEXT("edit during asynchronous save"));
            W.CargoChanged(0);
            W.FinishSave(true);
            Verify(W.Edits.Contains(Destination) && W.Saves.Index.Contains(Destination),TEXT("in-flight edits stay dirty"));
            Verify(W.SaveWorld() && !W.Saves.Index.Contains(Source) && W.Saves.Index.Contains(Destination),
                TEXT("commit destination and source removal"));
            return;
        }
        if(Stage==3){
            Verify(!W.Hauling && W.Cargo.Num()==1 && W.Pack.Bag[Brick]==12 &&
                W.Saves.Index.Contains(Destination) && !W.Saves.Index.Contains(Source),TEXT("only one destination after reboot"));
            if(W.Cargo.Num()!=1) return;
            auto& Box=W.Cargo[0].Box;
            if(Box.Count()!=4){Verify(false,TEXT("four cargo units retained"));return;}
            Verify(Box.Goods[0].Data.Moisture==47. && Box.Goods[1].Data.Pockets.size()==1 &&
                Box.Goods[1].Data.Pockets[0].Top==100 && Box.Goods[2].Data.Plan.Base.W==300,
                TEXT("log moisture and cut geometry survived"));
            Verify(!Box.CanRecover(W.Pack) && Box.Kit(W.Pack) && W.Pack.Bag[Slat]==Freight::WheelCost,
                TEXT("dismount kit once with cargo still present"));
            for(int I=3;I>=0;I--) if(Box.ToBag(W.Pack,I)!=Status::Ok){Verify(false,TEXT("unload failure"));return;}
            Verify(Box.ToBag(W.Pack,0)==Status::Missing && Box.CanRecover(W.Pack),TEXT("last item cannot be taken twice"));
            W.TestAim(W.Cargo[0].Site+V(0,0,20));
            W.View->SetRelativeRotation(FRotator(W.Pitch,W.Yaw,0.));
            W.Intent.Pressed=FOriginControls::Bit(EOriginAction::ReturnItem);
            W.Intent.Down=FOriginControls::Bit(EOriginAction::Precision);
            Verify(W.ManageCargo() && W.Cargo.IsEmpty() && W.Pack.Bag[Crate]==2,TEXT("shift G returns only the empty crate"));
            W.Intent={};
            Verify(W.SaveWorld() && !W.Saves.Index.Contains(Destination),TEXT("remove last carrier from regional index"));
            return;
        }
        Verify(!W.Hauling && W.Cargo.IsEmpty() && W.Pack.Bag[Log]==2 && W.Pack.Bag[Slat]==6 &&
            W.Pack.Bag[Brick]==12 && W.Pack.Bag[Charcoal]==4 && W.Pack.Bag[Crate]==2 &&
            W.Pack.Bag[Part]==1 && W.Pack.Bag[Offcut]==1,TEXT("quantities conserved over five launches"));
        Verify(W.Pack.Lumber[Log].size()==2 && W.Pack.Lumber[Log][0].Moisture==28.5 &&
            W.Pack.Lumber[Log][1].Moisture==47. && W.Pack.Lumber[Offcut].size()==1 &&
            W.Pack.Lumber[Offcut][0].Pockets.size()==1 && W.Pack.Lumber[Part].size()==1 &&
            W.Pack.Lumber[Part][0].Plan.Thickness==100,TEXT("wood identity returned to backpack"));
        Driver::Goto(W,Far);Driver::Goto(W,Home);
        Verify(W.Cargo.IsEmpty() && W.CargoMeshes.IsEmpty(),TEXT("unloaded empty regions do not respawn cargo"));
    }
};
#endif
