// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GroveGeometry.h"

using namespace Joinery;

FVector2D AOriginWalker::CursorMotion()const{
    auto* PC=CastChecked<APlayerController>(GetController());
    int SX,SY;
    PC->GetViewportSize(SX,SY);
    // UI coordinates use the same scale as FOriginPanel. Mouse axes reset to
    // zero on idle frames. Camera smoothing and look sensitivity stay in game.
    if(!PC->PlayerInput || SX<=0 || SY<=0) return FVector2D::ZeroVector;
    const FVector2D Pixels(PC->PlayerInput->GetRawKeyValue(EKeys::MouseX),
                         -PC->PlayerInput->GetRawKeyValue(EKeys::MouseY));
    return Pixels*(GameMenu.Speed*.01/FMath::Min(SX/1440.,SY/810.));
}

bool AOriginWalker::EditWood(double Dt){
    using Key=EOriginAction;
    auto Press=[&](Key K){return Intent.Start(K);};
    auto& D=Sketch;
    auto InReachOfTable=[&](){return TableBuild.Ready() && (MapPosition()-Station).Size2D()<178.;};
    auto Grade=[&](){D.Grade=Pack.Grade(InReachOfTable() && TableBuild.Mill);};
    auto Blanks=[&](){
        D.Sources.clear();
        for(int I:{1,0}){
            Item& H=I?Pack.Right:Pack.Left;
            if(H==Log || H==Plank || H==Offcut) D.Sources.push_back({H,I,Pack.InHand(H)});
        }
        for(auto& P:GroupPack(Pack)) if(P.Kind==Log || P.Kind==Plank || P.Kind==Offcut)
            D.Sources.push_back({P.Kind,-1,P.Example});
        D.CanCut=!D.Sources.empty();
    };
    if(!D.Open){
        if(!Press(Key::Design) || Stem().State.Age>=0) return false;
        if(Building || PlacingSet || Planning || Working){Say(TEXT("先结束当前动作再打开木工设计"));return false;}
        D={};D.Open=true;D.ReadSlots();Grade();Blanks();
        D.RockDistance=1.e5;
        for(auto Rock:Boulders) D.RockDistance=FMath::Min(D.RockDistance,(MapPosition()-Rock).Size2D()-Rock.Z);
        const Pile* PickedRow=Pocket.ReturnDesign?Pocket.Get(Pocket.Selected):nullptr;
        if(PickedRow && PickedRow->Kind==Part){
            D.Plan=PickedRow->Example.Plan;D.Plan.Move(-D.Plan.Base.X,-D.Plan.Base.Y);
            D.Page=Mode::Solid;D.Basis=D.Plan.Basis;D.FromPart=true;RefreshPreview(true);
        }else if(!PickedRow && (!D.CanCut || D.Sources[0].Hand<0)){
            if(Pack.Right==Part || Pack.Left==Part){
                auto& Hand=Pack.Right==Part?Pack.Right:Pack.Left;
                D.Plan=Pack.InHand(Hand).Plan;D.Plan.Move(-D.Plan.Base.X,-D.Plan.Base.Y);
                D.Page=Mode::Solid;D.Basis=D.Plan.Basis;D.FromPart=true;RefreshPreview(true);
            }
        }
        LastTracked[0]=LastTracked[1]=false;
        return true;
    }
    auto Close=[&](){D.Open=false;Sample->SetVisibility(false);HintTime=0;LastTracked[0]=LastTracked[1]=false;};
    auto ReturnModel=[&](){
        if(D.Layout()) D.Plan=D.DrawingPlan;
        D.Page=D.Plan.Base.Empty()?Mode::Start:Mode::Solid;
        D.Feature=FMath::Clamp(D.Feature,0,int(D.Plan.Cuts.size()));
        D.ResetInput();D.PreviewAngle();RefreshPreview(true);
    };
    auto SetView=[&](Scene S){
        if(S==Scene::Extract && !D.Room()){D.Tell(TEXT("先调整位置，避开旧切口和木料边缘"));return;}
        D.ResetInput();D.View=S;D.PreviewAngle();RefreshPreview(true);
    };
    auto BeginLayout=[&](){
        const bool Reuse=D.CanCut && !D.DrawingPlan.Base.Empty() && D.StockIndex<int(D.Sources.size());
        const auto Old=Reuse?D.Sources[D.StockIndex]:Blank{};
        Blanks();
        if(!D.CanCut){D.Tell(TEXT("手上和背包都没有木料，先存模板，再去收集原木"));return;}
        if(!D.MeshOK){D.Tell(TEXT("先完成一个有效的实体"));return;}
        D.DrawingPlan=D.Plan;D.Page=Mode::Layout;D.View=Scene::Position;
        int Index=0,Best=-1;
        for(int I=0;I<int(D.Sources.size());I++){
            auto& W=D.Sources[I].Wood;
            if(Reuse && Old.Hand==D.Sources[I].Hand && Old.Kind==D.Sources[I].Kind &&
               StackKey(Old.Kind,Old.Wood)==StackKey(Old.Kind,W)){Index=I;break;}
            const auto* Choice=Pocket.ReturnDesign?Pocket.Get(Pocket.Selected):nullptr;
            if(!Reuse && Choice && Choice->Kind!=Part && Inventory::Wooden(Choice->Kind)){
                if(D.Sources[I].Hand<0 && D.Sources[I].Kind==Choice->Kind && StackKey(Choice->Kind,W)==Choice->Key){Index=I;break;}
            }else if(!Reuse && I==0 && D.Sources[0].Hand>=0) break;
            if(!D.Plan.Fits(W.Size)) continue;
            auto Test=D.Plan;
            Test.Centre(W.Size);
            const bool Fits=W.Available(Test.Base,W.Suggest(Test.Base,Test.Thickness))>=Test.Thickness;
            const int Score=(Fits?2:0)+(W.Pockets.empty()?1:0);
            if(Score>Best){Index=I;Best=Score;}
        }
        D.SetBlank(Index);RefreshPreview(true);
    };
    auto Take=[&](bool More){
        Grade();
        if(!D.Accessible()){D.Tell(FString::Printf(TEXT("需要%s，点击上方「工具与制作」查看条件"),GradeName(D.Plan.Required())));return;}
        if(!D.MeshOK || !D.Room()){D.Tell(TEXT("当前位置没有足够木料，请换层或挪动木件"));return;}
        auto Source=D.Sources[D.StockIndex];
        const bool Machine=TableBuild.Mill && InReachOfTable();
        // Work on a copy. Failed cuts cannot change hands, stock or counts.
        Grove::Inventory After=Pack;
        WoodObject Rest;
        if(Source.Hand>=0){
            Item& H=Source.Hand?After.Right:After.Left;
            if(H!=Source.Kind || StackKey(H,After.InHand(H))!=StackKey(H,Source.Wood) ||
                !After.Cut(H,D.Plan,D.Top(),More,Machine)){D.Tell(TEXT("木料已变化，请重新选择"));return;}
            if(H==Offcut) Rest=After.InHand(H);
        }else{
            auto& Items=After.Lumber[Source.Kind];
            auto Found=std::find_if(Items.begin(),Items.end(),[&](const WoodObject& W){
                return StackKey(Source.Kind,W)==StackKey(Source.Kind,Source.Wood);});
            if(Found==Items.end() || !After.Bag[Source.Kind]){D.Tell(TEXT("背包里的木料已变化"));return;}
            Rest=*Found;
            if(!Rest.Extract(D.Plan,D.Top())) return;
            Items.erase(Found);--After.Bag[Source.Kind];
            After.Store(Part,WoodObject{D.Size,D.Plan});
            if(Rest.VolumeTwice()>0) After.Store(Offcut,Rest);
        }
        Pack=MoveTemp(After);ShowItems();WoodSound(false);Controls->OnTouch.Broadcast(Source.Hand==0,.52f);
        if(More && !Rest.Pockets.empty() && Rest.VolumeTwice()>0){
            Blanks();
            for(int I=0;I<int(D.Sources.size());I++){
                const auto& Row=D.Sources[I];
                if(Row.Hand==Source.Hand && Row.Kind==Offcut && StackKey(Offcut,Row.Wood)==StackKey(Offcut,Rest)){
                    D.StockIndex=I;D.Stock=Rest;D.Chosen=Plane::Automatic;
                    SetView(Scene::Section);D.Tell(TEXT("已收入背包，继续选层，或返回实体修改下一件"));return;
                }
            }
        }
        Close();Say(Source.Hand>=0?TEXT("已取下木件，余料可在背包查看"):TEXT("木件已放入背包    [B] 查看"));
    };
    if(D.RefreshIn>0.){
        D.RefreshIn-=Dt;
        if(D.RefreshIn<=0. && (D.Layout() || (D.Page==Mode::Solid && D.WoodFinish))){
            D.RefreshIn=-1.;RefreshPreview(false);D.RefreshIn=0.;
        }
    }
    D.NoticeTime-=Dt;
    if(D.NoticeTime<=0) D.Confirm=-1;
    if(Press(Key::Exit) && !D.SectionDrag){
        if(D.Editing>=0){D.Editing=-1;D.DimDialog=false;D.Buffer.Empty();return true;}
        if(D.ViewMenu){D.ViewMenu=false;return true;}
        if(D.Page==Mode::Templates || D.Page==Mode::Tools){
            D.Page=D.Previous;D.ResetInput();return true;
        }
        if(D.DragAxis>=0){
            D.PlaceAt(int(D.StartOffset.X),int(D.StartOffset.Y));D.PickLevel(int(D.StartOffset.Z));
            D.DragAxis=-1;RefreshPreview(true);return true;
        }
        if(D.Drawing || D.Corner>=0){D.Drawing=false;D.Corner=-1;return true;}
        if(D.Orbiting || D.ModelPan){D.Orbiting=D.ModelPan=D.MiddleOrbit=false;return true;}
        if(!D.Pulling){Close();return true;}
    }
    const bool Fine=D.Layout() && D.View==Scene::Section && Intent.Held(Key::Precision);
    const auto Motion=CursorMotion()*(Fine?.25:1.);
    const bool Held=Intent.Held(Key::Use),Click=Press(Key::Use),MiddleDown=Intent.Held(Key::Pan);
    const bool Ctrl=Intent.Held(Key::Crouch);
    constexpr Key Digits[]={Key::Number0,Key::Axe,Key::Timber,Key::Board,Key::Box,Key::Shovel,
        Key::PartSlot,Key::Number7,Key::Number8,Key::Number9};
    auto BeginFace=[&](int Surface){
        if(Surface<0){D.CutArmed=true;D.Tell(TEXT("选择实体上的一个平面来绘制切除轮廓"));return;}
        if(!D.Sides.Contains(int8(Surface))){D.Tell(TEXT("这个方向没有平直的加工面，请直接点实体上的平面"));return;}
        D.StartSketch(D.Basis,Surface);
    };
    auto NewPreview=[&](int Amount){
        auto Old=D.Plan;bool First=!D.Previewing();
        int Original=D.Pull;
        if(!D.PreviewFeature(Amount)) return;
        RefreshPreview(true);
        if(!D.MeshOK){
            if(First) D.ReturnToSketch();
            D.Plan=MoveTemp(Old);D.Pull=Original;
            if(!D.Plan.Base.Empty()) RefreshPreview(true);
            D.Tell(TEXT("无法生成实体，请检查切除位置与深度"));
        }
    };
    auto DepthChange=[&](int Amount){
        int Limit=D.Cutting()?D.Plan.FaceDepth(D.Side)-1:WoodPlan::MaxThickness;
        int N=FMath::Clamp(Amount,D.Cutting()?0:2,Limit);
        if(D.Previewing()){if(N!=D.Pull) NewPreview(N);}
        else D.Pull=N;
    };
    auto Accept=[&](){
        if(D.Previewing()){D.AcceptFeature();RefreshPreview(false);}
        else if(!D.Nodes.empty()) D.ClosePath();
        else NewPreview(D.Pull);
    };
    auto CancelFeature=[&](){
        if(D.Previewing()){D.ReturnToSketch();return;}
        ReturnModel();
    };
    auto Fit=[&](){
        if(D.Sketching()){D.FitGrid();return;}
        D.Zoom=1.;D.ViewShift=FVector2D::ZeroVector;RefreshPreview(false);
    };
    auto Choose=[&](int Which){
        D.ViewMenu=false;D.Orient(Which);RefreshPreview(false);
    };
    auto Modify=[&](){D.StartSketch(D.Basis,D.Feature?D.Plan.Cuts[D.Feature-1].Side:-1,D.Feature);};
    auto Erase=[&](){
        if(D.Feature<1){
            if(D.Confirm!=-2){D.Confirm=-2;D.Tell(TEXT("删除基础拉伸会清空零件，再点一次确认"));return;}
            D.ResetInput();D.Plan={};D.DrawingPlan={};D.History.clear();D.Page=Mode::Start;
            D.Feature=D.FirstFeature=0;RefreshPreview(true);return;
        }
        D.History.push_back(D.Plan);D.FaceSelection=D.Hovered=-1;
        D.Plan.Cuts.erase(D.Plan.Cuts.begin()+D.Feature-1);--D.Feature;D.Reveal();RefreshPreview(true);
    };
    auto UndoAction=[&](){
        bool Expanded=D.Expanded;D.UndoStep();
        if(!D.Sketching()) RefreshPreview(true);
        else D.Expanded=Expanded;
    };
    auto FullScreen=[&](){D.Expanded=!D.Expanded;D.FitGrid();};
    if(D.Orbiting || D.ModelPan){
        if(D.MiddleOrbit?MiddleDown:Held){
            D.DragLength+=Motion.Size();
            if(!Motion.IsNearlyZero() && (D.MiddleOrbit || D.DragLength>3.)){
                if(D.ModelPan){
                    D.ViewShift+=Motion;
                    D.ViewShift.X=FMath::Clamp(D.ViewShift.X,-1600.,1600.);
                    D.ViewShift.Y=FMath::Clamp(D.ViewShift.Y,-1200.,1200.);
                }else{
                    D.Rotation+=Motion.X*.44;D.Elevation=FMath::Clamp(D.Elevation+Motion.Y*.42,-89.99,89.99);
                }
                RefreshPreview(false);
            }
        }else{
            D.Orbiting=D.ModelPan=false;
            if(!D.MiddleOrbit && D.Page==Mode::Solid && D.DragLength<=3.){
                int Surface=D.PickFace(D.Pointer);
                if(Surface>=0 && (D.CutArmed || D.FaceSelection==Surface)) BeginFace(Surface);
                else{
                    D.FaceSelection=Surface;D.Hovered=-1;
                    if(!D.WoodFinish) ShadePart();
                }
            }
            D.MiddleOrbit=false;
        }
        return true;
    }
    D.Pointer.X=FMath::Clamp(D.Pointer.X+Motion.X,1.,1439.);
    D.Pointer.Y=FMath::Clamp(D.Pointer.Y+Motion.Y,1.,809.);
    auto M=D.Pointer;
    if(D.SectionDrag){
        if(Press(Key::Exit) || Press(Key::Dig)){
            D.PlaceAt(int(D.StartOffset.X),int(D.StartOffset.Y));
            D.Chosen=D.DragPlane;D.Level=int(D.StartOffset.Z);
            D.SectionDrag=false;
        }else{
            D.MoveSection(M);
            if(!Held) D.SectionDrag=false;
        }
        return true;
    }
    if(Click && MenuButton.Has(M)){GameMenu.Show(M);return true;}
    if(Click && Joinery::Exit.Has(M)){Close();return true;}
    if(D.Pulling){
        if(Press(Key::Exit)){D.Pulling=false;DepthChange(D.DragDepth);return true;}
        if(!Held){D.Pulling=false;return true;}
        double Delta=(M-D.PressedAt)|FVector2D(D.StartOffset.X,D.StartOffset.Y);
        DepthChange(D.DragDepth+FMath::RoundToInt(Delta/D.StartOffset.Z));return true;
    }
    if(D.Editing>=0){
        for(int I=0;I<10;I++) if(Press(Digits[I]) && D.Buffer.Len()<4) D.Buffer+=FString::FromInt(I);
        if(Press(Key::Erase) && !D.Buffer.IsEmpty()) D.Buffer.LeftChopInline(1);
        if(Press(Key::Dig) || (Click && D.DimDialog && DimBack.Has(M))){
            D.Editing=-1;D.DimDialog=false;return true;
        }
        if(!Click && !Press(Key::Accept)) return true;
        if(D.DimDialog && Click && !DimOK.Has(M)) return true;
        bool Consumed=D.DimDialog;
        D.DimDialog=false;
        if(D.Page==Mode::Start){
            const int I=D.Editing;
            const int N=D.Buffer.IsEmpty()?D.BoardSize[I]:FCString::Atoi(*D.Buffer);
            if(N<2 || N>(I==2?WoodPlan::MaxThickness:2000)){
                D.Tell(I==2?TEXT("厚度需要 2 至 150 mm"):TEXT("长宽需要 2 至 2000 mm"));return true;
            }
            D.BoardSize[I]=N;D.Editing=-1;D.NoticeTime=0;
            if(!Click) return true;
        }else if(D.Previewing()){
            D.Editing=-1;D.NoticeTime=0;
            if(!D.Buffer.IsEmpty()) NewPreview(FCString::Atoi(*D.Buffer));
            if(Click && !D.NoticeTime && (Check.Has(M) || Main.Has(M))) Accept();
            return true;
        }
        bool OK=D.Page==Mode::Start || D.ApplyNumber();
        if(OK && D.Layout()) RefreshPreview(true);
        if(!OK || !Click || Consumed) return true;
    }
    if(D.ViewMenu){
        if(Press(Key::Erase) || Press(Key::Expand) || Press(Key::Dig)){D.ViewMenu=false;return true;}
        if(Click){
            D.ViewMenu=false;
            for(int I=0;I<8;I++) if(ViewItem(I).Has(M)){Choose(I);break;}
        }
        return true;
    }
    bool Modal=D.Page==Mode::Templates || D.Page==Mode::Tools;
    if(Press(Key::Erase) || (Modal && Click && Back.Has(M))){
        if(D.Expanded){FullScreen();return true;}
        if(Modal){D.Page=D.Previous;D.ResetInput();return true;}
        if(D.Dimensioning || D.CutArmed || D.ArmedTool>=0){D.Dimensioning=D.CutArmed=false;D.ArmedTool=-1;return true;}
        if(D.Sketching() || D.Layout() || D.Previewing()){CancelFeature();return true;}
        if(D.FaceSelection>=0){D.FaceSelection=-1;D.Hovered=-1;RefreshPreview(false);return true;}
        return true;
    }
    if(Click && (LibraryButton.Has(M) || ToolsButton.Has(M))){
        if(D.Previewing()){D.Tell(TEXT("请先确认拉伸，或点叉号回到草图"));return true;}
        auto TargetPage=ToolsButton.Has(M)?Mode::Tools:Mode::Templates;
        if(!Modal) D.Previous=D.Page;
        D.Page=D.Page==TargetPage?D.Previous:TargetPage;D.ResetInput();return true;
    }
    if(Click && !Store.Has(M) && !Remove.Has(M)) D.Confirm=-1;
    if(D.Page==Mode::Templates){
        if(!Click) return true;
        for(int I=0;I<3;I++) if(SlotButton(I).Has(M)){D.Slot=I;D.NoticeTime=0;}
        if(Store.Has(M)){
            if(D.Previous==Mode::Outline || D.Previous==Mode::Carve) D.Tell(TEXT("先返回完成拉伸或切除，再保存实体"));
            else{
                auto HeldPlan=D.Plan;
                if(D.Previous==Mode::Layout) D.Plan=D.DrawingPlan;
                D.Library(true);D.Plan=MoveTemp(HeldPlan);
            }
        }
        if(Joinery::Load.Has(M)){
            D.Library(false);
            if(D.Page==Mode::Solid) RefreshPreview(true);
        }
        return true;
    }
    if(D.Page==Mode::Tools){
        if(!Click) return true;
        if(KnifeButton.Has(M) && !Pack.Has(Carver)){
            if(Pack.MakeKnife(D.RockDistance<=105.)){
                Grade();WoodSound(false);D.Tell(TEXT("已打制石刻刀，木工时自动使用"));
            }else D.Tell(TEXT("带着石斧和一根木条走到岩石旁，再来打制"));
        }
        if(MillButton.Has(M) && !TableBuild.Mill){
            if(TableBuild.InstallMill(Pack,InReachOfTable())){
                Grade();ShowItems();WoodSound(false);
                if(D.Previous==Mode::Layout){D.Plan=D.DrawingPlan;D.Previous=Mode::Solid;D.PreviewAngle();RefreshPreview(true);}
                Blanks();D.Tell(TEXT("机床已固定在桌边，靠近这张工作桌即可加工"));
            }else D.Tell(TEXT("需要靠近完工的空桌，备好刻刀和下方材料"));
        }
        return true;
    }
    auto FieldEdit=[&](int Index,bool InView=false){
        D.Editing=Index;D.Buffer.Reset();D.DimDialog=InView;D.Dimensioning=false;
    };
    auto StartSketchAction=[&](int Tool){
        D.ArmedTool=Tool;
        if(D.Sketching()){
            D.Dimensioning=false;D.ArmedTool=-1;
            if(Tool>=0){D.Nodes.clear();D.ToolIndex=Tool;}
            else Accept();
        }else if(D.Page==Mode::Start) D.Tell(TEXT("选择上视、前视或右视基准面"));
        else BeginFace(D.FaceSelection);
    };
    auto TurnBlank=[&](bool Rotate){
        if(Rotate) D.Plan=TurnPart(D.Plan);
        D.PlaceAt((D.Size.Length-D.Plan.Base.W)/2,(D.Size.Width-D.Plan.Base.H)/2);
        SetView(D.View==Scene::Extract?Scene::Position:D.View);
    };
    bool Model=D.Page==Mode::Solid || D.Previewing() || (D.Layout() && D.View!=Scene::Section);
    if(!D.Drawing && D.Corner<0 && D.DragAxis<0){
        if(Click){
            for(int I=0;I<3;I++) if(Tab(I).Has(M)){
                if(D.Layout() && I!=2){ReturnModel();D.TabIndex=I;return true;}
                if(I==2 && D.Page==Mode::Solid){BeginLayout();return true;}
                if(I==2 && !D.Layout()){D.Tell(TEXT("先完成一个拉伸实体，再选择木料"));return true;}
                D.TabIndex=I;return true;
            }
            auto List=Commands(D.ActiveTab());
            for(int I=0;I<List.Num();I++) if(D.CommandSlot(I)>=0 && Command(D.CommandSlot(I)).Has(M)){
                auto Item=List[I].Id;
                if(!D.Enabled(Item)){D.Tell(TEXT("此命令在当前状态下不可用"));return true;}
                switch(Item){
                case Cmd::Sketch:StartSketchAction(-1);break;
                case Cmd::Box:StartSketchAction(BoxTool);break;
                case Cmd::Circle:StartSketchAction(DiskTool);break;
                case Cmd::Line:StartSketchAction(LineTool);break;
                case Cmd::Snap:D.Snap=D.Snap==5?1:D.Snap==1?10:5;break;
                case Cmd::Dimension:D.Dimensioning=!D.Dimensioning;break;
                case Cmd::Undo:UndoAction();break;
                case Cmd::Clear:D.Nodes.clear();D.UndoShapes.push_back(D.Pending);D.Pending={};break;
                case Cmd::Wide:FullScreen();break;
                case Cmd::Fit:Fit();break;
                case Cmd::Boss:case Cmd::Cut:
                    if(D.Sketching() || D.Previewing()) Accept();
                    else StartSketchAction(-1);
                    break;
                case Cmd::Edit:Modify();break;
                case Cmd::Delete:Erase();break;
                case Cmd::Material:BeginLayout();break;
                case Cmd::View:D.ViewMenu=true;break;
                case Cmd::Normal:Choose(7);break;
                case Cmd::Iso:Choose(6);break;
                case Cmd::Shading:D.WoodFinish=!D.WoodFinish;RefreshPreview(false);break;
                case Cmd::Position:case Cmd::Section:case Cmd::Extract:
                    if(!D.Layout()) BeginLayout();
                    if(D.Layout()) SetView(Item==Cmd::Position?Scene::Position:Item==Cmd::Section?Scene::Section:Scene::Extract);
                    break;
                case Cmd::Centre:case Cmd::Turn:TurnBlank(Item==Cmd::Turn);break;
                case Cmd::Auto:D.Chosen=Plane::Automatic;SetView(Scene::Section);break;
                case Cmd::Back:ReturnModel();break;
                case Cmd::Finish:case Cmd::Again:Take(Item==Cmd::Again);break;
                default:break;
                }
                return true;
            }
        }
        if(Model){
            if(Press(Key::Expand)){D.ViewMenu=true;return true;}
            for(int I=0;I<8;I++) if(Ctrl && Press(Digits[I+1])){Choose(I);return true;}
            if(Click) for(int I=0;I<5;I++) if(CameraButton(I).Has(M)){
                if(!I) Fit();
                if(I==1) D.ViewMenu=true;
                if(I==2) Choose(6);
                if(I==3) Choose(7);
                if(I==4 && D.Page==Mode::Solid){D.WoodFinish=!D.WoodFinish;RefreshPreview(false);}
                return true;
            }
            if(MiddleDown && Orbit.Has(M)){
                D.MiddleOrbit=true;D.ModelPan=Ctrl;D.Orbiting=!Ctrl;D.DragLength=0.;
                if(D.Hovered!=-1){D.Hovered=-1;RefreshPreview(false);}
                return true;
            }
        }
        if(Press(Key::Craft) && (Model || D.Sketching())){Fit();return true;}
        if(D.Sketching() || D.Previewing()){
            if(Click && (Reject.Has(M) || (!D.Expanded && Cancel.Has(M)))){CancelFeature();return true;}
            if(Click && (Check.Has(M) || (!D.Expanded && Main.Has(M)))){Accept();return true;}
            if(!D.Expanded && D.Cutting() && Click && Through.Has(M)){
                DepthChange(D.Pull?0:D.LastDepth);return true;
            }
            if(!D.Expanded && Field(2).Has(M) && Intent.Wheel){DepthChange(D.Pull+(Intent.Wheel>0?1:-1));return true;}
        }
    }
    if(D.Page==Mode::Start){
        if(Click){
            for(int I=0;I<3;I++) if(BoardValue(I).Has(M)){FieldEdit(I);return true;}
            if(FastBoard.Has(M)){
                D.StartSketch(0);
                D.Pending=Shape::Rect(0,0,D.BoardSize[0],D.BoardSize[1]);
                NewPreview(D.BoardSize[2]);
                if(D.Previewing() && D.MeshOK){
                    D.AcceptFeature();
                    if(D.CanCut) BeginLayout();
                    else D.Tell(TEXT("实体已生成，可先存模板，找到木料后再取料"));
                }
                return true;
            }
        }
        int Surface=Click?D.DatumHit(M):-1;
        for(int I=0;I<3;I++) if(Surface==I || Press(Digits[I+1])){D.StartSketch(I);return true;}
        return true;
    }
    if(D.Previewing()){
        if(Press(Key::Accept)){Accept();return true;}
        if(Click && (Field(2).Has(M) || D.DepthLabel().Has(M))){FieldEdit(2);return true;}
        if(Click && (D.DepthGrip()-M).Size()<=24.){
            auto Axis=D.DepthDir();D.PressedAt=M;
            D.DragDepth=D.Cutting() && !D.Pull?D.Plan.FaceDepth(D.Side):D.Pull;
            D.StartOffset=FVector(Axis.X,Axis.Y,FMath::Clamp(D.Unit/D.PixelUnit,.65,12.));
            D.Pulling=true;return true;
        }
    }
    if(D.Sketching()){
        if(Press(Key::TreeToggle) || Press(Key::Expand)){FullScreen();return true;}
        if(MiddleDown){D.Origin+=Motion;return true;}
        if(D.Grid().Has(M) && Intent.Wheel){
            double K=FMath::Clamp(D.GridScale*pow(1.22,Intent.Wheel),.21,65.);
            D.Origin=M+(D.Origin-M)*(K/D.GridScale);D.GridScale=K;
        }
        D.Tip=D.SnapTo(M);
        if(Press(Key::Dig) || Press(Key::Undo)){UndoAction();return true;}
        if(D.Corner>=0 || D.Drawing){
            if(!Held){
                if(D.Corner>=0){
                    auto Points=D.Pending.Path;Points[D.Corner]=D.Tip;D.Corner=-1;
                    D.AddShape(Shape::Outline(std::move(Points)));
                }else{D.Drawing=false;D.AddShape(D.RubberBand());}
            }
            return true;
        }
        if(Press(Key::Accept)){Accept();return true;}
        if(!Click) return true;
        D.NoticeTime=0;
        if(!D.Expanded){
            if(FitShape.Has(M)){
                if(D.Cutting() && !D.Pending.Empty()){
                    auto P=D.Pending;auto L=D.Limits();
                    P.Move((L.X-P.W)/2-P.X,(L.Y-P.H)/2-P.Y);D.AddShape(P);
                }
                D.FitGrid();return true;
            }
            for(int I=0;I<5;I++) if(Field(I).Has(M)){FieldEdit(I);return true;}
        }
        if(!D.Grid().Has(M)) return true;
        if(!D.Pending.Empty() && D.Nodes.empty()){
            for(int I=0;I<2;I++) if(D.Dimension(I,D.Pending).Has(M)){FieldEdit(I,true);return true;}
            if(D.Dimensioning){
                auto& F=D.Pending;
                auto A=D.Local({F.X,F.Y}),B=D.Local({F.X+F.W,F.Y+F.H});
                double Y=FMath::Min(FMath::Abs(A.Y-M.Y),FMath::Abs(B.Y-M.Y));
                double X=FMath::Min(FMath::Abs(A.X-M.X),FMath::Abs(B.X-M.X));
                FieldEdit(F.Kind==Shape::Round || Y<X?0:1,true);return true;
            }
        }
        if(D.Dimensioning){D.Tell(TEXT("请先画出封闭轮廓"));return true;}
        if(D.ToolIndex==LineTool){
            if(D.Nodes.empty() && D.Pending.Kind==Shape::Polygon){
                for(int I=0;I<int(D.Pending.Path.size());I++) if((D.Local(D.Pending.Path[I])-M).Size()<10){D.Corner=I;return true;}
            }
            if(D.Nodes.size()>=3 && (D.Local(D.Nodes.front())-M).Size()<13){D.ClosePath();return true;}
            if(D.Nodes.size()>=48){D.Tell(TEXT("最多 48 个顶点，按回车闭合"));return true;}
            if(D.Nodes.empty() || D.Nodes.back()!=D.Tip) D.Nodes.push_back(D.Tip);
        }else{D.Start=D.Tip;D.Drawing=true;}
        return true;
    }
    if(D.Page==Mode::Solid){
        if(Click && Main.Has(M)){BeginLayout();return true;}
        if(Click && Cancel.Has(M)){Modify();return true;}
        if(Press(Key::Undo)){UndoAction();return true;}
        if(D.FaceSelection>=0){
            if(Click && FaceNormal.Has(M)){Choose(7);return true;}
            if((Click && FaceSketch.Has(M)) || Press(Key::Accept)){BeginFace(D.FaceSelection);return true;}
        }
        for(int I=0;I<6 && Click;I++) if(FaceButton(I).Has(M)){BeginFace(I);return true;}
        for(int I=0;I<3 && Click;I++) if(PlaneButton(I).Has(M)){Choose(I==0?4:I==1?0:3);return true;}
        if((M.X<270 && Intent.Wheel) || (Click && (TreePrev.Has(M) || TreeNext.Has(M)))){
            D.FirstFeature=FMath::Clamp(D.FirstFeature+(Intent.Wheel>0 || (Click && TreePrev.Has(M))?-1:1),0,FMath::Max(0,int(D.Plan.Cuts.size())-4));return true;
        }
        for(int I=0;I<5 && Click;I++) if(FeatureNode(I).Has(M)){
            int At=I+D.FirstFeature;
            if(At<=int(D.Plan.Cuts.size())){
                if(D.Feature==At) Modify();
                else{D.Feature=At;D.FaceSelection=D.Hovered=-1;RefreshPreview(false);}
            }
            return true;
        }
        int FaceHit=Orbit.Has(M) && M.Y>190?D.PickFace(M):-1;
        if(D.FaceSelection>=0 && (FaceSketch.Has(M) || FaceNormal.Has(M))) FaceHit=-1;
        if(D.Hovered!=FaceHit){
            D.Hovered=FaceHit;
            if(!D.WoodFinish) ShadePart();
        }
    }
    if(D.Layout()){
        if(Press(Key::GrabLeft)){SetView(D.View==Scene::Section?Scene::Position:Scene::Section);return true;}
        if(Press(Key::Vent)){SetView(D.View==Scene::Extract?Scene::Position:Scene::Extract);return true;}
        if(D.DragAxis>=0){
            if(!Held){D.DragAxis=-1;return true;}
            const int Axis=D.DragAxis;
            FVector StartPoint=D.Relative(D.StartOffset.X+.5*D.Plan.Base.W,D.StartOffset.Y+.5*D.Plan.Base.H,
                D.StartOffset.Z+.5*D.Plan.Thickness),Dir=FVector::ZeroVector;
            Dir[Axis]=(Axis==2?-1.:1.)*D.Unit;
            auto Delta=D.Project(StartPoint+Dir)-D.Project(StartPoint);
            if(Delta.SizeSquared()<.000001) return true;
            int Amount=FMath::RoundToInt(((M-D.PressedAt)|Delta)/Delta.SizeSquared());
            int CoordValue=int(D.StartOffset[Axis])+Amount;
            if(Axis==2) D.PickLevel(CoordValue);
            else D.PlaceAt(Axis==0?CoordValue:D.Plan.Base.X,Axis==1?CoordValue:D.Plan.Base.Y);
            RefreshPreview(true);return true;
        }
        if(D.View==Scene::Section && Orbit.Has(M) && Intent.Wheel){
            D.PickLevel(D.Top()+(Intent.Wheel>0?-1:1));return true;
        }
        if(Click){
            D.NoticeTime=0;
            if(Precise.Has(M)){D.Detailed=!D.Detailed;return true;}
            if(ReturnSolid.Has(M)){ReturnModel();return true;}
            if(Process.Has(M) || KeepCutting.Has(M)){Take(KeepCutting.Has(M));return true;}
            for(int I=0;I<3;I++){
                if(D.Detailed && Coord(I).Has(M)){
                    if(D.View==Scene::Extract) SetView(Scene::Position);
                    D.Editing=I;D.Buffer.Empty();return true;
                }
            }
            if(D.Sources.size()>1 && (StockPrev.Has(M) || StockNext.Has(M))){
                int N=int(D.Sources.size());D.SetBlank((D.StockIndex+N+(StockNext.Has(M)?1:-1))%N);
                SetView(Scene::Position);return true;
            }
            if(D.View==Scene::Section && D.SectionBounds().Has(M) && D.Plan.Fits(D.Size)){
                D.SectionDrag=true;D.PressedAt=M;D.DragPlane=D.Chosen;
                D.StartOffset=FVector(D.Plan.Base.X,D.Plan.Base.Y,D.Top());
                return true;
            }
            if(D.View==Scene::Extract && CrossToggle.Has(M)){D.Cutaway=!D.Cutaway;D.PreviewAngle();RefreshPreview(true);return true;}
            if(Upper.Has(M) || Middle.Has(M) || Lower.Has(M) || AutoFace.Has(M)){
                D.Chosen=Upper.Has(M)?Plane::UpFace:Middle.Has(M)?Plane::Middle:Lower.Has(M)?Plane::DownFace:Plane::Automatic;
                SetView(Scene::Section);return true;
            }
            if(CentreBlank.Has(M) || Turn.Has(M)){
                TurnBlank(Turn.Has(M));return true;
            }
            if(D.Placement()){
                for(int I=0;I<3;I++) if((D.Handle(I)-M).Size()<21.){
                    D.PickLevel(D.Top());D.DragAxis=I;D.PressedAt=M;D.StartOffset=FVector(D.Plan.Base.X,D.Plan.Base.Y,D.Top());return true;
                }
            }
        }
        if(D.View==Scene::Section) return true;
    }
    if(Orbit.Has(M) && D.MeshOK){
        if(Intent.Wheel){
            double K=FMath::Clamp(D.Zoom*pow(1.15,Intent.Wheel),.38,4.5);
            auto Delta=M-Orbit.Mid();
            D.ViewShift=Delta+(D.ViewShift-Delta)*(K/D.Zoom);D.Zoom=K;
            RefreshPreview(false);
        }
        if(Click){D.Orbiting=true;D.DragLength=0.;}
    }
    return true;
}
