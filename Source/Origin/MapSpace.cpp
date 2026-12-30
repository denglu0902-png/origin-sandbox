// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"

FVector AOriginWalker::EyesOnMap()const{
    return View->GetComponentLocation()+SceneOrigin;
}

void AOriginWalker::MoveOnMap(FVector Position){
    // All fixed meshes are children of MapLayer, including streamed tiles and
    // work in progress. Capture rigs and camera-relative equipment stay local.
    // A shift never edits save data, contacts, tile keys or queued worker jobs.
    const FVector Next(Grove::Land::Anchor(Position.X,SceneOrigin.X),
                       Grove::Land::Anchor(Position.Y,SceneOrigin.Y),0.);
    const bool Shift=Next!=SceneOrigin;
    if(Shift){
        SceneOrigin=Next;
        ++AnchorChanges;
        MapLayer->SetWorldLocation(-SceneOrigin,false,nullptr,ETeleportType::TeleportPhysics);
        if(auto* PC=Cast<APlayerController>(GetController()))
            if(PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
    }
    SetActorLocation(ScenePoint(Position),false,nullptr,Shift?ETeleportType::TeleportPhysics:ETeleportType::None);
}
