// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Craft.h"

namespace Grove {
// Compare the finished part, independent of the blank it was cut from. Normalise
// placement, quarter turns, starting vertex, winding and the order of the cuts.
inline WoodPlan TurnPart(WoodPlan P){
    const int Height=P.Base.Y+P.Base.H,Left=P.Base.X;
    auto Turn=[&](Shape& S){
        for(auto& Pt:S.Path) Pt={Height-Pt.Y,Pt.X-Left};
        const int X=Height-S.Y-S.H;
        S.Y=S.X-Left; S.X=X; std::swap(S.W,S.H);
    };
    Turn(P.Base);
    for(auto& S:P.Cuts){
        if(S.Side<2){Turn(S);continue;}
        if(S.Side>=6) continue;
        if(S.Side>=4){
            const int Limit=P.Base.W;
            S.X=Limit-S.X-S.W;
            for(auto& Point:S.Path) Point.X=Limit-Point.X;
        }
        constexpr int SideMap[]={0,1,5,4,2,3};
        S.Side=SideMap[S.Side];
    }
    return P;
}
inline WoodPlan Longways(WoodPlan P){
    if(P.Base.W<P.Base.H) P=TurnPart(P);
    P.Centre({P.Base.W,P.Base.H,P.Thickness});
    return P;
}
using FormKey=std::vector<int>;
inline FormKey GeometryKey(WoodPlan P){
    FormKey Best;
    for(int I=0;I<4;I++){
        P=TurnPart(P);
        FormKey K{P.Thickness,P.Base.W,P.Base.H,int(P.Base.Kind==Shape::Round)};
        if(P.Base.Kind!=Shape::Round){
            auto Points=P.Base.Points();
            const auto First=std::min_element(Points.begin(),Points.end(),[](Dot2 A,Dot2 B){
                return A.X==B.X?A.Y<B.Y:A.X<B.X;
            });
            std::rotate(Points.begin(),First,Points.end());
            if(Points.size()>2 && Shape::Cross(Points[0],Points[1],Points.back())<0)
                std::reverse(Points.begin()+1,Points.end());
            K.push_back(int(Points.size()));
            for(auto D:Points){K.push_back(D.X);K.push_back(D.Y);}
        }
        std::vector<FormKey> Slots;
        for(auto& S:P.Cuts){
            FormKey Feature{S.Side,int(S.Kind),S.X,S.Y,S.W,S.H,S.Depth,int(S.Path.size())};
            if(P.EdgeFace(S.Side)){
                auto A=P.Base.Path[S.Side-6],B=P.Base.Path[(S.Side-5)%P.Base.Path.size()];
                Feature[0]=6;
                Feature.insert(Feature.end(),{A.X,A.Y,B.X,B.Y});
            }
            if(!S.Path.empty()){
                auto Path=S.Path;
                auto Pivot=std::min_element(Path.begin(),Path.end(),[](Dot2 A,Dot2 B){
                    return A.X==B.X?A.Y<B.Y:A.X<B.X;
                });
                std::rotate(Path.begin(),Pivot,Path.end());
                if(Shape::Cross(Path[0],Path[1],Path.back())<0) std::reverse(Path.begin()+1,Path.end());
                for(auto Node:Path){Feature.push_back(Node.X);Feature.push_back(Node.Y);}
            }
            Slots.push_back(std::move(Feature));
        }
        std::sort(Slots.begin(),Slots.end());
        for(auto& S:Slots) K.insert(K.end(),S.begin(),S.end());
        if(Best.empty() || K<Best) Best=std::move(K);
    }
    return Best;
}

struct Pile {
    Item Kind=Empty;
    int Count=0;
    WoodObject Example;
    FormKey Key;
};
inline FormKey StackKey(Item Type,const WoodObject& Wood){
    if(Type==Part) return GeometryKey(Wood.Plan);
    if(Inventory::Wooden(Type)){
        FormKey K{Wood.Size.Length,Wood.Size.Width,Wood.Size.Depth,int(Wood.Size.Round)};
        std::vector<FormKey> Cuts;
        for(auto& C:Wood.Pockets){
            FormKey Key{int(C.Kind),C.X,C.Y,C.W,C.H,C.Top,C.Depth,int(C.Path.size())};
            for(auto Pt:C.Path){Key.push_back(Pt.X);Key.push_back(Pt.Y);}
            Cuts.push_back(std::move(Key));
        }
        std::sort(Cuts.begin(),Cuts.end());
        for(auto& Key:Cuts) K.insert(K.end(),Key.begin(),Key.end());
        return K;
    }
    return {};
}
inline std::vector<Pile> GroupPack(const Inventory& Pack){
    std::vector<Pile> Out;
    for(Item I:{Part,Offcut,Log,Plank,Slat,Hatchet,Carver,Shovel,Crate,Clay,Wet,Dry,Charcoal,Brick,Ash}){
        if(Pack.Bag[I]<=0) continue;
        if(!Inventory::Wooden(I)){
            Out.push_back({I,Pack.Bag[I],{},{}});
            continue;
        }
        for(const WoodObject& Data:Pack.Lumber[I]){
            auto Key=StackKey(I,Data);
            auto Old=std::find_if(Out.begin(),Out.end(),[&](const Pile& Row){return Row.Kind==I && Row.Key==Key;});
            if(Old!=Out.end()) ++Old->Count;
            else Out.push_back({I,1,Data,std::move(Key)});
        }
    }
    // The reusable brick mould is fixed to the work surface.
    return Out;
}
inline bool EquipPile(Inventory& Pack,const Pile& Row,Item& Hand){
    if(Hand!=Empty || !Pack.Bag[Row.Kind]) return false;
    if(Inventory::Wooden(Row.Kind)){
        auto& List=Pack.Lumber[Row.Kind];
        auto It=std::find_if(List.begin(),List.end(),[&](const WoodObject& W){return StackKey(Row.Kind,W)==Row.Key;});
        if(It==List.end()) return false;
        std::iter_swap(It,List.end()-1);
    }
    return Pack.Equip(Row.Kind,Hand);
}

enum class FitIssue {Ok,NeedTop,NeedLeg,NeedFour,Same,TopSize,LegSize,End,Clash,Edge,Unavailable};
struct MortiseSet {
    WoodPlan Top,Leg;
    FormKey TopKey,LegKey;
    int Length=0,Breadth=0,Height=0,Inset=0;
    int PinX=0,PinY=0;
    bool Ready=false;
    std::array<Shape,4> Holes{};
    // The shoulder is cut from the end of the drawn leg. Stop at a full-width
    // straight section so decoration lower on a leg remains intact.
    static bool Shoulder(WoodPlan& P,int Bite){
        Shape& Body=P.Base;
        if(Body.Kind==Shape::Round) return false;
        if(Body.Kind==Shape::Polygon){
            bool Edge=false;
            for(size_t I=0;I<Body.Path.size();I++){
                auto A=Body.Path[I],B=Body.Path[(I+1)%Body.Path.size()];
                if(!A.X && !B.X && std::abs(A.Y-B.Y)==Body.H) Edge=true;
                if(A.X && A.X<=Bite) return false;
            }
            if(!Edge) return false;
            for(auto& Pt:Body.Path) Pt.X=std::max(0,Pt.X-Bite);
        }
        Body.W-=Bite;
        for(auto& S:P.Cuts){
            if(S.Side==4 || S.Side>=6) return false;
            if(S.Side==5) continue;
            S.X-=Bite;
            if(S.X<=0) return false;
        }
        return P.Valid({2000,2000,150});
    }
    FitIssue Prepare(const Pile* Surface,const Pile* Foot,int Margin=25){
        Ready=false;
        if(!Surface || Surface->Kind!=Part) return FitIssue::NeedTop;
        if(!Foot || Foot->Kind!=Part) return FitIssue::NeedLeg;
        if(Surface->Key==Foot->Key) return FitIssue::Same;
        if(Foot->Count<4) return FitIssue::NeedFour;
        Top=Longways(Surface->Example.Plan);
        Leg=Longways(Foot->Example.Plan);
        TopKey=Surface->Key; LegKey=Foot->Key;
        Length=Top.Base.W; Breadth=Top.Base.H; Height=Leg.Base.W; Inset=Margin;
        if(Length<450 || Length>1500 || Breadth<180 || Breadth>800 || Top.Thickness<18 ||
           Top.Thickness>100) return FitIssue::TopSize;
        if(Height<350 || Height>1100 || Leg.Base.H<24 || Leg.Base.H>160 ||
           Leg.Thickness<24 || Leg.Thickness>150) return FitIssue::LegSize;
        if(Margin<5 || Margin>100 || 2*(Margin+Leg.Thickness)+30>Length ||
           2*(Margin+Leg.Base.H)+30>Breadth) return FitIssue::Edge;
        if(!Shoulder(Leg,Top.Thickness)){
            Leg=TurnPart(TurnPart(Longways(Foot->Example.Plan)));
            if(!Shoulder(Leg,Top.Thickness)) return FitIssue::End;
        }
        PinX=2*(Leg.Thickness/4);PinY=2*(Leg.Base.H/4);
        const auto Outline=Top.Base.Points();
        for(int I=0;I<4;I++){
            int X=Margin+(Leg.Thickness-PinX)/2,Y=Margin+(Leg.Base.H-PinY)/2;
            if(I&1) X=Length-X-PinX;
            if(I&2) Y=Breadth-Y-PinY;
            Shape Hole=Shape::Rect(X,Y,PinX,PinY);
            Shape Pad=Shape::Rect(X+PinX/2-(Leg.Thickness+1)/2,Y+PinY/2-(Leg.Base.H+1)/2,
                                  Leg.Thickness+1,Leg.Base.H+1);
            auto Face=Pad.Points();
            if(!Shape::Inside(Outline,Face[0]) || Shape::Touch(Outline,Face)) return FitIssue::Edge;
            bool Precut=false;
            for(auto& Cut:Top.Cuts){
                if(Cut==Hole){Precut=true;continue;}
                if(Cut.Side>=6) return FitIssue::Clash;
                if(Cut.Side>=2){
                    const int D=Cut.Depth?Cut.Depth:Top.FaceDepth(Cut.Side);
                    const Shape Project=Cut.Side<4?
                        Shape::Rect(Cut.X,Cut.Side==2?0:Breadth-D,Cut.W,D):
                        Shape::Rect(Cut.Side==4?0:Length-D,Cut.X,D,Cut.W);
                    if(WoodObject::Overlap(Pad,Project)) return FitIssue::Clash;
                    continue;
                }
                auto Border=Cut.Points();
                if(Shape::Inside(Face,Border[0]) || Shape::Inside(Border,Face[0]) || Shape::Touch(Face,Border))
                    return FitIssue::Clash;
            }
            Holes[I]=Hole;
            if(!Precut) Top.Cuts.push_back(Hole);
        }
        Ready=Top.Valid({2000,2000,150});
        return Ready?FitIssue::Ok:FitIssue::Clash;
    }
    // Keep the real pieces in the bag until the last placement gesture, then
    // claim exactly the chosen five indices, or leave the bag untouched.
    bool Commit(Inventory& Pack,Workbench& Site)const{
        if(!Ready || Site.Started() || TopKey.empty() || LegKey.empty() || TopKey==LegKey ||
            !Top.Valid({2000,2000,150}) || !Leg.Valid({2000,2000,150})) return false;
        auto& Parts=Pack.Lumber[Part];
        int Boards=0,Feet=0;
        std::vector<int> Used;
        for(int I=0;I<int(Parts.size());I++){
            const auto K=GeometryKey(Parts[I].Plan);
            if(K==TopKey && !Boards){Boards++;Used.push_back(I);}
            else if(K==LegKey && Feet<4){Feet++;Used.push_back(I);}
        }
        if(Boards!=1 || Feet!=4 || Pack.Bag[Part]!=int(Parts.size())) return false;
        for(auto It=Used.rbegin();It!=Used.rend();++It) Parts.erase(Parts.begin()+*It);
        Pack.Bag[Part]-=5;
        Site.Progress=Workbench::Stage::Finished;
        return true;
    }
};
}
