// SPDX-License-Identifier: MPL-2.0
#pragma once
#if !UE_BUILD_SHIPPING
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "AssemblySmoke.h"
#include "MotorSmoke.h"
#include "WorldTrial.h"

// Explicit opt-in for a single standalone game process. All events stay in UE.
namespace Grove {
inline void SmokeTick(AOriginWalker& Pawn, APlayerController& PC, float Dt) {
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("OriginSmoke"));
    if(!Enabled) return;
    static int Stage=0,Harvest=0,BuildTest=0,BenchTest=0;
    static double Wait=2.5;
    static bool Good=true,SeenClod=false,LeftSite=false;
    static double InitialX=0,Before=0;
    const bool WasGood=Good;
    if(Pawn.Options.Waiting && !FParse::Param(FCommandLine::Get(),TEXT("OriginSimpleLab"))){
        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::F,IE_Released,0.f,false,FPlatformTime::Cycles64()));
        Wait=FMath::Max(Wait,.06);return;
    }
    Wait-=FMath::Min(Dt,.05f);
    if(Wait>0){
        if(!SeenClod && Pawn.Planning && BuildTest==75 && Pawn.Pass>=.45){
            SeenClod=true;
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Laying.png")),false,false);
        }
        return;
    }
    auto Key=[&](FKey K,bool Down){
        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Shot=[](const TCHAR* Name){
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/Name),false,false);
    };
    UE_LOG(LogTemp,Display,TEXT("OriginSmoke stage=%d cuts=%d fall=%.2f at %s"),Stage,Pawn.Stem().State.Cuts,Pawn.Stem().State.Fall,*Pawn.MapPosition().ToString());
    Wait=.12;
    if(ExitStep>=0){CheckExit(Pawn,Key,Shot,Wait,Good);return;}
    if(Pawn.GameMenu.Practice){
        if(FParse::Param(FCommandLine::Get(),TEXT("OriginSimpleLab")) && FParse::Param(FCommandLine::Get(),TEXT("OriginWorkshopLab"))){
            if(FOriginWorkshopTrial::Simple(Pawn,Key,Shot,Wait,Good)) ExitStep=0;
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("OriginWorkshopLab"))){
            if(FOriginWorkshopTrial::Practice(Pawn,Key,Shot,Wait,Good)) ExitStep=0;
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("OriginCargoLab"))){
            if(FOriginCargoTrial::Practice(Pawn,Key,Shot,Wait,Good)) ExitStep=0;
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("OriginProductionLab"))){
            if(FOriginProductionTrial::Practice(Pawn,Key,Shot,Wait,Good)) ExitStep=0;
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("OriginRollLab"))){
            if(FOriginMotionTrial::Practice(Pawn,Key,Shot,Wait,Good)) ExitStep=0;
            return;
        }
        static int PracticeStep=0;
        switch(PracticeStep++){
        case 0:
            Good&=Pawn.Saves.Path.IsEmpty() && !Pawn.WriterLease && !Pawn.SaveWorld() && Pawn.Rig.Open &&
                Pawn.Rig.ShowLoad && Pawn.Rig.Reading.Safe() && Pawn.Rig.Probe.Kg==10. && Pawn.Objects.Num()==3;
            Shot(TEXT("PracticeLoad.png"));break;
        case 1:Key(EKeys::Escape,true);break;
        case 2:Key(EKeys::Escape,false);Good&=Pawn.Pocket.Open;break;
        case 3:Key(EKeys::Escape,true);break;
        case 4:Key(EKeys::Escape,false);Good&=!Pawn.Pocket.Open && !Pawn.Rig.Open;Wait=.38;break;
        case 5:Shot(TEXT("PracticeBridge.png"));Key(EKeys::W,true);Wait=.66;break;
        case 6:Key(EKeys::W,false);break;
        case 7:
            Good&=FMath::Abs(Pawn.MapPosition().Z-186.)<.01 && Pawn.Objects.Num()==3;
            UE_LOG(LogTemp,Display,TEXT("Practice walk eye=%.3f structures=%d"),Pawn.MapPosition().Z,Pawn.Objects.Num());
            Key(EKeys::SpaceBar,true);Wait=.15;break;
        case 8:Key(EKeys::SpaceBar,false);Good&=Pawn.MapPosition().Z>205.;Wait=.9;break;
        case 9:
            Good&=FMath::Abs(Pawn.MapPosition().Z-186.)<.01;
            Pawn.MoveOnMap(GroveArt::BenchClearing+FVector(-158.,0.,164.));
            Pawn.TestAim(GroveArt::BenchClearing+FVector(-36.,-53.,6.));Wait=.32;break;
        case 10:Key(EKeys::LeftShift,true);Key(EKeys::G,true);Wait=.1;break;
        case 11:Key(EKeys::LeftShift,false);Key(EKeys::G,false);Wait=1.5;break;
        case 12:
            Good&=Pawn.Objects.Num()==1 && Pawn.Pack.Bag[Part]==2 && Pawn.Saves.Path.IsEmpty() &&
                Pawn.TestDropped()==5 && Pawn.TestDropped(true)==2;
            UE_LOG(LogTemp,Display,TEXT("Practice debris total=%d snapped=%d left=%d bag=%d"),Pawn.TestDropped(),Pawn.TestDropped(true),Pawn.Objects.Num(),Pawn.Pack.Bag[Part]);
            Pawn.TestAim(GroveArt::BenchClearing);Wait=.38;break;
        case 13:Shot(TEXT("PracticeDebris.png"));break;
        case 14:
            Pawn.MoveOnMap(FVector(-80.,408.,164.));Pawn.TestAim(FVector(36.,408.,6.));Key(EKeys::K,true);break;
        case 15:Key(EKeys::K,false);Wait=.3;break;
        case 16:Key(EKeys::LeftShift,true);Key(EKeys::RightMouseButton,true);break;
        case 17:Key(EKeys::RightMouseButton,false);Key(EKeys::LeftShift,false);Wait=.8;break;
        case 18:Key(EKeys::Escape,true);break;
        case 19:
            Key(EKeys::Escape,false);Pawn.MoveOnMap(FVector(-53.,316.,164.));
            Pawn.TestAim(FVector(72.,405.,14.));Wait=.5;break;
        default:
            Shot(TEXT("PracticeWall.png"));
            UE_LOG(LogTemp,Display,TEXT("Practice wall total=%d column=%d planning=%d"),Pawn.TestDropped(),Pawn.Masonry.Height({2,17}),Pawn.Planning);
            Good&=Pawn.TestDropped()==12 && Pawn.Masonry.Height({2,17})==0 && Pawn.Masonry.Height({3,17})==4 && !Pawn.Planning && !Pawn.Pack.Bag[Clay];
            UE_LOG(LogTemp,Display,TEXT("OriginSmoke practice=%s left=%d parts=%d"),Good?TEXT("PASS"):TEXT("FAIL"),Pawn.Objects.Num(),Pawn.Pack.Bag[Part]);
            ExitStep=0;
        }
        return;
    }
    if(FOriginWorldTrial::Step(Pawn,Key,Shot,Wait,Good)) return;
    if(RunDisplay(Pawn,Key,Shot,Wait,Good)) return;
    if(RunMotor(Pawn,Key,Shot,Wait,Good)) return;
    if(RunMateDrag(Pawn,PC,Key,Shot,Wait,Good)) return;
    if(RunSection(Pawn,PC,Key,Shot,Wait,Good)) return;
    if(RunStudio(Pawn,Key,Shot,Wait,Good)) return;
    if(RunMates(Pawn,Key,Shot,Wait,Good)) return;
    if(RunFitting(Pawn,Key,Shot,Wait,Good)) return;
    static int AxeStep=0;
    if((Stage==13 || (Stage==78 && Harvest==12)) && AxeStep<(Stage==13?14:10)){
        static constexpr double Marks[]={353.,176.5,529.5,88.25,264.75,441.25,617.75};
        // On the second tree cut a 50 cm blank off-centre.
        const double X=64.+((Stage==78 && AxeStep/2==4)?226.5:Marks[AxeStep/2]);
        const bool Down=AxeStep%2==0;
        if(Down){
            Pawn.MoveOnMap(FVector(X,-84,164));
            Pawn.TestAim(FVector(X,0,12.));
            Wait=.69;
        }else{
            Good &= Pawn.Stem().Pieces.Num()==2+AxeStep/2;
            if(Stage==78 && AxeStep==9) Good &= Pawn.Stem().Pieces.Num()==6 && FMath::Abs(Pawn.Stem().Pieces[2].Length-50.)<.01;
            UE_LOG(LogTemp,Display,TEXT("OriginSmoke split=%d logs=%d"),AxeStep/2,Pawn.Stem().Pieces.Num());
            if(WasGood && !Good) UE_LOG(LogTemp,Display,TEXT("OriginSmoke axe failure at %d"),AxeStep);
            Pawn.MoveOnMap(FVector(170,0,164)); Pawn.TestLook(-28);
        }
        Key(EKeys::LeftMouseButton,Down);
        ++AxeStep;return;
    }
    if(Stage==0){
        InitialX=Pawn.MapPosition().X;
        Good &= Pawn.InReach && Pawn.Stem().State.Cuts==0 && !Pawn.HasClayMesh() && !Pawn.Pack.Bag[Clay];
        Good &= !Pawn.TableBuild.Started() && !Pawn.BenchVisible() && !Pawn.AtTable;
        Shot(TEXT("Standing.png"));
        Key(EKeys::Tab,true);
    } else if(Stage<=10){
        if(Stage==1){Shot(TEXT("ControlsCN.png"));Key(EKeys::Tab,false);}
        Key(EKeys::LeftMouseButton,Stage%2==1);
        if(Stage%2==0) Wait=.65;
        else Good &= Pawn.Stem().State.Cuts==(Stage-1)/2;
        if(Stage==7) Shot(TEXT("Notch.png"));
    } else if(Stage==11){
        Good &= Pawn.Stem().State.Cuts==5;
        Wait=2;
    } else if(Stage==12){
        Good &= Pawn.Stem().State.Fall>=1;
        Good &= Pawn.Stem().Pieces.Num()==1 && Pawn.Stem().Pieces[0].Length==706;
        Good &= Pawn.SoilOffset(FVector(145,0,0))<-5 && Pawn.SoilOffset(FVector(145,80,0))==0;
        Shot(TEXT("Fallen.png"));
    } else if(Stage<23){
        Key(EKeys::E,Stage==13);
        if(Stage==14){Good &= Pawn.Stem().Pieces.Num()==8 && Pawn.Pack.Bare();Stage=22;}
    } else if((Stage==23 || (Stage==78 && Harvest==18)) && BenchTest<52){
        // Build with actual wood twice. Use opposite clearings to rule out a fixed station.
        static const FKey Sequence[]={
            EKeys::J,EKeys::One,EKeys::J,EKeys::E, // no axe, then no wood
            EKeys::Tab,EKeys::Tab,EKeys::E,EKeys::E,
            EKeys::Tab,EKeys::E,EKeys::E,EKeys::One,
            EKeys::J,EKeys::LeftMouseButton,EKeys::Escape,EKeys::T, // occupied ground
            EKeys::J,EKeys::LeftMouseButton,EKeys::LeftMouseButton,
            EKeys::Escape,EKeys::T,EKeys::J,EKeys::J,EKeys::LeftMouseButton,EKeys::J,EKeys::E
        };
        const double Y=Stage==23?-292.:292.;
        auto Site=[&](){Pawn.MoveOnMap(FVector(-35,Y,164));Pawn.TestLook(-46);};
        int N=BenchTest/2;
        bool Down=BenchTest%2==0;
        static int Choosing=0;
        if(Down && Sequence[N]==EKeys::J && Choosing<2){
            Key(EKeys::J,Choosing==0);
            if(Choosing==1){Good&=Pawn.Options.Open();if(N==12)Shot(TEXT("BuildChoices.png"));}
            ++Choosing;Wait=.09;return;
        }
        Choosing=0;
        Key(Sequence[N],Down);
        if(Down){
            if(N==13 || N==23) Wait=1.14;
            if(N==17) Wait=.21;
            if(N==18) Wait=1.92; // a single hold must never buy both parts
        }else{
            const int Count=Pawn.Pack.Bag[Log];
            UE_LOG(LogTemp,Display,TEXT("OriginSmoke benchstep=%d logs=%d visible=%d ready=%d building=%d site=%d"),
                N,Count,Pawn.BenchVisible(),Pawn.TableBuild.Ready(),Pawn.Building,Pawn.BenchSite);
            if(N<=2) Good &= !Pawn.Building && !Pawn.BenchVisible();
            if(N==3) Pawn.MoveOnMap(FVector(100,0,164));
            if(N==5) Good &= Pawn.Stem().Pieces[0].Length==88.25 && Pawn.Stem().Pieces[1].Length==88.25;
            if(N==7) Pawn.MoveOnMap(FVector(281,0,164));
            if(N==10) Good &= Count==2 && Pawn.Logs==2 && Pawn.Pack.Bare();
            if(N==12 || N==13) Good &= Pawn.Building && !Pawn.BenchSite && Count==2 && !Pawn.TableBuild.Started();
            if(N==14){Good &= !Pawn.Building && !Pawn.BenchVisible();Site();}
            if(N==15){
                Good &= !Pawn.AtTable && !Pawn.Pack.OnTable && Count==2;
                Pawn.HintTime=0;Shot(TEXT("BeforeBench.png"));
            }
            if(N==16){
                Good &= Pawn.Building && Pawn.BenchSite && !Pawn.BenchVisible();
                Pawn.HintTime=0;Shot(TEXT("BenchSite.png"));
            }
            if(N==17) Good &= Count==2 && !Pawn.TableBuild.Started();
            if(N==18){
                Good &= Count==1 && Pawn.TableBuild.Started() && !Pawn.TableBuild.Ready() && Pawn.BenchVisible();
                Good &= Pawn.SoilCovered(85,Y) && !Pawn.AtTable;
                Pawn.HintTime=0;Shot(TEXT("BenchFrame.png"));
            }
            if(N==20){
                Good &= !Pawn.Building && !Pawn.AtTable && Count==1 && !Pawn.Pack.OnTable;
                Pawn.MoveOnMap(FVector(-360,Y,164));
            }
            if(N==21){Good &= !Pawn.Building && Pawn.BenchVisible();Site();}
            if(N==22) Good &= Pawn.Building && Pawn.BenchSite;
            if(N==23){
                Good &= Pawn.AtTable && !Pawn.Building && Pawn.TableBuild.Ready() && Pawn.BenchVisible() && !Count;
                Good &= (Pawn.Station-FVector(85,Y,0)).Size2D()<.25;
                Pawn.HintTime=0; Shot(TEXT("HandmadeBench.png"));
            }
            if(N==24) Good &= !Pawn.Building && Pawn.TableBuild.Ready();
            if(N==25){
                Good &= Pawn.Pack.Bare();
                Pawn.MoveOnMap(FVector(170,0,164));Pawn.TestLook(-28);
            }
            if(WasGood && !Good) UE_LOG(LogTemp,Display,TEXT("OriginSmoke bench failure at %d"),N);
        }
        ++BenchTest;
        --Stage;
    } else if(Stage==23 && TestActualWood(Pawn,Key,Shot,Wait,Good)){
        return;
    } else if(Stage<65){
        // One press/release cycle per action. Move between log and bench fixtures.
        const FKey Keys[]={EKeys::E,EKeys::Q,EKeys::E,EKeys::E,
            EKeys::E,EKeys::Q,EKeys::F,EKeys::T,EKeys::T,EKeys::T,EKeys::G,EKeys::T,
            EKeys::T,EKeys::F,EKeys::T,EKeys::F,EKeys::Four,EKeys::E,EKeys::One,EKeys::E,EKeys::F};
        int N=(Stage-23)/2+2;
        bool Down=Stage%2==1;
        if(N==6 && Down) Pawn.MoveOnMap(FVector(590,0,164));
        Key(Keys[N-2],Down);
        if(!Down){

            if(N==3){Good &= Pawn.Logs==6 && Pawn.Pack.Left==Grove::Log && Pawn.Pack.Right==Grove::Log; Shot(TEXT("Hands.png"));}
            if(N==4) Good &= Pawn.Pack.Left==Grove::Log && Pawn.Pack.Right==Grove::Empty;
            if(N==5){
                Good &= Pawn.Pack.Bag[Grove::Log]==2;
                Pawn.MoveOnMap(FVector(80,36,164));
                Pawn.HintTime=0;
                Shot(TEXT("Soil.png"));
                Wait=.45;
            }
            if(N==7){
                Good &= Pawn.SoilOffset(FVector(145,0,0))<-5;
                Good &= Pawn.Logs==8;
                Pawn.MoveOnMap(FVector(-50,-292,164));
            }
            if(N==8) Good &= Pawn.Pack.OnTable==0 && Pawn.Pack.Bag[Grove::Plank]==0 && Pawn.Pack.Right==Grove::Plank;
            if(N==8){
                // Separate table fixture after consuming the hand recipe.
                Pawn.Pack.Right=Grove::Log; Pawn.Pack.Left=Grove::Log;
            }
            if(N==12) Key(EKeys::Tab,true);
            if(N==15) Key(EKeys::Tab,false);
            if(N==12) Good &= Pawn.Pack.OnTable==2 && Pawn.Pack.Bag[Grove::Log]==2;
            if(N==14){Good &= Pawn.Pack.OnTable==4; Shot(TEXT("Bench.png"));}
            if(N==15) Good &= Pawn.Pack.OnTable==0 && Pawn.Pack.Bag[Grove::Crate]==1;
            if(N==17) Good &= Pawn.Pack.Bag[Grove::Crate]==1 && Pawn.Pack.OnTable==0;
            if(N==18) Good &= Pawn.Pack.Right==Grove::Crate && !Pawn.Pack.Bag[Grove::Crate];
            if(N==20) Good &= Pawn.Pack.Left==Grove::Hatchet;
            if(N==22) Pawn.MoveOnMap(FVector(InitialX,0,164));
        }
    } else if(Stage==65){
        BenchTest=0; AxeStep=0;
        Key(EKeys::R,true); Key(EKeys::S,true); Key(EKeys::LeftControl,true);
        Wait=.4;
    } else if(Stage==66){
        Good &= !Pawn.TableBuild.Started() && !Pawn.BenchVisible() && !Pawn.AtTable;
        Good &= Pawn.Stem().Pieces.IsEmpty() && Pawn.SoilOffset(FVector(145,0,0))<-5;
        Good &= Pawn.Logs==0 && Pawn.Nearby==-1 && Pawn.Pack.Bag[Grove::Crate]==0;
        Good &= Pawn.MapPosition().X<InitialX-20 && Pawn.MapPosition().Z<130 && Pawn.Stem().State.Cuts==0;
        Key(EKeys::R,false); Key(EKeys::S,false); Key(EKeys::LeftControl,false);
        Key(EKeys::LeftMouseButton,true);
        Wait=.65;
    } else if(Stage==67){
        Key(EKeys::LeftMouseButton,false);
        Good &= Pawn.Stem().State.Cuts==0 && Pawn.MapPosition().Z>150;
        Pawn.MoveOnMap(FVector(85,0,164)); Pawn.TestLook(-67);
        Key(EKeys::E,true);
        Before=Pawn.SoilOffset(FVector(154,0,0));
    }else if(Stage==68){
        Key(EKeys::E,false); Key(EKeys::LeftMouseButton,true); Wait=.2;
    }else if(Stage==69){
        Key(EKeys::LeftMouseButton,false);
    }else if(Stage==70){
        Good &= Pawn.CanWork && Pawn.Body.Energy==100 && Pawn.SoilOffset(FVector(154,0,0))==Before;
        Key(EKeys::LeftMouseButton,true); Wait=.68;
    }else if(Stage==71){
        Good &= Pawn.Body.Energy==90 && Pawn.Body.Grime[0]>0 && Pawn.Body.Grime[1]==0;
        Good &= Pawn.SoilOffset(FVector(154,0,0))>Before && Pawn.SoilOffset(FVector(154,0,0))<0;
        Key(EKeys::LeftMouseButton,false); Key(EKeys::Tab,true);
    }else if(Stage==72){
        Shot(TEXT("Mud.png"));
    }else if(Stage==73){
        Key(EKeys::Tab,false); Key(EKeys::Five,true);
    }else if(Stage==74){
        Good &= Pawn.Pack.Right==Shovel;
        Key(EKeys::Five,false); Key(EKeys::LeftMouseButton,true); Wait=.32;
    }else if(Stage==75){
        Shot(TEXT("Spade.png")); Wait=.48;
    }else if(Stage==76){
        Key(EKeys::LeftMouseButton,false);
        Good &= Pawn.SoilOffset(FVector(154,0,0))==0 && Pawn.SoilOffset(FVector(350,0,0))<-3;
        Good &= Pawn.Body.Grime[1]==0 && Pawn.Body.Energy>=90;
        Key(EKeys::E,true);
    }else if(Stage==77){
        Key(EKeys::E,false);
        Shot(TEXT("Level.png"));
        Pawn.MoveOnMap(FVector(-120,0,164)); Pawn.TestLook(-28);
    }else if(Stage==78 && Harvest<34){
        // Obtain three short logs and leave the fourth for splitting.
        static const FKey Sequence[]={
            EKeys::One,EKeys::LeftMouseButton,EKeys::LeftMouseButton,EKeys::LeftMouseButton,
            EKeys::LeftMouseButton,EKeys::LeftMouseButton,EKeys::E,EKeys::Tab,EKeys::Tab,
            EKeys::E,EKeys::E,EKeys::E,EKeys::E,EKeys::Tab,EKeys::E,EKeys::E,EKeys::Tab
        };
        int Index=Harvest/2;
        bool Down=Harvest%2==0;
        Key(Sequence[Index],Down);
        if(!Down){
            if(Index>=1 && Index<=5) Wait=Index==5?2.2:.64;
            if(Index==6) Pawn.MoveOnMap(FVector(170,0,164));
            if(Index==12) Pawn.MoveOnMap(FVector(470,0,164));
            if(Index==16){
                Good &= Pawn.Pack.Bag[Log]==3 && Pawn.Logs==5;
                Pawn.MoveOnMap(FVector(658,0,164)); Pawn.TestLook(-45);
            }
        }
        ++Harvest;
        --Stage;
    }else if(Stage==78 && BuildTest<120){
        // Obtain the fourth log for the mold. Only regular input supplies the kiln test.
        static const FKey Actions[]={
            EKeys::E,EKeys::E,EKeys::One,EKeys::Two,EKeys::F,EKeys::E,
            EKeys::T,EKeys::T,EKeys::T,EKeys::T,EKeys::F,EKeys::F,
            EKeys::Five,EKeys::RightMouseButton,EKeys::RightMouseButton,EKeys::RightMouseButton,
            EKeys::RightMouseButton,EKeys::E,EKeys::F,EKeys::F,EKeys::G,
            EKeys::K,EKeys::LeftMouseButton,EKeys::LeftMouseButton,EKeys::RightMouseButton,
            EKeys::Escape,EKeys::T,EKeys::K
        };
        static const FKey Jobs[]={EKeys::Escape,EKeys::T,EKeys::F,EKeys::F,EKeys::G,
            EKeys::T,EKeys::V,EKeys::F,EKeys::V,EKeys::V,EKeys::G,
            EKeys::K,EKeys::RightMouseButton,EKeys::Escape,EKeys::T,EKeys::Tab};
        int N=BuildTest/2;
        bool Down=BuildTest%2==0;
        static int Dug=0;
        auto& Pack=Pawn.Pack;
        auto& Field=Pawn.Masonry;
        auto Aim=[&](Spot Cell){
            Pawn.TestAim(Pawn.SpotPosition(Cell)+FVector(0,0,Field.Height(Cell)*ClayField::Rise));
        };
        auto Bench=[&](){Pawn.MoveOnMap(FVector(-35,292,164));Pawn.TestLook(-37);};
        auto Bank=[&](int Y){Pawn.MoveOnMap(FVector(-368,Y,164));Pawn.TestLook(-53);};
        auto Site=[&](){Pawn.MoveOnMap(FVector(-54,-288,164));Pawn.TestLook(-46);};
        static const Spot Border[]={{5,-11},{5,-12},{5,-13},{4,-11},{4,-13},{3,-11},{3,-12},{3,-13}};
        if(Down){
            // Duration depends on the weather and the measured moisture
            // of the fuel. Never issue a pickup while work is still active.
            if((N==20 && Pawn.Forms.Board==Wet) ||
               ((N==48 || N==53) && std::any_of(Field.Chambers.begin(),Field.Chambers.end(),[](const auto& Pair){return Pair.second.Oven.Busy();}))){
                Wait=.2;return;
            }
            if(N==19 || N==41 || N==46) Key(EKeys::Tab,true);
            if(N==36 && !LeftSite){
                LeftSite=true; Bank(-292); Wait=.35; return;
            }
            if(N==36 || N==48) Site();
            if(N==22 || N==23 || N==24) Aim({4,-12});
            if(N>=28 && N<44) Aim(Border[(N-28)%8]);
            if(N==56) Aim({3,-12});
            if(N==13) Wait=.81;
            if(N>=14 && N<=16) Wait=4.58;
            if(N==22) Wait=.15;
            if(N==23 || (N>=28 && N<44)) Wait=.67;
        }
        Key(N<28?Actions[N]:N<44?EKeys::LeftMouseButton:Jobs[N-44],Down);
        if(!Down){
            if(N==19 || N==41 || N==46) Key(EKeys::Tab,false);
            auto* Room=Pawn.ActiveChamber();
            const int Stock=Pack.Bag[Clay];
            auto Snap=[&](const TCHAR* Name){Pawn.HintTime=0;Shot(Name);};
            UE_LOG(LogTemp,Display,TEXT("OriginSmoke claystep=%d stock=%d logs=%d walls=%d chambers=%d aim=%d/%d"),
                N,Stock,Pack.Bag[Log],int(Field.Columns.size()),int(Field.Chambers.size()),Pawn.Target.X,Pawn.Target.Y);
            if(N==1) Good &= Pack.Bag[Log]==4 && Pawn.Logs==6 && Pack.Bare();
            if(N==4) Good &= Pack.Left==Hatchet && Pack.Bag[Slat]==4 && Pack.Bag[Log]==3;
            if(N==5) Bench();
            if(N==9){Good &= Pack.OnTable==4 && !Pack.Bag[Slat];Snap(TEXT("Slats.png"));}
            if(N==10){Good &= Pack.Bag[BrickMold]==1 && !Pack.OnTable;Snap(TEXT("Mold.png"));}
            if(N==11) Good &= !Stock && Pawn.Forms.InFrame==Empty && Pawn.Forms.Board==Empty;
            if(N==12) Site();
            if(N==13){Good &= !Stock && !Pawn.HasClayMesh();Bank(-292);}
            if(N==14){Shot(TEXT("ClayPit.png"));Bank(-248);}
            if(N==15) Bank(-336);
            if(N==16){Dug=Stock;Good &= Dug>=18 && Pawn.Soil.Height(-240,-292)<-8.;}
            if(N==17) Bench();
            if(N==18){Good &= Pawn.Forms.InFrame==Wet && Stock==Dug-1;Snap(TEXT("Pressed.png"));}
            if(N==19){
                Good &= Pawn.Forms.InFrame==Empty && Pawn.Forms.Board==Wet && Pack.Bag[BrickMold]==1;
                Snap(TEXT("Demoulded.png"));Wait=8.27;
            }
            if(N==20){Good &= Pack.Bag[Dry]==1 && Pawn.Forms.Board==Empty;Site();}
            if(N==21) Good &= Pawn.Planning && !Pawn.HasClayMesh();
            if(N==22) Good &= Stock==Dug-1 && Field.Columns.empty();
            if(N==23) Good &= Stock==Dug-2 && Field.Height({4,-12})==1;
            if(N==24) Good &= Stock==Dug-1 && !Pawn.HasClayMesh();
            if(N==26) Good &= !Room && Pack.Bag[Dry]==1;
            if(N>=28 && N<44){
                Good &= Stock==Dug-1-(N-27) && Field.Height(Border[(N-28)%8])==(N<36?1:2);
                Good &= Field.Chambers.size()==(N==43?1u:0u);
                if(N==32 || N==35 || N==41) Snap(N==32?TEXT("Wall.png"):N==35?TEXT("FirstRing.png"):TEXT("ClayStack.png"));
                if(N==35) Good &= Field.LowEdges.size()==8;
                if(N==43) Site();
            }
            if(N==44){Good &= SeenClod && Room && Room->Area()==1 && !Pawn.Planning;Snap(TEXT("Handbuilt.png"));}
            if(N==45) Good &= Room && Room->Oven.Load==Dry && !Pack.Bag[Dry];
            if(N==46){Good &= Room && Room->Oven.Pending==Brick && Pack.Bag[Log]==2;Snap(TEXT("Kiln.png"));}
            if(N==47){
                Good &= Room && Room->Oven.Pending==Brick && Pack.Bag[Log]==2;
                Pawn.MoveOnMap(FVector(-120,0,164));Wait=14.28;
            }
            if(N==48) Good &= Room && Pack.Bag[Brick]==1 && !Room->Oven.Locked();
            if(N==49) Good &= Room && Room->Oven.Load==Log && Pack.Bag[Log]==1;
            if(N==50) Good &= Room && Room->Oven.Limited && Stock==Dug-18;
            if(N==51) Good &= Room && Room->Oven.Pending==Charcoal && !Pack.Bag[Log];
            if(N==52){Good &= Room && Room->Oven.Limited && Stock==Dug-18;Snap(TEXT("Sealed.png"));Wait=12.28;}
            if(N==53) Good &= Room && !Room->Oven.Limited && Stock==Dug-17;
            if(N==54) Good &= Pack.Bag[Charcoal]==1 && Pack.Bag[Brick]==1;
            if(N==56) Good &= Field.Chambers.empty() && Stock==Dug-16;
            if(N==58) Good &= !Room;
            if(N==59){Pawn.MoveOnMap(FVector(-120,0,164));Pawn.TestLook(-28);}
        }
        ++BuildTest;
        Stage=BuildTest==120?103:77;
    }else if(Stage==104){
        Key(EKeys::R,true);
    }else if(Stage==105){
        Key(EKeys::R,false);
        Good &= !Pawn.TableBuild.Started() && !Pawn.BenchVisible() && !Pawn.AtTable;
        Good &= Pawn.Body.Grime[0]>0 && Pawn.SoilOffset(FVector(350,0,0))<-3;
        Good &= !Pawn.HasClayMesh() && Pawn.Masonry.Columns.empty() && !Pawn.AtKiln && !Pawn.Pack.Bag[Clay] && !Pawn.Pack.Bag[BrickMold];
        Good &= Pawn.Soil.Height(Terrain::BankX,Terrain::BankY)<-8.;
    }else if(Stage<=114){
        FOriginPose P;
        int Frame=Stage-2;
        P.Left.Valid=Frame!=106;
        double X=Frame==104?-90:Frame==105?-62:Frame==106?-50:Frame==107?-19:Frame==108?-95:Frame==109?-60:-24;
        P.Left.Palm.SetLocation(FVector(-81,0,115));
        P.Left.Contact.SetLocation(FVector(X,0,115));
        P.HasHead=true; P.Head.SetLocation(FVector(-120,0,164));
        P.Head.SetRotation(FRotator(0,90,0).Quaternion());
        Pawn.Controls->SubmitPose(P);
        if(Frame==108) Good &= Pawn.Stem().State.Cuts==0;
        if(Frame==112) Good &= Pawn.Stem().State.Cuts==1;
        Wait=.035;
    }else{
        Pawn.Controls->EndTracking();
        ExitStep=0;
    }
    if(WasGood && !Good) UE_LOG(LogTemp,Display,TEXT("OriginSmoke failure at %d soil=%.3f energy=%.1f"),Stage,Pawn.SoilOffset(FVector(154,0,0)),Pawn.Body.Energy);
    ++Stage;
}
}
#endif
