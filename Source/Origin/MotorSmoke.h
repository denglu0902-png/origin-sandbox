// SPDX-License-Identifier: MPL-2.0
#pragma once
#if !UE_BUILD_SHIPPING
#include "Misc/FileHelper.h"

namespace Grove {
// Exercise the same loose files, capture and button routes as a player. The
// smoke desk has a unique input directory and never scans the player's data.
template<typename TKey,typename TShot>
bool RunMotor(AOriginWalker& W,TKey Key,TShot Shot,double& Wait,bool& Good){
    namespace M=MotorLab;
    static int Phase=0;
    if(Phase<0) return false;
    const bool Down=Phase%2==0;
    const int N=Phase/2;
    StudioSteps<TKey,TShot> S{W,Key,Shot,Wait,Good,N,0,Down};
    auto& D=W.Motor;
    Wait=.06;
    auto Click=[&](Joinery::Area Place){
        if(S.Here()){W.Pocket.Pointer=Place.Mid();Key(EKeys::LeftMouseButton,Down);}
    };
    auto Check=[&](bool OK,const TCHAR* Title){
        if(S.Here() && Down){
            Good&=OK;
            UE_LOG(LogTemp,Display,TEXT("Motor %s %s part=%s rpm=%.2f level=%d faces=%d/%d error=%s"),
                OK?TEXT("PASS"):TEXT("FAIL"),Title,*D.Model,D.Run.RPM(),D.Level,D.CaseFaces,D.ShaftFaces,*D.Problem);
        }
    };
    auto EditCSV=[&](const TCHAR* Old,const TCHAR* New){
        if(!S.Here() || !Down) return;
        FString Data;
        const FString File=M::Desk::Inbox()/TEXT("QY-24/motor.csv");
        Good&=FFileHelper::LoadFileToString(Data,*File);
        Good&=Data.ReplaceInline(Old,New)>0;
        Good&=FFileHelper::SaveStringToFile(Data,*File,FFileHelper::EEncodingOptions::ForceUTF8);
    };
    S.Tap(EKeys::B);Click(Satchel::Tools);Click(M::Launch);
    Check(W.Pocket.Open && D.Open && D.Ready() && D.Model==TEXT("QY-24") && !D.Powered,TEXT("sample"));
    Click(M::Power);
    if(S.Here() && Down){W.Pocket.Pointer={976.,762.};Wait=1.95;}
    Check(D.Powered && D.Level==1 && FMath::Abs(D.Run.RPM()-2400.)<2. && D.Run.PreviewAngle>0.,TEXT("rated"));
    if(S.Here() && Down) Shot(TEXT("Motor.png"));
    Click(M::LoadButton(0));
    Check(D.Run.RPM()>2400. && D.Level==0,TEXT("unloaded"));
    Click(M::LoadButton(2));
    if(S.Here() && Down) Wait=.95;
    Check(D.Powered && D.Level==2 && D.Run.Omega==0.,TEXT("stall"));
    Click(M::LoadButton(0));Click(M::Power);
    static double Coasting=0.;
    if(S.Here() && Down){Coasting=D.Run.Omega;Wait=.28;}
    Check(!D.Powered && D.Run.Omega>0. && D.Run.Omega<Coasting,TEXT("coast"));
    Click(M::LoadButton(1));
    if(S.Here() && Down) Wait=1.25;
    Check(!D.Powered && D.Run.Omega==0.,TEXT("stopped"));
    Click(M::Solo);
    Check(D.Isolate,TEXT("isolate rotor"));
    Click(M::Reset);
    Check(!D.Isolate && D.Zoom==1.,TEXT("restore preview"));
    Click(M::Copy);
    Check(D.Ready() && D.Folders.Num()==2 && D.Index==0 && !D.Powered,TEXT("copy"));
    EditCSV(TEXT("QY-24,24,3000,2400,0.20,0.0008"),TEXT("QY-12,12,1500,1200,0.1,4E-4"));
    Click(M::Copy);Click(M::Reload);
    Check(D.Ready() && D.Model==TEXT("QY-12") && D.Spec.Volts==12. && D.Spec.Inertia==.0004,TEXT("reload external CSV"));
    Click(M::Power);
    Check(D.Run.Omega>0. && D.Run.RPM()<=1200.,TEXT("external powered"));
    EditCSV(TEXT("QY-12,12,"),TEXT("QY-12,12V,"));
    Click(M::Reload);
    Check(!D.Ready() && !D.Powered && D.Problem.Contains(TEXT("额定电压")),TEXT("reject unit string"));
    EditCSV(TEXT("12V,"),TEXT("12,"));
    EditCSV(TEXT("4E-4,0,0,0,1,0,0"),TEXT("4E-4,0,90,0,1,0,0"));
    Click(M::Reload);
    Check(!D.Ready() && D.Problem.Contains(TEXT("轴线")),TEXT("reject axis"));
    EditCSV(TEXT("4E-4,0,90,0,1,0,0"),TEXT("4E-4,0,0,0,1,0,0"));
    if(S.Here() && Down){
        TArray<uint8> Broken;
        Broken.Init(0,134);Broken[80]=2;
        Good&=FFileHelper::SaveArrayToFile(Broken,*(M::Desk::Inbox()/TEXT("QY-24/shaft.stl")));
    }
    Click(M::Reload);
    Check(!D.Ready() && D.Problem.Contains(TEXT("shaft.stl")),TEXT("reject invalid STL"));
    Click(M::Next);
    Check(D.Ready() && D.Model==TEXT("QY-24") && D.Index==1,TEXT("back to sample"));
    S.Tap(EKeys::B);S.Tap(EKeys::C);
    Check(D.Open && W.Pocket.Open && !W.Sketch.Open,TEXT("B and C cannot exit"));
    S.Tap(EKeys::Escape);
    Check(W.Pocket.Open && !D.Open && !W.GameMenu.Open,TEXT("back to pack"));
    S.Tap(EKeys::Escape);
    Check(!W.Pocket.Open && !W.GameMenu.Open,TEXT("back to world"));
    if(N>=S.Index){
        Phase=-1;
        UE_LOG(LogTemp,Display,TEXT("OriginSmoke motor=%s"),Good?TEXT("PASS"):TEXT("FAIL"));
        if(FParse::Param(FCommandLine::Get(),TEXT("OriginMotor"))) ExitStep=0;
    }else ++Phase;
    return true;
}
}
#endif
