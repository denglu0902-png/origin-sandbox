// SPDX-License-Identifier: MPL-2.0
#pragma once
#if !UE_BUILD_SHIPPING
namespace Grove {
// Drive the same key mapping and hit areas as mouse play. Setup seeds materials
// only. The main smoke run then uses actual felled stock to replay a template.
template<typename TKey,typename TShot>
struct StudioSteps {
    AOriginWalker& W;
    TKey Key;
    TShot Shot;
    double& Wait;
    bool& Good;
    int N,Index=0;
    bool Down;
    bool Here(){return Index++==N;}
    void Tap(FKey K){if(Here()) Key(K,Down);}
    void Click(Joinery::Area A){
        if(Here()){
            if(Down && A.Y==Joinery::Command(0).Y && A.W==Joinery::Command(0).W){
                int IndexInTab=FMath::RoundToInt((A.X-10.)/87.);
                int Slot=W.Sketch.CommandSlot(IndexInTab);
                if(Slot<0) Good=false;
                else A=Joinery::Command(Slot);
            }
            if(Down) W.Sketch.Pointer=A.Mid();
            Key(EKeys::LeftMouseButton,Down);
        }
    }
    void Drag(Dot2 A,Dot2 B){
        if(Here()){W.Sketch.Pointer=W.Sketch.Local(Down?A:B);Key(EKeys::LeftMouseButton,Down);}
    }
    void Number(int I,int V){
        Click(Joinery::Field(I));
        static const FKey Digit[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
        if(V>=100) Tap(Digit[(V/100)%10]);
        if(V>=10) Tap(Digit[(V/10)%10]);
        Tap(Digit[V%10]);Tap(EKeys::Enter);
    }
    void Feature(){Click(Joinery::Main);Click(Joinery::Check);}
    void Save(int Slot){
        Click(Joinery::LibraryButton);Click(Joinery::SlotButton(Slot));Click(Joinery::Store);
        if(Here() && (!Down || W.Sketch.Confirm>=0)){
            W.Sketch.Pointer=Joinery::Store.Mid();Key(EKeys::LeftMouseButton,Down);
        }
        Tap(EKeys::Escape);
    }
    void Load(int Slot){Click(Joinery::LibraryButton);Click(Joinery::SlotButton(Slot));Click(Joinery::Load);}
    void Test(bool OK,const TCHAR* Title,const TCHAR* File=nullptr){
        if(!Here() || !Down) return;
        auto& D=W.Sketch;
        UE_LOG(LogTemp,Display,TEXT("Studio %s %s step=%d page=%d mesh=%d cuts=%d grade=%d parts=%d info=%s"),
            Title,OK?TEXT("OK"):TEXT("failure at"),N,int(D.Page),D.MeshOK,int(D.Plan.Cuts.size()),int(D.Grade),W.Pack.Bag[Part],*D.Notice);
        Good &= OK;
        if(File){
            D.Pointer={1097,751};D.NoticeTime=0;W.HintTime=0;Shot(File);
        }
    }
};
// Finish every run via the same two-step exit path as the player.
inline int ExitStep=-1;
template<typename TKey,typename TShot>
void CheckExit(AOriginWalker& W,TKey Key,TShot Shot,double& Wait,bool& Good){
    auto& Menu=W.GameMenu;
    auto Click=[&](double X,double Y,bool Down){
        Menu.Pointer={X,Y};Key(EKeys::LeftMouseButton,Down);
    };
    Wait=.085;
    switch(ExitStep++){
        case 0:Key(EKeys::Escape,true);break;
        case 1:Key(EKeys::Escape,false);Good &= Menu.Open && !Menu.ConfirmExit;Shot(TEXT("Menu.png"));break;
        case 2:Click(720,Menu.Practice?430:502,true);break;
        case 3:Click(720,Menu.Practice?430:502,false);Good &= Menu.ConfirmExit;Shot(TEXT("Quit.png"));break;
        case 4:Key(EKeys::Escape,true);break;
        case 5:Key(EKeys::Escape,false);Good &= Menu.Open && !Menu.ConfirmExit;break;
        case 6:Click(720,285,true);break;
        case 7:Click(720,285,false);Good &= !Menu.Open;break;
        case 8:Key(EKeys::Escape,true);break;
        case 9:Key(EKeys::Escape,false);Good &= Menu.Open;break;
        case 10:Click(720,Menu.Practice?430:502,true);break;
        case 11:Click(720,Menu.Practice?430:502,false);Good &= Menu.ConfirmExit;break;
        case 12:
            UE_LOG(LogTemp,Display,TEXT("OriginSmoke result=%s"),Good?TEXT("PASS"):TEXT("FAIL"));
            Click(850,500,true);Wait=999;
            break;
    }
}
// Separate opt-in with a disposable .ini. Never change the player's real
// video configuration or switch the physical display in a test.
template<typename TKey,typename TShot>
bool RunDisplay(AOriginWalker& W,TKey Key,TShot Shot,double& Wait,bool& Good){
    static int Phase=0;
    if(Phase<0 || !FParse::Param(FCommandLine::Get(),TEXT("OriginDisplay"))) return false;
    FString TestFile;
    if(!FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")) || !FParse::Param(FCommandLine::Get(),TEXT("OriginSection")) ||
       !FParse::Value(FCommandLine::Get(),TEXT("GameUserSettingsINI="),TestFile) ||
       FPaths::GetCleanFilename(TestFile)!=TEXT("OriginDisplayTest.ini")){
        UE_LOG(LogTemp,Error,TEXT("OriginSmoke display missing isolated settings"));Good=false;Phase=-1;return false;
    }
    const int N=Phase/2;const bool Down=Phase%2==0;
    StudioSteps<TKey,TShot> S{W,Key,Shot,Wait,Good,N,0,Down};
    auto& V=W.GameMenu;
    Wait=.075;
    auto Click=[&](double X,double Y){
        if(!S.Here()) return;
        V.Pointer={X,Y};Key(EKeys::LeftMouseButton,Down);
    };
    auto Check=[&](bool OK,const TCHAR* Name,const TCHAR* File=nullptr){
        if(!S.Here() || !Down) return;
        Good &= OK;
        UE_LOG(LogTemp,Display,TEXT("Display %s %s %dx%d speed=%d preview=%d"),Name,
            OK?TEXT("OK"):TEXT("failure at"),V.Current.X,V.Current.Y,V.Speed,V.Preview);
        if(File) Shot(File);
    };
    S.Tap(EKeys::Escape);
    Check(V.Open && !V.Preview && !V.Settings,TEXT("Esc"));
    Click(720,430);
    Check(V.Settings,TEXT("settings"),TEXT("Display.png"));
    Click(516,533);
    Check(V.Speed==50,TEXT("slow UI speed"));
    Click(723,533);
    Check(V.Speed==75,TEXT("UI speed"));
    Click(860,322);
    Check(V.Preview && V.Current==FIntPoint(2560,1440),TEXT("2K"),TEXT("Confirm2K.png"));
    S.Tap(EKeys::Enter);
    Check(!V.Preview && V.Current==FIntPoint(2560,1440),TEXT("confirmed 2K"));
    Click(535,402);
    Check(V.Preview && V.Current==FIntPoint(3840,2160),TEXT("4K"));
    S.Tap(EKeys::Escape);
    Check(V.Open && !V.Preview && V.Current==FIntPoint(2560,1440),TEXT("revert to 2K"));
    Click(535,322);
    Check(V.Preview && V.Current==FIntPoint(1920,1080),TEXT("1080p"));
    if(S.Here() && Down) V.Deadline=FPlatformTime::Seconds()-.1;
    Check(V.Open && !V.Preview && V.Current==FIntPoint(2560,1440),TEXT("timeout"));
    Click(535,402);Click(847,499);
    Check(!V.Preview && V.Current==FIntPoint(3840,2160),TEXT("confirmed 4K"));
    S.Tap(EKeys::Escape);
    Check(V.Open && !V.Settings,TEXT("back to pause"));
    S.Tap(EKeys::Escape);
    Check(!V.Open,TEXT("close"));
    if(N>=S.Index){
        Phase=-1;
        UE_LOG(LogTemp,Display,TEXT("OriginSmoke display=%s"),Good?TEXT("PASS"):TEXT("FAIL"));
    }else ++Phase;
    return true;
}
// Real button events and raw mouse samples on the board/leg shown in the
// adjustment screen. Only the stock is seeded, not the joint or its offsets.
template<typename TKey,typename TShot>
bool RunMateDrag(AOriginWalker& W,APlayerController& PC,TKey Key,TShot Shot,double& Wait,bool& Good){
    using namespace Mating;
    static int Phase=0;
    static FVector Fixed,Eye,Grip;
    static FIntPoint Saved;
    if(Phase<0) return false;
    const bool Down=Phase%2==0;
    const int N=Phase/2;
    StudioSteps<TKey,TShot> S{W,Key,Shot,Wait,Good,N,0,Down};
    auto& D=W.Rig;
    Wait=.045;
    int SX=0,SY=0;PC.GetViewportSize(SX,SY);
    const double Scale=FMath::Min(SX/1440.,SY/810.)*100./W.GameMenu.Speed;
    auto Move=[&](P2 Diff){
        if(!S.Here() || !Down) return;
        auto Axis=[&](FKey K,double Pixels){
            PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
                float(FMath::RoundToInt(Pixels*Scale)),.016f,1,FPlatformTime::Cycles64()));
        };
        Axis(EKeys::MouseX,Diff.X);Axis(EKeys::MouseY,-Diff.Y);
    };
    auto Mouse=[&](P2 Cursor){
        if(S.Here()){D.Pointer=Cursor;Key(EKeys::LeftMouseButton,Down);}
    };
    auto BagClick=[&](Joinery::Area A){
        if(S.Here()){W.Pocket.Pointer=A.Mid();Key(EKeys::LeftMouseButton,Down);}
    };
    auto Release=[&](){if(S.Here() && Down) Key(EKeys::LeftMouseButton,false);};
    if(S.Here() && Down){
        auto Supply=[&](int L,int B,int T){
            W.Pack.Store(Part,WoodObject{StockSize{L,B,T},WoodPlan{Shape::Rect(0,0,L,B),T,{}}});
        };
        Supply(600,50,50);Supply(900,500,30);
    }
    S.Tap(EKeys::B);S.Tap(EKeys::B);
    S.Test(W.Pocket.Open && !W.GameMenu.Open,TEXT("B only opens pack"));
    BagClick(Satchel::Slot(0));S.Tap(EKeys::F);
    Mouse(TurnY.Mid());S.Tap(EKeys::Escape);
    S.Test(W.Pocket.Open && !D.Open && D.Parts.Num()==1 && !W.GameMenu.Open,TEXT("leg retained in pack"));
    BagClick(Satchel::Slot(1));S.Tap(EKeys::F);
    Mouse(TopView.Mid());Mouse(TopView.Mid());
    Mouse(D.Project({0,0,-15}));Mouse(D.Project({0,0,300}));
    auto Adjust=[&](){return D.Open && D.Page==Step::Adjust && D.Parts.Num()==2;};
    auto UV=[&](){
        if(!Adjust()) return FIntPoint(-9999,-9999);
        const auto& M=D.Parts[1].Mate;
        return FIntPoint(M.Offset[0],M.Offset[1]);
    };
    S.Test(Adjust() && !D.Clash && UV()==FIntPoint(0,0),TEXT("900 by 500 board on 50 mm leg"));
    if(S.Here() && Down && Adjust()){
        Fixed=D.Parts[0].Position;Eye=D.Eye;
        Grip=D.Parts[1].Point({165.,90.,15.});
        D.Pointer=D.Project(Grip);Key(EKeys::LeftMouseButton,true);
    }
    S.Test(D.Grab.Kind==Drag::Plane && UV()==FIntPoint(0,0),TEXT("off centre board grip"));
    Move({83.,-42.});
    S.Test(Adjust() && D.Eye.Equals(Eye) && D.Parts[0].Position.Equals(Fixed) &&
        (D.Project(D.Parts[1].Point({165.,90.,15.}))-D.Pointer).Size()<1.5 &&
        UV().X!=0 && UV().Y!=0 && !D.Clash,TEXT("perspective board drag"));
    Release();
    if(S.Here() && Down) Saved=UV();
    Move({46.,37.});
    S.Test(UV()==Saved && D.Grab.Kind==Drag::None,TEXT("board stops on release"),TEXT("MateDrag.png"));
    S.Tap(EKeys::B);
    S.Test(Adjust() && UV()==Saved,TEXT("B does not leave assembly"));
    Mouse(FineButton.Mid());Mouse(Value(0).Mid());S.Tap(EKeys::Seven);S.Tap(EKeys::Escape);
    S.Test(Adjust() && D.Editing<0 && UV()==Saved && !W.GameMenu.Open,TEXT("cancel offset entry"));
    for(int I=0;I<2;I++){
        P2 Root,Tip;
        if(S.Here() && Down && D.Handle(I,Root,Tip)){
            D.Pointer=Tip;Key(EKeys::LeftMouseButton,true);
        }
        S.Test(D.Grab.Kind==(I?Drag::VAxis:Drag::U),TEXT("axis hit"));
        Move({43.,-53.});
        S.Test((I?UV().Y!=Saved.Y && UV().X==Saved.X:UV().X!=Saved.X && UV().Y==Saved.Y),TEXT("axis lock"));
        S.Tap(EKeys::Escape);Release();
        S.Test(Adjust() && UV()==Saved && !W.GameMenu.Open,TEXT("Esc cancels single drag"));
    }
    if(S.Here() && Down){D.Pointer={220,633};Key(EKeys::LeftMouseButton,true);}
    Move({-35.,21.});Release();
    S.Test(Adjust() && !D.Eye.Equals(Eye) && UV()==Saved,TEXT("pan without changing joint"));
    Mouse(FitView.Mid());Mouse(Center.Mid());Mouse(FrontView.Mid());
    if(S.Here() && Down && Adjust()){D.Pointer=D.Project(D.Pivot());Key(EKeys::LeftMouseButton,true);}
    Move({56.,32.});Release();
    S.Test(Adjust() && UV()!=FIntPoint(0,0) && FMath::Max(FMath::Abs(UV().X),FMath::Abs(UV().Y))<300,TEXT("edge on visible axis"));
    Mouse(Center.Mid());Mouse(FitView.Mid());
    S.Tap(EKeys::Escape);S.Test(W.Pocket.Open && !D.Open && W.Pack.Bag[Part]==2,TEXT("assembly to bag"));
    BagClick(Satchel::Resume);
    S.Test(Adjust() && !D.Clash,TEXT("resume unconfirmed joint"));
    S.Tap(EKeys::Escape);S.Tap(EKeys::Escape);
    S.Test(!D.Open && !W.Pocket.Open && !W.GameMenu.Open,TEXT("back to world"));
    S.Tap(EKeys::R);
    if(N>=S.Index){
        Phase=-1;
        UE_LOG(LogTemp,Display,TEXT("OriginSmoke drag=%s viewport=%dx%d"),Good?TEXT("PASS"):TEXT("FAIL"),SX,SY);
        if(FParse::Param(FCommandLine::Get(),TEXT("OriginMateDrag"))) ExitStep=0;
        return true;
    }
    ++Phase;return true;
}
// Reproduce the small square at the left edge of a 563 mm offcut. Inject
// physical mouse deltas through the controller, including idle/release frames.
template<typename TKey,typename TShot>
bool RunSection(AOriginWalker& W,APlayerController& PC,TKey Key,TShot Shot,double& Wait,bool& Good){
    using namespace Joinery;
    static int Phase=0;
    if(Phase<0) return false;
    const int N=Phase/2;const bool Down=Phase%2==0;
    StudioSteps<TKey,TShot> S{W,Key,Shot,Wait,Good,N,0,Down};
    auto& D=W.Sketch;
    Wait=.045;
    if(S.Here() && Down){
        WoodObject Stock{StockSize{1040,563,563,true},{}};
        Good &= Stock.Extract(WoodPlan{Shape::Rect(20,25,1000,80),80,{}},242);
        Good &= Stock.Extract(WoodPlan{Shape::Rect(20,81,1000,400),30,{}},425);
        W.Pack.Right=Offcut;W.Pack.InHand(W.Pack.Right)=Stock;
    }
    S.Tap(EKeys::C);
    if(S.Here() && Down){
        D.Plan=WoodPlan{Shape::Rect(0,0,1000,80),80,{}};
        D.MeshOK=true;D.Page=Mode::Solid;
    }
    S.Click(Main);S.Click(Middle);
    if(S.Here() && Down){D.PlaceAt(20,25);D.PickLevel(154);}
    S.Test(D.Layout() && D.View==Scene::Section && !D.Room() && D.Stock.Pockets.size()==2,TEXT("offcut setup"));
    S.Tap(EKeys::C);
    S.Test(!W.GameMenu.Open && D.Open && D.Top()==154,TEXT("C only opens studio"));
    S.Click(MenuButton);
    S.Test(W.GameMenu.Open && D.View==Scene::Section,TEXT("settings in section"));
    S.Tap(EKeys::Escape);
    S.Test(!W.GameMenu.Open && D.Value(1)==25 && D.Top()==154,TEXT("back to section"));
    const auto Bounds=D.SectionBounds();
    const auto Grip=FVector2D(Bounds.X,Bounds.Y)+FVector2D(34.,164.)*D.SectionScale();
    if(S.Here() && Down){D.Pointer=Grip;Key(EKeys::LeftMouseButton,true);}
    S.Test(D.SectionDrag && D.Value(1)==25 && D.Top()==154,TEXT("off-centre grip"));
    int SX=0,SY=0;PC.GetViewportSize(SX,SY);
    const double Scale=FMath::Min(SX/1440.,SY/810.)*D.SectionScale()*100./W.GameMenu.Speed;
    auto Move=[&](int Y,int Z){
        if(!S.Here() || !Down) return;
        auto Push=[&](FKey Axis,int Pixels){
            PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Axis,
                float(Pixels),.016f,1,FPlatformTime::Cycles64()));
        };
        Push(EKeys::MouseX,FMath::RoundToInt(Scale*Y));
        Push(EKeys::MouseY,FMath::RoundToInt(-Scale*Z));
    };
    Move(100,0);
    S.Test(D.SectionDrag && D.Room() && D.Value(0)==20 && FMath::Abs(D.Value(1)-125)<=1 && D.Top()==154,TEXT("slide right"));
    if(S.Here() && Down) Key(EKeys::LeftShift,true);
    Move(40,20);
    S.Test(FMath::Abs(D.Value(1)-135)<=1 && FMath::Abs(D.Top()-159)<=1,TEXT("precision no snap"));
    if(S.Here() && Down) Key(EKeys::LeftShift,false);
    if(S.Here() && Down) Key(EKeys::LeftMouseButton,false);
    Move(-80,34);
    S.Test(!D.SectionDrag && FMath::Abs(D.Value(1)-135)<=1 && FMath::Abs(D.Top()-159)<=1 && D.Room(),TEXT("stop at release"),TEXT("ShiftSection.png"));
    if(S.Here() && Down){D.Pointer=Bounds.Mid();Key(EKeys::LeftMouseButton,true);}
    Move(-100,96);
    S.Test(!D.Room() && FMath::Abs(D.Value(1)-35)<=2 && FMath::Abs(D.Top()-255)<=2,TEXT("diagonal into old pocket"));
    Move(-240,-420);
    S.Test(D.Value(1)==0 && D.Top()==0 && !D.Room(),TEXT("section clamp"));
    S.Tap(EKeys::RightMouseButton);
    if(S.Here() && Down) Key(EKeys::LeftMouseButton,false);
    S.Test(!D.SectionDrag && D.Room() && FMath::Abs(D.Value(1)-135)<=1 && FMath::Abs(D.Top()-159)<=1,TEXT("undo section drag"));
    S.Tap(EKeys::Q);S.Tap(EKeys::Q);
    S.Test(D.View==Scene::Section && D.Room() && D.Stock.Pockets.size()==2 && D.Value(0)==20,TEXT("retain placement"));
    if(S.Here() && Down){
        // A wide, thin board is vertically centred in the square viewport.
        // Its two axes still share one scale, even from automatic placement.
        D.Stock=WoodObject{StockSize{1040,440,60,false},{}};
        D.Size=D.Stock.Size;D.Plan.Thickness=20;D.PlaceAt(20,180);D.Chosen=Plane::Automatic;
    }
    if(S.Here() && Down){
        D.Pointer=D.SectionBounds().Mid()+FVector2D(10,-14);Key(EKeys::LeftMouseButton,true);
    }
    S.Test(D.SectionDrag && D.Top()==0 && D.Value(1)==180,TEXT("flat board grip"));
    Move(-20,14);
    S.Test(D.Room() && D.Value(0)==20 && FMath::Abs(D.Value(1)-160)<=1 && FMath::Abs(D.Top()-14)<=1,TEXT("flat board axes"));
    if(S.Here() && Down) Key(EKeys::LeftMouseButton,false);
    S.Tap(EKeys::Escape);S.Tap(EKeys::R);
    if(N>=S.Index){
        Phase=-1;
        UE_LOG(LogTemp,Display,TEXT("OriginSmoke section=%s viewport=%dx%d speed=%d"),Good?TEXT("PASS"):TEXT("FAIL"),SX,SY,W.GameMenu.Speed);
        if(FParse::Param(FCommandLine::Get(),TEXT("OriginSection"))){ExitStep=0;}
        return true;
    }
    ++Phase;return true;
}
// Exercise the part editor with the same commands, preview, cancellation
// and hit boxes used by the player. This path does not need any inventory.
template<typename TKey,typename TShot>
bool RunStudio(AOriginWalker& W,TKey Key,TShot Shot,double& Wait,bool& Good){
    using namespace Joinery;
    static int Phase=0;
    if(Phase<0) return false;
    const int N=Phase/2;bool Down=Phase%2==0;
    StudioSteps<TKey,TShot> S{W,Key,Shot,Wait,Good,N,0,Down};
    auto& D=W.Sketch;
    Wait=.062;
    S.Tap(EKeys::C);
    if(S.Here() && Down) D.Pointer=PlaneOrigin+DX*.6+DY*.55;
    S.Test(D.Page==Mode::Start && D.DatumHit(D.Pointer)==0,TEXT("datum hit"));
    if(S.Here() && Down) Shot(TEXT("SWPlanes.png"));
    if(S.Here()){D.Pointer=PlaneOrigin+DX*.6+DY*.55;Key(EKeys::LeftMouseButton,Down);}
    S.Test(D.Page==Mode::Outline && !D.Basis,TEXT("datum to sketch"));
    S.Drag({110,80},{810,420});
    S.Click(Command(1));
    if(S.Here()){D.Pointer=D.Local({410,80});Key(EKeys::LeftMouseButton,Down);}
    S.Test(D.DimDialog && D.Editing==0,TEXT("edge dimension"),TEXT("SWModify.png"));
    S.Tap(EKeys::Seven);S.Tap(EKeys::Two);S.Tap(EKeys::Zero);S.Tap(EKeys::Enter);
    S.Test(!D.DimDialog && D.Pending.W==720 && D.Pending.H==340,TEXT("dimension applied"),TEXT("SWSketch.png"));
    S.Click(Tab(0));S.Click(Command(0));
    S.Test(D.Previewing() && D.MeshOK && D.History.empty(),TEXT("boss preview"));
    if(S.Here()){D.Pointer=D.DepthLabel().Mid();Key(EKeys::LeftMouseButton,Down);}
    S.Tap(EKeys::Eight);S.Tap(EKeys::Five);S.Tap(EKeys::Enter);
    S.Test(D.Previewing() && D.Plan.Thickness==85,TEXT("change depth"),TEXT("SWExtrude.png"));
    if(S.Here()){
        if(Down){D.Pointer=D.DepthGrip();Key(EKeys::LeftMouseButton,true);}
        else if(D.Pulling) D.Pointer+=D.DepthDir()*32.;
    }
    if(S.Here() && Down) Key(EKeys::LeftMouseButton,false);
    S.Test(D.Previewing() && D.Pull>85,TEXT("drag extrusion"));
    S.Click(Reject);
    S.Test(D.Sketching() && D.Pending.W==720 && D.Plan.Base.Empty() && D.History.empty(),TEXT("reject trial"));
    S.Number(2,80);S.Click(Command(10));S.Click(Check);
    S.Test(D.Page==Mode::Solid && D.Plan.Thickness==80 && D.History.size()==1,TEXT("one feature"));
    S.Tap(EKeys::SpaceBar);
    S.Test(D.ViewMenu,TEXT("orientation"),TEXT("SWViews.png"));
    S.Click(ViewItem(4));
    S.Test(!D.ViewMenu && D.Elevation>89. && D.PickFace(Orbit.Mid())==0,TEXT("orthogonal face"));
    S.Click(Orbit);
    S.Test(D.FaceSelection==0 && !D.Sketching(),TEXT("face selected"));
    S.Click(FaceNormal);S.Click(FaceSketch);
    S.Click(ToolButton(2));S.Drag({120,170},{193,170});S.Click(Through);S.Feature();
    S.Test(D.Page==Mode::Solid && D.Plan.Cuts.size()==1 && !D.Plan.Cuts[0].Depth,TEXT("through end condition"));
    S.Click(Command(1));S.Click(CameraButton(2));
    if(S.Here()){
        D.Pointer=D.Project(FVector(100,0,40)*D.Unit);Key(EKeys::LeftMouseButton,Down);
    }
    S.Test(D.Cutting() && D.Side==0,TEXT("cut then select"));
    S.Drag({285,75},{635,265});S.Number(2,40);S.Click(Main);
    S.Test(D.Previewing() && D.Cutting() && D.MeshOK && D.CutIDs.Contains(1) && D.CutIDs.Contains(2),TEXT("pocket preview"),TEXT("SWCut.png"));
    S.Click(Check);
    S.Test(D.Page==Mode::Solid && D.Plan.Cuts.size()==2 && D.History.size()==3,TEXT("tree"),TEXT("SWModel.png"));
    S.Click(FeatureNode(1));
    S.Test(D.Feature==1,TEXT("tree selection"));
    S.Click(EditFeature);S.Number(0,120);S.Feature();
    S.Test(D.Plan.Cuts.size()==2 && D.Plan.Cuts[0].W==120,TEXT("feature edit"));
    S.Tap(EKeys::Z);
    S.Test(D.Plan.Cuts.size()==2 && D.Plan.Cuts[0].W==146,TEXT("undo feature"));
    S.Click(Command(8));
    if(S.Here() && Down) Wait=.19;
    S.Test(D.WoodFinish && D.MeshOK,TEXT("wood view"),TEXT("SWGrain.png"));
    S.Click(Command(8));
    if(S.Here()){D.Pointer=Orbit.Mid();Key(EKeys::MiddleMouseButton,Down);if(!Down) Good &= D.Orbiting;}
    if(S.Here() && Down) Key(EKeys::LeftControl,true);
    if(S.Here()){D.Pointer=Orbit.Mid();Key(EKeys::MiddleMouseButton,Down);if(!Down) Good &= D.ModelPan;}
    if(S.Here() && Down) Key(EKeys::LeftControl,false);
    S.Tap(EKeys::F);S.Tap(EKeys::Escape);
    S.Test(!D.Open && W.Pack.Bag[Part]==0,TEXT("design without consuming"));
    if(N>=S.Index){
        Phase=-1;
        UE_LOG(LogTemp,Display,TEXT("OriginSmoke interface=%s"),Good?TEXT("PASS"):TEXT("FAIL"));
        if(FParse::Param(FCommandLine::Get(),TEXT("OriginInterface"))){ExitStep=0;}
        return true;
    }
    ++Phase;return true;
}
// Draw both the tenon and the two openings with real sketch input. There
// is no desk recipe here. One socket is blind, the other goes through.
template<typename TKey,typename TShot>
bool RunMates(AOriginWalker& Pawn,TKey Key,TShot Shot,double& Wait,bool& Good){
    using namespace Joinery;
    static int Phase=0;
    static FVector Start;
    if(Phase<0) return false;
    const int N=Phase/2;
    const bool Down=Phase%2==0;
    StudioSteps<TKey,TShot> S{Pawn,Key,Shot,Wait,Good,N,0,Down};
    auto& Bag=Pawn.Pack;
    auto& D=Pawn.Rig;
    using Page=Mating::Step;
    Wait=.060;
    auto Click=[&](Area A){
        if(S.Here()){D.Pointer=A.Mid();Key(EKeys::LeftMouseButton,Down);}
    };
    auto Add=[&](int Index){
        if(S.Here()){
            static bool FromRig=false;
            if(Down) FromRig=D.Open;
            Key(FromRig?EKeys::Escape:EKeys::B,Down);
        }
        if(S.Here()){Pawn.Pocket.Pointer=Satchel::Slot(Index).Mid();Key(EKeys::LeftMouseButton,Down);}
        S.Tap(EKeys::F);
    };
    auto Test=[&](bool OK,const TCHAR* Msg,const TCHAR* Image=nullptr){
        if(N==S.Index && Down) UE_LOG(LogTemp,Display,TEXT("Mate %s %s page=%d size=%d clash=%d stable=%d mass=%.3f %s"),
            Msg,OK?TEXT("OK"):TEXT("failure at"),int(D.Page),D.Parts.Num(),D.Clash,D.Stable,D.Kg,*D.Info);
        S.Test(OK,Msg,Image);
    };
    auto Face=[&](FVector Q,bool Hover=false){
        if(!S.Here()) return;
        if(Down && D.Open) D.Pointer=D.Project(Q);
        if(!Hover) Key(EKeys::LeftMouseButton,Down);
    };
    if(S.Here() && Down){
        Start=Pawn.MapPosition();
        Bag.Store(Carver);
        for(int I=0;I<3;I++) Bag.Store(Plank,WoodObject{StockSize{620,300,60,false},{}});
    }
    S.Tap(EKeys::C);S.Tap(EKeys::One);
    S.Drag({100,95},{600,335});S.Number(2,50);S.Feature();
    for(int I=0;I<2;I++){
        S.Click(FaceButton(0));S.Drag({65+330*I,105},{105+330*I,135});
        S.Number(2,I?0:40);S.Feature();
    }
    S.Click(Main);S.Click(Process);
    Test(Bag.Bag[Part]==1 && Bag.Lumber[Part][0].Plan.Cuts.size()==2,TEXT("two sockets"));
    for(int I=0;I<2;I++){
        S.Tap(EKeys::C);S.Tap(EKeys::One);S.Click(ToolButton(1));
        for(Dot2 Q:{Dot2{120,100},Dot2{470,100},Dot2{470,120},Dot2{510,120},Dot2{510,160},
            Dot2{470,160},Dot2{470,180},Dot2{120,180}}) S.Drag(Q,Q);
        S.Tap(EKeys::Enter);S.Feature();S.Click(Main);S.Click(Process);
    }
    Test(Bag.Bag[Part]==3 && Bag.Lumber[Part].back().Plan.Base.Path.size()==8,TEXT("hand drawn pins"));
    Add(0);Test(D.Open && D.Parts.Num()==1,TEXT("base"));
    Add(0);Test(Pawn.Pocket.Open && D.Parts.Num()==1,TEXT("no double spend"));
    if(S.Here()){Pawn.Pocket.Pointer=Satchel::Slot(1).Mid();Key(EKeys::LeftMouseButton,Down);}
    S.Tap(EKeys::F);
    Face({195,0,0},true);
    Test(D.Page==Page::Moving && D.Trace(D.Pointer).Valid(),TEXT("end face"),TEXT("MateEnd.png"));
    Face({195,0,0});Face({-165,0,25},true);
    Test(D.Page==Page::Fixed && D.Trace(D.Pointer).Valid(),TEXT("socket"),TEXT("MateOpening.png"));
    Face({-165,0,25});
    Test(D.Page==Page::Adjust && !D.Clash && D.Parts.Last().Position.Equals(FVector(-165,0,180),.001),TEXT("seat"));
    Click(Mating::Quarter);S.Tap(EKeys::F);
    Test(D.Page==Page::Adjust && D.Clash,TEXT("reject oversize"));
    Click(Mating::Center);Click(Mating::FineButton);Click(Mating::Plus(0));
    Test(D.Clash,TEXT("one millimetre interference"));
    Click(Mating::Minus(0));
    S.Tap(EKeys::F);S.Tap(EKeys::Z);
    Test(D.Page==Page::Adjust && !D.Clash,TEXT("edit joint"));
    S.Tap(EKeys::F);Add(1);
    Face({195,0,0});Face({165,0,25});
    Test(D.Page==Page::Adjust && D.Clash,TEXT("through depth shoulder"));
    Click(Mating::Value(2));S.Tap(EKeys::One);S.Tap(EKeys::Zero);S.Tap(EKeys::Enter);
    Test(D.Page==Page::Adjust && !D.Clash && D.Parts.Last().Position.Equals(FVector(165,0,180),.001),TEXT("through mate"),TEXT("MateAdjust.png"));
    S.Tap(EKeys::F);Click(Mating::LoadButton);
    Test(D.CanPlace() && D.Stable && D.WorkTop()<0 && D.Parts.Num()==3 && FMath::Abs(D.Kg-4.6008)<.02,TEXT("rigid balance"),TEXT("MateBalance.png"));
    if(S.Here() && Down){
        auto Missing=Bag;
        Missing.Pop(Part);--Missing.Bag[Part];
        bool OK=!D.Take(Missing) && Missing.Bag[Part]==2 && Missing.Lumber[Part].size()==2;
        UE_LOG(LogTemp,Display,TEXT("Mate atomic %s"),OK?TEXT("OK"):TEXT("failure at"));
        Good &= OK;
        Pawn.MoveOnMap(FVector(-8,292,164));Pawn.TestLook(-48);
    }
    S.Tap(EKeys::F);
    Test(D.Placing && Pawn.BenchSite,TEXT("object preview"));
    S.Tap(EKeys::Escape);
    Test(D.Open && Bag.Bag[Part]==3 && Pawn.Objects.IsEmpty(),TEXT("return draft"));
    Click(Mating::TurnX);Click(Mating::TurnX);
    Test(D.Stable && D.WorkTop()==0,TEXT("custom work surface"),TEXT("MateDesk.png"));
    Click(Mating::TurnX);Click(Mating::TurnX);
    S.Tap(EKeys::F);
    if(S.Here()){Key(EKeys::LeftMouseButton,Down);if(Down) Wait=.91;}
    Test(Pawn.Objects.Num()==1 && Pawn.Objects[0].Model.Parts.Num()==3 && !Pawn.BuiltSet &&
        !Pawn.TableBuild.Started() && Bag.Bag[Part]==0 && Bag.Bag[Offcut]==3,TEXT("free object"),TEXT("MatePlaced.png"));
    // A cantilever with a joint to the second part. This fixture checks
    // ordinary planar faces, dependent placement and an overhanging load.
    if(S.Here() && Down){
        auto Supply=[&](int X,int Y,int T){
            Bag.Store(Part,WoodObject{StockSize{X,Y,T},WoodPlan{Shape::Rect(0,0,X,Y),T,{}}});
        };
        Supply(160,110,25);Supply(345,60,45);Supply(500,90,55);
    }
    Add(0);Add(1);Face({172.5,0,0});Face({0,0,12.5});S.Tap(EKeys::F);
    Test(D.CanPlace() && D.Parts.Num()==2 && D.Stable,TEXT("plain faces"));
    Add(2);Click(Mating::TopView);Click(Mating::TopView);Face({0,0,-27.5});
    Face({0,0,357.5});
    Test(D.Page==Page::Adjust && D.Parts.Last().Mate.Fixed.Piece==1 && !D.Clash,TEXT("nonroot face"));
    Click(Mating::FineButton);Click(Mating::Value(0));S.Tap(EKeys::Two);S.Tap(EKeys::Two);S.Tap(EKeys::Zero);S.Tap(EKeys::Enter);
    S.Tap(EKeys::F);Click(Mating::LoadButton);
    Test(D.CanPlace() && !D.Stable && D.GravityCentre.X>80.,TEXT("cantilever"),TEXT("MateOverhang.png"));
    Click(Mating::Row(2));Click(Mating::Value(0));S.Tap(EKeys::One);S.Tap(EKeys::Zero);S.Tap(EKeys::Zero);S.Tap(EKeys::Enter);
    S.Tap(EKeys::F);
    Test(D.CanPlace() && D.Stable && D.GravityCentre.X<80.,TEXT("counterbalance"));
    Click(Mating::Row(1));Click(Mating::Plus(0));
    Test(D.Revision==1 && D.Parts.Num()==3 && FMath::Abs(D.Parts.Last().Position.X-101.)<.001,TEXT("dependent joint"));
    Click(Mating::LoadButton);
    Test(D.CanPlace() && FMath::Abs(D.Parts.Last().Position.X-100.)<.001,TEXT("restore edit"));
    Click(Mating::LoadButton);
    Test(D.ShowLoad && D.Stable,TEXT("stand"),TEXT("MateStand.png"));
    if(S.Here() && Down){Pawn.MoveOnMap(FVector(-8,-292,164));Pawn.TestLook(-48);}
    S.Tap(EKeys::F);
    if(S.Here()){Key(EKeys::LeftMouseButton,Down);if(Down) Wait=.92;}
    Test(Pawn.Objects.Num()==2 && !Pawn.TableBuild.Started() && !Bag.Bag[Part],TEXT("multiple props"));
    if(S.Here() && Down && Pawn.Objects.Num()==2){
        // Reuse the same three measured profiles to exercise the optional
        // work surface and verify it coexists with ordinary objects.
        for(auto& PartData:Pawn.Objects[0].Model.Parts)
            Bag.Store(Part,WoodObject{StockSize{620,300,60},PartData.Data->Plan});
        Pawn.MoveOnMap(FVector(156,292,164));Pawn.TestLook(-48);
    }
    Add(0);Add(1);Face({195,0,0});Face({-165,0,25});S.Tap(EKeys::F);
    Add(1);Face({195,0,0});Face({165,0,25});
    Click(Mating::FineButton);Click(Mating::Value(2));S.Tap(EKeys::One);S.Tap(EKeys::Zero);S.Tap(EKeys::Enter);S.Tap(EKeys::F);
    Click(Mating::TurnX);Click(Mating::TurnX);Click(Mating::Aux);
    Test(D.Desk && D.CanPlace(),TEXT("two support desk"));
    S.Tap(EKeys::F);
    if(S.Here()){Key(EKeys::LeftMouseButton,Down);if(Down) Wait=.92;}
    if(S.Here() && Down && D.Placing){
        UE_LOG(LogTemp,Display,TEXT("Mate second site requested, last site reason %s"),*D.Info);
        Pawn.MoveOnMap(FVector(-8,356,164));Pawn.TestLook(-48);
    }
    if(S.Here() && (D.Placing || !Down)){Key(EKeys::LeftMouseButton,Down);if(Down) Wait=.91;}
    Test(Pawn.BuiltSet && Pawn.Objects.Num()==3 && Pawn.BenchVisible() && Pawn.AtTable,TEXT("designated desk"));
    if(S.Here() && Down) Bag.Bag[Slat]=4;
    for(int I=0;I<4;I++) S.Tap(EKeys::T);
    S.Tap(EKeys::F);
    Test(Bag.Bag[BrickMold]==1 && !Bag.OnTable,TEXT("free assembly recipe"));
    S.Tap(EKeys::R);
    Test(Pawn.Objects.IsEmpty() && D.Parts.IsEmpty() && !Pawn.BenchVisible(),TEXT("assembly reset"));
    if(S.Here() && Down){Pawn.MoveOnMap(Start);Pawn.TestLook(-28);}
    if(N>=S.Index){
        Phase=-1;
        UE_LOG(LogTemp,Display,TEXT("OriginSmoke mates=%s"),Good?TEXT("PASS"):TEXT("FAIL"));
        if(FParse::Param(FCommandLine::Get(),TEXT("OriginMates"))){ExitStep=0;}
        return true;
    }
    ++Phase;return true;
}
template<typename TKey,typename TShot>
bool RunFitting(AOriginWalker& Pawn,TKey Key,TShot Shot,double& Wait,bool& Good){
    using namespace Joinery;
    static int Phase=0;
    static FVector Start;
    if(Phase<0) return false;
    const int N=Phase/2;
    const bool Down=Phase%2==0;
    StudioSteps<TKey,TShot> S{Pawn,Key,Shot,Wait,Good,N,0,Down};
    auto& Bag=Pawn.Pack;
    auto& D=Pawn.Sketch;
    auto& UI=Pawn.Pocket;
    auto BlankLog=[&](int L,int W){Bag.Store(Log,WoodObject{StockSize{L,W,W,true},{}});};
    Wait=.062;
    if(S.Here() && Down) Start=Pawn.MapPosition();
    S.Tap(EKeys::C);
    S.Test(D.Open && D.Page==Mode::Start && !D.CanCut,TEXT("origin"),TEXT("Planes.png"));
    S.Click(PlaneButton(1));
    S.Tap(EKeys::SpaceBar);
    S.Click(ToolButton(1));
    for(Dot2 Q:{Dot2{110,95},Dot2{810,95},Dot2{810,225},Dot2{450,225},Dot2{450,390},Dot2{110,390}}) S.Drag(Q,Q);
    S.Tap(EKeys::Enter);
    S.Test(D.Expanded && D.Pending.Path.size()==6,TEXT("canvas"),TEXT("FreeModel.png"));
    S.Tap(EKeys::BackSpace);
    S.Drag({810,225},{745,225});
    S.Feature();
    S.Test(D.Page==Mode::Solid && D.MeshOK && D.Plan.Basis==1 && D.Plan.Base.Path.size()==6 && D.Plan.Base.Path[2].X==635,TEXT("front extrusion"));
    S.Click(FaceButton(0));
    S.Click(ToolButton(2)); S.Drag({130,90},{175,90}); S.Number(2,0);S.Feature();
    S.Test(D.MeshOK && D.Plan.Cuts.size()==1 && D.Plan.Required()==WoodTool::Knife,TEXT("through"));
    S.Click(FaceButton(0)); S.Drag({284,31},{540,83});S.Feature();
    S.Test(D.MeshOK && D.Plan.Cuts.size()==2,TEXT("pocket"),TEXT("InspectSolid.png"));
    S.Tap(EKeys::Z);S.Test(D.MeshOK && D.Plan.Cuts.size()==1,TEXT("undo"));
    S.Click(FaceButton(0));S.Tap(EKeys::BackSpace);
    if(S.Here()){
        // Pick a non-axis-aligned edge of the tapered right end.
        D.Pointer=Joinery::Orbit.Mid();
        for(int I=0;I<D.Sides.Num();I++) if(D.Sides[I]==7){
            auto P=D.Project((D.Triangles[I*3]+D.Triangles[I*3+1]+D.Triangles[I*3+2])/3.);
            if(D.PickFace(P)==7){D.Pointer=P;break;}
        }
        Key(EKeys::LeftMouseButton,Down);
    }
    S.Click(Joinery::FaceSketch);
    S.Test(D.Page==Mode::Carve && D.Side==7,TEXT("angled face"));
    S.Drag({21,6},{59,20});S.Feature();
    S.Test(D.MeshOK && D.Plan.Cuts.size()==2 && D.Plan.Cuts.back().Side==7,TEXT("angled recess"));
    S.Tap(EKeys::Escape);
    if(S.Here() && Down) BlankLog(500,300);
    S.Tap(EKeys::E);S.Tap(EKeys::Two);S.Tap(EKeys::C);
    S.Click(PlaneButton(0));S.Drag({100,15},{400,285});S.Number(2,100);
    S.Test(D.Page==Mode::Outline && D.Pending.W==300 && D.Pull==100,TEXT("dimension"),TEXT("Sketch.png"));
    S.Feature();S.Click(Main);
    S.Test(D.Placement() && D.Room() && D.Top()==100,TEXT("middle"),TEXT("Locate.png"));
    if(S.Here()){
        if(Down){D.Pointer=D.Handle(0);Key(EKeys::LeftMouseButton,true);}
        else D.Pointer+=FVector2D(-28,-12);
    }
    if(S.Here() && Down) Key(EKeys::LeftMouseButton,false);
    S.Test(D.Plan.Base.X>100 && D.Top()==100,TEXT("drag on X"));
    S.Click(CentreBlank);S.Click(Process);
    S.Test(Bag.Right==Part && Bag.Bag[Offcut]==1 && !D.Open,TEXT("part"));
    S.Tap(EKeys::E);S.Tap(EKeys::B);
    if(S.Here()){UI.Pointer={340,216};Key(EKeys::RightMouseButton,Down);}
    S.Tap(EKeys::Escape);S.Tap(EKeys::C);S.Tap(EKeys::One);
    S.Drag({100,65},{400,235});S.Number(2,65);S.Feature();S.Click(Main);
    S.Click(Middle);S.Click(Process);
    S.Test(D.Open && !D.Room() && Bag.Right==Offcut && Bag.Bag[Part]==1,TEXT("blocked"));
    S.Click(Upper);
    S.Test(D.View==Scene::Section && D.Top()==35 && D.Room() && D.Stock.Pockets.size()==1,TEXT("upper"),TEXT("Round.png"));
    S.Tap(EKeys::V);
    S.Test(D.View==Scene::Extract,TEXT("cutaway"),TEXT("Extract.png"));
    S.Click(KeepCutting); S.Click(Lower);
    S.Test(D.Open && D.Room() && D.Top()==200 && D.Stock.Pockets.size()==2 && Bag.Bag[Part]==2,TEXT("lower"),TEXT("Lower.png"));
    S.Click(Process);
    S.Test(Bag.Right==Part && Bag.Bag[Offcut]==1 && Bag.Lumber[Offcut].back().Pockets.size()==3,TEXT("remainder"));
    S.Tap(EKeys::R);
    if(S.Here() && Down){BlankLog(850,400);for(int J=0;J<4;J++) BlankLog(850,220);}
    S.Tap(EKeys::E);
    for(int I=0;I<4;I++){
        S.Tap(EKeys::Two);S.Tap(EKeys::C);
        if(!I){
            S.Tap(EKeys::One);S.Drag({65,80},{785,140});S.Feature();S.Save(1);
        }else S.Load(1);
        S.Click(Main);S.Click(Process);S.Tap(EKeys::E);
        S.Test(Bag.Bag[Part]==I+1,TEXT("leg"));
    }
    S.Tap(EKeys::Two);S.Tap(EKeys::C);S.Tap(EKeys::One);S.Drag({25,50},{825,350});
    S.Feature();S.Click(Main);S.Click(Process);S.Tap(EKeys::E);
    for(int Try=0;Try<2;Try++){
        S.Tap(EKeys::B);
        S.Test(UI.Open && UI.Rows.size()>=4 && UI.Rows[0].Count==4,TEXT("backpack"),TEXT("Backpack.png"));
        if(S.Here()){UI.Pointer=Satchel::Slot(0).Mid();Key(EKeys::LeftMouseButton,Down);}
        if(S.Here()){UI.Pointer=Satchel::Assemble.Mid();Key(EKeys::LeftMouseButton,Down);}
        S.Test(UI.Assembly && UI.Issue==FitIssue::Ok,TEXT("assemble"),TEXT("Assembly.png"));
        for(int I=0;I<4;I++) S.Tap(EKeys::F);
        S.Test(UI.Joined==4 && Bag.Bag[Part]==5,TEXT("joined"),TEXT("Joined.png"));
        if(S.Here() && Down){Pawn.MoveOnMap(FVector(-43,292,164));Pawn.TestLook(-40);}
        S.Tap(EKeys::F);
        S.Test(Pawn.PlacingSet && Pawn.BenchSite,TEXT("site"));
        if(Try==0){
            S.Tap(EKeys::Escape);
            S.Test(!Pawn.PlacingSet && UI.Open && UI.Assembly && Bag.Bag[Part]==5,TEXT("cancel"));
            S.Tap(EKeys::Escape);
        }
    }
    if(S.Here()){Key(EKeys::LeftMouseButton,Down);if(Down) Wait=.9;}
    S.Test(Pawn.BuiltSet && Pawn.AtTable && !Bag.Bag[Part] && Bag.Bag[Offcut]==5,TEXT("desk"),TEXT("CustomTable.png"));
    if(S.Here() && Down) Bag.Bag[Slat]=4;
    for(int I=0;I<4;I++) S.Tap(EKeys::T);
    S.Tap(EKeys::F);S.Test(Bag.Bag[BrickMold]==1 && !Bag.OnTable,TEXT("mould"));
    if(S.Here() && Down){
        Pawn.TestStone(); Bag.Bag[Slat]=3;Bag.Bag[Brick]=1;BlankLog(670,280);BlankLog(670,280);BlankLog(670,280);
    }
    S.Tap(EKeys::C); S.Tap(EKeys::Three);
    S.Drag({120,50},{560,210}); S.Number(2,85); S.Feature();
    S.Test(D.MeshOK && D.Plan.Basis==2,TEXT("right extrusion"));
    if(S.Here()){
        // Pick the centre of a visibly exposed planar face in the capture.
        D.Pointer=Orbit.Mid();
        for(int X=350;X<775;X+=5) if(D.PickFace({double(X),420.})==0){D.Pointer={double(X),420.};break;}
        Key(EKeys::LeftMouseButton,Down);
    }
    S.Click(Joinery::FaceSketch);
    S.Test(D.Page==Mode::Carve && D.Side==0,TEXT("pick"));
    S.Click(ToolButton(1));
    for(Dot2 Q:{Dot2{40,80},Dot2{110,22},Dot2{192,80},Dot2{110,138}}) S.Drag(Q,Q);
    S.Tap(EKeys::Enter);S.Number(2,15);S.Feature();
    S.Test(D.MeshOK && D.Plan.Cuts.size()==1 && !D.Accessible(),TEXT("engraving"),TEXT("Carve.png"));
    S.Save(2);S.Click(Main);S.Click(Process);
    S.Test(D.Layout() && !D.Accessible() && !Bag.Bag[Part],TEXT("axe gate"));
    S.Click(ToolsButton); S.Click(KnifeButton);
    S.Test(Bag.Bag[Carver]==1 && D.Grade==WoodTool::Knife && Bag.Bag[Slat]==2,TEXT("stone knife"));
    S.Tap(EKeys::Escape); S.Click(Process);
    S.Test(!D.Open && Bag.Bag[Part]==1,TEXT("knife cut"));
    if(S.Here() && Down) {Pawn.MoveOnMap(FVector(-43,292,164));Pawn.TestLook(-39);}
    S.Tap(EKeys::C); S.Load(2);
    S.Test(D.Plan.Basis==2 && D.Plan.Cuts.size()==1,TEXT("reopen carving"));
    S.Click(FaceButton(2));S.Click(ToolButton(2));S.Drag({312,43},{338,43});S.Number(2,0);
    S.Test(D.Page==Mode::Carve && D.Pending.Kind==Shape::Round,TEXT("side sketch"),TEXT("Face.png"));
    S.Feature();
    S.Test(D.MeshOK && D.Plan.Cuts.size()==2 && D.Plan.Required()==WoodTool::Mill,TEXT("side boolean"),TEXT("MultiFace.png"));
    S.Save(2);S.Load(2);
    S.Test(D.MeshOK && D.Plan.Cuts.size()==2 && D.Plan.Cuts[1].Side==2,TEXT("multi template"));
    S.Click(Main);S.Click(Process);
    S.Test(D.Layout() && !D.Accessible() && Bag.Bag[Part]==1,TEXT("knife gate"));
    S.Click(ToolsButton);S.Click(MillButton);
    S.Test(Pawn.TableBuild.Mill && D.Grade==WoodTool::Mill && Bag.Bag[Log]==1 && !Bag.Bag[Slat] && !Bag.Bag[Brick],TEXT("install mill"),TEXT("Tooling.png"));
    S.Tap(EKeys::Escape); S.Click(Main);S.Click(Joinery::Precise);S.Click(Joinery::Coord(0));S.Tap(EKeys::Seven);S.Tap(EKeys::Zero);S.Tap(EKeys::Enter);
    S.Test(D.Placement() && D.Plan.Base.X==70 && D.Room(),TEXT("coordinate"),TEXT("Position.png"));
    S.Click(Process); S.Test(!D.Open && Bag.Bag[Part]==2 && !Bag.Bag[Log],TEXT("milling"),TEXT("Mill.png"));
    if(S.Here() && Down) Pawn.MoveOnMap(FVector(-325,0,164));
    S.Tap(EKeys::C);S.Load(2);S.Test(!D.Accessible() && D.Grade==WoodTool::Knife,TEXT("mill range"));
    S.Tap(EKeys::Escape);S.Tap(EKeys::R);
    if(S.Here() && Down){Pawn.MoveOnMap(Start);Pawn.TestLook(-28);}
    if(N>=S.Index){
        Phase=-1;
        UE_LOG(LogTemp,Display,TEXT("OriginSmoke fitting=%s"),Good?TEXT("PASS"):TEXT("FAIL"));
        if(FParse::Param(FCommandLine::Get(),TEXT("OriginFitting"))){ExitStep=0;}
        return true;
    }
    ++Phase;
    return true;
}
template<typename TKey,typename TShot>
bool TestActualWood(AOriginWalker& W,TKey Key,TShot Shot,double& Wait,bool& Good){
    using namespace Joinery;
    static int Phase=0;
    if(Phase<0) return false;
    const bool Down=Phase%2==0;
    StudioSteps<TKey,TShot> S{W,Key,Shot,Wait,Good,Phase/2,0,Down};
    auto& D=W.Sketch; auto& Pack=W.Pack;
    Wait=.075;
    if(S.Here() && Down){W.MoveOnMap(FVector(445,0,164));Pack.Bag[Carver]=1;}
    S.Tap(EKeys::E);S.Tap(EKeys::C);
    S.Test(D.Open && D.CanCut && Pack.Right==Log,TEXT("wood"),TEXT("DrawingStart.png"));
    S.Tap(EKeys::One);S.Drag({75,40},{685,160});S.Number(2,40);S.Feature();
    S.Click(FaceButton(0));S.Click(ToolButton(2));S.Drag({75,60},{105,60});S.Number(2,0);S.Feature();
    S.Click(FaceButton(0));S.Drag({305,20},{555,95});S.Number(2,15);S.Feature();
    S.Test(D.MeshOK && D.Plan.Cuts.size()==2 && D.Plan.Thickness==40,TEXT("features"),TEXT("Design.png"));
    S.Save(0);S.Click(Main);S.Click(Process);
    S.Test(!D.Open && Pack.Right==Part && Pack.HandWood[1].Plan.Cuts.size()==2,TEXT("carved from log"));
    if(S.Here() && Down){W.MoveOnMap(FVector(-50,-292,164));W.TestLook(-40);}
    S.Tap(EKeys::T);S.Test(Pack.Table[0]==Part && Pack.TableWood[0].Plan.Cuts.size()==2,TEXT("table"),TEXT("CutOnBench.png"));
    S.Tap(EKeys::G);S.Tap(EKeys::Six);S.Tap(EKeys::C);
    S.Test(D.FromPart && D.MeshOK && D.Page==Mode::Solid,TEXT("inspect"));
    S.Tap(EKeys::Escape);S.Tap(EKeys::E);
    if(S.Here() && Down) W.MoveOnMap(FVector(620,0,164));
    S.Tap(EKeys::E);S.Tap(EKeys::C);S.Load(0);S.Click(Main);
    S.Test(D.MeshOK && D.Size.Width<200 && D.Plan.Cuts.size()==2 && D.Room() && W.Logs==4,TEXT("second diameter"),TEXT("Template.png"));
    S.Click(Process);S.Tap(EKeys::E);S.Tap(EKeys::Six);S.Tap(EKeys::E);
    S.Test(Pack.Bag[Part]==2 && Pack.Bare() && !Pack.Bag[Log] && GroupPack(Pack).front().Count==2,TEXT("group"));
    if(S.Here() && Down){W.MoveOnMap(FVector(170,0,164));W.TestLook(-28);}
    if(Phase/2>=S.Index){Phase=-1;return false;}
    ++Phase;return true;
}
}
#endif
