// SPDX-License-Identifier: MPL-2.0
#include "../Source/Origin/Ground.h"
#include "../Source/Origin/Chop.h"
#include "../Source/Origin/ClayField.h"
#include "../Source/Origin/Furniture.h"
#include "../Source/Origin/Fracture.h"
#include "../Source/Origin/LandGrid.h"
#include "../Source/Origin/Cargo.h"
#include "../Source/Origin/Workshop.h"
#include <cassert>
using namespace Grove;
int main(){
    {
        using Status=Freight::Result;
        Inventory p;
        Freight box;
        assert(!box.Kit(p) && !box.Wheels);
        assert(box.FromHand(p,true)==Status::Excluded && p.Left==Hatchet);
        p.Bag[Crate]=1; p.Bag[Brick]=32;
        assert(box.FromBag(p,Crate)==Status::Excluded && p.Bag[Crate]==1);
        assert(box.ToBag(p,0)==Status::Missing);
        for(int i=0;i<Freight::Slots;i++) assert(box.FromBag(p,Brick)==Status::Ok);
        assert(box.FromBag(p,Brick)==Status::Full && p.Bag[Brick]==8 && !box.CanMove());
        p.Bag[Slat]=Freight::WheelCost;
        assert(box.Kit(p) && box.CanMove() && p.Bag[Slat]==0 && !box.CanRecover(p));
        assert(box.Kit(p) && !box.CanMove() && p.Bag[Slat]==Freight::WheelCost);
        while(box.Count()) assert(box.ToBag(p,0)==Status::Ok);
        assert(box.CanRecover(p) && p.Bag[Brick]==32 && box.ToBag(p,0)==Status::Missing);
        WoodObject huge{StockSize::FromLog(178.,38.),{}};
        p.Store(Log,huge);
        assert(box.FromBag(p,Log,0)==Status::Heavy && p.Bag[Log]==1);
        assert(p.Equip(Log,p.Right));
        assert(box.FromHand(p,false)==Status::Heavy && p.Right==Log && p.HandWood[1].Size.Width==760);
        p.Stow(p.Right);
        WoodObject piece{StockSize::FromLog(85.,10.),{}};
        piece.Moisture=21.25;p.Store(Log,piece);
        piece.Moisture=61.5;p.Store(Log,piece);
        assert(box.FromBag(p,Log,1)==Status::Ok && p.Lumber[Log][1].Moisture==61.5);
        assert(box.CanMove() && box.Valid() && !box.CanRecover(p) && box.Goods[0].Data.Moisture==21.25);
        assert(box.ToBag(p,0)==Status::Ok && p.Lumber[Log].back().Moisture==21.25);
        assert(box.FromBag(p,Log,99)==Status::Missing && p.Bag[Log]==3);
        assert(box.FromBag(p,Brick)==Status::Ok);
        p.Bag[Brick]=1000000;
        assert(box.ToBag(p,0)==Status::Limit && box.Count()==1 && box.Valid());
    }
    Terrain t;
    auto empty=[](double,double){return false;};
    {
        Terrain bank;
        bank.Set(Terrain::Index(200),Terrain::Index(0),42.);
        bank.Set(Terrain::Index(204),Terrain::Index(0),-24.);
        bank.Fall(1,0,706,32,6);
        assert(bank.Height(200,0)>32. && bank.Height(200,0)<40. && bank.Height(204,0)==-24.);
    }
    t.Fall(1,0,706,32,6);
    double x=t.Height(200,0),far=t.Height(410,0);
    assert(x < far && far<0 && t.Height(200,80)==0);
    t.Dirty.fill(false);
    assert(!t.Level(200,0,false,true,[](double,double){return true;}));
    assert(t.Height(200,0)==x);
    assert(t.Level(200,0,false,false,empty) && t.Height(200,0)==x);
    assert(t.Level(200,0,false,true,empty) && t.Height(200,0)>x && t.Height(200,0)<0);
    assert(t.Dirty[3*8+4] && t.Dirty[4*8+5] && !t.Dirty[0]);
    t.Level(200,0,true,true,empty);
    assert(t.Height(200,0)==0 && t.Height(410,0)==far);
    t.Fall(0,-1,706,32,6);
    assert(t.Height(200,0)==0 && t.Height(410,0)==far && t.Height(0,-185)<-5);
    const int cx=Terrain::BankX,cy=Terrain::BankY;
    assert(!t.Dig(0,0,true,empty) && !t.Dig(cx,cy,true,[](double,double){return true;}));
    t.Dirty.fill(false);
    assert(t.Dig(cx,cy,false,empty) && t.Height(cx,cy)==0);
    assert(std::none_of(t.Dirty.begin(),t.Dirty.end(),[](bool b){return b;}));
    int scoops=0;
    while(t.Dig(cx,cy,true,empty)) assert(++scoops<24);
    assert(scoops>=7 && t.Height(cx,cy)<-20 && t.Height(cx-36,cy)==0);
    double volume=0;
    for(float removed:t.Removed) volume+=removed*Terrain::Spacing*Terrain::Spacing;
    assert(std::abs(volume-2800.*scoops)<.1);
    for(int i=0;i<9;i++) t.Level(cx,cy,true,true,empty);
    assert(t.Height(cx,cy)==0 && !t.Dig(cx,cy,true,empty) && t.Dig(cx-50,cy,true,empty));
    // The last remnants at a seam edge cannot pay for a whole portion.
    auto bound=[](double xPos,double yPos){
        return xPos<Terrain::BankX+47 || xPos>Terrain::BankX+55 || std::abs(yPos-Terrain::BankY)>5;
    };
    auto oldZ=t.Z,oldRemoved=t.Removed;
    assert(!t.Dig(cx+50,cy,false,bound) && !t.Dig(cx+50,cy,true,bound));
    assert(t.Z==oldZ && t.Removed==oldRemoved);
    assert(t.Dig(cx+50,cy,false,empty));
    assert(t.Z==oldZ && t.Removed==oldRemoved);
    Effort e;
    for(int i=0;i<10;i++) assert(e.Spend(i%2));
    assert(!e.Spend(0) && e.Energy==0 && e.Grime[0]==1 && e.Grime[1]==1);
    e.Rest(1); assert(!e.Ready()); e.Rest(2); assert(e.Ready() && e.Grime[1]==1);
    e.Rest(60); assert(e.Energy==e.Capacity);
    Chop c;
    assert(c.Strike(-42,0,120,-15,0,0)<0 && c.Strike(-42,0,164,30,0,0)<0);
    assert(c.Strike(-42,0,120,20,0,0)==.5 && c.Cuts==1);
    assert(c.Strike(-23,0,120,4,0,0)<0 && c.Cuts==1);
    // Only a finished top can serve as a station. One installation pays for one part.
    Workbench bench;
    Inventory wood;
    assert(!bench.Started() && !bench.Ready() && !bench.Fit(wood));
    wood.Bag[Log]=1;
    wood.Stow(wood.Left);
    assert(!bench.Fit(wood) && wood.Bag[Log]==1);
    assert(wood.Equip(Hatchet,wood.Left));
    assert(wood.Equip(Shovel,wood.Right) && !bench.Fit(wood));
    assert(wood.Stow(wood.Right) && bench.Fit(wood));
    assert(bench.Started() && !bench.Ready() && !wood.Bag[Log] && !bench.Fit(wood));
    wood.Right=Log; wood.Bag[Log]=1;
    assert(bench.Fit(wood) && bench.Ready() && wood.Right==Empty && wood.Left==Hatchet);
    assert(!bench.Fit(wood) && wood.Bag[Log]==1);
    bench={};
    assert(!bench.Started() && !bench.Ready());
    // A recessed L-shaped outline and a through hole are real model features.
    WoodPlan profile{Shape::Outline({{10,10},{500,10},{500,130},{230,130},{230,270},{10,270}}),40,{}};
    Shape hole=Shape::Rect(65,40,70,70);
    hole.Kind=Shape::Round;
    Shape groove=Shape::Rect(280,40,145,60);
    groove.Depth=15;
    profile.Cuts={hole,groove};
    StockSize raw=StockSize::FromLog(88.25,20.);
    assert(raw.Length==882 && raw.Width==400 && raw.Depth==400 && raw.Round && profile.Valid(raw));
    assert(!profile.Valid({882,200,100}) && !profile.Valid({882,300,39}));
    auto damaged=profile;
    damaged.Cuts[1].Depth=40;
    assert(!damaged.Valid(raw));
    damaged=profile;
    damaged.Cuts[1].Y+=100; // outside the concave edge
    assert(!damaged.Valid(raw));
    damaged=profile;
    damaged.Cuts[1].X=85;
    assert(!damaged.Valid(raw));
    assert(!Shape::Outline({{0,0},{10,10},{0,10},{10,0}}).Valid());
    Inventory sawyer;
    sawyer.Bag[Carver]=1;
    sawyer.Right=Log; sawyer.InHand(sawyer.Right).Size=raw;
    assert(sawyer.Stow(sawyer.Right) && sawyer.Place() && sawyer.ReturnOne());
    assert(sawyer.Equip(Log,sawyer.Right) && sawyer.InHand(sawyer.Right).Size.Width==400);
    assert(!sawyer.Cut(sawyer.Right,damaged) && sawyer.Right==Log);
    assert(sawyer.Cut(sawyer.Right,profile) && sawyer.Right==Part && !sawyer.Cut(sawyer.Right,profile));
    assert(sawyer.Place() && sawyer.Table[0]==Part && !sawyer.Place() && sawyer.ReturnOne());
    assert(sawyer.Equip(Part,sawyer.Right) && sawyer.InHand(sawyer.Right).Plan==profile);
    profile.Centre(raw);
    assert(profile.Valid(raw) && profile.Cuts[0].X-profile.Base.X==55);
    assert(profile.Cuts[0].W==70 && profile.Cuts[1].Depth==15);
    // Millimetre-exact sandwich cuts. Leave both ends, the curved sides,
    // and the wood on both faces, rejecting a one-millimetre intrusion.
    {
        WoodObject blank{StockSize::FromLog(50,15),{}};
        const auto original=blank.VolumeTwice();
        const WoodPlan mid{Shape::Rect(100,15,300,270),100,{}};
        const WoodPlan extra{Shape::Rect(100,65,300,170),65,{}};
        assert(blank.Extract(mid) && blank.Pockets.back().Top==100);
        assert(blank.VolumeTwice()==original-2LL*300*270*100);
        assert(!blank.Extract(mid,100) && !blank.Extract(extra,36) && !blank.Extract(extra,199));
        assert(blank.Suggest(extra.Base,65)==35);
        assert(!blank.Extract(extra,20)); // board corners breach the cylinder
        assert(blank.Extract(extra,35) && blank.Suggest(extra.Base,65)==200);
        assert(blank.Extract(extra,200));
        assert(blank.VolumeTwice()==original-2LL*300*(270*100+2*170*65));
        WoodPlan endPiece{Shape::Rect(0,100,100,100),30,{}};
        assert(blank.Extract(endPiece,135));
        endPiece.Base.X=400;
        assert(blank.Extract(endPiece,135));
        assert(!blank.Extract(endPiece,135) && blank.Pockets.size()==5);
        Inventory cut;
        cut.Right=Log;
        cut.InHand(cut.Right).Size={500,300,300,true};
        WoodPlan first{Shape::Rect(100,100,300,100),30,{}};
        assert(cut.Cut(cut.Right,first,135) && cut.Bag[Offcut]==1);
        auto old=GroupPack(cut);
        assert(cut.Stow(cut.Right) && EquipPile(cut,old.front(),cut.Right));
        assert(!cut.Cut(cut.Right,first,135) && cut.Right==Offcut && !cut.Bag[Offcut]);
        assert(cut.Cut(cut.Right,first,105) && cut.Stow(cut.Right));
        assert(cut.Bag[Offcut]==1 && cut.Bag[Part]==2 && cut.Lumber[Offcut][0].Pockets.size()==2);
        assert(!EquipPile(cut,old.front(),cut.Right)); // same size, different voids
        Inventory sheet;
        sheet.Right=Plank;
        sheet.InHand(sheet.Right).Size={500,100,30};
        assert(sheet.Cut(sheet.Right,{Shape::Rect(0,0,500,100),30,{}},0) && !sheet.Bag[Offcut]);
    }
    {
        WoodPlan leg{Shape::Rect(10,40,720,60),60,{}};
        WoodPlan top{Shape::Rect(25,50,800,300),45,{}};
        WoodPlan moved=leg; moved.Base.Move(40,0);
        assert(GeometryKey(leg)==GeometryKey(moved) && GeometryKey(leg)==GeometryKey(TurnPart(leg)));
        WoodPlan perforated=leg;perforated.Cuts={Shape::Rect(18,50,15,15)};
        assert(GeometryKey(perforated)!=GeometryKey(leg));
        auto reversed=profile;std::reverse(reversed.Cuts.begin(),reversed.Cuts.end());
        assert(GeometryKey(profile)==GeometryKey(TurnPart(reversed)));
        Inventory parts;
        for(auto& p:{leg,leg,moved,TurnPart(leg),top,perforated}) parts.Store(Part,WoodObject{{900,420,100},p});
        auto piles=GroupPack(parts);
        assert(piles[0].Count==4 && piles[1].Count==1 && piles[2].Count==1);
        MortiseSet kit;
        Workbench desk;
        assert(kit.Prepare(&piles[1],&piles[0])==FitIssue::Ok);
        assert(kit.Top.Cuts.size()==4 && kit.Leg.Base.W==675 && kit.PinX==30 && kit.PinY==30);
        assert(kit.Prepare(&piles[1],&piles[2])==FitIssue::NeedFour && !kit.Commit(parts,desk));
        assert(kit.Prepare(&piles[1],&piles[0])==FitIssue::Ok);
        assert(EquipPile(parts,piles[0],parts.Right));
        assert(!kit.Commit(parts,desk) && parts.Bag[Part]==5 && !desk.Started());
        assert(parts.Stow(parts.Right) && kit.Commit(parts,desk) && desk.Ready());
        assert(!kit.Commit(parts,desk) && parts.Bag[Part]==1 && parts.Lumber[Part][0].Plan==perforated);
    }
    {
        // Follow the quick start exactly, including automatic face choice.
        Inventory single;
        single.Right=Log;
        single.InHand(single.Right).Size=StockSize::FromLog(80,17.5);
        WoodPlan tableTop{Shape::Rect(0,25,800,300),45,{}};
        WoodPlan foot{Shape::Rect(40,145,720,60),60,{}};
        assert(single.Cut(single.Right,tableTop,-1,true));
        for(int n=0;n<4;n++) assert(single.Cut(single.Right,foot,-1,true));
        assert(single.Right==Offcut && single.InHand(single.Right).Pockets.size()==5);
        auto restVolume=single.InHand(single.Right).VolumeTwice();
        assert(!single.Cut(single.Right,foot,-1,true));
        assert(single.InHand(single.Right).VolumeTwice()==restVolume && single.Bag[Part]==5);
        auto groups=GroupPack(single);
        MortiseSet joints;
        Workbench custom;
        assert(joints.Prepare(&groups[0],&groups[1])==FitIssue::Ok);
        assert(joints.Commit(single,custom) && custom.Ready() && !single.Bag[Part]);
        assert(single.Right==Offcut && single.InHand(single.Right).VolumeTwice()==restVolume);
    }
    // A seam can move around a pocket, but must never erase it or invent stock.
    {
        WoodPlan plank{Shape::Rect(30,20,600,140),35,{}};
        auto mortise=Shape::Rect(47,40,30,42);
        mortise.Depth=19;plank.Cuts.push_back(mortise);
        for(int spin=0;spin<4;spin++){
            std::array<WoodPlan,2> pieces;
            assert(Fracture::Divide(plank,.61,pieces));
            assert(pieces[0].Cuts.size()+pieces[1].Cuts.size()==1);
            assert(WoodObject::AreaTwice(pieces[0].Base)+WoodObject::AreaTwice(pieces[1].Base)==2*600*140);
            assert(pieces[0].Base.Kind==Shape::Polygon && pieces[1].Base.Kind==Shape::Polygon);
            for(auto& p:pieces){
                assert(p.Thickness==35 && p.Valid({p.Base.W,p.Base.H,p.Thickness}));
                if(!p.Cuts.empty()) assert(p.Cuts[0].Depth==19 && p.Cuts[0].W*p.Cuts[0].H==30*42);
            }
            plank=TurnPart(plank);
        }
        std::array<WoodPlan,2> pieces;
        plank.Cuts={Shape::Rect(1,1,598,138)};
        assert(plank.Valid({600,140,35}) && !Fracture::Divide(plank,.5,pieces));
        WoodPlan post{Shape::Rect(30,20,20,20),120,{}};
        auto bore=Shape::Rect(34,24,8,8);bore.Depth=15;
        post.Cuts.push_back(bore);
        assert(Fracture::Divide(post,.4,pieces) && pieces[0].Thickness==48 && pieces[1].Thickness==72);
        assert(pieces[0].Cuts.empty() && pieces[1].Cuts.size()==1 && pieces[1].Cuts[0].Depth==15);
        auto slow=Fracture::Tear(720,120,30,340,1.1);
        auto fast=Fracture::Tear(720,120,30,340,5.);
        assert(slow.Count==18 && fast.Seconds<slow.Seconds && slow.Offset!=fast.Offset);
        double prev=0.;
        for(int i=0;i<slow.Count;i++){
            const int k=slow.Order[i];
            assert(k>=0 && k<slow.Count && slow.FailedAt[k]>prev);
            prev=slow.FailedAt[k];
        }
        for(int len:{57,182,800,1763}) for(int wide:{13,30,41,110,370}) if(wide<len){
            WoodPlan specimen{Shape::Rect(0,0,len,wide),21,{}};
            for(double where:{.2,.4,.5,.8}){
                assert(Fracture::Divide(specimen,where,pieces,1.3));
                assert(pieces[0].Base.Path.size()>=6 && pieces[0].Base.Path.size()<=48);
                assert(WoodObject::AreaTwice(pieces[0].Base)+WoodObject::AreaTwice(pieces[1].Base)==2*len*wide);
            }
        }
        assert(Fracture::Shock(0,30,980.665)==0 && Fracture::Shock(320,30,980.665)>1.7);
        assert(Fracture::Shock(5000,8,980.665)==24);
    }
    // Six face coordinates, machining gates, geometry-preserving quarter turns.
    {
        Inventory kit;
        kit.Right=Log;
        kit.InHand(kit.Right).Size={650,320,320,true};
        WoodPlan body{Shape::Rect(50,20,440,160),85,{}};
        assert(body.Required()==WoodTool::Axe);
        auto relief=Shape::Outline({{87,67},{128,38},{169,67},{126,115}});
        relief.Depth=15;
        body.Cuts.push_back(relief);
        assert(body.Required()==WoodTool::Knife && body.Valid(kit.HandWood[1].Size));
        assert(!kit.Cut(kit.Right,body) && kit.Right==Log && kit.Bag[Offcut]==0);
        kit.Bag[Slat]=3;
        assert(!kit.MakeKnife(false) && kit.Bag[Slat]==3);
        assert(kit.MakeKnife(true) && !kit.MakeKnife(true) && kit.Bag[Slat]==2);
        assert(kit.Grade()==WoodTool::Knife);
        auto pocket=Shape::Rect(260,15,42,45);pocket.Side=2;
        body.Cuts.push_back(pocket);
        assert(body.Required()==WoodTool::Mill && body.Valid(kit.HandWood[1].Size));
        assert(!kit.Cut(kit.Right,body) && kit.Right==Log);
        auto flipped=body;
        for(int f=0;f<4;f++){
            flipped=TurnPart(flipped);
            assert(flipped.Valid({650,650,150}) && GeometryKey(flipped)==GeometryKey(body));
        }
        auto normal=body;
        normal.Move(-50,-20);
        assert(flipped==normal);
        auto shifted=body; shifted.Move(10,15);
        assert(shifted.Cuts[1]==pocket && shifted.Cuts[0].X==97);
        auto broken=body;broken.Cuts.back().Depth=body.Base.H;
        assert(!broken.Valid({650,650,150}));
        broken=body;broken.Cuts.back().Y=70;
        assert(!broken.Valid({650,650,150}));
        broken=body;broken.Cuts.back().Side=6;
        assert(!broken.Valid({650,650,150}));
        for(int side=0;side<6;side++){
            auto one=normal;
            Shape square=Shape::Rect(13,13,30,30);
            square.Side=side;square.Depth=10;
            one.Cuts={square};
            for(int rotation=0;rotation<4;rotation++){
                assert(one.Valid({500,500,150}));
                assert(one.Required()==(side<2?WoodTool::Knife:WoodTool::Mill));
                auto turned=TurnPart(one);
                assert(GeometryKey(turned)==GeometryKey(one));
                one=turned;
            }
            assert(one.Cuts[0]==square);
            one.Cuts[0].Depth=one.FaceDepth(side);
            assert(!one.Valid({500,500,150}));
        }
        // Non-rectangular side wall: local horizontal coordinate follows the
        // selected edge, independent of the blank's position or orientation.
        WoodPlan taper{Shape::Outline({{0,0},{300,0},{240,80},{0,80}}),40,{}};
        auto diamond=Shape::Outline({{7,10},{20,4},{55,10},{20,17}});
        diamond.Depth=9;diamond.Side=7;
        taper.Cuts.push_back(diamond);
        assert(taper.FaceSize(7).X==100 && taper.FaceSize(7).Y==40 && taper.Valid({400,400,120}));
        auto turnTaper=TurnPart(taper);
        assert(turnTaper.Valid({400,400,120}) && turnTaper.Cuts[0]==diamond && GeometryKey(turnTaper)==GeometryKey(taper));
        taper.Cuts[0].Move(50,0);
        assert(!taper.Valid({400,400,120}));
        Workbench toolBench;
        kit.Store(Log,WoodObject{{600,240,240,true},{}});
        kit.Bag[Brick]=1;
        assert(!toolBench.InstallMill(kit,true));
        toolBench.Progress=Workbench::Stage::Finished;
        assert(!toolBench.InstallMill(kit,false) && kit.Bag[Brick]==1);
        assert(toolBench.InstallMill(kit,true) && !toolBench.InstallMill(kit,true));
        assert(!kit.Bag[Brick] && !kit.Bag[Slat] && !kit.Bag[Log] && kit.Has(Carver));
        assert(kit.Cut(kit.Right,body,110,false,true) && kit.Right==Part && kit.HandWood[1].Plan==body);
    }
    Inventory pack;
    assert(pack.Stow(pack.Left) && !pack.Stow(pack.Left) && pack.Bag[Hatchet]==1);
    assert(pack.Equip(Shovel,pack.Right) && !pack.Equip(Hatchet,pack.Right));
    assert(pack.Stow(pack.Right));
    Book book={{StationType::Hew,{Log},Slat},{StationType::Mold,{Clay},Wet},
               {StationType::Table,{Slat,Slat,Slat,Slat},BrickMold},
               {StationType::Table,{Log,Log,Log,Log},Crate},
               {StationType::Hands,{Log,Log},Plank},
               {StationType::LowAir,{Log},Charcoal,Log,12},
               {StationType::OpenAir,{Log},Ash,Log,8},
               {StationType::Rack,{Wet},Dry,Empty,8},
               {StationType::OpenAir,{Dry},Brick,Log,14}};
    {
        using namespace Grove::Workshop;
        Freight supply,delivery;
        Stock input(supply),output(delivery);
        RackJob a,b;
        assert(input.Put(Clay) && input.Put(Slat,2));
        assert(Operate(a.Form,book,Action::Feed,input,output)==Result::Ok);
        assert(Operate(b.Form,book,Action::Feed,input,output)==Result::Missing && b.Form.InFrame==Empty);
        assert(Operate(a.Form,book,Action::Refund,input,output)==Result::Ok && input.Count(Clay)==1);
        assert(Operate(b.Form,book,Action::Feed,input,output)==Result::Ok && input.Count(Clay)==0);
        assert(Operate(b.Form,book,Action::Start,input,output)==Result::Ok);
        assert(Operate(b.Form,book,Action::Refund,input,output)==Result::NotReady);
        assert(input.Put(Wet) && Operate(a.Form,book,Action::Alternative,input,output)==Result::Ok);
        assert(Operate(a.Form,book,Action::Start,input,output)==Result::Ok);
        assert(Operate(a.Form,book,Action::Cover,input,output)==Result::Ok && input.Count(Slat)==0);
        a.Sampled=b.Sampled=119.;
        assert(a.AdvanceTo(128.) && !b.AdvanceTo(128.) && b.Form.Left==7.);
        assert(!b.AdvanceTo(150.) && b.AdvanceTo(156.) && a.Form.Board==Dry && b.Form.Board==Dry);
        assert(input.Put(Clay) && Operate(b.Form,book,Action::Feed,input,output)==Result::Ok);
        assert(Operate(b.Form,book,Action::Start,input,output)==Result::Occupied && b.Form.InFrame==Clay);
        assert(output.Put(Ash,Freight::Slots));
        assert(Operate(b.Form,book,Action::Unload,input,output)==Result::NoSpace && b.Form.Board==Dry);
        Kiln k;
        assert(Operate(a.Form,book,Action::Pass,input,output,&k)==Result::Ok && k.Load==Dry);
        assert(Operate(b.Form,book,Action::Pass,input,output,&k)==Result::NoKiln && b.Form.Board==Dry);
        assert(Operate(k,1,book,Action::Start,input,output)==Result::NeedFuel && !k.Busy());
        assert(input.Put(Charcoal,2));
        assert(Operate(k,1,book,Action::Coal,input,output)==Result::Ok);
        assert(Operate(k,1,book,Action::Coal,input,output)==Result::Occupied && input.Count(Charcoal)==1);
        assert(!k.Advance(10.4) && k.Stage()==Kiln::Phase::Cooling);
        assert(Operate(k,1,book,Action::Unload,input,output)==Result::Occupied && k.Advance(5.));
        assert(Operate(k,1,book,Action::Unload,input,output)==Result::NoSpace && k.Load==Brick);
        assert(output.Draw(Ash) && Operate(k,1,book,Action::Unload,input,output)==Result::Ok);
        assert(Operate(k,1,book,Action::Unload,input,output)==Result::NotReady && output.Count(Brick)==1);
        WoodObject moistLog{StockSize::FromLog(68.,12.),{}};moistLog.Moisture=58.;
        assert(input.Put(Log,1,moistLog) && Operate(k,1,book,Action::Alternative,input,output)==Result::Ok);
        assert(k.Wood.Moisture==58. && Operate(k,1,book,Action::Refund,input,output)==Result::Ok);
        assert(supply.Goods.back().Data.Moisture==58.);
        assert(Operate(k,1,book,Action::Alternative,input,output)==Result::Ok && input.Put(Clay,2));
        assert(Operate(k,3,book,Action::Cover,input,output)==Result::Missing && input.Count(Clay)==2);
        assert(Operate(k,2,book,Action::Cover,input,output)==Result::Ok && input.Count(Clay)==0);
        assert(input.Put(Log,1,moistLog) && Operate(k,2,book,Action::Start,input,output)==Result::Ok);
        assert(k.FuelMoisture==58. && k.Advance(21.) && k.Load==Charcoal);
        assert(Operate(k,2,book,Action::Unload,input,output)==Result::Closed);
        assert(input.Put(Ash,22));
        assert(Operate(k,2,book,Action::Cover,input,output)==Result::NoSpace && k.Limited && input.Count(Clay)==0);
        assert(input.Draw(Ash,1) && Operate(k,2,book,Action::Cover,input,output)==Result::Ok && input.Count(Clay)==2);
        Inventory bag;
        assert(Operate(k,2,book,Action::Unload,input,Stock(bag))==Result::Ok && bag.Bag[Charcoal]==1);
        assert(b.Form.Board==Dry && b.Form.InFrame==Clay);
        assert(Operate(b.Form,book,Action::Unload,input,Stock(bag))==Result::Ok && bag.Bag[Dry]==1);
        assert(Operate(b.Form,book,Action::Start,input,output)==Result::Ok);
        assert(b.AdvanceTo(1.e9) && b.Form.Board==Dry && !b.AdvanceTo(1.e9));
        Freight bin;
        Stock source(bin);
        BrickBench form;
        Kiln fresh;
        assert(Operate(form,book,Action::PressNow,source,output)==Result::Missing && form.InFrame==Empty && form.Board==Empty);
        assert(source.Put(Clay,2) && Operate(form,book,Action::PressNow,source,output)==Result::Ok);
        assert(form.Board==Wet && source.Count(Clay)==1 && form.InFrame==Empty);
        assert(Operate(form,book,Action::PressNow,source,output)==Result::Occupied && source.Count(Clay)==1);
        assert(Operate(form,book,Action::FireLog,source,output,&fresh)==Result::NotReady && fresh.Load==Empty);
        assert(form.Advance(20.,Weather::Clear));
        assert(Operate(form,book,Action::FireCoal,source,output,&fresh)==Result::NeedFuel && form.Board==Dry && fresh.Load==Empty);
        assert(source.Put(Charcoal));
        fresh.Limited=true;
        assert(Operate(form,book,Action::FireCoal,source,output,&fresh)==Result::NoKiln && form.Board==Dry && source.Count(Charcoal)==1);
        fresh.Limited=false;
        assert(Operate(form,book,Action::FireCoal,source,output,&fresh)==Result::Ok && fresh.Busy() && fresh.Fuel==Charcoal);
        assert(!source.Count(Charcoal) && form.Board==Empty);
        WoodObject timber;timber.Moisture=38.;
        assert(source.Put(Log,1,timber));
        assert(Operate(b.Form,book,Action::FireLog,source,output,&fresh)==Result::NoKiln && source.Count(Log)==1);
        assert(Operate(b.Form,book,Action::Feed,source,output)==Result::Ok);
        Kiln spare;
        assert(Operate(b.Form,book,Action::FireLog,source,output,&spare)==Result::Ok && spare.Busy() && spare.FuelMoisture==38.);
        assert(!source.Count(Log) && b.Form.Board==Empty && b.Form.InFrame==Clay);
    }
    {
        WorldTime day{118.};
        BrickBench drying; drying.Board=Wet;drying.Pending=Dry;drying.Left=8.;
        day.Advance(6.,[&](Weather state,double seconds){drying.Advance(seconds,state);});
        assert(day.Current()==Weather::Rain && drying.Left==6.);
        Inventory stock;
        assert(!drying.ToggleCover(stock) && !drying.Covered);
        stock.Bag[Slat]=2;
        assert(drying.ToggleCover(stock) && !stock.Bag[Slat]);
        assert(drying.Advance(6.,day.Current()) && !drying.Advance(10.,day.Current()));
        assert(drying.ToggleCover(stock) && stock.Bag[Slat]==2);
        assert(drying.Take(stock) && !drying.Take(stock));
        WorldTime cold{960.};
        assert(cold.Day()==2 && cold.Minute()==0);
        for(double now:{0.,36.,119.,120.,121.,150.,167.,241.,1835.,125678.}){
            day.Seconds=now;
            for(double start:{12.,35.,65.}){
                double exact=start;
                WorldTime::Intervals(0.,now,[&](Weather w,double d){
                    exact=std::clamp(exact+(w==Weather::Rain?.7:w==Weather::Wind?-.3:-.18)*d,12.,65.);
                });
                assert(std::abs(day.Exposed(0.,start)-exact)<.000001);
            }
        }
        // Hand selection, failed charges and the entire cooling stage.
        stock.Right=Log;
        stock.HandWood[1].Moisture=50.;
        Kiln chosen;
        assert(chosen.Place(stock) && chosen.Load==Log && chosen.Wood.Moisture==50. && stock.Bag[Dry]==1);
        assert(chosen.Collect(stock) && chosen.Place(stock) && chosen.Load==Dry);
        assert(chosen.Light(book,stock,true)==Kiln::Result::NoFuel && stock.Bag[Log]==1 && !chosen.Busy());
        stock.Bag[Charcoal]=1;
        Kiln damp=chosen,seasoned=chosen;
        assert(chosen.Light(book,stock,true)==Kiln::Result::Started && !stock.Bag[Charcoal] && stock.Bag[Log]==1);
        assert(damp.Light(book,stock)==Kiln::Result::Started && damp.FuelMoisture==50.);
        WoodObject log;log.Moisture=12.;
        stock.Store(Log,log);
        assert(seasoned.Light(book,stock)==Kiln::Result::Started);
        Kiln small=chosen,large=chosen;
        WorldTime a{118.25},b=a;
        a.Advance(11.,[&](Weather w,double span){large.Advance(span,w);});
        for(int n=0;n<1320;n++) b.Advance(1./120.,[&](Weather w,double span){small.Advance(span,w);});
        assert(large.Stage()==small.Stage() && std::abs(large.Elapsed-small.Elapsed)<1.e-7);
        assert(!chosen.Advance(2.) && !damp.Advance(2.) && !seasoned.Advance(2.));
        assert(chosen.Elapsed>seasoned.Elapsed && seasoned.Elapsed>damp.Elapsed);
        assert(!chosen.Advance(9.) && chosen.Stage()==Kiln::Phase::Cooling && !chosen.Burning());
        assert(!chosen.Toggle(stock,1) && !chosen.Collect(stock) && chosen.Locked());
        assert(chosen.Advance(4.,Weather::Rain) && chosen.Collect(stock) && stock.Bag[Brick]==1);
        assert(!chosen.Collect(stock) && !chosen.Advance(1.));
    }
    {
        Inventory builder;
        builder.Bag[Slat]=6;
        for(int i=0;i<4;i++) builder.Store(Log);
        assert(builder.Equip(Log,builder.Right));
        for(int i=0;i<4;i++) assert(builder.Place() && builder.Table[0]==Log);
        assert(builder.Craft(book,true)==Crate && builder.Bag[Slat]==6 && !builder.Bag[Log]);
    }
    pack.Bag[Log]=4;
    for(int i=0;i<3;i++) assert(pack.Place());
    assert(pack.Craft(book,true)==Empty && pack.OnTable==3);
    assert(pack.Place() && !pack.Place() && pack.Craft(book,false)==Empty);
    assert(pack.Craft(book,true)==Crate && !pack.ReturnOne() && pack.Bag[Crate]==1);
    BrickBench forms;
    assert(forms.Press(book,pack)==BrickBench::Result::NoMold && !forms.Take(pack));
    pack.Bag[Log]=4;
    assert(pack.Equip(Hatchet,pack.Left) && pack.Equip(Log,pack.Right) && pack.Hew(book));
    assert(pack.Left==Hatchet && pack.Right==Empty && !pack.Hew(book) && pack.Bag[Slat]==4);
    pack.Stow(pack.Left);
    assert(pack.Place() && pack.ReturnOne() && pack.Bag[Slat]==4);
    for(int i=0;i<3;i++) assert(pack.Place());
    assert(pack.Craft(book,true)==Empty && pack.Place());
    assert(pack.Craft(book,true)==BrickMold && pack.Bag[Log]==3 && !pack.Bag[Slat]);
    assert(forms.Press(book,pack)==BrickBench::Result::NoClay);
    pack.Bag[Clay]=2;
    assert(pack.Craft(book,false)==Empty && forms.Press(book,pack)==BrickBench::Result::Filled);
    assert(!forms.Take(pack) && forms.Press(book,pack)==BrickBench::Result::Released);
    assert(!forms.Advance(7.) && !forms.Take(pack) && pack.Bag[Clay]==1);
    assert(forms.Press(book,pack)==BrickBench::Result::Filled && !pack.Bag[Clay]);
    assert(forms.Press(book,pack)==BrickBench::Result::BoardFull && forms.InFrame==Wet);
    assert(forms.Advance(1.) && forms.Take(pack) && !forms.Take(pack));
    assert(forms.Press(book,pack)==BrickBench::Result::Released && pack.Bag[BrickMold]==1);
    ClayField field;
    assert(!field.Deposit({2,1},pack) && field.Columns.empty());
    pack.Bag[Clay]=300;
    auto put=[&](int a,int b){assert(field.Deposit({a,b},pack));};
    auto lift=[&](int a,int b){assert(field.Lift({a,b},pack));};
    for(int i=0;i<ClayField::Limit;i++) put(-6,1);
    assert(!field.Deposit({-6,1},pack) && field.Chambers.empty());
    for(int i=0;i<ClayField::Limit;i++) lift(-6,1);
    assert(!field.Lift({-6,1},pack) && pack.Bag[Clay]==300);
    for(int n=0;n<2;n++) for(int i=-1;i<=1;i++) for(int j=-1;j<=1;j++)
        if((i || j) && (i!=-1 || j!=-1)) put(i,j);
    assert(field.Chambers.empty()); // an open diagonal leaks
    put(-1,-1);
    assert(field.Chambers.empty() && field.LowEdges.size()==1);
    put(-1,-1);
    assert(field.Chambers.size()==1 && pack.Bag[Clay]==284);
    put(0,0); assert(field.Chambers.empty());
    lift(0,0);
    assert(field.Chambers.size()==1 && field.Chambers.begin()->second.Area()==1);
    auto first=[&]()->Kiln&{return field.Chambers.at({0,0}).Oven;};
    assert(first().Place(pack) && first().Load==Dry);
    assert(!field.Lift({-1,0},pack) && !field.Deposit({0,0},pack));
    assert(first().Toggle(pack,1) && first().Light(book,pack)==Kiln::Result::WrongInput);
    assert(first().Toggle(pack,1) && first().Light(book,pack)==Kiln::Result::Started);
    assert(!first().Toggle(pack,1) && !first().Advance(5));
    // A second, non-rectangular cavity must not reset the first job.
    for(int i=4;i<=7;i++) for(int j=0;j<4;j++)
        if(!((i==5 && (j==1 || j==2)) || (i==6 && j==1))){put(i,j);put(i,j);}
    assert(field.Chambers.size()==2 && field.Chambers.at({5,1}).Area()==3);
    assert(first().Advance(9) && first().Collect(pack) && !first().Collect(pack));
    assert(pack.Bag[Brick]==1 && pack.Bag[Log]==2);
    lift(1,0);
    assert(field.Chambers.size()==1 && !field.Chambers.count({0,0}));
    Kiln& k=field.Chambers.begin()->second.Oven;
    assert(k.Place(pack));
    pack.Bag[Clay]=2;
    assert(!k.Toggle(pack,3) && !k.Limited && pack.Bag[Clay]==2);
    pack.Bag[Clay]=3;
    assert(k.Toggle(pack,3) && pack.Bag[Clay]==0);
    assert(k.Light(book,pack)==Kiln::Result::Started && !k.Advance(11));
    assert(!k.Toggle(pack,3) && k.Light(book,pack)==Kiln::Result::Occupied && !pack.Bag[Log]);
    assert(!k.Collect(pack) && k.Advance(1) && !k.Collect(pack) && k.Toggle(pack,3));
    assert(k.Collect(pack) && pack.Bag[Charcoal]==1 && pack.Bag[Clay]==3);
    pack.Right=Wet;
    assert(!k.Place(pack));
    pack.Bag[Log]=1;
    assert(k.Place(pack) && k.Light(book,pack)==Kiln::Result::NoFuel && k.Load==Log);
    pack.Bag[Log]=1;
    assert(k.Light(book,pack)==Kiln::Result::Started && k.Advance(8) && k.Collect(pack) && pack.Bag[Ash]==1);

    // A rectangular kiln shares its entire east wall with a second one.
    // Starting a fire protects shared clay but leaves unrelated walls editable.
    ClayField twins;
    Inventory crew;
    assert(crew.Stow(crew.Left));
    crew.Bag[Clay]=72; crew.Bag[Log]=4;
    for(int a=-3;a<=3;a++) for(int b=-1;b<=1;b++){
        if(b==0 && std::abs(a)!=3 && a!=0) continue;
        for(int n=0;n<2;n++) assert(twins.Deposit({a,b},crew));
    }
    assert(twins.Chambers.size()==2);
    auto east=[&]()->Kiln&{return twins.Chambers.at({1,0}).Oven;};
    auto west=[&]()->Kiln&{return twins.Chambers.at({-2,0}).Oven;};
    assert(east().Place(crew) && east().Toggle(crew,2));
    int held=crew.Bag[Clay];
    assert(east().Light(book,crew)==Kiln::Result::Started && !east().Advance(4));
    assert(!twins.Lift({0,0},crew) && !twins.Deposit({0,1},crew) && crew.Bag[Clay]==held);
    assert(twins.Lift({-3,0},crew) && twins.Chambers.size()==1 && east().Elapsed==4);
    assert(twins.Deposit({-3,0},crew) && twins.Chambers.size()==2 && !west().Locked());
    assert(west().Place(crew) && west().Light(book,crew)==Kiln::Result::Started);
    assert(!west().Advance(3) && east().Advance(8) && west().Elapsed==3);
    assert(east().Toggle(crew,2) && east().Collect(crew) && crew.Bag[Clay]==held+2);
    assert(!twins.Lift({0,0},crew) && west().Advance(5) && west().Collect(crew));
    assert(crew.Bag[Ash]==1 && crew.Bag[Charcoal]==1 && !crew.Bag[Log]);
    assert(twins.Lift({0,0},crew) && twins.Chambers.empty());

    for(int tile=-10008;tile<=10008;tile++){
        const double edge=Land::Texture(tile,Land::Count)-Land::Texture(tile+1,0);
        assert(std::abs(edge-std::round(edge))<1.e-9);
        for(int n=1;n<=Land::Count;n++){
            assert(std::abs(Land::Texture(tile,n))<4.);
            assert(std::abs(Land::Texture(tile,n)-Land::Texture(tile,n-1)-20./315.)<1.e-9);
        }
    }
    assert(Land::Cell(-.01)==-1 && Land::Cell(-800.)==-1 && Land::Cell(-800.01)==-2);
    assert(Land::Cell(800.)==1 && Land::Region(-1)==-1 && Land::Region(-5)==-2);
    for(int u=-32;u<=32;u++) for(int v=-32;v<=32;v++){
        auto clay=Land::Bank(u,v);
        assert(Land::RedClay(clay.X,clay.Y));
        assert(!Land::RedClay(clay.X+6,clay.Y));
        assert(!Land::Inner(clay.X*20.,clay.Y*20.));
        const int tileX=Land::Cell(clay.X*20.),tileY=Land::Cell(clay.Y*20.);
        for(int n=0;n<4;n++){
            auto tree=Land::Site(tileX,tileY,n);
            assert(std::hypot(tree.X-clay.X*20.,tree.Y-clay.Y*20.)>tree.Radius+112.);
        }
    }
    assert(!Land::CriticalMemory(0,0,false));
    assert(Land::CriticalMemory(8192,600,false));
    assert(Land::CriticalMemory(8192,950,true) && !Land::CriticalMemory(8192,950,false));
    assert(!Land::CriticalMemory(8192,1300,true));
    assert(Land::ModestDevice(8192,8) && Land::ModestDevice(16384,4));
    assert(!Land::ModestDevice(16384,6));
    for(double sign:{-1.,1.}){
        double anchor=0.;
        int changes=0;
        for(int i=0;i<=10000;i++){
            const double p=sign*(i*double(Land::Side)-.125);
            const double next=Land::Anchor(p,anchor);
            if(anchor!=next) ++changes;
            anchor=next;
            assert(std::abs(p-anchor)<=Land::AnchorLimit);
            assert(std::fmod(anchor,Land::AnchorStep)==0.);
            assert((p-anchor)+anchor==p);
            assert(Land::Cell((p-anchor)+anchor)==Land::Cell(p));
            assert(Land::Anchor(p,anchor)==anchor);
        }
        assert(changes>200 && changes<400);
        assert(Land::Anchor(12.,anchor)==0.);
        anchor=Land::Anchor(sign*(Land::AnchorLimit+.001),0.);
        for(int i=0;i<2000;++i)
            assert(Land::Anchor(sign*(Land::AnchorLimit+(i%2?1:-1)),anchor)==anchor);
    }
    assert(Land::NeedsLowMemory(8192,900,false));
    assert(!Land::NeedsLowMemory(8192,1234,false));
    assert(Land::NeedsLowMemory(8192,1234,true));
    assert(!Land::NeedsLowMemory(8192,2048,true));
    assert(Land::NeedsLowMemory(32768,1746,false));
    assert(!Land::NeedsLowMemory(32768,3072,true));
    assert(Land::Slower(5.)==1. && Land::Slower(35.)<1. && Land::Slower(1.e6)==.52);
    // Two kilns, 144 km apart along each axis, must use a small amount of memory.
    ClayField distant;
    for(int a:{-300000,300000}) for(int dx=-1;dx<=1;dx++) for(int dy=-1;dy<=1;dy++)
        if(dx || dy) distant.Columns[{a+dx,a+dy}]=2;
    distant.Rebuild();
    assert(distant.Chambers.size()==2);
    int closeCells=0;
    distant.Nearby({300000,300000},4,[&](Spot,int count){closeCells+=count;});
    assert(closeCells==16);
    auto& active=distant.Chambers.at({-300000,-300000}).Oven;
    active.Load=Dry;active.Pending=Brick;active.Duration=60.;
    assert(!active.Advance(13.) && !distant.Lift({-300001,-300000},crew));
    assert(distant.Lift({300001,300001},crew) && distant.Chambers.size()==1);
    assert(distant.Chambers.begin()->second.Oven.Elapsed==13.);
    assert(distant.Deposit({300001,300001},crew) && distant.Chambers.size()==2);
}
