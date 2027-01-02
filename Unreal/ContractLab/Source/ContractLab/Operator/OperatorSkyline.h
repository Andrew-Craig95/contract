#pragma once
#include "OperatorFloors.h"
#include <cmath>
#include <initializer_list>

namespace OperatorFloors {
// Each side uses local X away from the map, Y to the right and Z up.
// Dimensions are in metres. Tilt rotates local Y up around the depth axis.
struct Block {
    Surface Finish;
    int Side;
    double X,Y,Z,Depth,Width,Height,Tilt;
};
template<class Emit> void BuildSkyline(Emit emit){
    constexpr double turn=6.283185307179586;
    for(int side=0;side<4;++side){
        auto box=[&](Surface m,double x,double y,double z,double d,double w,double h,double tilt=0){
            emit(Block{m,side,x,y,z,d,w,h,tilt});
        };
        auto shaft=[&](Surface m,double x,double y,double top,double d,double w){
            box(m,x,y,(top-320)/2,d,w,top+320);
        };
        // A second, paler depth layer leaves a deliberate opening behind the east relay.
        for(int i=-10;i<=10;++i){
            const int k=(i+10)*37+side*61;
            const double y=i*32+(k%9)-4;
            if(side==0&&y>-169&&y<-24)continue;
            const double x=345+k%66,h=45+(k*13)%123,w=16+(k%18);
            shaft(Haze,x,y,h,22,w);
            if(k%3==0)box(Haze,x,y,h+7,10,w*.5,15);
            if(k%4==0)box(Haze,x,y+w*.17,h+14,1.2,1.2,30);
        }
        for(int i=-5;i<=5;++i){
            const int k=(i+6)*17+side*11;
            const double y=i*39+(k%11)-5,x=202+(k*7)%43;
            if((side==0&&y>-108&&y<0)||(side==2&&y>0&&y<98))continue;
            const double w=16+k%15,h=49+(k*23)%86;
            shaft(Glass,x,y,h,21,w);
            shaft(Structure,x-10,y-w*.38,h+3,3,2.2);
            if(k%4==1){
                box(Structure,x,y,h,22,w+1,2);
                for(int j=0;j<3;++j){
                    const double width=w*(.83-.22*j);
                    box(Glass,x,y,h+4+7*j,17-3*j,width,7);
                    box(Ceramic,x,y,h+7+7*j,18-3*j,width+.8,1.1);
                }
                box(Light,x,y,h+25,.7,.7,8);
            }else if(k%4==2){
                for(int j=-1;j<=1;++j){
                    box(Ceramic,x-11,y+j*w*.3,h-28,2.2,1.2,62);
                    box(Structure,x-11,y+j*w*.3,h+6,1,.65,6);
                }
                box(Stripe,x,y,h-5,21.5,w+1,3.4);
            }else{
                box(Ceramic,x,y,h-2,22,w+1,3.4);
                box(Structure,x+3,y-2,h+2,12,w*.64,5);
            }
            if(k%2==0){
                box(Stripe,x-10.8,y+w*.32,h-21,1,3.1,40);
                box(Light,x-11.45,y+w*.32,h-8,.4,1.1,12);
            }
            if(k%3==0)box(Structure,x+3,y-2,h+11,.8,.8,24);
            for(int j=1;j<=3;++j)box(Structure,x-.1,y,h-14*j,22,w+.7,.94);
        }
        if(side==0){
            // A suspended transmission ring with a gap at twelve o'clock.
            // The service platform passes below eye height on floor seven.
            constexpr double x=176,y=-43,z=82,r=21;
            for(int s:{-1,1}){
                shaft(Structure,x,y+s*24,87,14,5);
                shaft(Glass,x+3,y+s*28,78,12,5.8);
                box(Ceramic,x-7,y+s*24,58,1.3,3.4,53);
                box(Stripe,x-8,y+s*24,79,.9,3.6,10);
                box(Light,x-8.6,y+s*24,83,.4,2.5,.7);
                box(Structure,x,y+s*20,53,7,4,26,-s*.29);
            }
            for(int i=0;i<48;++i){
                if(i==11||i==12)continue;
                const double t=(i+.5)*turn/48;
                auto arc=[&](Surface m,double offset,double rad,double width,double depth){
                    box(m,x+offset,y+rad*std::cos(t),z+rad*std::sin(t),depth,rad*.132,width,t+turn/4);
                };
                arc(Structure,0,r,3.5,6);
                arc(i%6==0?Stripe:Ceramic,-3.1,r+.5,1.7,.5);
                arc(Light,-3.2,r-1.33,.54,.55);
                if(i%4==0)arc(Structure,-3.8,r,4.1,.9);
            }
            // An elevated train deck crossing into the relay's maintenance platform.
            box(Structure,x,y,39,22,86,6);
            for(int s:{-1,1}){
                box(Structure,x+4,y+90*s,38,6,97,2);
                box(Ceramic,x+.8,y+90*s,38.7,1,97,1.4);
                for(int j=0;j<3;++j)shaft(Structure,x+4,y+s*(49+j*34),38,4,2.7);
            }
            for(int j=0;j<6;++j){
                box(Ceramic,x+4,y+48+j*11,40.6,3.6,10.8,2.4);
                box(Glass,x+2,y+48+j*11,40.8,.5,9,1);
            }
            box(Stripe,x-11.5,y,40,1.4,85,3);
            box(Light,x-12.3,y,39,.3,80,.5);
            for(int j=0;j<8;++j)box(Ceramic,x-12.3,y-34+j*2.4,40,.3,.9,2,-.38);
        }
        if(side==2){
            // Paired stepped stacks, joined by two differently sized transit galleries.
            for(int s:{-1,1}){
                const double y=37+s*23,top=s>0?137:114;
                shaft(Structure,158,y,top,17,12);
                for(int j=0;j<4;++j){
                    const double h=top-8-j*11;
                    shaft(j%2?Ceramic:Glass,154,y+s*(j*4+1),h,15+j,4.6);
                    box(Stripe,144,y+s*(j*4+1),h-2,3,4.7,2);
                }
                box(Light,149,y-s*5,top-25,1.2,.85,47);
                box(Structure,158,y,top+7,1,1,16);
            }
            for(int h:{56,93}){
                box(Structure,158,37,h,9,36,6);
                box(Light,153,37,h,1,35,.64);
                for(int j=0;j<8;++j)box(Ceramic,152,21+j*4.5,h,1,1,7,j%2?.54:-.54);
            }
        }
        if(side==1||side==3){
            // Offset garden terraces and a service viaduct above the old port.
            const double start=side==1?8:-48;
            for(int j=0;j<7;++j){
                const double h=39+j*10+(side==3?21:0),y=start+j*22-66;
                shaft(Glass,147,y,h,20,17);
                box(Ceramic,143,y,h,23,22,3);
                box(Stripe,143,y,h+2,20,19,1.4);
                box(Structure,146,y+4,h+5,15,7,5);
                box(Light,131,y,h-.6,1,13,.49);
            }
            box(Structure,128,start,30,6,222,3);
            for(int j=-3;j<=3;++j)shaft(Structure,128,start+j*32,29,4,3);
        }
    }
}
}
