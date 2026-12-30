// SPDX-License-Identifier: MPL-2.0
#include "MotorDesk.h"
#include "OriginPanel.h"
#include "Components/SceneCaptureComponent2D.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"

bool MotorLab::Desk::CopyExample(){
    auto& Files=IFileManager::Get();
    const FString Name=Inbox()/TEXT("QY-24");
    HintTime=4.;
    if(Files.DirectoryExists(*Name)){
        Hint=TEXT("QY-24 已存在，未覆盖。点击「导入目录」查看文件");return false;
    }
    if(!Files.MakeDirectory(*Name,true)){
        Hint=TEXT("无法写入导入目录，请检查目录权限");return false;
    }
    for(const TCHAR* File:{TEXT("motor.csv"),TEXT("housing.stl"),TEXT("shaft.stl")}){
        if(Files.Copy(*(Name/File),*(FPaths::ProjectContentDir()/TEXT("MotorExample")/File),false)!=COPY_OK){
            Hint=TEXT("示例复制未完成，请检查 QY-24 文件夹");return false;
        }
    }
    Scan();Index=Folders.Find(Name);
    Hint=TEXT("已复制到 QY-24。点击「导入目录」编辑文件，再重新读取");
    return Index>=0;
}
void AOriginWalker::DisplayMotor(bool Reload){
    const FVector Centre(0.,0.,6000.);
    auto& D=Motor;
    if(Reload){
        if(!D.Load(MotorCase,MotorShaft)) return;
        PrepareCapture();
        MotorCase->SetWorldLocationAndRotation(Centre,FQuat::Identity);
    }
    if(!D.Ready()) return;
    MotorShaft->SetWorldLocationAndRotation(Centre+D.Pivot,FQuat(D.Axis,-D.Run.PreviewAngle));
    MotorCase->SetVisibility(!D.Isolate);
    const FVector Eye=FRotator(D.Pitch,D.Yaw,0).Vector()*370./D.Zoom;
    const FRotator Angle=(-Eye).Rotation();
    const double PerPixel=2.*Eye.Size()*FMath::Tan(FMath::DegreesToRadians(Lens->FOVAngle*.5))/MotorLab::View.W;
    const FVector Shift=Angle.RotateVector(FVector(0.,-D.Pan.X,D.Pan.Y-46.))*PerPixel;
    Lens->SetWorldLocationAndRotation(Centre+Eye+Shift,Angle);
    Lens->CaptureScene();
}

void AOriginWalker::EditMotor(double Dt){
    using namespace MotorLab;
    using Key=EOriginAction;
    auto& D=Motor;
    D.HintTime-=Dt;
    auto& Cursor=Pocket.Pointer;
    const bool Click=Intent.Start(Key::Use);
    const bool Orbit=Intent.Held(Key::Pan) || Intent.Held(Key::Dig);
    const FVector2D Delta=CursorMotion();
    const bool Rotating=D.Turning || (Orbit && MotorLab::View.Has(Cursor));
    if(!Rotating){
        Cursor.X=FMath::Clamp(Cursor.X+Delta.X,1.,1438.);
        Cursor.Y=FMath::Clamp(Cursor.Y+Delta.Y,1.,808.);
    }
    auto Hit=[&](Joinery::Area A){return Click && A.Has(Cursor);};
    if(Intent.Start(Key::Exit) || Hit(MotorLab::Back)){
        for(auto* Preview:{MotorCase.Get(),MotorShaft.Get()}){
            Preview->SetVisibility(false);
            Preview->ClearAllMeshSections();
        }
        D={};
        if(Pocket.Assembly && Pocket.Issue==Grove::FitIssue::Ok) InspectSet(true);
        return;
    }
    if(Hit(MotorLab::Browse)){
        FPlatformProcess::ExploreFolder(*FPaths::ConvertRelativePathToFull(Desk::Inbox()));return;
    }
    if(Hit(MotorLab::Copy)){
        if(D.CopyExample()) DisplayMotor(true);
        return;
    }
    if(Hit(MotorLab::Reload) || Hit(Prev) || Hit(Next)){
        if(Hit(MotorLab::Reload)) D.Scan();
        else D.Index=(D.Index+(Hit(Next)?1:-1)+D.Folders.Num())%D.Folders.Num();
        D.HintTime=0.;
        DisplayMotor(true);return;
    }
    if(!D.Ready()) return;
    bool Changed=false;
    if(Hit(Power)) D.Powered=!D.Powered;
    for(int I=0;I<3;I++) if(Hit(MotorLab::LoadButton(I))) D.Level=I;
    if(Hit(MotorLab::Reset)){
        D.Yaw=55.;D.Pitch=22.;D.Zoom=1.;D.Pan=FVector2D::ZeroVector;D.Isolate=false;Changed=true;
    }else if(Hit(Solo)){
        D.Isolate=!D.Isolate;Changed=true;
    }else if(Hit(MotorLab::View)) D.Turning=true;
    if(D.Turning && !Intent.Held(Key::Use)) D.Turning=false;
    if(Rotating && !Delta.IsNearlyZero()){
        if(Intent.Held(Key::Crouch)){
            D.Pan.X=FMath::Clamp(D.Pan.X+Delta.X,-465.,465.);
            D.Pan.Y=FMath::Clamp(D.Pan.Y+Delta.Y,-245.,245.);
        }else{
            D.Yaw-=Delta.X*.45;D.Pitch=FMath::Clamp(D.Pitch+Delta.Y*.4,-89.9,89.9);
        }
        Changed=true;
    }
    if(Intent.Wheel && MotorLab::View.Has(Cursor)){
        D.Zoom=FMath::Clamp(D.Zoom*pow(1.14,Intent.Wheel),.55,2.45);Changed=true;
    }
    const double Before=D.Run.PreviewAngle;
    D.Run.Step(D.Spec,D.Powered?D.Spec.Volts:0.,D.Resistance(),Dt);
    if(Changed || Before!=D.Run.PreviewAngle) DisplayMotor(false);
}

void FOriginPanel::MotorView(AOriginWalker& Walker){
    using namespace MotorLab;
    const auto& D=Walker.Motor;
    const auto& Pm=D.Spec;
    const auto& R=D.Run;
    const bool OK=D.Ready(),Example=D.Index==D.Folders.Num()-1;
    const bool Stopped=R.Omega<.01;
    const auto Label=!OK?TEXT("无法试转"):D.Powered?
        (D.Level==2?(Stopped?TEXT("堵转"):TEXT("过载")):TEXT("已通电")):
        (Stopped?TEXT("已断电"):TEXT("滑行中"));
    const auto Tone=!OK || (D.Level==2 && D.Powered)?RGB(0xff9178):D.Powered?Mint:Soft;
    const auto Frame=MotorLab::View;
    Hud.DrawRect(Ink,0,0,Canvas->SizeX,Canvas->SizeY);
    Ring({44,40},14,Mint);Ring({44,40},5,Amber);
    Line({43,40},{68,40},Amber,2);
    Print(TEXT("电机试转"),83,40,28,White);
    Line({228,23},{228,58},Edge);
    Print(TEXT("预览模式   /   不消耗材料"),255,42,17,Soft);
    Button(MotorLab::Copy,TEXT("复制示例"));
    Button(Browse,TEXT("导入目录"));
    Button(Reload,TEXT("重新读取"));
    Button(MotorLab::Back,TEXT("返回背包   Esc"));
    Fill(Frame,Panel);
    if(OK && Walker.PreviewTexture){
        const auto Pos=XY({Frame.X,Frame.Y});
        Hud.DrawTexture(Walker.PreviewTexture,Pos.X,Pos.Y,Frame.W*S,Frame.H*S,0,0,1,1,Color::White,BLEND_Opaque);
    }
    Border(Frame,Edge);
    Fill({44,111,125,39},Ink);Fill({59,126,9,9},Tone);
    Print(Label,80,130,18,Tone);
    Fill({1045,90,368,624},Panel);Border({1045,90,368,624},Edge);
    Print(Example?TEXT("内置示例"):TEXT("本地导入"),1072,130,19,Mint);
    Print(FString::Printf(TEXT("%d   /   %d"),D.Index+1,D.Folders.Num()),1385,130,17,Soft,1.);
    if(D.Folders.Num()>1){Button(Prev,TEXT("<"));Button(Next,TEXT(">"));}
    const FString Source=Example?TEXT("QY-24"):D.Folders.IsValidIndex(D.Index)?FPaths::GetCleanFilename(D.Folders[D.Index]):TEXT("");
    Print(OK?D.Model:Source,1229,188,24,White,.5,209);
    Line({1072,233},{1386,233},Edge);
    if(!OK){
        Print(TEXT("请检查导入文件"),522,319,29,White,.5);
        Print(D.Problem,522,380,21,Tone,.5,925);
        Print(TEXT("修正后点击「重新读取」"),522,430,18,Soft,.5);
        Print(TEXT("每台电机单独一个文件夹"),1072,277,19,White);
        Print(TEXT("housing.stl    机壳"),1072,336,18,Soft);
        Print(TEXT("shaft.stl         转轴"),1072,383,18,Soft);
        Print(TEXT("motor.csv      参数表"),1072,430,18,Soft);
        Print(TEXT("STL 请选择二进制和毫米"),1072,519,17,White);
        Print(TEXT("两个零件保留相同的原点"),1072,560,17,White);
        Print(TEXT("点「复制示例」可获得模板"),1072,665,17,Mint);
    }else{
        Button(Solo,D.Isolate?TEXT("显示机壳"):TEXT("只看转轴"),D.Isolate);
        Button(MotorLab::Reset,TEXT("重置视角"));
        Ring({204,130},12,Edge);
        Line({204,130},{204+11.*cos(R.PreviewAngle),130.-11.*sin(R.PreviewAngle)},Amber,2.5);
        Print(FString::Printf(TEXT("转轴以 1/%.0f 速度显示"),Pm.Slowdown()),230,130,16,Soft);
        const auto Row=[&](double Y,const TCHAR* Key,const FString& Value){
            Print(Key,1072,Y,17,Soft);
            Print(Value,1385,Y,19,White,1.,208);
        };
        Row(267,TEXT("额定电压"),FString::Printf(TEXT("%g V"),Pm.Volts));
        Row(313,TEXT("空载转速"),FString::Printf(TEXT("%g 转 / 分"),Pm.FreeRPM));
        Row(359,TEXT("额定转速"),FString::Printf(TEXT("%g 转 / 分"),Pm.RatedRPM));
        Row(405,TEXT("额定扭矩"),FString::Printf(TEXT("%g N·m"),Pm.RatedNm));
        Row(451,TEXT("转动惯量"),FString::Printf(TEXT("%g kg·m²"),Pm.Inertia));
        Line({1072,490},{1386,490},Edge);
        Print(TEXT("试验负载"),1072,525,18,White);
        Print(FString::Printf(TEXT("%.4g N·m"),D.Resistance()),1386,525,17,Soft,1.);
        const TCHAR* Choices[]={TEXT("空载"),TEXT("额定"),TEXT("过载")};
        for(int I=0;I<3;I++) Button(MotorLab::LoadButton(I),Choices[I],I==D.Level);
        Button(Power,D.Powered?TEXT("切断电源"):TEXT("接通电源"),D.Powered,!D.Powered);
        const double Ratio=FMath::Clamp(R.RPM()/Pm.FreeRPM,0.,1.);
        Fill({44,601,954,90},Ink);
        Print(TEXT("实时转速"),66,626,16,Soft);
        Print(FString::Printf(TEXT("%.0f 转 / 分"),R.RPM()),66,663,26,White,0.,220);
        Print(TEXT("负载吸收功率"),302,626,16,Soft);
        Print(FString::Printf(TEXT("%.1f W"),R.Omega*D.Resistance()),302,663,26,White,0.,191);
        const double Mark=520.+446.*Pm.RatedRPM/Pm.FreeRPM;
        Print(TEXT("转速"),520,628,16,Soft);
        Print(FString::Printf(TEXT("空载的 %.0f%%"),Ratio*100.),966,628,16,Mint,1.);
        Fill({520,660,446,8},Edge);
        if(Ratio>0.) Fill({520,660,446.*Ratio,8},Mint);
        Line({Mark,654},{Mark,674},Amber,2.);
    }
    if(D.HintTime>0.) Print(D.Hint,26,760,18,Mint,0.,950);
    else Print(OK?TEXT("拖动旋转视角     Ctrl + 拖动平移     滚轮缩放     修改参数后点「重新读取」"):TEXT("机壳和转轴分开导出，参数表保存为 UTF-8 CSV"),26,760,17,Soft);
    if(OK){
        Fill({1023,752,15,15},RGB(0x47b0c1));Print(TEXT("固定机壳"),1050,760,17,White);
        Fill({1171,752,15,15},Amber);Print(TEXT("旋转轴"),1198,760,17,White);
        Print(Source,1412,760,15,Soft,1.,120);
    }
    Arrow();
}
