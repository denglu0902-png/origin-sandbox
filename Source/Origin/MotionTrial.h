// SPDX-License-Identifier: MPL-2.0
#pragma once
#if !UE_BUILD_SHIPPING
#include "StructureSamples.h"
struct FOriginMotionTrial : FOriginStructureSamples {
    using Drop=OriginWorld::Loose;
    static void Report(const AOriginWalker& W,const TCHAR* Stage){
        for(const auto& D:W.Drops){
            UE_LOG(LogTemp,Display,TEXT("Rolling %s mm=%d xyz=%s v=%s roll=%.3f seated=%d active=%d hits=%d"),
                Stage,D.Length,*D.Site.ToString(),*D.Velocity.ToString(),D.Roll,D.Seated,D.Active,W.DropImpacts);
        }
    }
    template<class TKey,class TShot>
    static bool Practice(AOriginWalker& W,TKey Key,TShot Shot,double& Wait,bool& Good){
        static int Step=0;
        switch(Step++){
        case 0:
            Good&=W.Saves.Path.IsEmpty() && !W.WriterLease && !W.SaveWorld() && W.Drops.Num()==1;
            Shot(TEXT("RollStart.png"));break;
        case 1:Key(EKeys::X,true);break;
        case 2:Key(EKeys::X,false);W.HintTime=0.;Wait=.94;break;
        case 3:
            Report(W,TEXT("slope"));
            Good&=W.Pack.Right==Grove::Empty && W.Drops.Num()==2 && W.Drops[1].Site.X>4. && W.Drops[1].Active &&
                FMath::Abs(W.Drops[1].RollRate)>.1 && !W.CollectDrop(1,false);
            Shot(TEXT("RollInMotion.png"));Wait=3.8;break;
        case 4:
            Report(W,TEXT("wall"));
            Good&=W.Drops.Num()==2 && W.DropImpacts>0 && W.Drops[0].Site.X>176. &&
                W.Drops[0].Site.X-W.Drops[1].Site.X>=20.98 && W.Drops[1].Site.X>120.;
            Key(EKeys::LeftShift,true);break;
        case 5:Key(EKeys::X,true);break;
        case 6:Key(EKeys::X,false);Key(EKeys::LeftShift,false);W.HintTime=0.;Wait=2.;break;
        case 7:
            Report(W,TEXT("board"));
            Good&=W.Pack.Bare() && W.Drops.Num()==3 && !W.Drops[2].Round() && W.Drops[2].Site.X<-5. &&
                !W.FlyingDrops && !W.Pack.Bag[Grove::Log] && !W.Pack.Bag[Grove::Part];
            W.MoveOnMap(V(-193.,292.,242.));W.TestAim(V(22.,292.,18.));Wait=.5;break;
        case 8: Shot(TEXT("RollRest.png"));break;
        case 9:
            W.MoveOnMap(V(57.,292.,182.));W.TestAim(W.Drops.Num()>=2?W.Drops[1].Site:V::ZeroVector);Wait=.42;break;
        case 10:Key(EKeys::E,true);break;
        case 11:Key(EKeys::E,false);break;
        default:
            Good&=W.Pack.Right==Grove::Log && W.Pack.InHand(W.Pack.Right).Size.Length==840 && W.Drops.Num()==2;
            UE_LOG(LogTemp,Display,TEXT("OriginSmoke practice=%s left=%d impacts=%d"),Good?TEXT("PASS"):TEXT("FAIL"),W.Drops.Num(),W.DropImpacts);
            return true;
        }
        return false;
    }
    template<class Verify>
    static void Mechanics(AOriginWalker& W,Verify Test){
        using namespace Grove;
        auto Block=Slab(200,140,35,V::ZeroVector);
        Drop Flat;Flat.Plan=Block.Data->Plan;
        W.Toss(Flat,V(20.,292.,1.775),FQuat::Identity,V(.02,0.,0.));
        W.DropStep(.4);
        W.Toss(Flat,V(-15.,292.,1.775),FQuat::Identity,V(220.,0.,0.));
        W.DropStep(2.);
        Report(W,TEXT("impact"));
        Test(W.DropImpacts>0 && W.Drops[0].Site.X>28. && W.Drops[0].Site.X-W.Drops[1].Site.X>=19.98 &&
            !W.FlyingDrops,TEXT("a fast shard wakes a stationary shard without crossing it"));
        W.ResetAssembly();
        W.Toss(Flat,V(28.,292.,1.775),FQuat::Identity,V(.02,0.,0.));
        W.Toss(Flat,V(28.,292.,48.),FQuat::Identity,V(.02,0.,0.));
        W.DropStep(2.);
        Test(!W.FlyingDrops && W.Drops[1].Site.Z-W.Drops[0].Site.Z>=3.48,TEXT("vertical contact supports the upper shard"));
        W.RemoveDrop(0,true);W.SortDrops();W.DropStep(1.);
        Test(!W.FlyingDrops && W.Drops[0].Site.Z<1.8,TEXT("taking the bottom shard removes support"));
        W.ResetAssembly();
        Drop Long;Long.Length=2200;Long.Diameter=230;Long.Tip=190;
        W.Toss(Long,V(68.,292.,18.),FQuat::Identity,V::ZeroVector);
        W.DropStep(1.5);
        const V Point=W.Drops[0].Site;
        Test(!W.FlyingDrops && W.CollectDrop(0,false) && W.Pack.Right==Empty && W.Drops.Num()==1,
            TEXT("cannot put an overlength moving-world trunk into a hand"));
        Test(W.CutTimber(Point+V::UpVector*100.,-V::UpVector*180.) && W.Drops.Num()==2,
            TEXT("the axe can split a settled trunk"));
        W.DropStep(2.);
        Test(!W.FlyingDrops && W.Drops.Num()==2 && W.Drops[0].Length+W.Drops[1].Length==2200 &&
            W.Drops[1].Diameter==W.Drops[0].Tip && W.Drops[1].Tip==190 && W.Drops[1].Riven==1 && W.Drops[0].Riven==2,TEXT("cut conserves length and taper"));
        W.ResetAssembly();
        W.StartRollPractice();
        const auto Other=W.Drops[0];
        const FQuat R(V::UpVector,UE_DOUBLE_PI*.5);
        Drop Round;Round.Length=840;Round.Diameter=Round.Tip=220;
        double Ref=0.,Final=0.;
        for(int Hz:{120,60,30,15}){
            W.ResetAssembly();W.Drops.Add(Other);W.SortDrops();
            W.Toss(Round,V(-53.,292.,197.2),R,V(9.,0.,0.));
            double Peak=0.;
            for(int I=0;I<Hz;++I) W.DropStep(1./Hz);
            const auto& LogBody=W.Drops[1];
            const double X=LogBody.Site.X;
            Test(X>3. && LogBody.RollRate>1. && LogBody.Active && (Hz==120 || FMath::Abs(Ref-X)<1.e-5),
                TEXT("slope motion and rotation agree at fixed elapsed time"));
            Ref=X;
            for(int I=0;I<Hz*5;++I){W.DropStep(1./Hz);Peak=FMath::Max(Peak,W.Drops[0].Site.X);}
            UE_LOG(LogTemp,Display,TEXT("Rolling hz=%d x1=%.4f x2max=%.4f xEnd=%.4f hits=%d"),Hz,X,Peak,LogBody.Site.X,W.DropImpacts);
            Test(Peak>190. && !W.FlyingDrops && W.DropImpacts && W.Drops[0].Site.X-LogBody.Site.X>=20.98 &&
                (Hz==120 || FMath::Abs(Final-LogBody.Site.X)<1.e-5),TEXT("collision and final pose independent of tick rate"));
            Final=LogBody.Site.X;
        }
        W.ResetAssembly();W.Drops.Add(Other);W.SortDrops();
        W.ReleaseWood(false);
        W.DropStep(1.);
        Test(W.FlyingDrops && W.Drops.Num()==2 && W.Drops[1].Site.X>0. && W.Drops[1].Active,TEXT("crosses the region boundary under gravity"));
        W.ReleaseWood(true);
        Test(W.Pack.Bare() && W.Drops.Num()==3 && W.FlyingDrops && W.SaveWorld() && !W.FlyingDrops,
             TEXT("save in motion settles all three once"));
        Report(W,TEXT("saved"));
    }
    template<class Driver,class TKey,class Verify>
    static bool Run(AOriginWalker& W,TKey Key,Verify Test,int Step,double& Wait,bool Read,bool Check){
        using namespace Grove;
        if(!Read && !Check){Mechanics(W,Test);return true;}
        if(Check){
            Test(W.Drops.Num()==2 && W.Pack.Right==Log && W.Pack.InHand(W.Pack.Right).Size.Length==840 &&
                 W.Pack.Bag[Log]==0,TEXT("after another restart exactly one log in hand"));
            for(const auto& D:W.Drops) Test(D.Length!=840,TEXT("no stale copy remains in the starting region"));
            // Use the actual terrain under a severed midsection across
            // the slope. The unchanged test tree is at the local origin.
            W.ResetAssembly();
            auto& Fallen=W.Stems[0];W.FocusTree=0;
            Fallen.Face=-UE_DOUBLE_PI*.5;
            Fallen.Pieces.Add({192.,72.,false});
            W.DentGround();W.BuildLogs();W.FreeTimber();W.FreeTimber();
            Test(Fallen.Pieces[0].Taken && W.Drops.Num()==1 && W.Drops[0].Riven==3 && W.FlyingDrops,
                 TEXT("a severed trunk transfers out of its dent only once"));
            W.DropStep(5.);
            Report(W,TEXT("felled"));
            Test(W.Drops.Num()==1 && W.Drops[0].Site.X>60. && !W.FlyingDrops && W.Drops[0].Length==720,
                 TEXT("severed segment rolls on the altered ground and settles"));
            return true;
        }
        if(Step==0){
            Report(W,TEXT("reload"));
            Test(W.Drops.Num()==3 && !W.FlyingDrops && W.Pack.Bare(),TEXT("three ground items after restart"));
            Driver::Goto(W,V(84000.,92000.,0.));
            Driver::Goto(W,V(57.,292.,0.));
            Test(W.Drops.Num()==3,TEXT("three ground items after stream round trip"));
            int Found=0;
            for(const auto& D:W.Drops){
                if(D.Length==840 && D.Site.X>118. && FMath::Abs(D.Roll)>.01){Found|=1;W.TestAim(D.Site);}
                if(D.Length==780 && D.Site.X>176.) Found|=2;
                if(!D.Round() && D.Site.X<-5. && D.Normal.X>.2) Found|=4;
            }
            Test(Found==7,TEXT("reload preserves taper fields, roll, slope and positions"));
            Wait=.5;
        }else if(Step==1) Key(EKeys::E,true);
        else if(Step==2) Key(EKeys::E,false);
        else{
            Test(W.Pack.Right==Log && !W.Pack.Bag[Log] && W.Drops.Num()==2 && W.SaveWorld(),
                TEXT("pickup after restart reaches hand only"));
            return true;
        }
        return false;
    }
};
#endif
