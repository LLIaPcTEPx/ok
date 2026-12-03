#include "raylib.h"
#include "raymath.h"
#include "world.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {
constexpr float PI_F = 3.1415926535f;
const Color ink{13,22,38,255}, cream{239,242,225,255}, muted{167,188,193,255}, cyan{100,240,218,255}, orange{255,165,96,255};
const char* names[] = {"ПРОБУЖДЕНИЕ", "РАЗБИТЫЙ МОСТ", "СЛЕДЫ СТРАЖЕЙ", "ДЫХАНИЕ ВЕТРА", "САД МАЯКОВ", "ВЫШЕ ОБЛАКОВ", "ПУСТОЙ ГОРОД", "ЧАСОВОЙ МЕХАНИЗМ", "ПОСЛЕДНИЙ СТРАЖ", "ГРАНЬ НЕБА", "ПАМЯТЬ МИРА", "СЕРДЦЕ МАЯКА"};
const char* stories[] = {
 "Ты просыпаешься среди островов. Голос маяка зовёт тебя вперёд.",
 "Мосты разрушены, но их осколки ещё держатся в небе.",
 "Стражи оставили защитные огни. Не подходи к ним слишком близко.",
 "Маяк хранит воспоминания о мире, который когда-то был целым.",
 "Собирай кристаллы: в них живут голоса тех, кто был здесь до тебя.",
 "Облака скрывают землю. Твоя задача — добраться до сердца маяка.",
 "Когда-то здесь жили люди. Теперь их город стал дорогой к свету.",
 "Механизм маяка останавливается. Каждый шаг приближает его запуск.",
 "Последние стражи не враги: они берегут то, что осталось.",
 "За этой гранью больше нет пути назад. Продолжай движение.",
 "Воспоминания возвращаются: ты и есть хранитель маяка.",
 "Зажги сердце. Пусть острова снова найдут дорогу друг к другу."
};
struct Save { int unlocked=1; std::array<int,world::LEVELS> best{}; };
Save loadSave() { Save s; FILE* f=std::fopen("echoes.save","r"); if(!f) return s; int version=0,u=0; if(std::fscanf(f,"ECHOES %d %d",&version,&u)==2 && version==1) {s.unlocked=std::clamp(u,1,world::LEVELS); for(auto &b:s.best) {int v=0; if(std::fscanf(f,"%d",&v)!=1) break; b=std::clamp(v,0,5);}} std::fclose(f); return s; }
void saveGame(const Save& s) { FILE* f=std::fopen("echoes.save","w"); if(!f) return; std::fprintf(f,"ECHOES 1 %d\n",s.unlocked); for(int b:s.best) std::fprintf(f,"%d ",b); std::fclose(f); }
Font font;
void text(const char* s,float x,float y,int size,Color c=cream) { DrawTextEx(font,s,{x,y},(float)size,0.5f,c); }
void centered(const char* s,float y,int size,Color c=cream) { float w=MeasureTextEx(font,s,(float)size,0.5f).x; text(s,(GetScreenWidth()-w)/2,y,size,c); }
void panel(int x,int y,int w,int h,Color c={12,25,38,224}) { DrawRectangleRounded({(float)x,(float)y,(float)w,(float)h},0.15f,8,c); }
void wrap(const char* str,float x,float y,float width,int size,Color color) {
    std::string s(str),line,word; size_t at=0;
    while(at<s.size()) { size_t end=s.find(' ',at); if(end==std::string::npos) end=s.size(); word=s.substr(at,end-at); std::string candidate=line.empty()?word:line+" "+word; if(!line.empty() && MeasureTextEx(font,candidate.c_str(),(float)size,0.5f).x>width){text(line.c_str(),x,y,size,color);y+=size+6;line=word;} else line=candidate; at=end+1; }
    if(!line.empty()) text(line.c_str(),x,y,size,color);
}
struct Game {
 Save save=loadSave(); world::Level level; int stage=0, checkpoint=0, deaths=0, collected=0; std::array<bool,world::PLATFORMS> shards{};
 Vector3 pos{}, vel{}; float yaw=0,pitch=.36f, dash=0, dashCooldown=0, elapsed=0, notice=0; bool grounded=false, completed=false;
 void load(int n) {stage=std::clamp(n,0,world::LEVELS-1);level=world::makeLevel(stage);checkpoint=0;deaths=0;collected=0;shards.fill(false);yaw=0;pitch=.36f;elapsed=0;notice=7;completed=false;respawn(false);}
 void respawn(bool count=true) {auto p=level.platforms[checkpoint]; pos={p.x,p.y+0.03f,p.z};vel={};grounded=false;dash=0;dashCooldown=0;if(count) deaths++;}
 void finish() {completed=true;save.best[stage]=std::max(save.best[stage],collected);save.unlocked=std::max(save.unlocked,std::min(world::LEVELS,stage+2));saveGame(save);}
 void update(float dt) {
  elapsed+=dt;notice=std::max(0.f,notice-dt); dashCooldown=std::max(0.f,dashCooldown-dt);
  Vector2 mouse=GetMouseDelta(); yaw-=mouse.x*.003f; pitch=std::clamp(pitch+mouse.y*.002f,.12f,.85f);
  if(IsKeyDown(KEY_LEFT)) yaw+=1.8f*dt;
  if(IsKeyDown(KEY_RIGHT)) yaw-=1.8f*dt;
  float f=(float)(IsKeyDown(KEY_W)||IsKeyDown(KEY_UP))-(float)(IsKeyDown(KEY_S)||IsKeyDown(KEY_DOWN));
  float r=(float)IsKeyDown(KEY_D)-(float)IsKeyDown(KEY_A);
  Vector3 forward={sinf(yaw),0,cosf(yaw)}, right={-cosf(yaw),0,sinf(yaw)};
  Vector3 wish=Vector3Add(Vector3Scale(forward,f),Vector3Scale(right,r)); if(Vector3Length(wish)>0) wish=Vector3Normalize(wish);
  if(IsKeyPressed(KEY_SPACE)&&grounded){vel.y=9.0f;grounded=false;}
  if((IsKeyPressed(KEY_LEFT_SHIFT)||IsKeyPressed(KEY_RIGHT_SHIFT)) && dashCooldown<=0 && Vector3Length(wish)>0){dash=.18f;dashCooldown=2.5f;}
  dash=std::max(0.f,dash-dt);
  // Fixed-size substeps keep fast falls from passing through thin platforms.
  int steps=std::max(1,(int)std::ceil(dt/(1.0f/120))); float h=dt/steps;
  for(int k=0;k<steps;k++){
   float speed=dash>0?12.0f:6.3f; float accel=grounded?16.f:7.f;
   vel.x+=(wish.x*speed-vel.x)*std::min(1.f,accel*h);vel.z+=(wish.z*speed-vel.z)*std::min(1.f,accel*h);
   vel.y-=20.f*h; float oldY=pos.y; pos.x+=vel.x*h;pos.z+=vel.z*h;pos.y+=vel.y*h;grounded=false;
   int hit=vel.y<=0?world::landing(level,pos.x,pos.z,oldY,pos.y):-1;
   if(hit>=0){pos.y=level.platforms[hit].y;vel.y=0;grounded=true;if(level.platforms[hit].checkpoint && checkpoint!=hit){checkpoint=hit;notice=3;}}
  }
  if(pos.y < -12){respawn();return;}
  for(int i=0;i<world::PLATFORMS;i++) {const auto& p=level.platforms[i];
   if(i>0 && i<16 && i%3==0 && !shards[i] && Vector3Distance(pos,{p.x,p.y,p.z})<1.25f){shards[i]=true;collected++;}
   if(p.hazard){float hx=p.x+std::sin(elapsed*1.5f+i)*p.width*.27f;float dx=pos.x-hx,dz=pos.z-p.z;if(dx*dx+dz*dz<.60f*.60f && pos.y<p.y+1.8f && pos.y>p.y-.5f){respawn();return;}}
  }
  const auto& end=level.platforms.back(); if(grounded && Vector3Distance(pos,{end.x,end.y,end.z})<1.5f)finish();
 }
};
void drawWorld(const Game& g) {
 ClearBackground({135,190,195,255});
 Camera3D camera{}; Vector3 forward={sinf(g.yaw),0,cosf(g.yaw)};
 Vector3 focus=Vector3Add(g.pos,{0,1.0f,0}); camera.position=Vector3Add(Vector3Subtract(focus,Vector3Scale(forward,7.5f*cosf(g.pitch))),{0,7.5f*sinf(g.pitch)+1.5f,0});camera.target=focus;camera.up={0,1,0};camera.fovy=60;camera.projection=CAMERA_PERSPECTIVE;
 BeginMode3D(camera);
 // Distant monoliths provide depth without introducing unreachable terrain.
 for(int i=0;i<24;i++){float z=(float)(i*8-10),x=(i%2?1.f:-1.f)*(17.f+(i%3)*4.f);float height=3.f+(i%5)*2.f;DrawCube({x,-8+height/2,z},3,height,3,{103,157,163,255});}
 for(int i=0;i<world::PLATFORMS;i++) { const auto& p=g.level.platforms[i];
  Color top=i==g.checkpoint&&i!=0?Color{50,143,133,255}:Color{72,105,108,255};
  DrawCube({p.x,p.y-.6f,p.z},p.width,1.2f,p.depth,top);DrawCubeWires({p.x,p.y-.6f,p.z},p.width,1.2f,p.depth,{124,169,159,255});
  DrawCube({p.x,p.y+.02f,p.z},p.width-.15f,.05f,p.depth-.15f,{101,140,133,255});
  if(p.checkpoint){DrawCylinder({p.x,p.y+.03f,p.z},1.0f,1.0f,.07f,24,cyan);DrawCylinderWires({p.x,p.y+.08f,p.z},1.2f,1.2f,.05f,24,cream);}
  if(i>0 && i<16 && i%3==0 && !g.shards[i]) {float bob=0.2f*sinf(g.elapsed*3+i);DrawCube({p.x,p.y+1.3f+bob,p.z},.45f,.65f,.45f,orange);DrawCubeWires({p.x,p.y+1.3f+bob,p.z},.55f,.75f,.55f,cream);}
  if(p.hazard){float hx=p.x+std::sin(g.elapsed*1.5f+i)*p.width*.27f;DrawCylinder({hx,p.y+.05f,p.z},.32f,.42f,1.4f,12,{229,98,73,255});DrawSphere({hx,p.y+1.5f,p.z},.35f,orange);}
 }
 const auto& e=g.level.platforms.back(); DrawCylinderWires({e.x,e.y+.04f,e.z},1.25f,1.25f,2.9f,24,cyan);DrawCylinder({e.x,e.y+.03f,e.z},1.2f,1.2f,.08f,24,cyan);
 // A small, geometric 3D character: coat, head, legs and a glowing backpack.
 Vector3 p=g.pos; DrawCube({p.x,p.y+.85f,p.z},.65f,.9f,.38f,{33,61,73,255});DrawSphere({p.x,p.y+1.5f,p.z},.29f,{234,197,161,255});
 DrawCube({p.x-.19f,p.y+.25f,p.z},.2f,.5f,.25f,{25,43,55,255});DrawCube({p.x+.19f,p.y+.25f,p.z},.2f,.5f,.25f,{25,43,55,255});
 DrawSphere({p.x-forward.x*.27f,p.y+1.f,p.z-forward.z*.27f},.18f,cyan);
 EndMode3D();
}
}
int main(){
 ChangeDirectory(GetApplicationDirectory());
 SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT); InitWindow(1280,720,"Echoes of the Sky"); SetWindowMinSize(800,600);SetExitKey(KEY_NULL);SetTargetFPS(60);
 // Load explicit Cyrillic glyphs: raylib's default font is ASCII-only.
 std::vector<int> chars;for(int i=32;i<127;i++)chars.push_back(i);for(int i=0x400;i<=0x4ff;i++)chars.push_back(i);
 font=LoadFontEx("assets/DejaVuSans.ttf",48,chars.data(),(int)chars.size());if(font.texture.id==0)font=GetFontDefault();SetTextureFilter(font.texture,TEXTURE_FILTER_BILINEAR);
 Game g; enum Screen{MENU,PLAY,PAUSE,RESULT};Screen screen=MENU;int selected=0;
 while(!WindowShouldClose()){
  float dt=std::min(GetFrameTime(),.05f);int w=GetScreenWidth(),h=GetScreenHeight();
  if(screen==MENU){if(IsKeyPressed(KEY_LEFT))selected=(selected+g.save.unlocked-1)%g.save.unlocked;if(IsKeyPressed(KEY_RIGHT))selected=(selected+1)%g.save.unlocked;if(IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_SPACE)){g.load(selected);screen=PLAY;DisableCursor();}}
  else if(screen==PLAY){if(IsKeyPressed(KEY_ESCAPE)){screen=PAUSE;EnableCursor();}else {if(IsKeyPressed(KEY_R))g.respawn();g.update(dt);if(g.completed){screen=RESULT;EnableCursor();}}}
  else if(screen==PAUSE){if(IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(KEY_ENTER)){screen=PLAY;DisableCursor();}else if(IsKeyPressed(KEY_M)){screen=MENU;EnableCursor();}}
  else if(screen==RESULT){if(IsKeyPressed(KEY_ENTER)){if(g.stage+1<world::LEVELS){g.load(g.stage+1);screen=PLAY;DisableCursor();}else {selected=0;screen=MENU;}}else if(IsKeyPressed(KEY_M)){selected=g.stage;screen=MENU;}}
  BeginDrawing();
  if(screen==MENU){
   ClearBackground({17,38,53,255}); for(int i=0;i<18;i++)DrawCircle((i*197+80)%w,(i*103+60)%h,(float)(i%3+1),{133,210,203,100});
   DrawRectangle(0,h-150,w,150,{25,58,65,255});DrawCircle(w/2,h-160,105,{71,128,125,255});
   text("ECHOES OF THE SKY",55,52,24,cyan);text("ЭХО НЕБА",55,94,54);text("Паркур-приключение среди забытых островов",57,168,20,muted);
   panel(55,225,std::min(680,w-110),230);text(TextFormat("ЭПИЗОД %02d / %02d",selected+1,world::LEVELS),80,246,17,cyan);text(names[selected],80,280,30);wrap(stories[selected],80,326,(float)std::min(600,w-170),19,muted);text("← / →  выбрать эпизод     ENTER  начать",80,407,18,cream);
   text("WASD — движение   •   мышь — камера   •   ПРОБЕЛ — прыжок",55,h-112,18);text("SHIFT — рывок   •   R — контрольная точка   •   ESC — пауза",55,h-80,18,muted);
  } else {
   drawWorld(g);
   if(screen==PLAY){panel(20,20,330,100);text(TextFormat("%02d  /  %s",g.stage+1,names[g.stage]),37,32,19,cyan);text(TextFormat("Кристаллы  %d / 5     Падения  %d",g.collected,g.deaths),37,62,17);text(g.checkpoint?"Контрольная точка активна":"Найди контрольную точку",37,88,15,muted);
    panel(w-220,20,200,68);text(g.dashCooldown<=0?"РЫВОК ГОТОВ":"РЫВОК",w-205,31,16,cyan);DrawRectangle(w-205,59,170,6,{49,75,80,255});DrawRectangle(w-205,59,(int)(170*(1-g.dashCooldown/2.5f)),6,cyan);
    if(g.notice>0){panel(20,h-111,std::min(700,w-40),90);wrap(g.checkpoint && g.notice<=3?"Контрольная точка сохранена. При падении ты вернёшься сюда.":stories[g.stage],38,h-91,(float)std::min(660,w-80),18,cream);}
   } else {DrawRectangle(0,0,w,h,{8,19,29,180});panel(w/2-300,h/2-175,600,350);if(screen==PAUSE){centered("ПАУЗА",h/2-140,34,cyan);centered("ENTER / ESC — продолжить",h/2-60,21);centered("M — в меню",h/2-20,21,muted);centered("WASD · ПРОБЕЛ · SHIFT · R",h/2+48,18,muted);}else{centered(g.stage==world::LEVELS-1?"МАЯК ПРОБУЖДЁН":"ПУТЬ ПРОЙДЕН",h/2-140,30,cyan);centered(TextFormat("Кристаллы: %d / 5   ·   Падения: %d",g.collected,g.deaths),h/2-72,21);centered(TextFormat("Время: %02d:%02d",(int)g.elapsed/60,(int)g.elapsed%60),h/2-35,19,muted);centered(g.stage==world::LEVELS-1?"Острова снова видят свет маяка.":"Маяк становится ближе.",h/2+3,20);centered(g.stage==world::LEVELS-1?"ENTER — в меню":"ENTER — следующий эпизод",h/2+65,20,cream);centered("M — выбор эпизода",h/2+100,17,muted);}}
  }
  EndDrawing();
 }
 if(font.texture.id!=GetFontDefault().texture.id) UnloadFont(font);
 CloseWindow();
 return 0;
}
