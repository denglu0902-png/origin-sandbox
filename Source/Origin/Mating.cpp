// SPDX-License-Identifier: MPL-2.0
#include "Mating.h"
#include "Math/RotationMatrix.h"

namespace Mating {
namespace {
// Moller-Trumbore, in part coordinates. The caller chooses whether the ray
// represents a camera or a finite segment, so it need not be a unit vector.
double RayTri(V From,V Ray,const V* ABC){
    V A=ABC[0],E=ABC[1]-A,F=ABC[2]-A,H=Ray^F;
    const double Det=E|H;
    if(FMath::Abs(Det)<1.e-10) return -1.;
    V D=From-A,K=D^E;
    const double U=(D|H)/Det,W=(Ray|K)/Det;
    if(U< -1.e-8 || W< -1.e-8 || U+W>1.+1.e-8) return -1.;
    return (F|K)/Det;
}
bool InSocket(const Plane& Face,V Hit){
    bool Inside=false;
    for(int I=0,J=Face.Rim.Num()-1;I<Face.Rim.Num();J=I++){
        V A=Face.Rim[I]-Hit,B=Face.Rim[J]-Hit;
        double Y=A|Face.Across(),Z=B|Face.Across();
        if((Y>0.)!=(Z>0.) && (A|Face.U)+(Y/(Y-Z))*((B-A)|Face.U)>0.) Inside=!Inside;
    }
    return Inside;
}
}
bool ShapeData::Build(const Grove::Pile& Source){
    Plan=Source.Example.Plan;Key=Source.Key;
    const V Half(Plan.Base.W*.5,Plan.Base.H*.5,Plan.Thickness*.5);
    if(!WoodSurface::Make(Mesh,Plan,1.,V(0,0,-Half.Z))) return false;
    const auto& Q=Mesh.Points;
    // Grow separate connected, coplanar patches. Two shoulders at the same
    // depth and two mortise floors at the same height remain distinct.
    TMap<V,int> Vertex;
    TMap<uint64,TArray<int>> Edges;
    TArray<int> Id;
    for(V Point:Q){
        if(!Vertex.Contains(Point)) Vertex.Add(Point,Vertex.Num());
        Id.Add(Vertex.FindChecked(Point));
    }
    auto EdgeId=[&](int At,int J){
        uint32 A=Id[At+J],B=Id[At+(J+1)%3];
        return (uint64(FMath::Min(A,B))<<32)|FMath::Max(A,B);
    };
    for(int I=0;I<Q.Num();I+=3){
        const double Vol=(Q[I]|(Q[I+1]^Q[I+2]))/6.;
        Volume+=Vol;Centroid+=(Q[I]+Q[I+1]+Q[I+2])*(Vol*.25);
        for(int J=0;J<3;J++) Edges.FindOrAdd(EdgeId(I,J)).Add(I);
    }
    if(Volume<.0001) return false;
    Centroid/=Volume;
    TBitArray<> Seen(false,Q.Num()/3);
    for(int I=0;I<Q.Num();I+=3){
        if(Seen[I/3]) continue;
        auto& Face=Faces.AddDefaulted_GetRef();
        Face.N=Mesh.Normals[I];
        Face.U=FMath::Abs(Face.N.Z)>.99?V::ForwardVector:(V::UpVector^Face.N).GetSafeNormal();
        if(Face.U.X<-.0001 || (FMath::Abs(Face.U.X)<.0001 && Face.U.Y<0)) Face.U=-Face.U;
        const V Across=Face.Across();
        Seen[I/3]=true;Face.Tri.Add(I);
        FBox2D Limits(ForceInit);
        for(int K=0;K<Face.Tri.Num();K++){
            int At=Face.Tri[K];
            for(int J=0;J<3;J++){
                Limits+=P2(Q[At+J]|Face.U,Q[At+J]|Across);
                for(int Next:Edges.FindChecked(EdgeId(At,J))){
                    if(!Seen[Next/3] && (Mesh.Normals[Next]|Face.N)>.99999999){
                        Seen[Next/3]=true;Face.Tri.Add(Next);
                    }
                }
            }
        }
        Face.O=Face.N*(Q[I]|Face.N)+Face.U*Limits.GetCenter().X+Across*Limits.GetCenter().Y;
        Face.Width=Limits.GetSize().X;Face.Height=Limits.GetSize().Y;
    }
    for(int I=0;I<int(Plan.Cuts.size());I++){
        const auto& Cut=Plan.Cuts[I];
        const double X=Cut.X+Cut.W*.5,Y=Cut.Y+Cut.H*.5;
        auto Point=[&](double A,double B,double D){return WoodSurface::CutPoint(Plan,Cut.Side,A,B,D)-Half;};
        auto& Slot=Faces.AddDefaulted_GetRef();
        V Entry=Point(X,Y,0);
        Slot.N=(Entry-Point(X,Y,1.)).GetSafeNormal();
        Slot.U=(Point(X+1,Y,0)-Entry).GetSafeNormal();
        Slot.Depth=Cut.Depth?Cut.Depth:Plan.FaceDepth(Cut.Side);
        Slot.Cut=I; Slot.Width=Cut.W;Slot.Height=Cut.H;
        Slot.O=Entry-Slot.N*Slot.Depth;
        for(auto P:Cut.Points()) Slot.Rim.Add(Point(P.X,P.Y,0.));
    }
    return true;
}

int Build::Count(const FormKey& Key)const{
    int Total=0;
    for(const auto& Part:Parts) if(Part.Data->Key==Key) ++Total;
    return Total;
}
bool Build::Take(Grove::Inventory& Bag)const{
    auto& Stock=Bag.Lumber[Grove::Part];
    if(Parts.Num()<2 || Bag.Bag[Grove::Part]<Parts.Num()) return false;
    // Preflight the exact multiset before changing either inventory index.
    std::vector<FormKey> Need;
    for(auto& Part:Parts) Need.push_back(Part.Data->Key);
    std::vector<size_t> Used;
    for(size_t I=Stock.size();I>0 && !Need.empty();--I){
        const auto Key=Grove::GeometryKey(Stock[I-1].Plan);
        auto It=std::find(Need.begin(),Need.end(),Key);
        if(It!=Need.end()){Need.erase(It);Used.push_back(I-1);}
    }
    if(!Need.empty()) return false;
    for(auto Id:Used) Stock.erase(Stock.begin()+Id);
    Bag.Bag[Grove::Part]-=Parts.Num();
    return true;
}

void Build::Measure(bool WithLoads){
    Bounds.Init();GravityCentre=V::ZeroVector;Kg=0.;Support.Reset();Stable=false;
    Bottom.Reset();Top.Reset();Joints.Reset();Floor.Reset();Hull.Reset();EmptyLoad={};
    for(auto& Part:Parts){
        const auto& Data=*Part.Data;
        double Mass=Data.Volume*600.e-9; // demo wood density, kg per cubic millimetre
        Kg+=Mass;GravityCentre+=Part.Point(Data.Centroid)*Mass;
        for(V Q:Data.Mesh.Points) Bounds+=Part.Point(Q);
    }
    if(Kg<=0.) return;
    GravityCentre/=Kg;
    if(!WithLoads) return;
    Bearings();
    EmptyLoad=Test(Floor,{});
    Stable=EmptyLoad.Safe();
}
int Build::WorkTop()const{
    // The existing crafting station needs a flat rectangular work area.
    if(!Stable || Parts.Num()<2 || Bounds.GetSize().Z<350. || Bounds.GetSize().Z>1250.) return -1;
    for(int I=0;I<Parts.Num();I++){
        const auto& Part=Parts[I];
        const auto& Plan=Part.Data->Plan;
        if(Plan.Base.Kind!=Grove::Shape::Rectangle || FMath::Min(Plan.Base.W,Plan.Base.H)<180 ||
            FMath::Max(Plan.Base.W,Plan.Base.H)<450) continue;
        if(FMath::Abs(Part.Dir(V::UpVector).Z)>.999999 &&
            FMath::Abs(Part.Position.Z+Plan.Thickness*.5-Bounds.Max.Z)<.01) return I;
    }
    return -1;
}
double Installed::Intersect(V From,V Direction)const{
    V Origin=ToLocal(From),Ray=Axes.UnrotateVector(Direction);
    double Nearest=1.e12;
    for(const auto& Part:Model.Parts){
        V Start=Part.Rotation.UnrotateVector(Origin-Part.Position);
        V D=Part.Rotation.UnrotateVector(Ray);
        const auto& Points=Part.Data->Mesh.Points;
        for(int I=0;I<Points.Num();I+=3){
            double T=RayTri(Start,D,Points.GetData()+I);
            if(T>=0.) Nearest=FMath::Min(T,Nearest);
        }
    }
    return Nearest*.1;
}
bool Installed::Covers(V P,double Padding)const{
    V Local=Axes.UnrotateVector(P-Site),Half=Model.Bounds.GetExtent()*.1;
    return FMath::Abs(Local.X)<Half.X+Padding && FMath::Abs(Local.Y)<Half.Y+Padding;
}
namespace {
// Classify a point against a closed boundary. Touching walls are valid mates.
// The three non-axis-aligned rays also make edge and vertex hits unambiguous.
bool Inside(const GroveArt::Geo& Mesh,V Point){
    int Votes=0;
    for(V D:{V(.83,.23,.508),V(-.46,.71,-.527),V(.38,-.519,.76)}){
        double Best=1.e12,Side=0.;
        for(int I=0;I<Mesh.Points.Num();I+=3){
            double T=RayTri(Point,D,Mesh.Points.GetData()+I);
            if(T<0. || T>=Best) continue;
            Best=T;Side=Mesh.Normals[I]|D;
        }
        if(Best<.0001) return false;
        if(Side>0.) ++Votes;
    }
    return Votes==3;
}
bool Crosses(const Member& A,const Member& B){
    const auto& Pts=A.Data->Mesh.Points;
    const auto& Other=B.Data->Mesh;
    auto Local=[&](V P){return B.Rotation.UnrotateVector(A.Point(P)-B.Position);};
    FBox BoxA(ForceInit),BoxB(ForceInit);
    for(V P:Pts) BoxA+=Local(P);
    for(V P:Other.Points) BoxB+=P;
    if(!BoxA.Intersect(BoxB) || BoxA.Overlap(BoxB).GetSize().GetMin()<.001) return false;
    auto Penetrates=[&](V P){return BoxB.IsInside(P) && Inside(Other,P);};
    // Split the edges at every crossing, so a thin wall crossed by a long
    // board is still detected when both of its endpoints are in free space.
    TArray<double> Hits;
    for(int I=0;I<Pts.Num();I+=3){
        V Q[]={Local(Pts[I]),Local(Pts[I+1]),Local(Pts[I+2])};
        auto N=B.Rotation.UnrotateVector(A.Dir(A.Data->Mesh.Normals[I]));
        if(Penetrates((Q[0]+Q[1]+Q[2])/3.-N*.005)) return true;
        for(int K=0;K<3;K++){
            V Start=Q[K],End=Q[(K+1)%3],Ray=End-Start;
            if(!FBox(Start.ComponentMin(End),Start.ComponentMax(End)).Intersect(BoxB)) continue;
            Hits.Reset();Hits.Add(0.);Hits.Add(1.);
            for(int J=0;J<Other.Points.Num();J+=3){
                double T=RayTri(Start,Ray,Other.Points.GetData()+J);
                if(T>0. && T<1.) Hits.Add(T);
            }
            Hits.Sort();
            for(int J=1;J<Hits.Num();J++){
                if(Hits[J]-Hits[J-1]<1.e-7) continue;
                V Mid=Start+Ray*(.5*(Hits[J-1]+Hits[J]));
                if(Penetrates(Mid)) return true;
            }
        }
    }
    return false;
}
}
bool Studio::Add(const Grove::Pile& RowData){
    if(Page!=Step::Ready || RowData.Kind!=Grove::Part || RowData.Count<=Count(RowData.Key)) return false;
    Member New;
    for(auto& Part:Parts) if(Part.Data->Key==RowData.Key){New.Data=Part.Data;break;}
    if(!New.Data){
        auto Data=MakeShared<ShapeData>();
        if(!Data->Build(RowData)) return false;
        New.Data=Data;
    }
    Parts.Add(MoveTemp(New));
    if(Parts.Num()>1) Page=Step::Moving;
    Sheet=(Parts.Num()-1)/5;
    Desk=ShowLoad=ClearPrompt=Clash=false;Time=0.;Editing=-1;
    Measure(Page==Step::Ready);ResetView();
    return true;
}
void Studio::Revise(int Index){
    if(Page!=Step::Ready || Index<=0 || !Parts.IsValidIndex(Index)) return;
    BeforeEdit=Parts;Revision=Index;Page=Step::Adjust;
    Desk=ShowLoad=Clash=ClearPrompt=false;Time=0.;
    Solve();
}
void Studio::CancelChange(){
    if(Revision<0) return;
    Parts=MoveTemp(BeforeEdit);ConfirmChange();ResetView();
}
void Studio::ConfirmChange(){
    BeforeEdit.Reset();Revision=-1;Time=0.;Editing=-1;Clash=false;
    Page=Step::Ready;Measure();
}
void Studio::Back(){
    Time=0.;Editing=-1;Clash=ClearPrompt=Desk=ShowLoad=false;
    if(Parts.IsEmpty()) return;
    auto& Last=Parts[Current()];
    if(Page==Step::Adjust){
        Page=Step::Fixed; Last.Mate.Fixed={};Last.Position=V::ZeroVector;Last.Rotation=FQuat::Identity;
    }else if(Page==Step::Fixed){
        Last.Mate={};Page=Step::Moving;
    }else if(Page==Step::Ready && Parts.Num()>1){
        Page=Step::Adjust; Solve();
    }else{
        if(Revision>=0){CancelChange();return;}
        Parts.Pop();Page=Step::Ready;
    }
    Sheet=FMath::Max(0,(Parts.Num()-1)/5);
    Measure(Page==Step::Ready);ResetView();
}
void Studio::Pick(Selection Hit){
    if(!Selecting() || !Parts.IsValidIndex(Hit.Piece) || !Visible(Hit.Piece) ||
       !Parts[Hit.Piece].Data->Faces.IsValidIndex(Hit.Face)) return;
    auto& Last=Parts[Current()];Time=0.;
    if(Page==Step::Moving){
        Last.Mate.Moving=Hit.Face;Page=Step::Fixed;UseSocket=true;
    }else{
        const auto& Fixed=Parts[Hit.Piece].Data->Faces[Hit.Face];
        const auto& Own=Last.Data->Faces[Last.Mate.Moving];
        auto& M=Last.Mate;
        M.Fixed=Hit;
        M.Offset[0]=M.Offset[1]=M.Offset[2]=M.Offset[3]=0;M.Flip=false;
        if(Fixed.Cut>=0 && (Own.Width>Fixed.Width+.01 || Own.Height>Fixed.Height+.01) &&
            Own.Width<=Fixed.Height+.01 && Own.Height<=Fixed.Width+.01) M.Offset[3]=90;
        Page=Step::Adjust;Solve();
    }
    ResetView();
}
void Studio::Solve(){
    if(Page!=Step::Adjust) return;
    // Each parent predates its children. Recompute the edited branch in
    // insertion order and check it against the rest of the assembly.
    TBitArray<> Affected(false,Parts.Num());
    for(int I=Current();I<Parts.Num();I++){
        auto& Part=Parts[I];
        const auto& M=Part.Mate;
        if(I!=Current() && !Affected[M.Fixed.Piece]) continue;
        Affected[I]=true;
        const auto& Parent=Parts[M.Fixed.Piece];
        const auto& A=Part.Data->Faces[M.Moving];
        const auto& B=Parent.Data->Faces[M.Fixed.Face];
        const V X=Parent.Dir(B.U),N=Parent.Dir(B.N),Y=N^X;
        const FQuat Source=FRotationMatrix::MakeFromXZ(A.U,A.N).ToQuat();
        const FQuat Destination=FRotationMatrix::MakeFromXZ(X,M.Flip?N:-N).ToQuat();
        Part.Rotation=(FQuat(N,FMath::DegreesToRadians(double(M.Offset[3])))*Destination*Source.Inverse()).GetNormalized();
        Part.Position=Parent.Point(B.O)+X*M.Offset[0]+Y*M.Offset[1]+N*M.Offset[2]-Part.Dir(A.O);
    }
    Clash=false;
    for(int I=Current();I<Parts.Num() && !Clash;I++) if(Affected[I]){
        for(int J=0;J<Parts.Num() && !Clash;J++) if(!Affected[J])
            Clash=Crosses(Parts[I],Parts[J]) || Crosses(Parts[J],Parts[I]);
    }
    Measure(false);
}
void Studio::Turn(V Axis){
    FQuat R(Axis,PI*.5);
    for(auto& Part:Parts){
        Part.Rotation=(R*Part.Rotation).GetNormalized();
        Part.Position=R.RotateVector(Part.Position);
    }
    Desk=false;Measure();
}
bool Studio::Visible(int I)const{
    if(Page==Step::Moving) return I==Current();
    return Page!=Step::Fixed || I<Current();
}
void Studio::ResetView(){
    Pan=V::ZeroVector;Grab={};
    Pitch=Page==Step::Fixed?65.:Page==Step::Moving?22.:29.;
    Yaw=Page==Step::Moving?-32.:-57.;Zoom=1.;
}
void Studio::Camera(){
    if(Grab.Kind!=Drag::None) return;
    Display.Init();
    for(int I=0;I<Parts.Num();I++) if(Visible(I))
        for(V Q:Parts[I].Data->Mesh.Points) Display+=Parts[I].Point(Q);
    auto Look=FRotator(-Pitch,Yaw+180.,0.);
    ViewX=Look.Vector();ViewY=Look.RotateVector(V::RightVector);ViewZ=Look.RotateVector(V::UpVector);
    // Fit the projected vertices, so thin pegs remain easy to select.
    double Distance=0.,Front=0.;
    const V Centre=Display.GetCenter();
    for(int I=0;I<Parts.Num();I++) if(Visible(I)){
        for(V Q:Parts[I].Data->Mesh.Points){
            V D=Parts[I].Point(Q)-Centre;
            const double Span=FMath::Max(FMath::Abs(D|ViewY),1.6056*FMath::Abs(D|ViewZ));
            Distance=FMath::Max(Distance,Span*4.62-(D|ViewX));
            Front=FMath::Max(Front,-(D|ViewX));
        }
    }
    Eye=Centre+Pan-ViewX*FMath::Max(Distance/Zoom,Front+.127*Display.GetSize().GetMax());
}
P2 Studio::Project(V Point)const{
    V D=Point-Eye;
    return Joinery::AssemblyViewport.Mid()+P2(D|ViewY,-(D|ViewZ))*(Joinery::AssemblyViewport.W*.5/
        (FMath::Max(.0001,D|ViewX)*std::tan(16.*PI/180.)));
}
V Studio::RayFor(P2 Screen)const{
    const P2 D=(Screen-Joinery::AssemblyViewport.Mid())*(std::tan(16.*PI/180.)/(Joinery::AssemblyViewport.W*.5));
    return ViewX+ViewY*D.X-ViewZ*D.Y;
}
V Studio::Pivot()const{
    const auto& Part=Parts[Current()];
    return Part.Point(Part.Data->Faces[Part.Mate.Moving].O);
}
V Studio::Along(int Index)const{
    const auto& Sel=Parts[Current()].Mate.Fixed;
    const auto& Base=Parts[Sel.Piece];
    const auto& F=Base.Data->Faces[Sel.Face];
    return Base.Dir(Index==0?F.U:F.Across());
}
bool Studio::Handle(int Index,P2& Root,P2& Tip)const{
    if(Page!=Step::Adjust) return false;
    V Q=Pivot(),Axis=Along(Index);
    Root=Project(Q);
    if(!Joinery::AssemblyViewport.Has(Root)) return false;
    // An axis pointing almost straight at the camera has no useful screen handle.
    if((Axis-RayFor(Root)*(Axis|ViewX)).SizeSquared()<.01) return false;
    Tip=Root+(Project(Q+Axis)-Root).GetSafeNormal()*87.;
    return Joinery::AssemblyViewport.Has(Tip);
}
int Studio::HitAxis(P2 Cursor)const{
    double Best=10.;
    int Result=-1;
    for(int I=0;I<2;I++){
        P2 Root,Tip;
        if(!Handle(I,Root,Tip) || (Cursor-Root).Size()<13.) continue;
        // Include the letter just past the arrowhead in the drag target.
        auto L=(Tip-Root)*(107./87.);
        const double T=FMath::Clamp(((Cursor-Root)|L)/L.SizeSquared(),0.,1.);
        const double Distance=(Cursor-Root-L*T).Size();
        if(Distance<Best){Best=Distance;Result=I;}
    }
    return Result;
}
void Studio::BeginDrag(bool PanOnly,bool Middle){
    Grab={};
    Grab.Cursor=Pointer;Grab.Eye=Eye;Grab.PreviousPan=Pan;Grab.Middle=Middle;
    Time=0.;ClearPrompt=false;
    Grab.Kind=Drag::Pan;
    Grab.Anchor=Display.GetCenter();
    if(PanOnly || Page!=Step::Adjust) return;
    const int Axis=HitAxis(Pointer);
    V Contact=Pivot();
    if(Axis<0 && (Project(Contact)-Pointer).Size()>13.){
        const auto Hit=Trace(Pointer,&Contact);
        if(Hit.Piece!=Current()) return;
    }
    Grab.Kind=Axis==0?Drag::U:Axis==1?Drag::VAxis:Drag::Plane;
    Grab.Anchor=Contact;
    const auto& JointData=Parts[Current()].Mate;
    Grab.Origin={JointData.Offset[0],JointData.Offset[1]};
}
bool Studio::MoveDrag(P2 Cursor){
    if(Grab.Kind==Drag::None) return false;
    const V Delta=RayFor(Cursor)-RayFor(Grab.Cursor);
    const double Depth=(Grab.Anchor-Grab.Eye)|ViewX;
    if(Grab.Kind==Drag::Pan){
        const V NewEye=Grab.Eye-Delta*Depth;
        if(Eye.Equals(NewEye,.00001)) return false;
        Eye=NewEye;Pan=Grab.PreviousPan+(Eye-Grab.Eye);
        return true;
    }
    // Intersect the new mouse ray with the plane through the original grip,
    // parallel to the fixed face. The camera and the grip stay fixed for the
    // entire gesture, including when the bounding box changes.
    const V U=Along(0),Across=Along(1),N=U^Across;
    const V Ray=(Grab.Anchor-Grab.Eye)/Depth;
    const double Facing=Ray|N;
    V Motion;
    if(Grab.Kind==Drag::Plane && FMath::Abs(Facing)>.14){
        const double Slope=(Delta|N)/Facing;
        Motion=(Delta-Ray*Slope)*(Depth/FMath::Max(.25,1.+Slope));
    }else{
        // With the face edge-on only the visible direction can be recovered.
        const V Axis=Grab.Kind==Drag::U?U:Grab.Kind==Drag::VAxis?Across:(N^Ray).GetSafeNormal();
        const V Span=Axis-Ray*(Axis|ViewX);
        const double StepSize=Delta|Span.GetSafeNormal();
        Motion=Axis*(Depth*StepSize/FMath::Max(.1,Span.Size()-StepSize*(Axis|ViewX)));
    }
    auto* Offset=Parts[Current()].Mate.Offset;
    const int X=FMath::Clamp(Grab.Origin.X+FMath::RoundToInt(Motion|U),-9999,9999);
    const int Y=FMath::Clamp(Grab.Origin.Y+FMath::RoundToInt(Motion|Across),-9999,9999);
    if(X==Offset[0] && Y==Offset[1]) return false;
    Offset[0]=X;Offset[1]=Y;Solve();
    return true;
}
Selection Studio::Trace(P2 Screen,V* Contact)const{
    if(!Joinery::AssemblyViewport.Has(Screen)) return {};
    const V Ray=RayFor(Screen);
    double Best=1.e12;
    Selection Result;
    for(int I=0;I<Parts.Num();I++){
        if(!Visible(I)) continue;
        const auto& Part=Parts[I];
        V Start=Part.Rotation.UnrotateVector(Eye-Part.Position);
        V Dir=Part.Rotation.UnrotateVector(Ray);
        for(int J=0;J<Part.Data->Faces.Num();J++){
            const auto& F=Part.Data->Faces[J];
            if((F.N|Dir)>=-.0000001) continue;
            double T=((F.O-Start)|F.N)/(Dir|F.N);
            if(F.Cut>=0){
                if(Page!=Step::Fixed || !UseSocket) continue;
                T+=F.Depth/(Dir|F.N);
                if(T>0. && T<Best && InSocket(F,Start+T*Dir)){Best=T;Result={I,J};}
            }else if(T>0. && T<Best){
                for(int K:F.Tri){
                    if(RayTri(Start,Dir,Part.Data->Mesh.Points.GetData()+K)>0.){Best=T;Result={I,J};break;}
                }
            }
        }
    }
    if(Contact && Result.Valid()) *Contact=Eye+Ray*Best;
    return Result;
}
void Studio::Draw(GroveArt::Geo& Out,bool Preview)const{
    const auto& Box=Preview?Display:Bounds;
    V Centre=Box.GetCenter();
    if(!Preview) Centre.Z=Box.Min.Z;
    const double Scale=Preview?106./Box.GetSize().GetMax():.1;
    for(int I=0;I<Parts.Num();I++){
        if(Preview && !Visible(I)) continue;
        const auto& Part=Parts[I];
        auto& Src=Part.Data->Mesh;
        FLinearColor Tint=I%2?FLinearColor(.84,.63,.49):FLinearColor::White;
        if(Preview && Page==Step::Adjust && I==Current())
            Tint=Clash?FLinearColor(1.,.11,.08):FLinearColor(.56,1.,.92);
        int Base=Out.Points.Num();
        for(int J=0;J<Src.Points.Num();J++){
            Out.Points.Add((Part.Point(Src.Points[J])-Centre)*Scale);
            Out.Normals.Add(Part.Dir(Src.Normals[J]));
            Out.UVs.Add(Src.UVs[J]);Out.Colors.Add(Tint*Src.Colors[J]);
            Out.Tangents.Emplace(Part.Dir(Src.Tangents[J].TangentX),Src.Tangents[J].bFlipTangentY);
            Out.Indices.Add(Base+Src.Indices[J]);
        }
    }
}
}
