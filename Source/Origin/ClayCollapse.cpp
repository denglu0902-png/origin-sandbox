// SPDX-License-Identifier: MPL-2.0
#include "Origin.h"

void AOriginWalker::ScatterClay(const std::vector<Grove::ClayField::Fallen>& Loss){
    if(Loss.empty()) return;
    for(const auto& Block:Loss){
        const FVector From=SpotPosition(Block.Cell)+FVector(0.,0.,(Block.Layer+.5)*Grove::ClayField::Rise);
        OriginWorld::Loose D;D.Mud=true;
        Toss(MoveTemp(D),From,FQuat::Identity);
    }
    Say(FString::Printf(TEXT("泥墙坍塌    散落 %d 块黏土    空手瞄准后按 Q 或 E 拾取"),int(Loss.size())));
}
bool AOriginWalker::BreakWall(Grove::Spot Cell,int Keep){
    auto Lost=Masonry.Collapse(Cell,Keep);
    if(Lost.empty()) return false;
    ScatterClay(Lost);
    UpdateClayMesh();
    return true;
}
void AOriginWalker::TrunkImpact(){
    if(Masonry.Columns.empty()) return;
    const auto& T=Stem();
    const FVector Middle=T.Base+T.Along()*(64.+T.Length()*.5);
    const double Reach=T.Length()*.5+T.State.Pine.Radius+20.;
    TArray<Grove::Spot> Struck;
    Masonry.Nearby(Grove::ClayField::Snap(Middle.X,Middle.Y),FMath::CeilToInt(Reach/Grove::ClayField::Step),
        [&](Grove::Spot Cell,int){
            const FVector P=SpotPosition(Cell);
            double S;
            const double Dist=T.Range(P,{0.,T.Length()},S);
            if(Dist>T.Radius(S)+12.) return;
            Struck.Add(Cell);
        });
    std::vector<Grove::ClayField::Fallen> Debris;
    for(auto P:Struck){
        auto Lost=Masonry.Collapse(P,0);
        Debris.insert(Debris.end(),Lost.begin(),Lost.end());
    }
    if(!Debris.empty()){
        ScatterClay(Debris);
        UpdateClayMesh();
    }
}
