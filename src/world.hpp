#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace world {
constexpr int LEVELS = 12;
constexpr int PLATFORMS = 17;
struct Platform { float x, y, z, width, depth; bool checkpoint, hazard; };
struct Level { std::vector<Platform> platforms; };
// Each jump has a consistent maximum gap and height difference. The seed only
// changes the rhythm, so generated courses stay reproducible between runs.
inline Level makeLevel(int level) {
    level = std::clamp(level, 0, LEVELS - 1);
    Level result;
    unsigned seed = 0x9e3779b9u + static_cast<unsigned>(level)*7919u;
    float x = 0, y = 0;
    for (int i=0; i<PLATFORMS; ++i) {
        seed = seed*1664525u+1013904223u;
        if (i>0 && i<PLATFORMS-1) {
            float dx = static_cast<float>(static_cast<int>((seed >> 16)%3)-1) * (level < 3 ? 1.0f : 1.45f);
            x = std::clamp(x+dx, -4.0f, 4.0f);
            y = static_cast<float>((seed >> 20)%3)*0.45f;
        }
        float width = (i==0 || i==8 || i==PLATFORMS-1) ? 6.2f : (level < 3 ? 4.4f : 3.8f);
        float depth = (i==0 || i==8 || i==PLATFORMS-1) ? 5.5f : 3.8f;
        result.platforms.push_back({x,y,static_cast<float>(i)*5.0f,width,depth,i==8,level>=2 && i>2 && i<16 && i!=8 && i%4==0});
    }
    return result;
}
inline bool overlaps(float x,float z,const Platform& p,float radius=0.35f) {
    return x+radius > p.x-p.width/2 && x-radius < p.x+p.width/2 && z+radius > p.z-p.depth/2 && z-radius < p.z+p.depth/2;
}
inline int landing(const Level& l,float x,float z,float oldY,float newY) {
    int best=-1; float height=-10000;
    for (int i=0;i<(int)l.platforms.size();++i) {
        const auto& p=l.platforms[i];
        if (overlaps(x,z,p) && oldY>=p.y-0.001f && newY<=p.y && p.y>height) {best=i;height=p.y;}
    }
    return best;
}
}
