// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Origin.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/TextureRenderTarget2D.h"
#include "CanvasItem.h"
#include "Fonts/SlateFontInfo.h"
#include "CompGeom/PolygonTriangulation.h"


class FOriginPanel final {
    using P=FVector2D;
    using Color=FLinearColor;
    using Area=Joinery::Area;
    AOriginHUD& Hud;
    UCanvas* Canvas;
    P Mouse;
    double S;
    P Shift;
    P XY(P Q)const{return Shift+Q*S;}
    static Color RGB(uint32 N){return Color::FromSRGBColor(FColor(uint8(N>>16),uint8(N>>8),uint8(N)));}
    Color Ink=RGB(0x10202b),Panel=RGB(0x192e3a),Edge=RGB(0x35505e),Soft=RGB(0x96b4be),
        White=RGB(0xf2f6ee),Amber=RGB(0xffbf65),AmberInk=RGB(0x281a09),Mint=RGB(0x61d9c2),
        Blueprint=RGB(0x0e2434),Selected=RGB(0x264b52),Hover=RGB(0x2c4553);
    void Fill(Area A,Color C){
        Hud.DrawRect(C,Shift.X+A.X*S,Shift.Y+A.Y*S,A.W*S,A.H*S);
    }
    void Line(P A,P B,Color C,double Width=1.){
        A=XY(A);B=XY(B);
        Hud.DrawLine(A.X,A.Y,B.X,B.Y,C,FMath::Max(1.,Width*S));
    }
    void Border(Area A,Color C,double W=1.){
        P L(A.X,A.Y),R(A.X+A.W,A.Y+A.H);
        Line(L,{R.X,L.Y},C,W);Line(L,{L.X,R.Y},C,W);
        Line(R,{R.X,L.Y},C,W);Line(R,{L.X,R.Y},C,W);
    }
    struct LabelItem final:FCanvasTextItem {using FCanvasTextItem::FCanvasTextItem;using FCanvasTextItem::GetTextSize;};
    void Print(FString Msg,double X,double Y,double Height,Color C,double Anchor=0.,double Max=1440.){
        if(Msg.IsEmpty()) return;
        FSlateFontInfo Font=GEngine->GetMediumFont()->GetLegacySlateFontInfo();
        Font.Size=FMath::Max(8,int(FMath::RoundToInt(S*Height*.75)));
        LabelItem Label(P::ZeroVector,FText::FromString(Msg),Font,C);
        auto Extent=Label.GetTextSize(1.f);
        if(Extent.X>Max*S){
            Label.Scale=P(1.,1.)*(Max*S/Extent.X);
            Extent=Label.GetTextSize(1.f);
        }
        Label.Position=P(FMath::RoundToDouble(Shift.X+X*S-Anchor*Extent.X),FMath::RoundToDouble(Shift.Y+Y*S-.5*Extent.Y));
        Canvas->DrawItem(Label);
    }
    void Button(Area A,FString Text,bool Lit=false,bool Primary=false){
        const bool Hot=A.Has(Mouse);
        Color Face=Primary?(Hot?RGB(0xffce88):Amber):Lit?Selected:Hot?Hover:Panel;
        Color TextInk=Primary?AmberInk:Lit?Mint:White;
        Fill(A,Face); Border(A,Primary?Amber:(Lit || Hot)?Mint:Edge,Lit?1.8:1.);
        Print(Text,A.X+A.W*.5,A.Y+A.H*.5,Primary?21:18,TextInk,.5,A.W-10);
    }
    FCanvasUVTri Triangle(P A,P B,P E,Color C){
        FCanvasUVTri T;
        T.V0_Pos=XY(A);T.V1_Pos=XY(B);T.V2_Pos=XY(E);
        T.V0_UV=T.V1_UV=T.V2_UV=P::ZeroVector;
        T.V0_Color=T.V1_Color=T.V2_Color=C;
        return T;
    }
    void Poly(const TArray<P>& Path,Color Tint,Color Stroke,bool Solid,double W=2.){
        if(Path.Num()<2) return;
        if(Solid && Path.Num()>2){
            TArray<UE::Geometry::FIndex3i> Indices;
            PolygonTriangulation::TriangulateSimplePolygon<double>(Path,Indices);
            TArray<FCanvasUVTri> Faces;
            for(auto I:Indices) Faces.Add(Triangle(Path[I.A],Path[I.B],Path[I.C],Tint));
            Canvas->K2_DrawTriangle(nullptr,MoveTemp(Faces));
        }
        for(int I=0;I<Path.Num();I++) Line(Path[I],Path[(I+1)%Path.Num()],Stroke,W);
    }
    void Ring(P Centre,double Radius,Color C){
        P L=Centre+P(Radius,0);
        for(int I=1;I<=28;I++){
            P R=Centre+P(cos(I*PI/14.),sin(I*PI/14.))*Radius;
            Line(L,R,C,1.65);L=R;
        }
    }

    void Arrow(){
        Poly({Mouse,Mouse+P(3,22),Mouse+P(8,15),Mouse+P(18,15)},White,Ink,true,1.3);
    }
public:
    FOriginPanel(AOriginHUD& Owner,UCanvas* Screen,P Point):Hud(Owner),Canvas(Screen),Mouse(Point),
        S(FMath::Min(Screen->SizeX/1440.,Screen->SizeY/810.)),
        Shift((Screen->SizeX-1440*S)*.5,(Screen->SizeY-810*S)*.5){}
    void OptionsView(const FOriginOptions& V);
    void MenuView(const FOriginMenu& V);
    void DraftView(AOriginWalker& Walker);
    void Ribbon(const Joinery::Draft& D);
    void Mark(Joinery::Cmd What,P Centre,bool Active,double Scale=1.);
    void Manager(const Joinery::Draft& D);
    void Direction(const Joinery::Draft& D);
    void ConfirmCorner();
    void DrawingAxes(P At,const Joinery::Draft& D,bool Flat);
    void DraftCard(const Joinery::Draft& D);
    void PlaneStage(const Joinery::Draft& D);
    void DrawGrid(const Joinery::Draft& D);
    void PositionPanel(AOriginWalker& Walker);
    void ModelPanel(AOriginWalker& Walker);
    void StockSection(const Joinery::Draft& D);
    void StudioHome(AOriginWalker& Walker);
    void DrawCapture(AOriginWalker& Walker);
    void PackView(AOriginWalker& Walker);
    void CargoView(AOriginWalker& Walker);
    void WorkshopView(AOriginWalker& Walker);
    void MotorView(AOriginWalker& Walker);
    void AssemblyView(AOriginWalker& Walker);
};
