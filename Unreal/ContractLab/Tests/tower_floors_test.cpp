#include "../Source/ContractLab/Operator/OperatorSkyline.h"
#include <cassert>
#include <iostream>
#include <string>

int main(int argc,char** argv){
    namespace F=OperatorFloors;
    const bool dump=argc==2 && std::string(argv[1])=="--dump";
    assert(!F::Address(0)&&!F::Address(19)&&!F::Number(32)&&!F::Number(64));
    for(int round=1;round<=18;++round){
        const int a=F::Address(round),b=F::Address(round,true);
        assert(F::Number(a)==round && F::Number(b)==round);
        assert(F::Height(a)==(round-1)*690 && F::Height(a)==F::Height(b));
        assert(F::Theme(a)==(round<=12?F::District((round-1)/3):F::District::Crown));
        if(round<=12)assert(F::Theme(b)==F::Theme(F::Address((round+5)%12+1)));
        else assert(F::Theme(b)==F::District::Crown);
        for(int i=0;i<F::Count;++i){
            const auto hue=F::Palette(F::Theme(a),F::Surface(i));
            assert(hue.R>0 && hue.G>0 && hue.B>0);
            if(dump)std::cout<<"floor "<<round<<" "<<F::Name(F::Theme(a))<<" "<<F::Height(a)<<" "<<i<<" "<<hue.R<<" "<<hue.G<<" "<<hue.B<<"\n";
        }
    }
    int groups[F::Count]={},sides[4]={},blocks=0;
    F::BuildSkyline([&](const F::Block& b){
        assert(b.Side>=0 && b.Side<4 && b.Finish<F::Count);
        assert(b.Width>0 && b.Height>0 && b.Depth>0 && std::isfinite(b.Tilt));
        // Rotation around the outward axis never reduces the radial clearance.
        assert(b.X-b.Depth*.5>115);
        ++groups[b.Finish];++sides[b.Side];++blocks;
        if(dump)std::cout<<"piece "<<b.Finish<<" "<<b.Side<<" "<<b.X<<" "<<b.Y<<" "<<b.Z<<" "<<b.Depth<<" "<<b.Width<<" "<<b.Height<<" "<<b.Tilt<<"\n";
    });
    for(int n:groups)assert(n>0);
    for(int n:sides)assert(n>0);
    assert(blocks<1100);
    if(!dump)std::cout<<"18 floors, both district orders, "<<blocks<<" skyline instances in "<<F::Count<<" groups\n";
}
