#include "../Source/MadCraps/ThrowPath.h"
#include <random>
#include <cassert>
#include <iostream>
#include <set>
int main(){
 std::mt19937 g(3409);Toss::Pair pair;std::set<std::pair<int,int>> bins;
 auto free=[](Toss::Pos p){return std::hypot(std::abs(p.X)-88,p.Y-25)>12;};
 for(int r=0;r<10000;r++){
  double side=r%2?1.:-1.;auto prev=pair;
  pair.Plan(side,[&](double a,double b){return std::uniform_real_distribution<double>(a,b)(g);},free);
  for(int i=0;i<2;i++){
   auto& d=pair.Dice[i];assert(d.At(0).X==prev.Dice[i].End.X && d.At(0).Y==prev.Dice[i].End.Y);
   auto end=d.At(1);assert(end.X*side>0&&free(end)&&end.Z==3.05);bins.emplace(int(end.X/10),int(end.Y/10));
   auto hit=d.At(d.Duration*d.Contact);assert(hit.X*side>174&&std::abs(std::hypot(std::abs(hit.X)-137.5,hit.Y)-50.)<.001);
   for(int k=0;k<=100;k++){auto p=d.At(.01*k);assert(std::hypot(std::max(0.,std::abs(p.X)-137.5),p.Y)<=50.01&&p.Z>=3.05&&p.Z<36);}
  }
  auto a=pair.Dice[0].At(1),b=pair.Dice[1].At(1);assert(std::hypot(a.X-b.X,a.Y-b.Y)>11.99);
 }
 // Force rejection of the random midpoints; the deterministic search must
 // still find a pair on the requested end, clear of the occupied band.
 for(double side:{-1.,1.}){
  pair.Plan(side,[](double a,double b){return (a+b)/2;},[](Toss::Pos p){return std::abs(p.X)>140;});
  for(const auto& d:pair.Dice) assert(d.End.X*side>140);
 }
 assert(bins.size()>100);std::cout<<"10000 paired throws passed, "<<bins.size()<<" distinct 10 cm landing bins"<<std::endl;
}
