// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace Grove {
// All sketch dimensions are in millimetres. Contours have one outer loop and
// zero or more disjoint pockets. A depth of zero cuts all the way through.
struct StockSize {
    int Length=800,Width=200,Depth=40;
    bool Round=false;
    static StockSize FromLog(double LengthCm,double EndRadiusCm){
        const int Diameter=int(std::floor(EndRadiusCm*20.+1.e-6));
        return {int(std::floor(LengthCm*10.+1.e-5)),Diameter,Diameter,true};
    }
};
struct Dot2 {int X=0,Y=0;bool operator==(const Dot2&)const=default;};
struct Shape {
    enum Type {Rectangle,Polygon,Round};
    Type Kind=Rectangle;
    int X=0,Y=0,W=0,H=0,Depth=0;
    std::vector<Dot2> Path;
    // 0..5 are cap and principal sides. 6+i addresses an outline edge
    // by its start vertex, even on an internal corner or a sloping wall.
    int Side=0;
    bool operator==(const Shape&)const=default;
    bool Empty()const{return W<1 || H<1;}
    static Shape Rect(int X,int Y,int W,int H){
        return {Rectangle,X,Y,W,H,0,{}};
    }
    static Shape Outline(std::vector<Dot2> P){
        Shape F;
        F.Kind=Polygon;
        if(P.size()<3) return F;
        int L=P.front().X,T=P.front().Y,R=L,B=T;
        for(auto V:P){L=std::min(L,V.X);T=std::min(T,V.Y);R=std::max(R,V.X);B=std::max(B,V.Y);}
        F.X=L;F.Y=T;F.W=R-L;F.H=B-T;F.Path=std::move(P);
        return F;
    }
    std::vector<Dot2> Points()const{
        if(Kind==Polygon) return Path;
        if(Kind==Rectangle) return {{X,Y},{X+W,Y},{X+W,Y+H},{X,Y+H}};
        std::vector<Dot2> P;
        const int Sides=std::clamp((W/4)*4,12,64);
        for(int I=0;I<Sides;I++){
            double A=6.283185307179586*I/Sides;
            Dot2 D{X+int(std::lround((1.+std::cos(A))*W*.5)),Y+int(std::lround((1.+std::sin(A))*H*.5))};
            if(P.empty() || D!=P.back()) P.push_back(D);
        }
        return P;
    }
    void Move(int DX,int DY){
        X+=DX; Y+=DY;
        for(auto& P:Path){P.X+=DX;P.Y+=DY;}
    }
    void Resize(int L,int B){
        if(W<=0 || H<=0) return;
        for(auto& P:Path){
            P.X=X+int(std::lround(double(P.X-X)*L/W));
            P.Y=Y+int(std::lround(double(P.Y-Y)*B/H));
        }
        W=L;H=B;
    }
    static int Cross(Dot2 A,Dot2 B,Dot2 P){
        return (B.X-A.X)*(P.Y-A.Y)-(B.Y-A.Y)*(P.X-A.X);
    }
    static bool On(Dot2 A,Dot2 B,Dot2 P){
        return Cross(A,B,P)==0 && P.X>=std::min(A.X,B.X) && P.X<=std::max(A.X,B.X)
            && P.Y>=std::min(A.Y,B.Y) && P.Y<=std::max(A.Y,B.Y);
    }
    static bool Meets(Dot2 A,Dot2 B,Dot2 C,Dot2 D){
        if(On(A,B,C) || On(A,B,D) || On(C,D,A) || On(C,D,B)) return true;
        auto Opposite=[](int U,int V){return (U<0 && V>0) || (V<0 && U>0);};
        return Opposite(Cross(A,B,C),Cross(A,B,D)) && Opposite(Cross(C,D,A),Cross(C,D,B));
    }
    static bool Inside(const std::vector<Dot2>& P,Dot2 D){
        bool In=false;
        for(size_t I=0,J=P.size()-1;I<P.size();J=I++){
            Dot2 A=P[J],B=P[I];
            if(On(A,B,D)) return false;
            if((A.Y>D.Y)!=(B.Y>D.Y) && (Cross(A,B,D)>0)==(B.Y>A.Y)) In=!In;
        }
        return In;
    }
    static bool Touch(const std::vector<Dot2>& A,const std::vector<Dot2>& B){
        for(size_t I=0;I<A.size();I++) for(size_t J=0;J<B.size();J++)
            if(Meets(A[I],A[(I+1)%A.size()],B[J],B[(J+1)%B.size()])) return true;
        return false;
    }
    bool Valid()const{
        if(X<0 || Y<0 || X>2000 || Y>2000 || W<4 || H<4 || W>2000 || H>2000) return false;
        if(Kind==Round) return W==H && W>=8 && Path.empty();
        if(Kind==Rectangle) return Path.empty();
        size_t N=Path.size();
        if(Kind!=Polygon || N<3 || N>48) return false;
        for(auto P:Path) if(P.X<X || P.X>X+W || P.Y<Y || P.Y>Y+H) return false;
        auto Bounds=Outline(Path);
        Bounds.Side=Side;Bounds.Depth=Depth;
        if(Bounds!=*this) return false;
        for(size_t I=0;I<N;I++){
            Dot2 A=Path[I],B=Path[(I+1)%N];
            if(Cross(A,B,Path[(I+2)%N])==0) return false;
            for(size_t J=I+2;J<N;J++)
                if((J+1)%N!=I && Meets(A,B,Path[J],Path[(J+1)%N])) return false;
        }
        return true;
    }
};
enum class WoodTool {None,Axe,Knife,Mill};
struct WoodPlan {
    Shape Base;
    int Thickness=30;
    std::vector<Shape> Cuts;
    int Basis=0; // 0 XY, 1 XZ, 2 YZ
    static constexpr int MaxThickness=150;
    bool EdgeFace(int Side)const{
        return Side>=6 && Base.Kind==Shape::Polygon && Side-6<int(Base.Path.size());
    }
    Dot2 FaceSize(int Side)const{
        if(EdgeFace(Side)){
            auto A=Base.Path[Side-6],B=Base.Path[(Side-5)%Base.Path.size()];
            return {int(std::hypot(B.X-A.X,B.Y-A.Y)),Thickness};
        }
        return Side<2?Dot2{Base.W,Base.H}:Dot2{Side<4?Base.W:Base.H,Thickness};
    }
    int FaceDepth(int Side)const{
        if(EdgeFace(Side)){
            auto A=Base.Path[Side-6],B=Base.Path[(Side-5)%Base.Path.size()];
            int Limit=0;
            for(auto Point:Base.Path) Limit=std::max(Limit,std::abs(Shape::Cross(A,B,Point)));
            return int(std::ceil(Limit/std::hypot(B.X-A.X,B.Y-A.Y)));
        }
        return Side<2?Thickness:Side<4?Base.H:Base.W;
    }
    WoodTool Required()const{
        if(Cuts.size()>4 || Thickness<6 || Base.W<6 || Base.H<6) return WoodTool::Mill;
        for(const auto& C:Cuts){
            if(C.Side>=2 || C.Side!=Cuts.front().Side || C.W<6 || C.H<6) return WoodTool::Mill;
        }
        if(!Cuts.empty() || Base.Kind==Shape::Round || Base.Path.size()>6 ||
           Thickness<12 || Base.W<12 || Base.H<12) return WoodTool::Knife;
        return WoodTool::Axe;
    }
    void Move(int DX,int DY){
        Base.Move(DX,DY);
        for(auto& C:Cuts) if(C.Side<2) C.Move(DX,DY);
    }
    // Coordinates on a lateral face are measured along its edge and from
    // the top down. A sketch needs a flat support at its whole opening.
    bool Supports(const Shape& C)const{
        if(C.Side<2) return true;
        if(Base.Kind==Shape::Round) return false;
        auto Size=FaceSize(C.Side);
        if(C.X<=0 || C.Y<=0 || C.X+C.W>=Size.X || C.Y+C.H>=Size.Y) return false;
        if(Base.Kind==Shape::Rectangle || EdgeFace(C.Side)) return true;
        for(size_t I=0;I<Base.Path.size();I++){
            auto A=Base.Path[I],B=Base.Path[(I+1)%Base.Path.size()];
            if(C.Side<4){
                if(A.Y!=B.Y || A.Y!=Base.Y+(C.Side==3?Base.H:0)) continue;
                if(std::min(A.X,B.X)<Base.X+C.X && std::max(A.X,B.X)>Base.X+C.X+C.W) return true;
            }else{
                if(A.X!=B.X || A.X!=Base.X+(C.Side==5?Base.W:0)) continue;
                if(std::min(A.Y,B.Y)<Base.Y+C.X && std::max(A.Y,B.Y)>Base.Y+C.X+C.W) return true;
            }
        }
        return false;
    }
    bool operator==(const WoodPlan&)const=default;
    void Centre(StockSize Size){
        int DX=(Size.Length-Base.W)/2-Base.X,DY=(Size.Width-Base.H)/2-Base.Y;
        Move(DX,DY);
    }
    bool Fits(StockSize S)const{
        return Base.W<=S.Length && Base.H<=S.Width && Thickness<=S.Depth;
    }
    bool Valid(StockSize S)const{
        if(Basis<0 || Basis>2 || !Base.Valid() || Base.Depth || Base.Side || !Fits(S) || Base.X+Base.W>S.Length || Base.Y+Base.H>S.Width ||
           Thickness<2 || Thickness>MaxThickness || Cuts.size()>12) return false;
        const auto Outer=Base.Points();
        for(size_t I=0;I<Cuts.size();I++){
            const Shape& C=Cuts[I];
            if(C.Side<0 || (C.Side>5 && !EdgeFace(C.Side)) || !C.Valid() || C.Depth<0 || C.Depth>=FaceDepth(C.Side) || !Supports(C)) return false;
            const auto A=C.Points();
            if(C.Side<2 && (!Shape::Inside(Outer,A[0]) || Shape::Touch(Outer,A))) return false;
            for(size_t J=0;J<I;J++){
                if(C.Side!=Cuts[J].Side){
                    if(C.Side>5 || (C.Side/2)!=(Cuts[J].Side/2)) continue;
                    if(C.Depth && Cuts[J].Depth && C.Depth+Cuts[J].Depth<FaceDepth(C.Side)) continue;
                }
                const auto B=Cuts[J].Points();
                if(Shape::Inside(B,A[0]) || Shape::Inside(A,B[0]) || Shape::Touch(A,B)) return false;
            }
        }
        return true;
    }
};
// Top is the distance from the top tangent of the stock, in millimetres.
// Coordinates stay in the original blank even when a cut exposes two faces.
struct Slice : Shape {
    int Top=0;
    bool InLayer(int Level,int T)const{return Top<Level+T && Level<Top+Depth;}
};
struct WoodObject {
    StockSize Size;
    WoodPlan Plan;
    std::vector<Slice> Pockets{};
    double Moisture=35.; // Log only. Stored under cover while in inventory.
    static long long AreaTwice(const Shape& S){
        auto P=S.Points();
        long long Sum=0;
        for(size_t J=0;J<P.size();J++){
            auto A=P[J],B=P[(J+1)%P.size()];
            Sum+=A.X*B.Y-A.Y*B.X;
        }
        return std::abs(Sum);
    }
    long long VolumeTwice()const{
        long long V=Size.Round?std::llround(1.5707963267948966*Size.Width*Size.Width*Size.Length):
            2LL*Size.Length*Size.Width*Size.Depth;
        for(const auto& S:Pockets) V-=AreaTwice(S)*S.Depth;
        return V;
    }
    int EdgeAt(int Start,int End)const{
        if(!Size.Round) return 0;
        // At the outermost of the two edges calculate the inscribed chord.
        const double R=.5*Size.Width,D=std::max(std::abs(R-Start),std::abs(R-End));
        return int(std::ceil(R-std::sqrt(std::max(0.,R*R-D*D))-1.e-8));
    }
    static bool Overlap(const Shape& A,const Shape& B){
        if(A.X>=B.X+B.W || B.X>=A.X+A.W || A.Y>=B.Y+B.H || B.Y>=A.Y+A.H) return false;
        const auto U=A.Points(),V=B.Points();
        return Shape::Touch(U,V) || Shape::Inside(U,V.front()) || Shape::Inside(V,U.front());
    }
    int Available(const Shape& S,int Top)const{
        const int Edge=EdgeAt(S.Y,S.Y+S.H);
        if(Top<Edge) return -1;
        int End=Size.Depth-Edge;
        for(const auto& C:Pockets){
            if(C.Top+C.Depth<=Top || C.Top>=End || !Overlap(S,C)) continue;
            if(C.Top<=Top) return 0;
            End=C.Top;
        }
        return std::max(0,End-Top);
    }
    int Middle(int T)const{return Size.Round?(Size.Depth-T)/2:0;}
    // Try a free middle plane, then work outwards to a face of a previous cut.
    int Suggest(const Shape& S,int T)const{
        int Best=Middle(T);
        if(Available(S,Best)>=T) return Best;
        int Distance=Size.Depth+1;
        for(auto& C:Pockets) for(int Candidate:{C.Top-T,C.Top+C.Depth}){
            int Delta=std::abs(Candidate-Middle(T));
            if(Delta<Distance && Available(S,Candidate)>=T){Distance=Delta;Best=Candidate;}
        }
        return Best;
    }
    bool Extract(const WoodPlan& P,int Top=-1){
        if(!P.Valid(Size)) return false;
        if(Top==-1) Top=Suggest(P.Base,P.Thickness);
        if(Available(P.Base,Top)<P.Thickness) return false;
        Slice Cut{P.Base,Top};Cut.Depth=P.Thickness;
        Pockets.push_back(std::move(Cut));
        return true;
    }
};
}
