// SPDX-License-Identifier: MPL-2.0
#include "OriginMenu.h"
#include "OriginPanel.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/GameUserSettings.h"
#include "UnrealClient.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/IConsoleManager.h"

namespace OriginMenuUI {
constexpr Joinery::Area Resume{512,259,416,60},Save{512,330,416,60};
constexpr Joinery::Area Settings(bool Practice){return {512.,Practice?330.:401.,416.,60.};}
constexpr Joinery::Area Quit(bool Practice){return {512.,Practice?401.:472.,416.,60.};}
constexpr Joinery::Area Close{858,163,161,40};
constexpr Joinery::Area Accept{732,476,250,48},Undo{458,476,250,48};
constexpr Joinery::Area Resolution(int I){return {429.+(I%2)*301.,295.+(I/2)*79.,281.,65.};}
constexpr Joinery::Area Rate(int I){return {429.+I*198.,511.,186.,45.};}
constexpr Joinery::Area Quality(int I){return {625.+130.*I,730.,123.,39.};}
constexpr int Speeds[]={50,75,100};
constexpr auto Config=TEXT("Origin.Interface");
FViewport* Viewport(){
    return GEngine && GEngine->GameViewport?GEngine->GameViewport->Viewport:nullptr;
}
void Apply(FIntPoint Size,EWindowMode::Type Mode){
    // A trial changes the live viewport only. Unconfirmed sizes never touch
    // the player's saved startup settings, even if they close during a trial.
    UGameUserSettings::RequestResolutionChange(Size.X,Size.Y,Mode,false);
    IConsoleManager::Get().CallAllConsoleVariableSinks();
}
FString Dimensions(FIntPoint Size){return FString::Printf(TEXT("%d × %d"),Size.X,Size.Y);}
}
void FOriginMenu::Load(){
    int Stored=0;
    if(GConfig->GetInt(OriginMenuUI::Config,TEXT("StreamMode"),Stored,GGameUserSettingsIni))
        StreamMode=FMath::Clamp(Stored,0,2);
    if(GConfig->GetInt(OriginMenuUI::Config,TEXT("PointerSpeed"),Stored,GGameUserSettingsIni))
        for(int Rate:OriginMenuUI::Speeds) if(Stored==Rate) Speed=Rate;
}
void FOriginMenu::Sample(){
    if(auto* Screen=OriginMenuUI::Viewport()) Current=Screen->GetSizeXY();
}
void FOriginMenu::Show(FVector2D Start){
    if(!OriginMenuUI::Viewport()) return;
    Sample();
    Desktop=UGameUserSettings::GetGameUserSettings()->GetDesktopResolution();
    if(Desktop.X<=0 || Desktop.Y<=0) Desktop=Current;
    Open=true;Settings=Preview=ConfirmExit=SaveFailed=false;Note.Reset();Pointer=Start;
    if(Practice){
        const auto* Cmd=FCommandLine::Get();
        PracticeName=FParse::Param(Cmd,TEXT("OriginWorkshopLab"))?TEXT("工坊练习场"):
            FParse::Param(Cmd,TEXT("OriginCargoLab"))?TEXT("运输练习场"):
            FParse::Param(Cmd,TEXT("OriginProductionLab"))?TEXT("生产练习场"):
            FParse::Param(Cmd,TEXT("OriginRollLab"))?TEXT("滚木练习场"):TEXT("承重练习场");
    }
}
void FOriginMenu::TrySize(int Index){
    auto* Screen=OriginMenuUI::Viewport();
    if(!Screen || Current.X<=0 || Current.Y<=0) return;
    Before=Current;BeforeMode=Screen->GetWindowMode();
    Requested=Size(Index);
    RequestedMode=Index==3?EWindowMode::WindowedFullscreen:EWindowMode::Fullscreen;
    // An offscreen test must never switch the desktop monitor's mode.
    if(FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))) RequestedMode=EWindowMode::Windowed;
    OriginMenuUI::Apply(Requested,RequestedMode);
    Preview=true;Deadline=FPlatformTime::Seconds()+15.;Sample();
    Pointer={720,440};
}
void FOriginMenu::Restore(){
    OriginMenuUI::Apply(Before,BeforeMode);
    Preview=false;Sample();
    Note=TEXT("已恢复之前的显示设置");
}
void FOriginMenu::Keep(){
    if(!Preview || !Ready()) return;
    auto* DisplaySettings=UGameUserSettings::GetGameUserSettings();
    DisplaySettings->SetScreenResolution(Requested);
    DisplaySettings->SetFullscreenMode(RequestedMode);
    DisplaySettings->ApplyResolutionSettings(false);
    DisplaySettings->ConfirmVideoMode();
    DisplaySettings->SaveSettings();
    Preview=false;Sample();
    Note=TEXT("已保存分辨率，下次启动将沿用此设置");
    UE_LOG(LogTemp,Display,TEXT("Origin display confirmed %dx%d"),Current.X,Current.Y);
}
bool AOriginWalker::EditMenu(){
    using Key=EOriginAction;
    auto& V=GameMenu;
    const bool Toggle=Intent.Start(Key::Exit),Click=Intent.Start(Key::Use);
    if(!V.Open){
        if(V.Release){
            V.Release=Intent.Held(Key::Use) || Intent.Held(Key::Dig);
            if(V.Release) return true;
        }
        // The foreground editor consumes Esc first. Only the world opens this menu.
        if(!Toggle || Options.Open() || Options.Waiting || Shop.Open || OpenBox>=0 || Sketch.Open || Pocket.Open || Rig.Open) return false;
        if(LeaveMode()) return true;
        V.Show(FVector2D(720.,405.));
        return true;
    }
    V.Sample();
    V.Pointer+=CursorMotion();
    V.Pointer.X=FMath::Clamp(V.Pointer.X,1.,1439.);
    V.Pointer.Y=FMath::Clamp(V.Pointer.Y,1.,809.);
    auto Hit=[&](Joinery::Area A){return Click && A.Has(V.Pointer);};
    const bool Back=Toggle || Intent.Start(Key::Dig);
    if(V.ConfirmExit){
        if(Back || Hit(OriginMenuUI::Undo)){V.ConfirmExit=V.SaveFailed=false;}
        else if(Hit(OriginMenuUI::Accept) || Intent.Start(Key::Accept)){
            if(!V.Practice && !V.SaveFailed && !SaveWorld()){V.SaveFailed=true;return true;}
            SkipEndSave=true;
            UE_LOG(LogTemp,Display,TEXT("Origin exit via menu confirmation"));
            UKismetSystemLibrary::QuitGame(this,CastChecked<APlayerController>(GetController()),EQuitPreference::Quit,false);
        }
    }else if(V.Preview){
        const double Left=V.Deadline-FPlatformTime::Seconds();
        if(Back || Hit(OriginMenuUI::Undo) || Left<=0.) V.Restore();
        else if(!V.Ready() && Left<11.){
            V.Restore();V.Note=TEXT("当前显示器未能切换到该分辨率，已恢复");
        }else if(V.Ready() && (Hit(OriginMenuUI::Accept) || Intent.Start(Key::Accept))) V.Keep();
    }else if(!V.Settings){
        if(Back || Hit(OriginMenuUI::Resume)){V.Open=false;V.Release=true;}
        else if(Hit(OriginMenuUI::Settings(V.Practice))){V.Settings=true;V.Note.Reset();}
        else if(!V.Practice && Hit(OriginMenuUI::Save)){
            V.Note=SaveWorld()?TEXT("世界已保存"):TEXT("保存失败，请检查磁盘或存档版本");
        }else if(Hit(OriginMenuUI::Quit(V.Practice))) V.ConfirmExit=true;
    }else if(Back || Hit(OriginMenuUI::Close)){
        V.Settings=false;V.Note.Reset();
    }else{
        for(int I=0;I<4;I++) if(Hit(OriginMenuUI::Resolution(I))){V.TrySize(I);return true;}
        for(int I=0;I<3;I++) if(Hit(OriginMenuUI::Quality(I))){
            V.StreamMode=I;
            GConfig->SetInt(OriginMenuUI::Config,TEXT("StreamMode"),I,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
            V.Note=I==0?TEXT("按设备、帧耗时和内存调整预载与枝叶"):I==1?TEXT("简化枝叶与阴影，保留地形和采集精度"):TEXT("加大预载范围，内存告急时暂时收缩");
            return true;
        }
        for(int I=0;I<3;I++) if(Hit(OriginMenuUI::Rate(I))){
            V.Speed=OriginMenuUI::Speeds[I];
            GConfig->SetInt(OriginMenuUI::Config,TEXT("PointerSpeed"),V.Speed,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
            V.Note=TEXT("已保存界面鼠标速度");
        }
    }
    return true;
}
void AOriginHUD::DrawMenu(AOriginWalker& Walker){
    FOriginPanel(*this,Canvas,Walker.GameMenu.Pointer).MenuView(Walker.GameMenu);
}
void FOriginPanel::MenuView(const FOriginMenu& V){
    using namespace OriginMenuUI;
    Ink=RGB(0xffffff);White=RGB(0x203449);Soft=RGB(0x50677b);Edge=RGB(0xc4cfda);
    Panel=RGB(0xf5f8fb);Hover=RGB(0xeaf4fe);Selected=RGB(0xdaecff);Mint=RGB(0x1266ad);
    Hud.DrawRect(Color(.008,.017,.032,.61),0,0,Canvas->SizeX,Canvas->SizeY);
    const bool Home=!V.ConfirmExit && !V.Settings;
    const Area Window=Home?Area{466,161,508,V.Practice?401.:472.}:Area{394,153,652,V.Settings?638.:440.};
    Fill(Window,Ink);Border(Window,Edge);
    Fill({Window.X,Window.Y,Window.W,64},RGB(0x273846));
    Print(V.Settings?TEXT("设置"):V.Practice?V.PracticeName:TEXT("游戏暂停"),Window.X+35,Window.Y+32,22,Ink);
    if(Home){
        const auto Exit=Quit(V.Practice);
        Fill(Resume,Resume.Has(Mouse)?RGB(0x0a5296):Mint);
        Print(TEXT("继续游戏    Esc"),720,Resume.Mid().Y,20,Ink,.5);
        if(!V.Practice) Button(Save,TEXT("保存世界"));
        Button(Settings(V.Practice),TEXT("设置"));
        Fill(Exit,Exit.Has(Mouse)?RGB(0xffe6e0):Panel);Border(Exit,Edge);
        Print(V.Practice?TEXT("退出练习场"):TEXT("退出游戏"),720,Exit.Mid().Y,19,RGB(0xa33125),.5);
        const FString Status=V.Practice?TEXT("退出后重置，正式世界不受影响"):!V.Note.IsEmpty()?V.Note:
            V.LastSave.IsEmpty()?TEXT("每 90 秒自动保存，退出时保存"):V.LastSave;
        Print(Status,720,Exit.Mid().Y+81,16,Soft,.5,432.);
    }else if(V.ConfirmExit){
        Print(V.Practice?TEXT("退出练习场吗？"):V.SaveFailed?TEXT("保存失败，仍要退出吗？"):TEXT("保存并退出游戏吗？"),720,297,26,White,.5);
        Print(V.Practice?TEXT("本次练习不会保存，重新打开即可重试。"):V.SaveFailed?TEXT("本次更改会丢失。按 Esc 返回检查。"):TEXT("下次启动会继续这个世界，窑火与晾坯暂停计时。"),720,361,18,White,.5);
        Print(V.Practice?TEXT("正常世界的物品与建筑保持原样。"):V.SaveFailed?TEXT("已有存档保持不变。"):TEXT("未保存的草图和未放置的装配草稿不会保留。"),720,397,17,Soft,.5);
        Button(Undo,TEXT("取消   Esc"));
        Fill(Accept,Accept.Has(Mouse)?RGB(0x932d22):RGB(0xb63b2d));
        Print(V.Practice?TEXT("退出练习场"):V.SaveFailed?TEXT("放弃此次进度并退出"):TEXT("保存并退出"),Accept.Mid().X,Accept.Mid().Y,18,Ink,.5);
    }else if(!V.Preview){
        if(Close.Has(Mouse)) Fill(Close,RGB(0x52697d));
        Print(TEXT("返回   Esc"),Close.Mid().X,183,16,Ink,.5);
        Print(TEXT("游戏分辨率"),429,257,19,White);
        Print(TEXT("当前    ")+Dimensions(V.Current),1011,257,17,Soft,1.);
        const TCHAR* Names[]={TEXT("1080p"),TEXT("2K"),TEXT("4K"),TEXT("跟随桌面")};
        for(int I=0;I<4;I++){
            auto A=Resolution(I);
            bool Active=V.Size(I)==V.Current && I<3;
            Fill(A,A.Has(Mouse)?Hover:Active?Selected:Panel);
            Border(A,A.Has(Mouse) || Active?Mint:Edge,Active?1.8:1.);
            Print(Names[I],A.X+18,A.Mid().Y,19,Active?Mint:White);
            Print(Dimensions(V.Size(I)),A.X+A.W-16,A.Mid().Y,17,Active?Mint:Soft,1.);
        }
        Line({429,461},{1011,461},Edge);
        Print(TEXT("界面鼠标速度"),429,486,18,White);
        Print(TEXT("不影响游戏视角"),1011,486,15,Soft,1.);
        for(int I=0;I<3;I++) Button(Rate(I),FString::Printf(TEXT("%d%%"),Speeds[I]),V.Speed==Speeds[I]);
        Line({429,573},{1011,573},Edge);
        Print(V.Note.IsEmpty()?TEXT("切换后 15 秒内未确认，自动恢复原分辨率"):V.Note,429,610,16,V.Note.IsEmpty()?Soft:Mint,0.,576.);
        Line({429,645},{1011,645},Edge);
        Print(TEXT("林地加载"),429,683,19,White);
        Print(FString::Printf(TEXT("%s  %d 米"),V.MemoryLimited?TEXT("内存紧张"):V.LightFoliage?TEXT("精简林地"):TEXT("林地预载"),V.DrawDistance),429,749,17,White);
        const TCHAR* Levels[]={TEXT("自动"),TEXT("低占用"),TEXT("较远")};
        for(int I=0;I<3;I++) Button(Quality(I),Levels[I],V.StreamMode==I);

    }else{
        Print(V.Ready()?TEXT("保留这个分辨率吗？"):TEXT("正在切换分辨率…"),720,288,23,White,.5);
        Print(Dimensions(V.Requested),720,349,34,Mint,.5);
        const int Seconds=FMath::Max(0,FMath::CeilToInt(V.Deadline-FPlatformTime::Seconds()));
        Print(FString::Printf(TEXT("%d 秒后自动恢复为  %s"),Seconds,*Dimensions(V.Before)),720,410,18,Soft,.5);
        Button(Undo,TEXT("恢复   Esc"));
        if(V.Ready()){
            Fill(Accept,Accept.Has(Mouse)?RGB(0x0a5296):Mint);
            Print(TEXT("保留并保存   Enter"),Accept.Mid().X,Accept.Mid().Y,18,Ink,.5);
        }else Button(Accept,TEXT("切换中…"));
        Fill({458,571,524,4},Panel);Fill({458,571,524.*Seconds/15.,4},Mint);
    }
    Poly({Mouse,Mouse+P(3,22),Mouse+P(8,15),Mouse+P(18,15)},Ink,White,true,1.25);
}
