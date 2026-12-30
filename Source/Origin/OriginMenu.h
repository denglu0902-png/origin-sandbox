// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"
#include "OriginInput.h"

struct FOriginOptions {
    enum class Page {Closed,Build,Use};
    struct Option { FString Name,Hint; EOriginAction Action; bool Shift=false; };
    TArray<Option> Rows;
    Page Current=Page::Closed;
    bool Waiting=false;
    double Held=0.,NextCheck=0.,Visible=0.;
    FString Cue;
    FVector2D Pointer{720.,195.};
    bool Open()const{return Current!=Page::Closed;}
};
struct FOriginMenu {
    bool Open=false,Preview=false,ConfirmExit=false,Release=false;
    bool Practice=false,Settings=false;
    FString PracticeName;
    bool SaveFailed=false,MemoryLimited=false,LightFoliage=false;
    FString LastSave;
    FVector2D Pointer{720.,405.};
    int Speed=75,StreamMode=0,DrawDistance=32;
    FIntPoint Current{},Before{},Requested{},Desktop{};
    EWindowMode::Type BeforeMode=EWindowMode::WindowedFullscreen;
    EWindowMode::Type RequestedMode=EWindowMode::Fullscreen;
    double Deadline=0.;
    FString Note;
    void Load();
    void Show(FVector2D Start);
    void Sample();
    void TrySize(int Index);
    void Restore();
    void Keep();
    bool Ready()const{return Current==Requested;}
    FIntPoint Size(int Index)const{
        return Index==0?FIntPoint(1920,1080):Index==1?FIntPoint(2560,1440):Index==2?FIntPoint(3840,2160):Desktop;
    }
};
