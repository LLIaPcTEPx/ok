#include "world.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
int main(){
 for(int n=0;n<world::LEVELS;n++){
  auto l=world::makeLevel(n); assert(l.platforms.size()==world::PLATFORMS);
  assert(l.platforms[8].checkpoint);
  for(int i=1;i<world::PLATFORMS;i++){
   auto a=l.platforms[i-1],b=l.platforms[i];
   assert(std::abs(a.x-b.x)<=1.46f); assert(std::abs(a.y-b.y)<=0.91f);
   assert(b.z-a.z==5.0f);
   assert(world::landing(l,b.x,b.z,b.y+1,b.y-1)==i);
  }
  assert(world::landing(l,1000,1000,10,-10)==-1);
  auto l2=world::makeLevel(n); assert(l.platforms[4].x==l2.platforms[4].x);
 }
 std::cout<<"All generated courses and landing checks passed.\n";
}
