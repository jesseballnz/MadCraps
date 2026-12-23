#pragma once
#include <cmath>
#include <initializer_list>
// Venue details in centimetres relative to the felt. Primitives are grouped
// by geometry and finish before they are passed to the Unreal renderer.
namespace Interiors {
enum Finish { Brass, Ivory, Ink, Wine, Azure, Jade, Honey, Coral, Violet, Ice, Walnut, Moss, FinishCount };
enum Form { Box, Drum, Orb };
struct Piece {
    Form Shape; Finish Surface;
    double X,Y,Z,W,D,H,Pitch,Yaw,Roll;
};
struct Lens { double X,Y,Z,Pitch,Yaw,Fov; };
inline Lens Camera(int Angle){
    if(Angle<0) return {145,-216,96,-3,103,81};
    if(Angle>0) return {-145,-216,96,-3,77,81};
    return {0,-239,88,-4,90,86};
}
template<class Sink> void Furnish(int Room,Sink Emit){
    constexpr double Rad=3.141592653589793/180.;
    auto Put=[&](Form G,Finish C,double X,double Y,double Z,double W,double D,double H,double P=0,double A=0,double R=0){
        Emit(Piece{G,C,X,Y,Z,W,D,H,P,A,R});
    };
    const Finish Accent[]={Honey,Wine,Ivory,Jade};
    // Offset banks leave the central sightline open. Two satellite pits
    // overlap the slot aisle in perspective, not in physical space.
    for(int S:{-1,1}){
        const int X=S*315;
        Put(Drum,Walnut,X,101,-56,124,91,68);
        Put(Drum,Brass,X,101,-20,160,110,7);
        Put(Drum,Ink,X,101,-13,164,114,10);
        Put(Drum,Room==1?Wine:Moss,X,101,-7,150,100,3);
        for(int j=-2;j<=2;j++){
            const double A=j*34*Rad, PX=X+100*std::sin(A), PY=101-83*std::cos(A);
            Put(Drum,Brass,PX,PY,-87,33,33,4);
            Put(Drum,Ink,PX,PY,-63,6,6,46);
            Put(Drum,Brass,PX,PY,-40,37,37,4);
            Put(Drum,Wine,PX,PY,-34,38,38,10);
            Put(Orb,Wine,PX+17*std::sin(A),PY-17*std::cos(A),-12,39,10,42,0,j*34);
            Put(Drum,Ivory,X+54*std::sin(A),101-34*std::cos(A),-5,14,14,.4);
            Put(Drum,Moss,X+54*std::sin(A),101-34*std::cos(A),-4.7,12,12,.4);
        }
        for(int n=0;n<7;n++) Put(Drum,n%2?Wine:Ivory,X-18+n*6,115,-1,5,5,9);
        // Inlaid lozenges in the carpet and a brass edging strip.
        for(int k=-3;k<10;k++) for(int m=0;m<4;m++){
            const int FX=S*(123+62*m),FY=k*61+30*(m%2);
            Put(Box,Room==3?Azure:Brass,FX,FY,-89.81,24,24,.2,0,45);
            Put(Box,Room==2?Wine:Ink,FX,FY,-89.63,21,21,.1,0,45);
        }
        for(int n=0;n<5;n++){
            const int PX=S*(192+91*n), PY=496+18*(n%2);
            Put(Box,Ink,PX,PY,-14,71,55,152);
            Put(Box,Brass,PX,PY-29,17,65,4,81);
            Put(Box,n%2?Violet:Azure,PX,PY-32,17,60,3,76);
            Put(Box,Ink,PX,PY-42,-29,68,32,9);
            for(int b=-2;b<=2;b++) Put(Drum,b==2?Honey:Ice,PX+b*10,PY-49,-23,6,6,2);
            for(int b=-1;b<=1;b++){
                Put(Box,Ivory,PX+17*b,PY-34,15,15,2,25);
                Put(Orb,b==0?Coral:Jade,PX+17*b,PY-36,15,11,2,13);
            }
            Put(Orb,Accent[Room],PX,PY,76,63,16,32);
            Put(Drum,Brass,PX,PY-101,-61,7,7,56);
            Put(Drum,Wine,PX,PY-101,-30,41,41,10);
        }
    }
    if(Room==0){
        // Downtown: warm ribbed surround with an aquarium visible across the pit.
        Put(Box,Walnut,0,578,44,373,44,231);
        Put(Box,Brass,0,552,49,352,7,174);
        Put(Box,Ink,0,547,49,343,5,166);
        Put(Box,Azure,0,542,49,335,6,157);
        for(int k=-7;k<=7;k++){
            Put(Box,Brass,k*23,540,147,4,6,20);
            Put(Orb,Ice,k*23,535,148,6,7,6);
            Put(Orb,k%2?Jade:Moss,k*22,514,-12,35,14,19+12*std::abs(k%3));
        }
        for(int i=0;i<19;i++){
            const int X=(i*89)%265-132, Z=8+(i*43)%105;
            const int S=i%2?1:-1;
            Put(Orb,i%3?Ice:Honey,X,521,Z,24,6,9,7*S);
            Put(Box,Coral,X+12*S,522,Z,8,2,8,45);
            Put(Orb,Ink,X-7*S,518,Z+1,2,1,2);
        }
        for(int k=-5;k<=5;k++) Put(Box,Walnut,k*88,188,294,17,780,35);
    }else if(Room==1){
        // Suspended fluted blossoms on three staggered canopy frames.
        const Finish Petals[]={Honey,Azure,Coral,Violet,Jade,Ice};
        for(int j=-1;j<=1;j++) for(int k=0;k<12;k++){
            const double A=k*30*Rad, X=j*237+86*std::cos(A), Y=321+72*std::sin(A), Z=161+17*std::sin(A*3)+j*9;
            Put(Drum,Brass,X,Y,(320+Z)/2,1,1,320-Z);
            for(int b=0;b<6;b++){
                const double B=b*60*Rad;
                Put(Orb,Petals[(k+j+6)%6],X+12*std::cos(B),Y+12*std::sin(B),Z,32,15,5,24,b*60);
            }
            Put(Orb,Ivory,X,Y,Z-5,14,14,10);
        }
        for(int k=-2;k<=2;k++){
            Put(Drum,Brass,67*k,535,-40,41,41,92);
            for(int j=-3;j<=3;j++) Put(Orb,j%2?Moss:Jade,67*k+j*4,535,20+6*(j%2),12,18,64,j*16);
        }
    }else if(Room==2){
        // Three arched openings with radial stone voussoirs, keystones and coffers.
        for(int j=-1;j<=1;j++){
            const int X=j*276;
            Put(Box,Azure,X,605,40,240,6,272);
            for(int n=0;n<21;n++){
                const double A=(n+.5)*180/21;
                Put(Box,n==10?Brass:Ivory,X+125*std::cos(A*Rad),453,70+125*std::sin(A*Rad),n==10?38:25,29,18,A);
            }
        }
        for(int n=-3;n<=3;n+=2){
            Put(Drum,Ivory,n*138,453,-9,35,35,158);
            Put(Box,Brass,n*138,453,68,47,47,8);
        }
        for(int i=-3;i<=3;i++)for(int j=0;j<5;j++){
            Put(Box,Brass,112*i,114*j,318,110,110,4);Put(Box,Ivory,112*i,114*j,315,97,97,3);
        }
    }else{
        // Contemporary stepped entrance, alternating emerald and amber fins.
        for(int i=0;i<7;i++){
            const int Y=559-i*35, X=100+i*12;
            for(int S:{-1,1}){
                Put(Box,Ink,S*X,Y,38,13,18,255);
                Put(Box,i%2?Jade:Honey,S*X,Y-10,38,5,3,255);
            }
            Put(Box,Brass,0,Y,165,2*X+13,18,6);
        }
        for(int i=-10;i<=10;i++){
            const int H=24+(i*i+41)%59;
            Put(Box,i%3?Jade:Honey,i*8,577,H/2,5,7,H);
        }
    }
}
}
