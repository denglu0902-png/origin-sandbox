// SPDX-License-Identifier: MPL-2.0
#pragma once
#if !UE_BUILD_SHIPPING
struct FOriginProductionTrial {
    using V=FVector;
    template<class TKey,class TShot>
    static bool Practice(AOriginWalker& W,TKey Key,TShot Shot,double& Wait,bool& Good){
        using namespace Grove;
        static int Step=0;
        static double Paused=0.;
        auto It=W.Masonry.Chambers.find({4,7});
        if(It==W.Masonry.Chambers.end()){Good=false;return true;}
        auto& K=It->second.Oven;
        UE_LOG(LogTemp,Display,TEXT("Production step=%d seconds=%.3f left=%.3f covered=%d phase=%d progress=%.3f table=%d kiln=%d"),
            Step,W.Clock.Seconds,W.Forms.Left,W.Forms.Covered,int(K.Stage()),K.Elapsed,W.AtTable,W.AtKiln);
        switch(Step++){
        case 0:
            Good&=W.GameMenu.Practice && W.Saves.Path.IsEmpty() && !W.WriterLease && !W.SaveWorld() &&
                W.Forms.Board==Wet && W.Forms.Left==8. && W.Clock.Current()==Weather::Rain;
            Key(EKeys::Tab,true);break;
        case 1:Shot(TEXT("ProductionRain.png"));break;
        case 2:Key(EKeys::V,true);break;
        case 3:Key(EKeys::V,false);Wait=.6;break;
        case 4:
            Good&=W.Forms.Covered && W.Forms.Left<8. && !W.Pack.Bag[Slat] && W.Bench->IsMeshSectionVisible(19);
            Shot(TEXT("ProductionCover.png"));break;
        case 5:Key(EKeys::Tab,false);Key(EKeys::Escape,true);break;
        case 6:
            Key(EKeys::Escape,false);Good&=W.GameMenu.Open;Paused=W.Clock.Seconds;Wait=.55;break;
        case 7:
            Good&=W.Clock.Seconds==Paused;
            Key(EKeys::Escape,true);break;
        case 8:
            Key(EKeys::Escape,false);W.TestAim(W.SpotPosition({4,7})+V::UpVector*20.);Wait=.42;break;
        case 9:Key(EKeys::T,true);break;
        case 10:Key(EKeys::T,false);Key(EKeys::LeftShift,true);break;
        case 11:
            Good&=!W.GameMenu.Open && K.Load==Dry && !W.Pack.Bag[Dry];
            Key(EKeys::F,true);break;
        case 12:Key(EKeys::F,false);Key(EKeys::LeftShift,false);Key(EKeys::Tab,true);Wait=.55;break;
        case 13:
            Good&=K.Fuel==Charcoal && K.Burning() && !W.Pack.Bag[Charcoal] && W.Pack.Bag[Log]==2;
            Shot(TEXT("ProductionFire.png"));break;
        case 14:Key(EKeys::Tab,false);W.AdvanceJobs(25.);break;
        case 15:Key(EKeys::G,true);break;
        case 16:Key(EKeys::G,false);break;
        default:
            Good&=K.Load==Empty && !K.Busy() && W.Pack.Bag[Brick]==1 && W.Forms.Board==Dry;
            UE_LOG(LogTemp,Display,TEXT("OriginSmoke practice=%s production brick=%d"),Good?TEXT("PASS"):TEXT("FAIL"),W.Pack.Bag[Brick]);
            return true;
        }
        return false;
    }
    template<class Driver,class Test>
    static void Run(AOriginWalker& W,Test Verify,bool Read,bool Check){
        using namespace Grove;
        if(!Read && !Check) W.StartProductionPractice();
        auto Here=W.Masonry.Chambers.find({4,7});
        Verify(Here!=W.Masonry.Chambers.end(),TEXT("production kiln exists"));
        if(Here==W.Masonry.Chambers.end()) return;
        auto& K=Here->second.Oven;
        UE_LOG(LogTemp,Display,TEXT("Production resume clock=%.3f phase=%d left=%.3f drops=%d"),W.Clock.Seconds,int(K.Stage()),W.Forms.Left,W.Drops.Num());
        if(Check){
            Verify(W.Clock.Seconds>=175. && !W.Forms.Covered && W.Pack.Bag[Slat]==2 &&
                !K.Busy() && K.Load==Empty && W.ActiveOvens.empty(),TEXT("station state after second restart"));
            Verify(W.Pack.Bag[Brick]==1 && W.Pack.Bag[Dry]==1 && W.Pack.Bag[Log]==2 &&
                W.Pack.Bag[Charcoal]==0 && W.Pack.Right==Log && W.Drops.IsEmpty(),TEXT("no duplicate output or fuel"));
            Verify(FMath::Abs(W.Pack.HandWood[1].Moisture-31.5)<.001 && !W.Forms.Take(W.Pack) &&
                !K.Collect(W.Pack),TEXT("hand moisture and collection preserved"));
            return;
        }
        if(!Read){
            W.AdvanceJobs(2.);
            Verify(W.Clock.Seconds==122. && W.Forms.Left==8. && W.Forms.Board==Wet,TEXT("rain pauses outdoor drying"));
            Verify(W.Forms.ToggleCover(W.Pack) && W.Pack.Bag[Slat]==0,TEXT("cover reserves two slats"));
            Verify(K.Place(W.Pack) && K.Load==Dry && K.Light(W.Recipes,W.Pack,true)==Kiln::Result::Started,
                TEXT("light with charcoal"));
            W.UpdateKiln();
            OriginWorld::Loose Timber;
            Timber.Length=700;Timber.Diameter=Timber.Tip=180;Timber.Moisture=19.4;
            W.Toss(Timber,V(2.,365.,22.),FQuat::Identity,V::ZeroVector);
            W.AdvanceJobs(1.);
            Verify(K.Stage()==Kiln::Phase::Heating && W.Forms.Left==7. && K.Fuel==Charcoal &&
                W.ActiveOvens.size()==1 && W.Pack.Bag[Log]==2,TEXT("rain, fire and protected rack advance together"));
            Verify(W.SaveWorld() && !W.FlyingDrops,TEXT("save an active work order and a log in the rain"));
            return;
        }
        Verify(W.Clock.Seconds>=123. && W.Clock.Seconds<135. && W.Forms.Covered &&
            W.Pack.Bag[Slat]==0 && W.Pack.Bag[Charcoal]==0 && K.Fuel==Charcoal && K.Busy() &&
            W.ActiveOvens.size()==1,TEXT("day, weather, cover, fuel and progress restored"));
        Verify(W.Drops.Num()==1 && W.Drops[0].GroundSince==122. && W.Drops[0].Moisture==19.4,
               TEXT("moisture and exposure time restored"));
        Driver::Goto(W,V(84000.,92000.,0.));
        Verify(W.Drops.IsEmpty(),TEXT("out-of-range timber unloaded"));
        for(int N=0;N<500 && K.Burning();++N) W.AdvanceJobs(.05);
        Verify(K.Stage()==Kiln::Phase::Cooling && !K.Burning() && !K.Collect(W.Pack) &&
            W.ActiveOvens.size()==1,TEXT("cooling stays scheduled and locked without visible flames"));
        W.AdvanceJobs(175.-W.Clock.Seconds);
        Driver::Goto(W,V(-48.,258.,0.));
        Verify(K.Load==Brick && W.ActiveOvens.empty() && W.Forms.Board==Dry && W.Clock.Current()==Weather::Wind,
            TEXT("remote kiln and covered rack completed across weather change"));
        Verify(W.Drops.Num()==1 && W.CollectDrop(0,false) &&
            FMath::Abs(W.Pack.HandWood[1].Moisture-31.5)<.001,TEXT("timber absorbed rain and dried in wind while unloaded"));
        Verify(W.Forms.ToggleCover(W.Pack) && K.Collect(W.Pack) && W.Forms.Take(W.Pack) &&
            W.Pack.Bag[Slat]==2 && W.SaveWorld(),TEXT("return cover and commit products"));
    }
};
#endif
