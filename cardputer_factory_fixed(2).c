// CARDPUTER FACTORY v2.0 - Factorio-like Automation Game for M5Stack Cardputer Zero
// Build:   gcc -O2 -Wall -Wextra -o cardputer-factory factory.c
// Install: sudo ./cardputer-factory --install
// Run:     sudo ./cardputer-factory          (new game: --new, test: --test out.ppm)
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <poll.h>
#include <time.h>
#include <pwd.h>
#include <sys/stat.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>
#include <linux/input.h>

#define SW 320
#define SH 170
#define TS 8
#define VW 40
#define VH 18
#define MW 128
#define MH 128
#define FPS 20
#define SAVE_MAGIC 0xC2F00004u
#define RGB(r,gg,b) ((uint16_t)((((r)&0xF8)<<8)|(((gg)&0xFC)<<3)|(((b)&0xFF)>>3)))

enum{IT_NONE=0,IORE,CORE,COAL,IPL,CPL,STL,GEAR,CIRC,RED,GRN,RKT,NIT};
enum{RES_NONE=0,RES_IRON=1,RES_COPPER=2,RES_COAL=3};
enum{B_NONE=0,B_BELT,B_MINER,B_FURN,B_ASM,B_SPLIT,B_BRIDGE,B_LAB,B_HUB,B_SILO,NB};

static const char*ITN_EN[NIT]={"","IRON ORE","COPPER ORE","COAL","IRON PLATE","COPPER PLATE","STEEL","GEAR","CIRCUIT","RED PACK","GREEN PACK","ROCKET UNIT"};
static const char*ITN_RU[NIT]={"","ЖЕЛЕЗНАЯ РУДА","МЕДНАЯ РУДА","УГОЛЬ","ЖЕЛЕЗНЫЙ ЛИСТ","МЕДНЫЙ ЛИСТ","СТАЛЬ","ШЕСТЕРНЯ","МИКРОСХЕМА","КРАСНЫЙ ПАКЕТ","ЗЕЛЁНЫЙ ПАКЕТ","РАКЕТНЫЙ БЛОК"};
#define ITN (lang?ITN_RU:ITN_EN)
static const char*ITS_EN[NIT]={"","FE ORE","CU ORE","COAL","FE","CU","STL","GEAR","CIRC","RED","GRN","RKT"};
static const char*ITS_RU[NIT]={"","ЖЕЛ.РУДА","МЕД.РУДА","УГОЛЬ","ЖЕЛЕЗО","МЕДЬ","СТАЛЬ","ШЕСТЕРНЯ","СХЕМА","КРАСН.ПАК","ЗЕЛЁН.ПАК","РАКЕТА"};
#define ITS (lang?ITS_RU:ITS_EN)
static const char*BN_EN[NB]={"","BELT","MINER","FURNACE","ASSEMBLER","SPLITTER","BRIDGE","LAB","HUB","SILO"};
static const char*BN_RU[NB]={"","ЛЕНТА","ШАХТА","ПЕЧЬ","СБОРЩИК","ДЕЛИТЕЛЬ","МОСТ","ЛАБА","СКЛАД","РАКЕТА"};
#define BN (lang?BN_RU:BN_EN)
static const uint16_t ICOL[NIT]={0,RGB(120,165,220),RGB(225,135,70),RGB(75,78,86),RGB(220,226,238),RGB(250,175,115),RGB(140,185,205),RGB(220,195,95),RGB(45,200,150),RGB(240,60,65),RGB(115,240,75),RGB(235,115,245)};

static const int CI[5]={IPL,CPL,GEAR,CIRC,STL};
static const int COST[NB][5]={{0},{1,0,0,0,0},{5,0,0,0,0},{5,0,0,0,0},{8,4,0,0,0},{4,0,2,0,0},{4,0,0,0,0},{10,5,5,0,0},{15,0,5,0,0},{0,0,40,30,40}};

#define NREC 6
typedef struct{uint8_t i1,n1,i2,n2,out;uint16_t time;}Rec;
static const Rec REC[NREC]={{IPL,2,0,0,GEAR,20},{IPL,1,CPL,2,CIRC,30},{IPL,4,0,0,STL,45},{CPL,1,GEAR,1,RED,38},{CIRC,1,GEAR,1,GRN,52},{STL,1,CIRC,2,RKT,70}};

#define NT 8
typedef struct{const char*name,*desc;int red,green;}Tech;
static const Tech TECH_EN[NT]={
  {"MINER SPEED I","DRILLS +35% FASTER",10,0},{"BELT SPEED I","BELTS +40% FASTER",15,0},
  {"FURNACE SPEED","SMELTING +35% FASTER",20,0},{"ELECTRIC SMELT","NO COAL NEEDED TO SMELT",25,15},
  {"MINER SPEED II","DRILLS +50% FASTER",30,20},{"ASSEMBLER SPEED","CRAFTING +40% FASTER",30,25},
  {"BELT SPEED II","EXPRESS BELTS",40,30},{"ROCKET SILO","UNLOCKS KEY 9: SILO",50,40}
};
static const Tech TECH_RU[NT]={
  {"СКОРОСТЬ ШАХТЫ I","ДОБЫЧА БЫСТРЕЕ НА 35%",10,0},{"СКОРОСТЬ ЛЕНТЫ I","ЛЕНТЫ БЫСТРЕЕ НА 40%",15,0},
  {"СКОРОСТЬ ПЕЧИ","ПЛАВКА БЫСТРЕЕ НА 35%",20,0},{"ЭЛЕКТРОПЛАВКА","ПЕЧЬ БЕЗ УГЛЯ",25,15},
  {"СКОРОСТЬ ШАХТЫ II","ДОБЫЧА БЫСТРЕЕ НА 50%",30,20},{"СКОРОСТЬ СБОРЩИКА","СБОРКА БЫСТРЕЕ НА 40%",30,25},
  {"СКОРОСТЬ ЛЕНТЫ II","ЭКСПРЕСС-ЛЕНТЫ",40,30},{"РАКЕТНАЯ ШАХТА","ОТКРЫВАЕТ ЗДАНИЕ 9",50,40}
};
#define TECH (lang?TECH_RU:TECH_EN)
static const int SREQ[4]={40,40,30,20},SIT[4]={GEAR,CIRC,RKT,GRN};

typedef struct{uint8_t res,bld,dir,item,moved,a,b,buf[2];uint16_t prog,res_amt;}Tile;
typedef struct{
  uint32_t magic;Tile t[MH][MW];int inv[NIT],prod[NIT];uint8_t done[NT];int rp_red[NT],rp_grn[NT];
  int cur,silo[4],launched;uint32_t launch_t,ticks,buildings;int cx,cy,camx,camy,sel,dir,rsel;
}Game;
static Game G,preview_save;
#define TL(x,y) (&G.t[y][x])
static const int dx[4]={0,1,0,-1},dy[4]={-1,0,1,0};
static int minerIv=28,furnIv=38,beltIv=5,asmPct=100;
static char msg[160];static int msgt;
static volatile sig_atomic_t run=1;
enum{SCR_TITLE=0,SCR_PLAY,SCR_TECH,SCR_REC,SCR_INV,SCR_MAP,SCR_MENU,SCR_HELP};
static int screen=SCR_PLAY,prev_screen=SCR_PLAY,ri=0,smi=0,ti=0,mapx=MW/2,mapy=MH/2;
static int lang=0,help_page=0;
static int paused=0,winseen=0,qarm=0,new_confirm=0,has_save=0;
static uint32_t autosaved_tick=0;

static const char*translate_message(const char*f){
  static const struct{const char*en,*ru;} t[]={
    {"NEED %d MORE %s","НЕ ХВАТАЕТ %d %s"},{"MINER MUST BE ON ORE/COAL","ШАХТУ СТАВЬ НА РУДУ ИЛИ УГОЛЬ"},
    {"OCCUPIED - PRESS X TO REMOVE","ЗАНЯТО - НАЖМИ X ДЛЯ УДАЛЕНИЯ"},{"SILO LOCKED - RESEARCH TECH 8","РАКЕТА ЗАКРЫТА - НУЖНО ИССЛЕДОВАНИЕ 8"},
    {"CANNOT REMOVE LAST HUB","НЕЛЬЗЯ УДАЛИТЬ ПОСЛЕДНИЙ СКЛАД"},{"DROPPED %s","ПРЕДМЕТ НА ЛЕНТЕ: %s"},
    {"BELT FULL OR NO ORE/COAL","ЛЕНТА ЗАНЯТА ИЛИ НЕТ РУДЫ/УГЛЯ"},{"F FEEDS FURN/ASM/LAB/SILO","F ЗАГРУЖАЕТ ПЕЧЬ/СБОРЩИК/ЛАБУ/РАКЕТУ"},
    {"NO NEEDED ITEMS TO FEED","НЕТ ПОДХОДЯЩИХ ПРЕДМЕТОВ ДЛЯ ЗАГРУЗКИ"},{"CRAFTED %dX %s","СОЗДАНО: %d X %s"},
    {"PICKED %s","ВЫБРАНО: %s"},{"RESEARCH: %s","ИССЛЕДОВАНИЕ: %s"},
    {"RESEARCHED: %s!","ИССЛЕДОВАНО: %s!"},{"ROCKET LAUNCHED!","РАКЕТА ЗАПУЩЕНА!"},
    {"PRESS Q AGAIN TO QUIT","НАЖМИ Q ЕЩЁ РАЗ ДЛЯ ВЫХОДА"},{"PAUSED","ПАУЗА"},{"RESUMED","ИГРА ПРОДОЛЖЕНА"},
    {"SAVE LOADED","СОХРАНЕНИЕ ЗАГРУЖЕНО"},{"NO SAVE FOUND","СОХРАНЕНИЕ НЕ НАЙДЕНО"},
    {"GAME SAVED","ИГРА СОХРАНЕНА"},{"ALREADY RESEARCHED","УЖЕ ИССЛЕДОВАНО"},
    {"NEW WORLD CREATED","НОВЫЙ МИР СОЗДАН"},{"WELCOME BACK!","С ВОЗВРАЩЕНИЕМ!"},{"PRESS H FOR HELP","НАЖМИ H ДЛЯ ОБУЧЕНИЯ"}
  };
  if(!lang)return f;
  for(size_t i=0;i<sizeof t/sizeof t[0];i++){if(!strcmp(f,t[i].en))return t[i].ru;}
  return f;
}
static void msgf(const char*f,...){f=translate_message(f);va_list a;va_start(a,f);vsnprintf(msg,sizeof msg,f,a);va_end(a);msgt=65;}
static uint32_t hsh(int x,int y){uint32_t h=(uint32_t)x*374761393u+(uint32_t)y*668265263u+1013904223u;h=(h^(h>>13))*1274126177u;return h^(h>>16);}
static void recompute(void){
  minerIv=28-(G.done[0]?8:0)-(G.done[4]?7:0);
  furnIv=38-(G.done[2]?14:0);
  beltIv=5-(G.done[1]?2:0)-(G.done[6]?1:0);
  asmPct=G.done[5]?60:100;
}
static void patch(int px_,int py_,int r,int res,int base_amt){
  for(int y=py_-r-3;y<=py_+r+3;y++)for(int x=px_-r-3;x<=px_+r+3;x++){
    if(x<1||y<1||x>=MW-1||y>=MH-1)continue;
    int d=(x-px_)*(x-px_)+(y-py_)*(y-py_),lim=r*r+(int)(hsh(x,y)%(r*r/2+1))-r*r/4;
    if(d<lim){G.t[y][x].res=(uint8_t)res;G.t[y][x].res_amt=(uint16_t)(base_amt+(int)(hsh(x+17,y+31)%450));}
  }
}
static void newgame(void){
  memset(&G,0,sizeof G);G.magic=SAVE_MAGIC;G.cur=-1;autosaved_tick=0;
  patch(56,62,5,RES_IRON,750);patch(72,66,5,RES_COPPER,750);patch(63,55,4,RES_COAL,800);
  patch(35,42,6,RES_IRON,900);patch(90,38,6,RES_IRON,900);patch(28,92,7,RES_IRON,1000);patch(95,90,6,RES_IRON,950);patch(50,22,6,RES_IRON,900);
  patch(88,64,6,RES_COPPER,900);patch(40,82,6,RES_COPPER,900);patch(22,26,6,RES_COPPER,950);patch(102,22,6,RES_COPPER,950);patch(66,102,6,RES_COPPER,900);
  patch(32,64,5,RES_COAL,900);patch(84,84,5,RES_COAL,900);patch(72,26,5,RES_COAL,900);patch(20,106,6,RES_COAL,1000);patch(106,68,5,RES_COAL,950);
  for(int y=62;y<=66;y++)for(int x=62;x<=66;x++){G.t[y][x].res=0;G.t[y][x].res_amt=0;}
  G.t[64][64].bld=B_HUB;G.buildings=1;
  G.inv[IPL]=80;G.inv[CPL]=30;G.inv[COAL]=30;G.inv[GEAR]=10;
  G.cx=64;G.cy=64;G.sel=B_BELT;G.dir=1;G.rsel=0;winseen=0;paused=0;recompute();
}

// ---------- simulation ----------
static int acc(int x,int y,int it,int d){
  if(x<0||y<0||x>=MW||y>=MH)return 0;
  Tile*t=TL(x,y);
  switch(t->bld){
    case B_BELT:if(t->item||t->dir==((d+2)&3))return 0;t->item=(uint8_t)it;t->moved=1;return 1;
    case B_SPLIT:if(t->item)return 0;t->item=(uint8_t)it;t->moved=1;return 1;
    case B_BRIDGE:
      if(d==0||d==2){if(t->item)return 0;t->item=(uint8_t)it;t->a=(uint8_t)d;t->moved|=1;return 1;}
      else{if(t->buf[0])return 0;t->buf[0]=(uint8_t)it;t->b=(uint8_t)d;t->moved|=2;return 1;}
    case B_FURN:
      if(it==COAL){if(t->buf[1]>=6)return 0;t->buf[1]++;return 1;}
      if(it!=IORE&&it!=CORE)return 0;
      if(t->b>=6||(t->b&&t->a!=it))return 0;
      t->a=(uint8_t)it;t->b++;return 1;
    case B_ASM:{const Rec*r=&REC[t->a%NREC];
      if(it==r->i1&&t->buf[0]<2*r->n1){t->buf[0]++;return 1;}
      if(r->i2&&it==r->i2&&t->buf[1]<2*r->n2){t->buf[1]++;return 1;}
      return 0;}
    case B_LAB:if(it==RED&&t->buf[0]<20){t->buf[0]++;return 1;}if(it==GRN&&t->buf[1]<20){t->buf[1]++;return 1;}return 0;
    case B_HUB:G.inv[it]++;return 1;
    case B_SILO:{int k=-1;for(int i=0;i<4;i++)if(it==SIT[i])k=i;if(k<0||G.silo[k]>=SREQ[k])return 0;G.silo[k]++;
      if(!G.launched&&G.silo[0]>=SREQ[0]&&G.silo[1]>=SREQ[1]&&G.silo[2]>=SREQ[2]&&G.silo[3]>=SREQ[3]){G.launched=1;G.launch_t=G.ticks;msgf("ROCKET LAUNCHED!");}
      return 1;}
  }
  return 0;
}
static void sim(void){
  G.ticks++;int elec=G.done[3];
  for(int y=0;y<MH;y++)for(int x=0;x<MW;x++){
    Tile*t=TL(x,y);
    switch(t->bld){
      case B_MINER:if(t->res&&t->res_amt>0){if(t->prog<minerIv)t->prog++;
        if(t->prog>=minerIv&&!t->item){uint8_t out=(t->res==RES_IRON)?IORE:(t->res==RES_COPPER)?CORE:COAL;t->item=out;t->prog=0;G.prod[out]++;if(--t->res_amt==0)t->res=0;}}break;
      case B_FURN:if(t->b&&!t->item){
        if(t->buf[0]==0&&t->buf[1]>0){t->buf[1]--;t->buf[0]=10;}
        if(t->buf[0]>0||elec){t->prog+=(uint16_t)((elec&&t->buf[0]>0)?2:1);
          if(t->prog>=furnIv){t->prog=0;t->b--;if(t->buf[0]>0)t->buf[0]--;uint8_t out=(t->a==IORE)?IPL:CPL;t->item=out;G.prod[out]++;}}
      }else if(!t->b)t->prog=0;break;
      case B_ASM:{const Rec*r=&REC[t->a%NREC];
        if(!t->item&&t->buf[0]>=r->n1&&(!r->i2||t->buf[1]>=r->n2)){
          int req=(int)r->time*asmPct/100;if(req<4)req=4;
          if(++t->prog>=req){t->prog=0;t->buf[0]-=r->n1;if(r->i2)t->buf[1]-=r->n2;t->item=r->out;G.prod[r->out]++;}
        }else if(!t->item)t->prog=0;break;}
      case B_LAB:if(G.cur>=0){int nr=G.rp_red[G.cur]<TECH[G.cur].red,ng=G.rp_grn[G.cur]<TECH[G.cur].green;
        if((nr&&t->buf[0]>0)||(ng&&t->buf[1]>0)){if(++t->prog>=36){t->prog=0;
          if(nr&&t->buf[0]>0){t->buf[0]--;G.rp_red[G.cur]++;}if(ng&&t->buf[1]>0){t->buf[1]--;G.rp_grn[G.cur]++;}
          if(G.rp_red[G.cur]>=TECH[G.cur].red&&G.rp_grn[G.cur]>=TECH[G.cur].green){G.done[G.cur]=1;msgf("RESEARCHED: %s!",TECH[G.cur].name);G.cur=-1;recompute();}}
        }else t->prog=0;}else t->prog=0;break;
    }
  }
  if(G.ticks%beltIv)return;
  for(int y=0;y<MH;y++)for(int x=0;x<MW;x++)TL(x,y)->moved=0;
  for(int p=0;p<3;p++)for(int y=0;y<MH;y++)for(int x=0;x<MW;x++){
    Tile*t=TL(x,y);int b=t->bld;
    if(b==B_BRIDGE){
      if(t->item&&!(t->moved&1)){int d=t->a&3;if(acc(x+dx[d],y+dy[d],t->item,d))t->item=0;}
      if(t->buf[0]&&!(t->moved&2)){int d=t->b&3;if(acc(x+dx[d],y+dy[d],t->buf[0],d))t->buf[0]=0;}
      continue;
    }
    if(!t->item||t->moved)continue;
    if(b==B_BELT||b==B_MINER||b==B_FURN||b==B_ASM){int d=t->dir&3;if(acc(x+dx[d],y+dy[d],t->item,d))t->item=0;}
    else if(b==B_SPLIT){int c[3]={t->dir&3,(t->dir+3)&3,(t->dir+1)&3};
      for(int k=0;k<3;k++){int d=c[(t->a+k)%3];if(acc(x+dx[d],y+dy[d],t->item,d)){t->item=0;t->a=(uint8_t)((t->a+k+1)%3);break;}}}
  }
}

// ---------- player actions ----------
static int afford(int b){for(int i=0;i<5;i++)if(G.inv[CI[i]]<COST[b][i]){msgf("NEED %d MORE %s",COST[b][i]-G.inv[CI[i]],ITN[CI[i]]);return 0;}return 1;}
static void place(int x,int y){
  Tile*t=TL(x,y);int b=G.sel;
  if(b==B_SILO&&!G.done[7]){msgf("SILO LOCKED - RESEARCH TECH 8");return;}
  if(b==B_BELT&&t->bld==B_BELT){t->dir=(uint8_t)G.dir;return;}
  if(t->bld){msgf("OCCUPIED - PRESS X TO REMOVE");return;}
  if(b==B_MINER&&!t->res){msgf("MINER MUST BE ON ORE/COAL");return;}
  if(!afford(b))return;
  for(int i=0;i<5;i++)G.inv[CI[i]]-=COST[b][i];
  uint8_t r=t->res;uint16_t ra=t->res_amt;memset(t,0,sizeof *t);
  t->res=r;t->res_amt=ra;t->bld=(uint8_t)b;t->dir=(uint8_t)G.dir;if(b==B_ASM)t->a=(uint8_t)G.rsel;G.buildings++;
}
static void remove_at(int x,int y){
  Tile*t=TL(x,y);int b=t->bld;if(!b)return;
  if(b==B_HUB){int n=0;for(int j=0;j<MH;j++)for(int i=0;i<MW;i++)n+=(TL(i,j)->bld==B_HUB);if(n<2){msgf("CANNOT REMOVE LAST HUB");return;}}
  for(int i=0;i<5;i++)G.inv[CI[i]]+=COST[b][i];
  if(t->item&&b!=B_MINER)G.inv[t->item]++;
  if(b==B_BRIDGE&&t->buf[0])G.inv[t->buf[0]]++;
  uint8_t r=t->res;uint16_t ra=t->res_amt;memset(t,0,sizeof *t);t->res=r;t->res_amt=ra;if(G.buildings>0)G.buildings--;
}
static void handcraft_n(int idx,int count){
  const Rec*r=&REC[idx%NREC];int crafted=0;
  for(int k=0;k<count;k++){if(G.inv[r->i1]<r->n1||(r->i2&&G.inv[r->i2]<r->n2))break;G.inv[r->i1]-=r->n1;if(r->i2)G.inv[r->i2]-=r->n2;G.inv[r->out]++;G.prod[r->out]++;crafted++;}
  if(!crafted){if(r->i2)msgf("%s NEEDS %d %s + %d %s",ITN[r->out],r->n1,ITS[r->i1],r->n2,ITS[r->i2]);else msgf("%s NEEDS %d %s",ITN[r->out],r->n1,ITS[r->i1]);}
  else msgf("CRAFTED %dX %s",crafted,ITN[r->out]);
}
static void feed(int x,int y){
  Tile*t=TL(x,y);
  if(t->bld==B_BELT||t->bld==B_SPLIT){int pref[5]={COAL,IORE,CORE,IPL,CPL};
    for(int k=0;k<5;k++)if(G.inv[pref[k]]>0&&acc(x,y,pref[k],G.dir)){G.inv[pref[k]]--;msgf("DROPPED %s",ITN[pref[k]]);return;}
    msgf("BELT FULL OR NO ORE/COAL");return;}
  if(t->bld!=B_FURN&&t->bld!=B_ASM&&t->bld!=B_LAB&&t->bld!=B_SILO){msgf("F FEEDS FURN/ASM/LAB/SILO");return;}
  int fed=0,last=0;
  for(int p=0;p<4;p++){int did=0;for(int it=1;it<NIT;it++)if(G.inv[it]>0&&acc(x,y,it,0)){G.inv[it]--;fed++;last=it;did=1;break;}if(!did)break;}
  if(fed)msgf("FED %dX %s",fed,ITN[last]);else msgf("NO NEEDED ITEMS TO FEED");
}
static void pipette(int x,int y){
  Tile*t=TL(x,y);if(!t->bld){msgf("NOTHING TO PICK");return;}
  G.sel=t->bld;if(t->bld!=B_HUB&&t->bld!=B_LAB&&t->bld!=B_SILO&&t->bld!=B_BRIDGE)G.dir=t->dir;if(t->bld==B_ASM)G.rsel=t->a%NREC;
  msgf("PICKED %s",BN[G.sel]);
}
static void info(char*o,int n,int x,int y){
  Tile*t=TL(x,y);const char*it=t->item?ITS[t->item]:"-";
  if(lang){
    switch(t->bld){
      case B_BELT:snprintf(o,n,"ЛЕНТА [%c] ПРЕДМЕТ:%s","NESW"[t->dir&3],it);return;
      case B_MINER:{const char*rn=t->res==1?"ЖЕЛЕЗО":t->res==2?"МЕДЬ":t->res==3?"УГОЛЬ":"ПУСТО";snprintf(o,n,"ШАХТА %s (%u) ВЫХОД:%s",rn,t->res_amt,it);return;}
      case B_FURN:snprintf(o,n,"ПЕЧЬ ТОПЛИВО:%d ВХОД:%d %s ВЫХ:%s",t->buf[0]+t->buf[1]*10,t->b,t->b?ITS[t->a]:"-",it);return;
      case B_ASM:{const Rec*r=&REC[t->a%NREC];snprintf(o,n,"СБОРЩИК %s ВХ:%d/%d ВЫХ:%s",ITN[r->out],t->buf[0],t->buf[1],it);return;}
      case B_SPLIT:snprintf(o,n,"ДЕЛИТЕЛЬ [%c] ПРЕДМЕТ:%s","NESW"[t->dir&3],it);return;
      case B_BRIDGE:snprintf(o,n,"МОСТ ВЕРТ:%s ГОР:%s",t->item?ITS[t->item]:"-",t->buf[0]?ITS[t->buf[0]]:"-");return;
      case B_LAB:snprintf(o,n,"ЛАБА КРАСН:%d ЗЕЛ:%d",t->buf[0],t->buf[1]);return;
      case B_HUB:snprintf(o,n,"СКЛАД: ПРЕДМЕТЫ ИДУТ В ИНВЕНТАРЬ");return;
      case B_SILO:snprintf(o,n,"РАКЕТА Ж:%d/%d М:%d/%d Ш:%d/%d З:%d/%d",G.silo[0],SREQ[0],G.silo[1],SREQ[1],G.silo[2],SREQ[2],G.silo[3],SREQ[3]);return;
      default:if(t->res==1)snprintf(o,n,"ЖЕЛЕЗО (%u ОСТАЛОСЬ)",t->res_amt);else if(t->res==2)snprintf(o,n,"МЕДЬ (%u ОСТАЛОСЬ)",t->res_amt);else if(t->res==3)snprintf(o,n,"УГОЛЬ (%u ОСТАЛОСЬ)",t->res_amt);else snprintf(o,n,"ПУСТО (%d,%d)",x,y);return;
    }
  }
  switch(t->bld){
    case B_BELT:snprintf(o,n,"BELT [%c] ITEM:%s","NESW"[t->dir&3],t->item?ITN[t->item]:"EMPTY");break;
    case B_MINER:{const char*rn=t->res==1?"IRON":t->res==2?"COPPER":t->res==3?"COAL":"EMPTY";snprintf(o,n,"MINER ON %s(%u) OUT:%s",rn,t->res_amt,it);break;}
    case B_FURN:if(!G.done[3]&&t->buf[0]==0&&t->buf[1]==0)snprintf(o,n,"FURNACE NEEDS COAL! IN:%dX %s",t->b,t->b?ITS[t->a]:"-");
      else snprintf(o,n,"FURNACE FUEL:%d IN:%dX%s OUT:%s",t->buf[0]+t->buf[1]*10,t->b,t->b?ITS[t->a]:"-",it);
      break;
    case B_ASM:{const Rec*r=&REC[t->a%NREC];snprintf(o,n,"ASM %s IN:%d/%d OUT:%s",ITN[r->out],t->buf[0],t->buf[1],it);break;}
    case B_SPLIT:snprintf(o,n,"SPLITTER [%c] ITEM:%s","NESW"[t->dir&3],it);break;
    case B_BRIDGE:snprintf(o,n,"BRIDGE NS:%s EW:%s",t->item?ITS[t->item]:"-",t->buf[0]?ITS[t->buf[0]]:"-");break;
    case B_LAB:snprintf(o,n,"LAB RED:%d GRN:%d",t->buf[0],t->buf[1]);break;
    case B_HUB:snprintf(o,n,"HUB - ITEMS SENT HERE GO TO INV");break;
    case B_SILO:snprintf(o,n,"SILO G:%d/%d C:%d/%d R:%d/%d P:%d/%d",G.silo[0],SREQ[0],G.silo[1],SREQ[1],G.silo[2],SREQ[2],G.silo[3],SREQ[3]);break;
    default:if(t->res==1)snprintf(o,n,"IRON ORE PATCH (%u LEFT)",t->res_amt);else if(t->res==2)snprintf(o,n,"COPPER ORE PATCH (%u LEFT)",t->res_amt);else if(t->res==3)snprintf(o,n,"COAL VEIN (%u LEFT)",t->res_amt);else snprintf(o,n,"GRASS (%d,%d)",x,y);
  }
}
static const char*objective_hint(void){
  if(G.launched)return "VICTORY! KEEP EXPANDING OR ESC:MENU";
  if(G.done[7])return "GOAL: BUILD SILO(9) & FEED 130 PARTS!";
  int hm=0,hf=0,hl=0;for(int y=0;y<MH;y++)for(int x=0;x<MW;x++){int b=G.t[y][x].bld;if(b==B_MINER)hm=1;if(b==B_FURN)hf=1;if(b==B_LAB)hl=1;}
  if(!hm)return "GOAL: PLACE MINER(2) ON IRON/COAL ORE";
  if(!hf)return "GOAL: ROUTE ORE+COAL TO FURNACE(3) > HUB";
  if(!hl)return lang?"ЦЕЛЬ: ПОСТРОЙ ЛАБУ (7) И НАЖМИ T":"GOAL: BUILD LAB(7) & PRESS T FOR TECH";
  if(G.cur<0)return lang?"ЦЕЛЬ: НАЖМИ T И ВЫБЕРИ ИССЛЕДОВАНИЕ":"PRESS T TO START NEXT RESEARCH! (M:MAP)";
  if(G.cur==7)return lang?"ЦЕЛЬ: СОБЕРИ ПАКЕТЫ И ОТКРОЙ РАКЕТУ":"GOAL: MAKE PACKS TO UNLOCK THE SILO";
  return lang?"ЦЕЛЬ: ПОДАВАЙ КРАСНЫЕ/ЗЕЛЁНЫЕ ПАКЕТЫ В ЛАБУ":"GOAL: FEED RED/GREEN PACKS TO THE LAB";
}

// ---------- drawing ----------
static uint16_t fb[SH][SW];
static void px(int x,int y,uint16_t c){if((unsigned)x<SW&&(unsigned)y<SH)fb[y][x]=c;}
static void rect(int x,int y,int w,int h,uint16_t c){for(int j=0;j<h;j++)for(int i=0;i<w;i++)px(x+i,y+j,c);}
static void box(int x,int y,int w,int h,uint16_t c){rect(x,y,w,1,c);rect(x,y+h-1,w,1,c);rect(x,y,1,h,c);rect(x+w-1,y,1,h,c);}
static void notch(int sx,int sy,int d,uint16_t c){
  switch(d&3){case 0:rect(sx+3,sy,2,2,c);break;case 1:rect(sx+6,sy+3,2,2,c);break;case 2:rect(sx+3,sy+6,2,2,c);break;default:rect(sx,sy+3,2,2,c);}
}
static const char GL[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ /:-+%.!>()[]&,;=?";
static const uint8_t FT[][5]={
  {7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},{7,4,7,1,7},{7,4,7,5,7},{7,1,1,1,1},{7,5,7,5,7},{7,5,7,1,7},
  {2,5,7,5,5},{6,5,6,5,6},{3,4,4,4,3},{6,5,5,5,6},{7,4,6,4,7},{7,4,6,4,4},{3,4,5,5,3},{5,5,7,5,5},{7,2,2,2,7},{1,1,1,5,2},
  {5,5,6,5,5},{4,4,4,4,7},{5,7,7,5,5},{6,5,5,5,5},{2,5,5,5,2},{6,5,6,4,4},{2,5,5,6,3},{6,5,6,5,5},{3,4,2,1,6},{7,2,2,2,2},
  {5,5,5,5,7},{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,2,2,2},{7,1,2,4,7},
  {0,0,0,0,0},{1,1,2,4,4},{0,2,0,2,0},{0,0,7,0,0},{0,2,7,2,0},{5,1,2,4,5},{0,0,0,0,2},{2,2,2,0,2},{4,2,1,2,4},
  {2,4,4,4,2},{2,1,1,1,2},{6,4,4,4,6},{3,1,1,1,3},{2,5,2,5,3},{0,0,0,2,4},{0,2,0,2,4},{0,7,0,7,0},{6,1,2,0,2}
};
static const uint8_t RUFT[][7]={
  {0,6,6,6,6,15,9},{0,15,8,8,15,9,15},{0,14,9,9,14,9,15},{0,15,8,8,8,8,8},{0,14,10,10,10,10,31},
  {0,15,8,8,15,8,15},{10,15,8,8,15,8,15},{0,21,14,14,14,14,21},{0,14,1,1,6,1,15},{0,9,11,11,13,13,9},
  {12,9,11,11,13,13,9},{0,9,10,12,10,10,9},{0,14,10,10,10,10,26},{0,9,15,15,15,9,9},{0,9,9,9,15,9,9},
  {0,6,9,9,9,9,6},{0,15,9,9,9,9,9},{0,15,9,15,8,8,8},{0,7,8,8,8,8,7},{0,31,4,4,4,4,4},
  {0,18,28,12,12,8,24},{0,4,31,21,21,15,4},{0,9,6,6,6,6,9},{0,18,18,18,18,18,31},{0,9,9,9,15,1,1},
  {0,21,21,21,21,21,31},{0,21,21,21,21,21,31},{0,24,8,14,10,10,14},{0,17,17,29,21,21,25},{0,8,8,8,15,9,15},
  {0,14,1,7,1,1,14},{0,14,13,13,13,13,10},{0,30,18,14,10,10,18}
};
static int ru_index(unsigned cp){
  if(cp==0x451)cp=0x401;else if(cp>=0x430&&cp<=0x44f)cp-=0x20;
  if(cp==0x401)return 6;
  if(cp>=0x410&&cp<=0x42f)return (int)(cp-0x410)+(cp>=0x416?1:0);
  return -1;
}
static const char*translate_static(const char*s){
  static const struct{const char*en,*ru;} t[]={
    {"CARDPUTER FACTORY - GUIDE","CARDPUTER FACTORY - СПРАВКА"},{"RESEARCH TREE  ENTER:SELECT  T/ESC:CLOSE","ИССЛЕДОВАНИЯ  ENTER:ВЫБРАТЬ  T/ESC:НАЗАД"},
    {"SELECT RECIPE  ENTER:SET  Z:CRAFT","РЕЦЕПТЫ  ENTER:ВЫБРАТЬ  Z:СОЗДАТЬ"},{"INVENTORY & CRAFTING   Z:CRAFT1  C:CRAFT5","СКЛАД И КРАФТ  Z:1 ШТ  C:5 ШТ"},
    {"WORLD MAP (128X128)","КАРТА МИРА (128X128)"},{"CURSOR: %d, %d","КУРСОР: %d, %d"},{"TIME: %d:%02d  BLDG: %u","ВРЕМЯ: %d:%02d  ЗДАНИЙ: %u"},
    {"TECH DONE: %d/%d","ИССЛЕДОВАНО: %d/%d"},{"WASD/ARROWS: PAN MAP","WASD/СТРЕЛКИ: КАРТА"},{"SPACE/ENTER: JUMP HERE","SPACE/ENTER: ПЕРЕЙТИ"},
    {"M OR ESC: BACK TO GAME","M ИЛИ ESC: НАЗАД"},{"SYSTEM MENU   ESC:RESUME","МЕНЮ   ESC: ПРОДОЛЖИТЬ"},{"CONTINUE","ПРОДОЛЖИТЬ"},
    {"NEW GAME","НОВАЯ ИГРА"},{"HOW TO PLAY","ОБУЧЕНИЕ"},{"QUIT","ВЫХОД"},{"ARROWS/WS:SELECT  ENTER/SPACE:GO","СТРЕЛКИ: ВЫБОР  ENTER: ОК"},
    {"RESUME GAME","ПРОДОЛЖИТЬ"},{"SAVE GAME","СОХРАНИТЬ"},{"LOAD GAME","ЗАГРУЗИТЬ"},{"RESEARCH (T)","ИССЛЕДОВАНИЯ (T)"},
    {"WORLD MAP (M)","КАРТА МИРА (M)"},{"QUIT GAME","ВЫЙТИ ИЗ ИГРЫ"},{"NEW GAME? ENTER=YES!","НОВАЯ ИГРА? ENTER=ДА!"},
    {"ALREADY RESEARCHED","УЖЕ ИССЛЕДОВАНО"},{"PAUSED (P)","ПАУЗА (P)"},{"LANGUAGE","ЯЗЫК"},{"PLACE LAB(7) & FEED RED/GREEN PACKS","ПОСТРОЙ ЛАБУ И ПОДАВАЙ ПАКЕТЫ"},
    {"SETS HANDCRAFT & CURSOR ASSEMBLER","КРАФТ ВРУЧНУЮ И РЕЦЕПТ СБОРЩИКА"},{"1-9:SEL BUILD   E:CYCLE CRAFT   I/ESC:CLOSE","1-9:ЗДАНИЕ E:РЕЦЕПТ I/ESC:НАЗАД"},
    {"T:TECH I:INV M:MAP H:HELP ESC:MENU","T:ТЕХ I:СКЛАД M:КАРТА H:ПОМОЩЬ ESC:МЕНЮ"},{"H:HELP M:MAP ESC:MENU","H:ПОМОЩЬ M:КАРТА ESC:МЕНЮ"},
    {"PRESS T TO START NEXT RESEARCH! (M:MAP)","НАЖМИ T ДЛЯ НОВОГО ИССЛЕДОВАНИЯ"},{"GOAL: PLACE MINER(2) ON IRON/COAL ORE","ЦЕЛЬ: ПОСТАВЬ ШАХТУ (2) НА РУДУ"},
    {"GOAL: ROUTE ORE+COAL TO FURNACE(3) > HUB","ЦЕЛЬ: ВЕДИ РУДУ И УГОЛЬ В ПЕЧЬ (3)"},{"IRON","ЖЕЛЕЗО"},{"COPPER","МЕДЬ"},{"COAL","УГОЛЬ"},
    {"HUB","СКЛАД"},{"MINER","ШАХТА"},{"FURN","ПЕЧЬ"},{"ASM","СБОРЩИК"},{"LAB","ЛАБА"},{"SILO","РАКЕТА"}
  };
  if(!lang)return s;
  for(size_t i=0;i<sizeof t/sizeof t[0];i++){if(!strcmp(s,t[i].en))return t[i].ru;}
  return s;
}
static void txt(int x,int y,uint16_t c,const char*s){
  s=translate_static(s);
  for(size_t n=0;s&&s[n];){
    unsigned char ch=(unsigned char)s[n];
    if(ch<0x80){char a=(char)ch;if(a>='a'&&a<='z')a-=32;const char*q=strchr(GL,a);
      if(q){int i=(int)(q-GL);for(int r=0;r<5;r++)for(int k=0;k<3;k++)if((FT[i][r]>>(2-k))&1)px(x+k,y+r,c);}x+=4;n++;continue;}
    unsigned cp=0;size_t adv=1;
    if((ch&0xE0)==0xC0&&s[n+1]){cp=((unsigned)(ch&31)<<6)|((unsigned char)s[n+1]&63);adv=2;}
    else if((ch&0xF0)==0xE0&&s[n+1]&&s[n+2]){cp=((unsigned)(ch&15)<<12)|(((unsigned char)s[n+1]&63)<<6)|((unsigned char)s[n+2]&63);adv=3;}
    int idx=ru_index(cp);if(idx>=0){for(int rr=0;rr<7;rr++)for(int k=0;k<5;k++)if((RUFT[idx][rr]>>(4-k))&1)px(x+k,y+rr,c);}else{box(x,y+1,4,5,c);}x+=6;n+=adv;
  }
}
static void draw_item_dot(int sx,int sy,int it){
  rect(sx,sy,6,6,ICOL[it]);
  if(it==COAL){box(sx,sy,6,6,RGB(145,150,165));rect(sx+1,sy+1,4,4,RGB(35,38,45));}
  else if(it==RED||it==GRN)px(sx+1,sy,RGB(255,255,255));
  else if(it==GEAR)px(sx+1,sy+1,RGB(110,90,30));
  else if(it==RKT)px(sx+1,sy+1,RGB(255,255,255));
}
static void draw_tile(int tx,int ty,int sx,int sy){
  Tile*t=TL(tx,ty);uint32_t h=hsh(tx,ty),h2=hsh(tx+977,ty+131);
  rect(sx,sy,TS,TS,(h&3)?RGB(26,42,30):RGB(31,49,35));
  if(!(h&12))px(sx+((h>>8)&7),sy+((h>>12)&7),RGB(44,68,46));
  if(t->res){
    uint16_t d=t->res==1?RGB(48,62,84):t->res==2?RGB(88,54,32):RGB(24,26,30);
    uint16_t b=t->res==1?RGB(125,170,225):t->res==2?RGB(230,140,70):RGB(68,72,84);
    rect(sx+1,sy+1,6,6,d);for(int i=0;i<7;i++)px(sx+((h>>(i*4))&7),sy+((h2>>(i*4))&7),b);
  }
  int on=(G.ticks>>1)&1;
  switch(t->bld){
    case B_BELT:{rect(sx,sy,TS,TS,RGB(50,52,60));
      if(t->dir&1){rect(sx,sy,TS,1,RGB(36,38,44));rect(sx,sy+7,TS,1,RGB(36,38,44));}else{rect(sx,sy,1,TS,RGB(36,38,44));rect(sx+7,sy,1,TS,RGB(36,38,44));}
      int ph=(int)(G.ticks*8/beltIv),horiz=t->dir&1,rev=(t->dir==0||t->dir==3);
      for(int i=0;i<8;i++){int lit=rev?(((i+ph)&3)==0):(((i-ph)&3)==0);if(lit){if(horiz)rect(sx+i,sy+2,1,4,RGB(96,102,118));else rect(sx+2,sy+i,4,1,RGB(96,102,118));}}
      if(t->item)draw_item_dot(sx+2,sy+2,t->item);
      break;}
    case B_MINER:rect(sx,sy,TS,TS,RGB(135,112,62));box(sx,sy,TS,TS,RGB(74,60,30));
      rect(sx+2,sy+2,4,4,t->res==1?RGB(120,165,220):t->res==2?RGB(225,135,70):RGB(55,58,66));
      if(t->prog&&t->prog<minerIv)px(sx+(on?3:4),sy+(on?4:3),RGB(255,245,140));
      notch(sx,sy,t->dir,t->item?ICOL[t->item]:RGB(210,210,215));break;
    case B_FURN:rect(sx,sy,TS,TS,RGB(118,58,42));box(sx,sy,TS,TS,RGB(60,28,20));
      if(t->b&&(t->buf[0]>0||G.done[3])){rect(sx+2,sy+2,4,4,on?RGB(255,195,55):RGB(240,115,30));px(sx+3,sy+3,RGB(255,245,190));}
      else{rect(sx+2,sy+2,4,4,RGB(46,24,20));if(!G.done[3]&&t->b&&t->buf[0]==0&&t->buf[1]==0&&((G.ticks>>3)&1))px(sx+3,sy+3,RGB(255,60,60));}
      notch(sx,sy,t->dir,t->item?ICOL[t->item]:RGB(200,200,205));break;
    case B_ASM:rect(sx,sy,TS,TS,RGB(50,80,138));box(sx,sy,TS,TS,RGB(26,42,84));rect(sx+2,sy+2,4,4,ICOL[REC[t->a%NREC].out]);
      if(t->prog&&on)px(sx+1,sy+1,RGB(255,255,255));
      notch(sx,sy,t->dir,t->item?ICOL[t->item]:RGB(200,200,205));break;
    case B_SPLIT:rect(sx,sy,TS,TS,RGB(158,136,42));box(sx,sy,TS,TS,RGB(94,78,20));rect(sx+2,sy+2,4,4,t->item?ICOL[t->item]:RGB(65,54,14));
      notch(sx,sy,t->dir,RGB(245,235,160));notch(sx,sy,t->dir+1,RGB(245,235,160));notch(sx,sy,t->dir+3,RGB(245,235,160));break;
    case B_BRIDGE:rect(sx,sy,TS,TS,RGB(42,46,54));rect(sx+2,sy,4,TS,RGB(64,68,78));rect(sx,sy+2,TS,4,RGB(105,112,126));
      rect(sx,sy+2,TS,1,RGB(150,158,175));rect(sx,sy+5,TS,1,RGB(60,64,72));
      if(t->item)draw_item_dot(sx+2,sy,t->item);
      if(t->buf[0])draw_item_dot(sx+2,sy+2,t->buf[0]);
      break;
    case B_LAB:rect(sx,sy,TS,TS,RGB(102,52,135));box(sx,sy,TS,TS,RGB(54,26,78));
      rect(sx+3,sy+1,2,6,t->prog?(on?RGB(130,255,140):RGB(60,210,235)):RGB(215,220,235));
      rect(sx+2,sy+5,4,2,t->prog?RGB(90,230,190):RGB(215,220,235));break;
    case B_HUB:rect(sx,sy,TS,TS,RGB(34,125,74));box(sx,sy,TS,TS,RGB(18,72,42));rect(sx+2,sy+2,4,4,RGB(175,245,200));
      px(sx+3,sy+3,((G.ticks>>3)&1)?RGB(255,255,255):RGB(40,180,95));break;
    case B_SILO:rect(sx,sy,TS,TS,RGB(160,165,178));box(sx,sy,TS,TS,RGB(82,86,98));rect(sx+2,sy+1,4,3,RGB(225,60,55));rect(sx+3,sy+4,2,3,RGB(65,68,78));
      if(!G.launched&&((G.ticks>>3)&1))px(sx+1,sy+1,RGB(255,220,60));
      break;
  }
}
static void draw_cursor(int sx,int sy){
  int bad=(G.sel==B_MINER&&!TL(G.cx,G.cy)->res&&!TL(G.cx,G.cy)->bld)||(G.sel==B_SILO&&!G.done[7]);
  uint16_t cc=bad?RGB(255,80,80):((G.ticks/5)&1)?RGB(255,230,70):RGB(255,255,255);
  rect(sx,sy,3,1,cc);rect(sx,sy,1,3,cc);rect(sx+5,sy,3,1,cc);rect(sx+7,sy,1,3,cc);
  rect(sx,sy+7,3,1,cc);rect(sx,sy+5,1,3,cc);rect(sx+5,sy+7,3,1,cc);rect(sx+7,sy+5,1,3,cc);
  if(G.sel!=B_HUB&&G.sel!=B_LAB&&G.sel!=B_SILO&&G.sel!=B_BRIDGE)notch(sx,sy,G.dir,cc);
}
static void draw_tech(void){
  char b[96];rect(14,6,292,134,RGB(12,18,40));box(14,6,292,134,RGB(105,130,225));
  txt(20,11,RGB(255,255,255),"RESEARCH TREE  ENTER:SELECT  T/ESC:CLOSE");rect(15,19,290,1,RGB(55,70,120));
  for(int i=0;i<NT;i++){int y=23+i*12;if(i==ti)rect(18,y-1,284,9,RGB(28,42,88));
    uint16_t col=G.done[i]?RGB(95,225,130):(i==G.cur)?RGB(85,225,245):(i==ti)?RGB(255,230,70):RGB(195,205,225);
    if(TECH[i].green)snprintf(b,sizeof b,"%c%-15s R:%2d/%2d G:%2d/%2d %s",i==ti?'>':' ',TECH[i].name,G.rp_red[i],TECH[i].red,G.rp_grn[i],TECH[i].green,G.done[i]?(lang?"ГОТОВО":"DONE"):(i==G.cur?(lang?"АКТИВНО":"ACT"):""));
    else snprintf(b,sizeof b,"%c%-15s R:%2d/%2d         %s",i==ti?'>':' ',TECH[i].name,G.rp_red[i],TECH[i].red,G.done[i]?"DONE":(i==G.cur?"ACT":""));
    txt(22,y+1,col,b);}
  rect(15,120,290,1,RGB(55,70,120));txt(20,124,RGB(255,215,120),TECH[ti].desc);txt(20,131,RGB(145,165,200),"PLACE LAB(7) & FEED RED/GREEN PACKS");
}
static void draw_rec_menu(void){
  char b[96];rect(26,16,268,114,RGB(14,24,42));box(26,16,268,114,RGB(95,160,235));
  txt(32,22,RGB(255,255,255),"SELECT RECIPE  ENTER:SET  Z:CRAFT");rect(27,30,266,1,RGB(55,85,135));
  for(int i=0;i<NREC;i++){int y=35+i*13;if(i==ri)rect(30,y-1,260,10,RGB(28,50,86));
    draw_item_dot(33,y+1,REC[i].out);
    if(REC[i].i2)snprintf(b,sizeof b,"%-11s = %d %s + %d %s",ITN[REC[i].out],REC[i].n1,ITS[REC[i].i1],REC[i].n2,ITS[REC[i].i2]);
    else snprintf(b,sizeof b,"%-11s = %d %s",ITN[REC[i].out],REC[i].n1,ITS[REC[i].i1]);
    txt(41,y+1,i==ri?RGB(255,230,70):RGB(210,220,235),b);}
  txt(32,118,RGB(150,185,220),"SETS HANDCRAFT & CURSOR ASSEMBLER");
}
static void draw_inv(void){
  char b[96];rect(10,6,300,134,RGB(14,22,28));box(10,6,300,134,RGB(95,200,150));
  txt(16,11,RGB(255,255,255),"INVENTORY & CRAFTING   Z:CRAFT1  C:CRAFT5");rect(11,19,298,1,RGB(50,95,80));
  for(int i=1;i<NIT;i++){int col=(i-1)/6,row=(i-1)%6,x=16+col*148,y=24+row*12;
    draw_item_dot(x,y+1,i);snprintf(b,sizeof b,"%-12s %5d",ITN[i],G.inv[i]);txt(x+7,y+1,RGB(220,235,230),b);}
  rect(11,96,298,1,RGB(50,95,80));
  if(lang)snprintf(b,sizeof b,"ПОСТРОЙКА %d:%s ЦЕНА:",G.sel,BN[G.sel]);else snprintf(b,sizeof b,"BUILD %d:%s COST:",G.sel,BN[G.sel]);int cx=16;txt(cx,101,RGB(255,225,110),b);cx+=(int)strlen(b)*4+4;
  for(int i=0;i<5;i++)if(COST[G.sel][i]){snprintf(b,sizeof b,"%d%s ",COST[G.sel][i],ITS[CI[i]]);
    txt(cx,101,G.inv[CI[i]]>=COST[G.sel][i]?RGB(130,235,160):RGB(255,105,105),b);cx+=(int)strlen(b)*4;}
  const Rec*r=&REC[G.rsel%NREC];
  if(r->i2)snprintf(b,sizeof b,"CRAFT[E]:%s (%d %s+%d %s)",ITN[r->out],r->n1,ITS[r->i1],r->n2,ITS[r->i2]);
  else snprintf(b,sizeof b,"CRAFT[E]:%s (%d %s)",ITN[r->out],r->n1,ITS[r->i1]);
  txt(16,113,RGB(150,215,245),b);txt(16,127,RGB(145,170,180),"1-9:SEL BUILD   E:CYCLE CRAFT   I/ESC:CLOSE");
}
static void draw_map(void){
  rect(0,0,SW,SH-26,RGB(10,14,18));int ox=6,oy=8;box(ox-1,oy-1,MW+2,MH+2,RGB(95,120,145));
  for(int y=0;y<MH;y++)for(int x=0;x<MW;x++){
    Tile*t=TL(x,y);uint16_t c=((x^y)&1)?RGB(22,34,25):RGB(26,38,29);
    if(t->res==RES_IRON)c=RGB(75,120,185);else if(t->res==RES_COPPER)c=RGB(195,105,48);else if(t->res==RES_COAL)c=RGB(45,48,54);
    switch(t->bld){
      case B_BELT:c=RGB(125,130,142);break;case B_MINER:c=RGB(230,195,80);break;case B_FURN:c=RGB(255,55,45);break;
      case B_ASM:c=RGB(70,145,245);break;case B_SPLIT:c=RGB(240,220,75);break;case B_BRIDGE:c=RGB(175,180,195);break;
      case B_LAB:c=RGB(195,90,240);break;case B_HUB:c=RGB(70,255,130);break;case B_SILO:c=RGB(255,255,255);break;
    }
    px(ox+x,oy+y,c);
  }
  box(ox+mapx-2,oy+mapy-2,5,5,((G.ticks>>2)&1)?RGB(255,240,70):RGB(255,255,255));
  int rx=144;char b[64];txt(rx,10,RGB(255,255,255),"WORLD MAP (128X128)");rect(rx,18,168,1,RGB(60,75,95));
  snprintf(b,sizeof b,"CURSOR: %d, %d",mapx,mapy);txt(rx,24,RGB(255,225,100),b);
  info(b,sizeof b,mapx,mapy);b[40]='\0';txt(rx,33,RGB(145,205,245),b);
  snprintf(b,sizeof b,"TIME: %d:%02d  BLDG: %u",(int)(G.ticks/FPS/60),(int)(G.ticks/FPS%60),G.buildings);txt(rx,46,RGB(210,220,230),b);
  int dc=0;for(int i=0;i<NT;i++)dc+=G.done[i];snprintf(b,sizeof b,"TECH DONE: %d/%d",dc,NT);txt(rx,56,RGB(120,235,155),b);
  rect(rx,70,5,5,RGB(75,120,185));txt(rx+8,70,RGB(195,210,225),"IRON");
  rect(rx+56,70,5,5,RGB(195,105,48));txt(rx+64,70,RGB(195,210,225),"COPPER");
  rect(rx+114,70,5,5,RGB(45,48,54));box(rx+114,70,5,5,RGB(120,125,135));txt(rx+122,70,RGB(195,210,225),"COAL");
  rect(rx,80,5,5,RGB(70,255,130));txt(rx+8,80,RGB(195,210,225),"HUB");
  rect(rx+56,80,5,5,RGB(230,195,80));txt(rx+64,80,RGB(195,210,225),"MINER");
  rect(rx+114,80,5,5,RGB(255,55,45));txt(rx+122,80,RGB(195,210,225),"FURN");
  rect(rx,90,5,5,RGB(70,145,245));txt(rx+8,90,RGB(195,210,225),"ASM");
  rect(rx+56,90,5,5,RGB(195,90,240));txt(rx+64,90,RGB(195,210,225),"LAB");
  rect(rx+114,90,5,5,RGB(255,255,255));txt(rx+122,90,RGB(195,210,225),"SILO");
  txt(rx,112,RGB(160,185,210),"WASD/ARROWS: PAN MAP");txt(rx,121,RGB(255,225,110),"SPACE/ENTER: JUMP HERE");txt(rx,130,RGB(160,185,210),"M OR ESC: BACK TO GAME");
}
static void draw_sys_menu(void){
  static const char*IT[8]={"RESUME GAME","SAVE GAME","LOAD GAME","RESEARCH (T)","WORLD MAP (M)","NEW GAME","LANGUAGE","QUIT GAME"};
  rect(74,12,172,138,RGB(14,18,30));box(74,12,172,138,RGB(255,210,85));
  txt(84,17,RGB(255,255,255),"SYSTEM MENU   ESC:RESUME");rect(75,25,170,1,RGB(70,80,115));
  for(int i=0;i<8;i++){int y=29+i*14;if(i==smi)rect(80,y-1,160,9,RGB(40,52,85));
    const char*lbl=(i==5&&new_confirm)?"NEW GAME? ENTER=YES!":IT[i];
    txt(86,y+1,(i==5&&new_confirm)?RGB(255,95,95):(i==smi)?RGB(255,230,70):RGB(210,220,235),lbl);}
}
static void draw_help(void){
  static const char*EN[4][11]={
    {"THE LAST OUTPOST","A mining colony has gone silent.","Your ship is damaged. The crew is safe,","but the outpost has no working supply line.","You are the new automation engineer.","Rebuild production, unlock the research","network and launch a rescue rocket.","Every machine matters. Every belt counts.","PAGE 1/4  STORY","UP/DOWN: PAGE   ENTER/H: CLOSE",""},
    {"CONTROLS","WASD / ARROWS: MOVE CURSOR","SPACE / ENTER: PLACE BUILDING","HOLD SPACE + MOVE: BUILD BELT LINE","X / DEL: REMOVE   R: ROTATE","G: COPY BUILDING UNDER CURSOR","1-9: SELECT BUILDING   TAB: NEXT","E: SELECT RECIPE   Z: HANDCRAFT","F: FEED MACHINE   I: INVENTORY","T: RESEARCH   M: MAP   P: PAUSE","PAGE 2/4  UP/DOWN: PAGE"},
    {"RECIPES & PRODUCTION","MINER ON IRON -> FURNACE + COAL.","FURNACE OUTPUT GOES TO THE GREEN HUB.","GEAR = 2 IRON PLATES.","CIRCUIT = 1 IRON + 2 COPPER PLATES.","STEEL = 4 IRON PLATES.","RED PACK = 1 COPPER PLATE + 1 GEAR.","GREEN PACK = 1 CIRCUIT + 1 GEAR.","ROCKET UNIT = 1 STEEL + 2 CIRCUITS.","PRESS E TO PICK A RECIPE; Z TO HANDCRAFT.","PAGE 3/4  UP/DOWN: PAGE"},
    {"RESEARCH & CONVEYORS","PRESS T, PICK A TECH, THEN FEED THE LAB.","RED/GREEN PACKS ARE CONSUMED BY RESEARCH.","BELT ARROW SHOWS THE ITEM DIRECTION.","POINT MINER AND BELTS TOWARD THE NEXT TILE.","A FURNACE NEEDS ORE AND COAL (UNLESS ELECTRIC).","F: FEED THE SELECTED MACHINE FROM INVENTORY.","G: COPY A BUILDING AND ITS DIRECTION.","IF A BELT IS BACKWARDS, SELECT IT AND PRESS R.","ITEMS MOVE ONE TILE PER BELT STEP.","PAGE 4/4  UP/DOWN: PAGE"}
  };
  static const char*RU[4][11]={
    {"ПОСЛЕДНИЙ АВАНПОСТ","Шахтёрская колония замолчала.","Корабль повреждён, экипаж цел,","но снабжение базы остановилось.","Ты — новый инженер автоматизации.","Восстанови производство, открой","исследования и запусти спасательную ракету.","Каждая машина важна. Каждый конвейер тоже.","СТРАНИЦА 1/4  ИСТОРИЯ","ВВЕРХ/ВНИЗ: СТРАНИЦА  ENTER/H: ВЫХОД",""},
    {"УПРАВЛЕНИЕ","WASD / СТРЕЛКИ: ДВИГАТЬ КУРСОР","SPACE / ENTER: ПОСТАВИТЬ ЗДАНИЕ","ЗАЖАТЬ SPACE + ДВИЖЕНИЕ: ЛИНИЯ ЛЕНТ","X / DEL: УДАЛИТЬ   R: ПОВОРОТ","G: СКОПИРОВАТЬ ЗДАНИЕ ПОД КУРСОРОМ","1-9: ВЫБРАТЬ ЗДАНИЕ   TAB: СЛЕДУЮЩЕЕ","E: РЕЦЕПТ   Z: СОЗДАТЬ ВРУЧНУЮ","F: ЗАГРУЗИТЬ МАШИНУ   I: СКЛАД","T: ИССЛЕДОВАНИЯ   M: КАРТА   P: ПАУЗА","СТРАНИЦА 2/4  ВВЕРХ/ВНИЗ: СТРАНИЦА"},
    {"РЕЦЕПТЫ И ПРОИЗВОДСТВО","ШАХТА НА ЖЕЛЕЗЕ -> ПЕЧЬ + УГОЛЬ.","ГОТОВЫЕ ЛИСТЫ ИДУТ НА ЗЕЛЁНЫЙ СКЛАД.","ШЕСТЕРНЯ = 2 ЖЕЛЕЗНЫХ ЛИСТА.","СХЕМА = 1 ЖЕЛЕЗНЫЙ + 2 МЕДНЫХ ЛИСТА.","СТАЛЬ = 4 ЖЕЛЕЗНЫХ ЛИСТА.","КРАСНЫЙ ПАКЕТ = МЕДНЫЙ ЛИСТ + ШЕСТЕРНЯ.","ЗЕЛЁНЫЙ ПАКЕТ = СХЕМА + ШЕСТЕРНЯ.","РАКЕТА = 1 СТАЛЬ + 2 СХЕМЫ.","E: ВЫБРАТЬ РЕЦЕПТ, Z: СОЗДАТЬ ВРУЧНУЮ.","СТРАНИЦА 3/4  ВВЕРХ/ВНИЗ: СТРАНИЦА"},
    {"ИССЛЕДОВАНИЯ И ЛЕНТЫ","НАЖМИ T, ВЫБЕРИ ТЕХНОЛОГИЮ, ЗАГРУЗИ ЛАБУ.","ИССЛЕДОВАНИЕ ПОТРЕБЛЯЕТ КРАСНЫЕ/ЗЕЛЁНЫЕ ПАКЕТЫ.","СТРЕЛКА НА ЛЕНТЕ ПОКАЗЫВАЕТ НАПРАВЛЕНИЕ.","ШАХТА И ЛЕНТЫ ДОЛЖНЫ СМОТРЕТЬ К СЛЕДУЮЩЕЙ КЛЕТКЕ.","ПЕЧИ НУЖНЫ РУДА И УГОЛЬ (КРОМЕ ЭЛЕКТРОПЕЧИ).","F: ЗАГРУЗИТЬ МАШИНУ ИЗ ИНВЕНТАРЯ.","G: СКОПИРОВАТЬ ЗДАНИЕ И ЕГО НАПРАВЛЕНИЕ.","ЕСЛИ ЛЕНТА НАЗАД — ВЫБЕРИ ЕЁ И НАЖМИ R.","ПРЕДМЕТЫ ДВИГАЮТСЯ НА 1 КЛЕТКУ ЗА ШАГ.","СТРАНИЦА 4/4  ВВЕРХ/ВНИЗ: СТРАНИЦА"}
  };
  rect(6,5,308,160,RGB(12,26,22));box(6,5,308,160,RGB(90,210,145));
  const char*(*pages)[11]=lang?RU:EN;const char**L=pages[help_page];
  txt(13,10,RGB(255,255,255),L[0]);rect(7,19,306,1,RGB(45,105,78));
  for(int i=1;i<11;i++)if(L[i]&&*L[i])txt(13,23+(i-1)*11,(i==8||i==10)?RGB(255,225,120):RGB(200,235,215),L[i]);
}
static void draw_title(void){
  for(int j=0;j<SH;j+=8)for(int i=0;i<SW;i+=8)rect(i,j,8,8,((i+j)/8)&1?RGB(18,26,22):RGB(21,31,25));
  for(int x=0;x<SW;x+=8){rect(x,128,8,8,RGB(50,52,60));rect(x+(int)(G.ticks/2)%8,130,1,4,RGB(95,105,125));
    if((x/8)%5==0)draw_item_dot(x+2,130,1+((x/40)%(NIT-1)));}
  rect(36,16,248,106,RGB(12,16,28));box(36,16,248,106,RGB(255,195,70));box(38,18,244,102,RGB(85,100,145));
  txt(126,26,RGB(255,215,75),"CARDPUTER FACTORY");txt(108,35,RGB(135,190,235),"POCKET AUTOMATION SIM V2.0");
  rect(46,44,228,1,RGB(65,80,115));
  const char*opts[5]={"CONTINUE","NEW GAME","HOW TO PLAY","QUIT",lang?"ЯЗЫК: РУССКИЙ":"LANGUAGE: ENGLISH"};
  for(int i=0;i<5;i++){int y=48+i*12;if(i==0&&!has_save)continue;
    if(i==smi)rect(60,y-1,200,10,RGB(35,50,82));
    txt(70,y+1,(i==smi)?RGB(255,230,70):RGB(210,220,235),opts[i]);
    if(i==0&&has_save){char sb[40];int dc=0;for(int k=0;k<NT;k++)dc+=preview_save.done[k];
      snprintf(sb,sizeof sb,"%d:%02d  TECH %d/%d",(int)(preview_save.ticks/FPS/60),(int)(preview_save.ticks/FPS%60),dc,NT);
      txt(140,y+1,RGB(120,225,155),sb);}}
  txt(82,112,RGB(150,165,190),lang?"ENTER: ВЫБРАТЬ  L: ЯЗЫК":"ENTER: SELECT  L: LANGUAGE");
}
static void render(void){
  if(screen==SCR_TITLE){draw_title();return;}
  for(int j=0;j<VH;j++)for(int i=0;i<VW;i++)draw_tile(G.camx+i,G.camy+j,i*TS,j*TS);
  draw_cursor((G.cx-G.camx)*TS,(G.cy-G.camy)*TS);
  rect(0,144,SW,26,RGB(13,17,25));rect(0,144,SW,1,RGB(70,84,110));
  char b[128],c[128];
  if(lang)snprintf(b,sizeof b,"%d:%s %c Ж:%d М:%d У:%d С:%d %s",G.sel,BN[G.sel],"NESW"[G.dir&3],G.inv[IPL],G.inv[CPL],G.inv[COAL],G.inv[STL],paused?"ПАУЗА":"РАБОТА");
  else snprintf(b,sizeof b,"%d:%s %c  FE:%d CU:%d C:%d S:%d  %s",G.sel,BN[G.sel],"NESW"[G.dir&3],G.inv[IPL],G.inv[CPL],G.inv[COAL],G.inv[STL],paused?"PAUSE":"RUN");
  txt(2,146,RGB(240,244,252),b);info(c,sizeof c,G.cx,G.cy);txt(2,153,RGB(130,200,245),c);
  if(msgt>0)txt(2,160,RGB(255,205,95),msg);
  else if(G.cur>=0){int tot=TECH[G.cur].red+TECH[G.cur].green,got=G.rp_red[G.cur]+G.rp_grn[G.cur];
    if(lang)snprintf(b,sizeof b,"ТЕХ:%s %d/%d H:ПОМОЩЬ M:КАРТА ESC:МЕНЮ",TECH[G.cur].name,got,tot);
    else snprintf(b,sizeof b,"TECH:%s %d/%d  H:HELP M:MAP ESC:MENU",TECH[G.cur].name,got,tot);
    txt(2,160,RGB(115,230,155),b);
    rect(2,167,SW-4,2,RGB(30,40,55));if(tot>0)rect(2,167,(SW-4)*got/tot,2,RGB(80,225,140));}
  else{const char*hint=objective_hint();txt(2,160,RGB(175,190,210),hint?hint:"T:TECH I:INV M:MAP H:HELP ESC:MENU");}
  if(paused&&screen==SCR_PLAY){rect(110,58,100,24,RGB(12,16,28));box(110,58,100,24,RGB(255,205,85));txt(126,67,RGB(255,220,105),"PAUSED (P)");}
  if(screen==SCR_TECH)draw_tech();else if(screen==SCR_REC)draw_rec_menu();else if(screen==SCR_INV)draw_inv();
  else if(screen==SCR_MAP)draw_map();else if(screen==SCR_MENU)draw_sys_menu();else if(screen==SCR_HELP)draw_help();
  if(G.launched){int age=(int)(G.ticks-G.launch_t);
    if(age<120){int ry=138-age*2;rect(158,ry,4,14,RGB(240,240,245));rect(158,ry,4,3,RGB(230,60,55));rect(157,ry+14,6,3+(age&3),RGB(255,175,45));}
    if(!winseen){rect(38,30,244,80,RGB(12,14,34));box(38,30,244,80,RGB(255,220,75));
      txt(66,38,RGB(255,230,85),"ROCKET LAUNCHED! YOU WIN!");
      snprintf(b,sizeof b,"TIME: %d:%02d   BUILDINGS: %u",(int)(G.launch_t/FPS/60),(int)(G.launch_t/FPS%60),G.buildings);txt(56,52,RGB(255,255,255),b);
      snprintf(b,sizeof b,"PLATES:%d  CIRCUITS:%d  ROCKETS:%d",G.prod[IPL]+G.prod[CPL],G.prod[CIRC],G.prod[RKT]);txt(48,63,RGB(140,220,245),b);
      txt(66,86,RGB(175,185,210),"PRESS SPACE OR ENTER TO CONTINUE");}}
}

// ---------- fb output ----------
static int fbfd=-1;static uint8_t*fbm,*tmp;static struct fb_var_screeninfo vi;static struct fb_fix_screeninfo fi;static size_t fbsz;
static void conv(uint8_t*d){
  int bp=vi.bits_per_pixel/8,sw=(bp==2&&vi.red.offset!=11),sx=(int)vi.xres/SW,sy=(int)vi.yres/SH,sc=sx<sy?sx:sy;
  if(sc<1)sc=1;
  int ox=((int)vi.xres-SW*sc)/2,oy=((int)vi.yres-SH*sc)/2;
  if(ox<0)ox=0;
  if(oy<0)oy=0;
  if(sc==1&&ox==0&&oy==0){
    int w=vi.xres<SW?(int)vi.xres:SW,h=vi.yres<SH?(int)vi.yres:SH;
    for(int y=0;y<h;y++){uint8_t*r=d+(size_t)y*fi.line_length;
      if(bp==2){if(!sw)memcpy(r,fb[y],(size_t)w*2);else for(int x=0;x<w;x++){uint16_t c=fb[y][x];((uint16_t*)r)[x]=(uint16_t)(((c&0x1F)<<11)|(c&0x07E0)|(c>>11));}}
      else if(bp==4)for(int x=0;x<w;x++){uint16_t c=fb[y][x];uint32_t R=(c>>8)&0xF8,Gc=(c>>3)&0xFC,B=(c<<3)&0xF8;((uint32_t*)r)[x]=(R<<vi.red.offset)|(Gc<<vi.green.offset)|(B<<vi.blue.offset);}}
    return;
  }
  for(int y=0;y<SH;y++)for(int ry=0;ry<sc;ry++){int dy_=oy+y*sc+ry;if(dy_>=(int)vi.yres)continue;uint8_t*r=d+(size_t)dy_*fi.line_length;
    for(int x=0;x<SW;x++){uint16_t c=fb[y][x],c16=sw?(uint16_t)(((c&0x1F)<<11)|(c&0x07E0)|(c>>11)):c;uint32_t c32=0;
      if(bp==4){uint32_t R=(c>>8)&0xF8,Gc=(c>>3)&0xFC,B=(c<<3)&0xF8;c32=(R<<vi.red.offset)|(Gc<<vi.green.offset)|(B<<vi.blue.offset);}
      for(int rx=0;rx<sc;rx++){int dx_=ox+x*sc+rx;if(dx_>=(int)vi.xres)continue;if(bp==2)((uint16_t*)r)[dx_]=c16;else((uint32_t*)r)[dx_]=c32;}}}
}
static int fb_open(void){
  const char*cands[3]={getenv("FBDEV"),"/dev/fb_lcd","/dev/fb0"},*used=NULL;
  for(int i=0;i<3;i++){if(!cands[i]||!*cands[i])continue;int fd=open(cands[i],O_RDWR);if(fd>=0){fbfd=fd;used=cands[i];break;}}
  if(fbfd<0){perror("open framebuffer");return -1;}
  if(ioctl(fbfd,FBIOGET_VSCREENINFO,&vi)<0||ioctl(fbfd,FBIOGET_FSCREENINFO,&fi)<0){perror("fb ioctl");close(fbfd);fbfd=-1;return -1;}
  if((vi.bits_per_pixel!=16&&vi.bits_per_pixel!=32)||!vi.xres||!vi.yres||fi.line_length<(uint64_t)vi.xres*(vi.bits_per_pixel/8)||vi.yres>SIZE_MAX/fi.line_length){fprintf(stderr,"unsupported framebuffer geometry/depth\n");close(fbfd);fbfd=-1;return -1;}
  fbsz=(size_t)fi.line_length*vi.yres;void*m=mmap(0,fbsz,PROT_READ|PROT_WRITE,MAP_SHARED,fbfd,0);
  if(m==MAP_FAILED){fbm=0;tmp=calloc(1,fbsz);if(!tmp){perror("framebuffer buffer allocation");close(fbfd);fbfd=-1;return -1;}}else{fbm=m;memset(fbm,0,fbsz);}
  fprintf(stderr,"fb(%s): %ux%u %ubpp stride %u\n",used,vi.xres,vi.yres,vi.bits_per_pixel,fi.line_length);return 0;
}
static void present(void){if(fbfd<0)return;if(fbm)conv(fbm);else{conv(tmp);if(pwrite(fbfd,tmp,fbsz,0)<0){}}}

// ---------- input ----------
static int kfd[8],nk;static uint8_t down[768],edge[768],hold[768];
static void open_inputs(void){
  for(int i=0;i<32&&nk<8;i++){char p[40];snprintf(p,sizeof p,"/dev/input/event%d",i);int fd=open(p,O_RDONLY|O_NONBLOCK);if(fd<0)continue;
    unsigned char ev=0;uint8_t bits[KEY_MAX/8+1];memset(bits,0,sizeof bits);
    if(ioctl(fd,EVIOCGBIT(0,sizeof ev),&ev)<0||!(ev&(1<<EV_KEY))||ioctl(fd,EVIOCGBIT(EV_KEY,sizeof bits),bits)<0||!(bits[KEY_A/8]&(1<<(KEY_A%8)))){close(fd);continue;}
    if(ioctl(fd,EVIOCGRAB,1)<0){}kfd[nk++]=fd;}
}
static int64_t now_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return(int64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static void pump(int ms){
  struct pollfd p[8];for(int i=0;i<nk;i++){p[i].fd=kfd[i];p[i].events=POLLIN;p[i].revents=0;}poll(p,nk,ms);
  for(int i=0;i<nk;i++)if(p[i].revents&POLLIN){struct input_event e[32];ssize_t n;
    while((n=read(kfd[i],e,sizeof e))>0)for(int j=0;j<(int)(n/sizeof e[0]);j++)
      if(e[j].type==EV_KEY&&e[j].code<768){if(e[j].value==1){down[e[j].code]=1;edge[e[j].code]=1;}else if(e[j].value==0)down[e[j].code]=0;}}
}
static int rep(int k){if(edge[k]){hold[k]=0;return 1;}if(down[k]){if(++hold[k]>7&&!(hold[k]&1))return 1;}else hold[k]=0;return 0;}
static const int KU[]={KEY_UP,KEY_W,KEY_SEMICOLON},KR[]={KEY_RIGHT,KEY_D,KEY_SLASH},KD[]={KEY_DOWN,KEY_S,KEY_DOT},KL[]={KEY_LEFT,KEY_A,KEY_COMMA};
static int grp(const int*k){int r=0;for(int i=0;i<3;i++)r|=rep(k[i]);return r;}

// ---------- save / load ----------
static const char*user_home(void){
  const char*su=getenv("SUDO_USER");if(geteuid()==0&&su&&*su){struct passwd*pw=getpwnam(su);if(pw&&pw->pw_dir&&*pw->pw_dir)return pw->pw_dir;}
  const char*h=getenv("HOME");return(h&&*h)?h:".";
}
static const char*lang_path(void){static char path[512];snprintf(path,sizeof path,"%s/.config/cardputer-factory/lang.cfg",user_home());return path;}
static void load_language(void){FILE*f=fopen(lang_path(),"r");if(!f)return;int v=fgetc(f);fclose(f);if(v=='1')lang=1;else if(v=='0')lang=0;}
static void toggle_language(void){lang=!lang;char path[512],dir[512];snprintf(path,sizeof path,"%s",lang_path());snprintf(dir,sizeof dir,"%s",path);char*q=strrchr(dir,'/');if(q){*q='\0';for(char*z=dir+1;*z;z++)if(*z=='/'){*z='\0';mkdir(dir,0755);*z='/';}mkdir(dir,0755);}FILE*f=fopen(path,"w");if(f){fprintf(f,"%d\n",lang);fclose(f);if(geteuid()==0&&getenv("SUDO_USER")){struct passwd*pw=getpwnam(getenv("SUDO_USER"));if(pw)chown(path,pw->pw_uid,pw->pw_gid);}}}
static const char*save_path(void){const char*p=getenv("CZF_SAVE");if(p&&*p)return p;static char path[512];snprintf(path,sizeof path,"%s/.local/share/cardputer-factory/factory.sav",user_home());return path;}
static void save(void){
  if(screen==SCR_TITLE)return;
  char path[600],tmpf[640],dir[600];snprintf(path,sizeof path,"%s",save_path());snprintf(dir,sizeof dir,"%s",path);
  char*sl=strrchr(dir,'/');if(sl){*sl='\0';for(char*q=dir+1;*q;q++)if(*q=='/'){*q='\0';mkdir(dir,0755);*q='/';}if(*dir)mkdir(dir,0755);}
  snprintf(tmpf,sizeof tmpf,"%s.tmp",path);G.magic=SAVE_MAGIC;FILE*f=fopen(tmpf,"wb");
  if(!f){fprintf(stderr,"save: %s: %s\n",tmpf,strerror(errno));return;}
  int ok=fwrite(&G,sizeof G,1,f)==1&&fflush(f)==0&&fsync(fileno(f))==0;if(fclose(f)!=0)ok=0;
  if(ok&&rename(tmpf,path)==0){
    if(geteuid()==0&&getenv("SUDO_USER")){struct passwd*pw=getpwnam(getenv("SUDO_USER"));if(pw)if(chown(path,pw->pw_uid,pw->pw_gid)<0){}}
    has_save=1;preview_save=G;msgf("GAME SAVED");
  }else unlink(tmpf);
}
static int validate_game(const Game*g){
  if(g->magic!=SAVE_MAGIC||g->cx<0||g->cx>=MW||g->cy<0||g->cy>=MH||g->cur<-1||g->cur>=NT||g->sel<=0||g->sel>=NB||g->dir<0||g->dir>=4||g->rsel<0||g->rsel>=NREC)return 0;
  for(int y=0;y<MH;y++)for(int x=0;x<MW;x++){const Tile*t=&g->t[y][x];if(t->bld>=NB||t->res>3||t->item>=NIT)return 0;}
  return 1;
}
static int peek_save(Game*out){FILE*f=fopen(save_path(),"rb");if(!f)return 0;int ok=fread(out,sizeof*out,1,f)==1&&fgetc(f)==EOF&&validate_game(out);fclose(f);return ok;}
static int load(void){static Game tmpg;if(!peek_save(&tmpg))return 0;G=tmpg;autosaved_tick=G.ticks;winseen=G.launched?1:0;recompute();return 1;}

// ---------- input handling ----------
static void step_input(void){
  int mv[4]={grp(KU),grp(KR),grp(KD),grp(KL)},md=-1;for(int i=0;i<4;i++)if(mv[i]){md=i;break;}
  int ent=edge[KEY_ENTER]||edge[KEY_SPACE];
  if(G.launched&&!winseen&&screen==SCR_PLAY){if(ent)winseen=1;return;}
  if(screen==SCR_TITLE){
    int min_opt=has_save?0:1;if(smi<min_opt)smi=min_opt;if(md==0&&smi>min_opt)smi--;if(md==2&&smi<4)smi++;
    if(edge[KEY_L])toggle_language();
    if(ent){if(smi==0&&has_save){load();screen=SCR_PLAY;msgf("WELCOME BACK!");}else if(smi==1){newgame();screen=SCR_PLAY;prev_screen=SCR_PLAY;help_page=0;screen=SCR_HELP;msgf("PRESS H FOR HELP");}
      else if(smi==2){prev_screen=SCR_TITLE;help_page=0;screen=SCR_HELP;}else if(smi==3)run=0;else if(smi==4)toggle_language();}
    if(edge[KEY_Q]||edge[KEY_ESC])run=0;
    return;
  }
  if(screen==SCR_TECH){
    if(md==0&&ti>0)ti--;
    if(md==2&&ti<NT-1)ti++;
    if(ent){if(G.done[ti])msgf("ALREADY RESEARCHED");else{G.cur=ti;msgf("RESEARCH: %s",TECH[ti].name);screen=SCR_PLAY;}}
    if(edge[KEY_T]||edge[KEY_ESC])screen=SCR_PLAY;
    return;
  }
  if(screen==SCR_REC){
    if(md==0&&ri>0)ri--;
    if((md==2||edge[KEY_E])&&ri<NREC-1)ri++;else if(edge[KEY_E]&&ri==NREC-1)ri=0;
    if(ent){G.rsel=ri;Tile*t=TL(G.cx,G.cy);if(t->bld==B_ASM){t->a=(uint8_t)G.rsel;t->buf[0]=t->buf[1]=0;t->prog=0;}msgf("RECIPE: %s",ITN[REC[G.rsel].out]);screen=SCR_PLAY;}
    if(rep(KEY_Z)){G.rsel=ri;handcraft_n(G.rsel,1);}if(edge[KEY_ESC])screen=SCR_PLAY;return;
  }
  if(screen==SCR_INV){
    for(int k=KEY_1;k<=KEY_9;k++)if(edge[k])G.sel=k-KEY_1+1;
    if(edge[KEY_E])G.rsel=(G.rsel+1)%NREC;
    if(rep(KEY_Z)||ent)handcraft_n(G.rsel,1);
    if(rep(KEY_C))handcraft_n(G.rsel,5);
    if(edge[KEY_I]||edge[KEY_ESC])screen=SCR_PLAY;
    return;
  }
  if(screen==SCR_MAP){
    if(mv[0])mapy-=3;
    if(mv[2])mapy+=3;
    if(mv[1])mapx+=3;
    if(mv[3])mapx-=3;
    if(mapx<0)mapx=0;
    if(mapx>=MW)mapx=MW-1;
    if(mapy<0)mapy=0;
    if(mapy>=MH)mapy=MH-1;
    if(ent){G.cx=mapx;G.cy=mapy;screen=SCR_PLAY;}if(edge[KEY_M]||edge[KEY_ESC])screen=SCR_PLAY;return;
  }
  if(screen==SCR_MENU){
    if(md==0&&smi>0){smi--;new_confirm=0;}if(md==2&&smi<7){smi++;new_confirm=0;}
    if(ent){switch(smi){
      case 0:screen=SCR_PLAY;break;case 1:save();screen=SCR_PLAY;break;
      case 2:if(load())msgf("SAVE LOADED");else msgf("NO SAVE FOUND");screen=SCR_PLAY;break;
      case 3:screen=SCR_TECH;break;case 4:mapx=G.cx;mapy=G.cy;screen=SCR_MAP;break;
      case 5:if(!new_confirm)new_confirm=1;else{newgame();new_confirm=0;screen=SCR_PLAY;help_page=0;prev_screen=SCR_PLAY;screen=SCR_HELP;msgf("NEW WORLD CREATED");}break;
      case 6:toggle_language();break;
      case 7:run=0;break;}}
    if(edge[KEY_ESC]){new_confirm=0;screen=SCR_PLAY;}return;
  }
  if(screen==SCR_HELP){if(md==0&&help_page>0)help_page--;if(md==2&&help_page<3)help_page++;
    if(edge[KEY_H]||edge[KEY_ESC]||ent)screen=prev_screen;
    return;}

  int pd=down[KEY_SPACE]||down[KEY_ENTER],re=edge[KEY_X]||edge[KEY_BACKSPACE]||edge[KEY_DELETE],rd=down[KEY_X]||down[KEY_BACKSPACE]||down[KEY_DELETE];
  for(int k=KEY_1;k<=KEY_9;k++)if(edge[k])G.sel=k-KEY_1+1;
  if(edge[KEY_TAB])G.sel=G.sel%(NB-1)+1;
  if(edge[KEY_R]){G.dir=(G.dir+1)&3;Tile*t=TL(G.cx,G.cy);if(t->bld&&t->bld!=B_HUB&&t->bld!=B_LAB&&t->bld!=B_SILO&&t->bld!=B_BRIDGE)t->dir=(uint8_t)G.dir;}
  if(edge[KEY_E]){ri=G.rsel;screen=SCR_REC;return;}
  if(rep(KEY_Z))handcraft_n(G.rsel,1);
  if(rep(KEY_F))feed(G.cx,G.cy);
  if(edge[KEY_G])pipette(G.cx,G.cy);
  if(edge[KEY_T]){screen=SCR_TECH;return;}if(edge[KEY_I]){screen=SCR_INV;return;}if(edge[KEY_M]){mapx=G.cx;mapy=G.cy;screen=SCR_MAP;return;}
  if(edge[KEY_H]){prev_screen=SCR_PLAY;help_page=0;screen=SCR_HELP;return;}if(edge[KEY_L]){toggle_language();msgf(lang?"РУССКИЙ ЯЗЫК":"ENGLISH LANGUAGE");}if(edge[KEY_ESC]){smi=0;new_confirm=0;screen=SCR_MENU;return;}
  if(edge[KEY_P]){paused=!paused;msgf(paused?"PAUSED":"RESUMED");}if(edge[KEY_F5])save();if(edge[KEY_F9]){if(load())msgf("SAVE LOADED");else msgf("NO SAVE FOUND");}
  if(edge[KEY_Q]){if(qarm>0)run=0;else{qarm=40;msgf("PRESS Q AGAIN TO QUIT");}}if(qarm>0)qarm--;
  if(ent)place(G.cx,G.cy);
  if(re)remove_at(G.cx,G.cy);
  if(md>=0){int ox=G.cx,oy=G.cy;G.cx+=dx[md];G.cy+=dy[md];if(G.cx<0)G.cx=0;if(G.cy<0)G.cy=0;if(G.cx>=MW)G.cx=MW-1;if(G.cy>=MH)G.cy=MH-1;
    if(G.cx!=ox||G.cy!=oy){if(pd){if(G.sel==B_BELT){Tile*o=TL(ox,oy);if(o->bld==B_BELT)o->dir=(uint8_t)md;G.dir=md;}place(G.cx,G.cy);}else if(rd)remove_at(G.cx,G.cy);}}
}
static void camera(void){
  if(G.cx<G.camx+3)G.camx=G.cx-3;
  if(G.cx>G.camx+VW-4)G.camx=G.cx-(VW-4);
  if(G.cy<G.camy+3)G.camy=G.cy-3;
  if(G.cy>G.camy+VH-4)G.camy=G.cy-(VH-4);
  if(G.camx<0)G.camx=0;
  if(G.camy<0)G.camy=0;
  if(G.camx>MW-VW)G.camx=MW-VW;
  if(G.camy>MH-VH)G.camy=MH-VH;
}

// ---------- PNG icon generator & Cardputer Zero APPLaunch installer ----------
static uint32_t crc32_buf(const uint8_t*buf,size_t len){uint32_t c=0xFFFFFFFFu;for(size_t i=0;i<len;i++){c^=buf[i];for(int k=0;k<8;k++)c=(c&1)?(0xEDB88320u^(c>>1)):(c>>1);}return c^0xFFFFFFFFu;}
static void put_be32(uint8_t*p,uint32_t v){p[0]=(uint8_t)(v>>24);p[1]=(uint8_t)(v>>16);p[2]=(uint8_t)(v>>8);p[3]=(uint8_t)v;}
static void write_chunk(FILE*f,const char*tag,const uint8_t*data,uint32_t len){
  uint8_t hdr[8];put_be32(hdr,len);memcpy(hdr+4,tag,4);fwrite(hdr,1,8,f);if(len)fwrite(data,1,len,f);
  uint8_t*ci=malloc(4+len),cb[4];memcpy(ci,tag,4);if(len)memcpy(ci+4,data,len);put_be32(cb,crc32_buf(ci,4+len));fwrite(cb,1,4,f);free(ci);
}
static int write_icon_png(const char*path){
  const int W=96,H=96;uint8_t rgba[96*96*4];
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){
    int dx_=x-48,dy_=y-48,ax=dx_<0?-dx_:dx_,ay=dy_<0?-dy_:dy_;uint8_t r=18,g=24,b=38,a=255;
    if(ax>43||ay>43||(ax>36&&ay>36&&(ax-36)*(ax-36)+(ay-36)*(ay-36)>49))a=0;
    else if(ax>=40||ay>=40){r=255;g=195;b=65;}
    else{if((x%16==0)||(y%16==0)){r=26;g=34;b=52;}
      if(y>=70&&y<=82){r=55;g=58;b=68;if((x/6)%2==0&&y>=73&&y<=79){r=95;g=104;b=120;}}
      int gx=x-48,gy=y-42,agx=gx<0?-gx:gx,agy=gy<0?-gy:gy,gr2=gx*gx+gy*gy;
      if(gr2>=120&&(gr2<=440||(gr2<=676&&(agx<=4||agy<=4||(agx-agy<=5&&agy-agx<=5))))){r=240;g=185;b=55;if(gr2<210){r=170;g=122;b=30;}}
      if(gr2<=100){r=255;g=115;b=40;}if(gr2<=36){r=255;g=230;b=120;}
      if(x>=20&&x<=28&&y>=72&&y<=80){r=225;g=230;b=240;}if(x>=44&&x<=52&&y>=72&&y<=80){r=240;g=65;b=70;}if(x>=68&&x<=76&&y>=72&&y<=80){r=115;g=240;b=75;}}
    size_t idx=((size_t)y*W+x)*4;rgba[idx]=r;rgba[idx+1]=g;rgba[idx+2]=b;rgba[idx+3]=a;
  }
  FILE*f=fopen(path,"wb");if(!f)return-1;
  const uint8_t sig[8]={137,80,78,71,13,10,26,10};fwrite(sig,1,8,f);
  uint8_t ihdr[13]={0};put_be32(ihdr,W);put_be32(ihdr+4,H);ihdr[8]=8;ihdr[9]=6;write_chunk(f,"IHDR",ihdr,13);
  size_t raw_row=1+(size_t)W*4,raw_len=raw_row*H;uint8_t*raw=malloc(raw_len);uint32_t s1=1,s2=0;
  for(int y=0;y<H;y++){raw[y*raw_row]=0;memcpy(raw+y*raw_row+1,rgba+(size_t)y*W*4,(size_t)W*4);
    for(size_t k=0;k<raw_row;k++){s1=(s1+raw[y*raw_row+k])%65521u;s2=(s2+s1)%65521u;}}
  uint8_t*zbuf=malloc(raw_len+64);size_t zp=0,off=0;zbuf[zp++]=0x78;zbuf[zp++]=0x01;
  while(off<raw_len){size_t bl=raw_len-off;if(bl>32768)bl=32768;int last=(off+bl==raw_len);
    zbuf[zp++]=last?0x01:0x00;zbuf[zp++]=(uint8_t)(bl&0xFF);zbuf[zp++]=(uint8_t)((bl>>8)&0xFF);
    uint16_t nl=(uint16_t)(~bl);zbuf[zp++]=(uint8_t)(nl&0xFF);zbuf[zp++]=(uint8_t)((nl>>8)&0xFF);
    memcpy(zbuf+zp,raw+off,bl);zp+=bl;off+=bl;}
  put_be32(zbuf+zp,(s2<<16)|s1);zp+=4;write_chunk(f,"IDAT",zbuf,(uint32_t)zp);write_chunk(f,"IEND",NULL,0);
  free(raw);free(zbuf);fclose(f);return 0;
}
static int copy_file(const char*src,const char*dst,mode_t mode){
  struct stat ss,ds;
  if(stat(src,&ss)==0&&stat(dst,&ds)==0&&ss.st_dev==ds.st_dev&&ss.st_ino==ds.st_ino)return chmod(dst,mode);
  FILE*in=fopen(src,"rb");if(!in)return-1;
  FILE*out=fopen(dst,"wb");if(!out){fclose(in);return-1;}
  char buf[8192];size_t n;int ok=1;
  while((n=fread(buf,1,sizeof buf,in))>0){if(fwrite(buf,1,n,out)!=n){ok=0;break;}}
  if(ferror(in))ok=0;
  if(fflush(out)!=0||fsync(fileno(out))!=0)ok=0;
  if(fclose(out)!=0)ok=0;
  if(fclose(in)!=0)ok=0;
  if(ok&&chmod(dst,mode)==0)return 0;
  unlink(dst);return-1;
}
static int do_install(const char*self){
  if(geteuid()!=0){fprintf(stderr,"Run with sudo: sudo %s --install\n",self);return 1;}
  if(copy_file(self,"/usr/local/bin/cardputer-factory",0755)==0)printf("Installed /usr/local/bin/cardputer-factory\n");
  struct stat st;
  if(stat("/usr/share/APPLaunch",&st)==0&&S_ISDIR(st.st_mode)){
    mkdir("/usr/share/APPLaunch/bin",0755);mkdir("/usr/share/APPLaunch/applications",0755);
    mkdir("/usr/share/APPLaunch/share",0755);mkdir("/usr/share/APPLaunch/share/images",0755);
    copy_file(self,"/usr/share/APPLaunch/bin/cardputer-factory",0755);
    write_icon_png("/usr/share/APPLaunch/share/images/cardputer-factory.png");
    FILE*df=fopen("/usr/share/APPLaunch/applications/cardputer-factory.desktop","w");
    if(df){fprintf(df,"[Desktop Entry]\nName=Factory\nExec=/usr/bin/sudo -n -- /usr/share/APPLaunch/bin/cardputer-factory\nTerminal=false\nIcon=share/images/cardputer-factory.png\n");fclose(df);}
    const char*su=getenv("SUDO_USER");
    if(su&&*su&&stat("/etc/sudoers.d",&st)==0){FILE*sf=fopen("/etc/sudoers.d/cardputer-factory","w");
      if(sf){fprintf(sf,"%s ALL=(ALL) NOPASSWD: /usr/share/APPLaunch/bin/cardputer-factory\n",su);fclose(sf);chmod("/etc/sudoers.d/cardputer-factory",0440);}}
    printf("Registered in APPLaunch! Restart launcher:\n  systemctl --user restart APPLaunch\n");
  }else printf("APPLaunch not found - run from terminal: sudo cardputer-factory\n");
  return 0;
}

// ---------- test & main ----------
static void onsig(int s){(void)s;run=0;}
static void bset(int x,int y,int b,int d){Tile*t=TL(x,y);t->bld=(uint8_t)b;t->dir=(uint8_t)d;}
static void dump_ppm(const char*out){
  FILE*f=fopen(out,"wb");fprintf(f,"P6\n%d %d\n255\n",SW,SH);
  for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){uint16_t c=fb[y][x];fputc((c>>8)&0xF8,f);fputc((c>>3)&0xFC,f);fputc((c<<3)&0xF8,f);}
  fclose(f);
}
static void selftest(const char*out,const char*mode){
  newgame();bset(56,62,B_MINER,1);for(int x=57;x<=60;x++)bset(x,62,B_BELT,1);bset(61,62,B_FURN,1);
  bset(62,62,B_BELT,1);bset(63,62,B_BELT,1);bset(64,62,B_BELT,2);bset(64,63,B_BELT,2);
  bset(63,55,B_MINER,3);bset(62,55,B_BELT,3);bset(61,55,B_BELT,2);for(int y=56;y<=61;y++)bset(61,y,B_BELT,2);
  bset(72,66,B_MINER,3);bset(71,66,B_BELT,3);bset(70,66,B_BELT,3);bset(69,66,B_FURN,3);TL(69,66)->buf[1]=6;
  for(int x=68;x>=65;x--)bset(x,66,B_BELT,3);
  bset(64,66,B_BELT,0);bset(64,65,B_BELT,0);
  bset(67,62,B_BRIDGE,0);bset(67,61,B_BELT,2);bset(67,63,B_BELT,2);bset(66,62,B_BELT,1);bset(68,62,B_BELT,1);
  TL(67,61)->item=RED;TL(66,62)->item=GRN;
  bset(60,65,B_ASM,1);TL(60,65)->a=3;TL(60,65)->buf[0]=2;TL(60,65)->buf[1]=2;bset(61,65,B_BELT,1);bset(62,65,B_LAB,0);G.cur=0;
  for(int i=0;i<2400;i++)sim();
  printf("after 2400 ticks: iron=%d copper=%d coal=%d tech0_red=%d\n",G.inv[IPL],G.inv[CPL],G.inv[COAL],G.rp_red[0]);
  G.cx=64;G.cy=64;camera();
  if(!mode||!strcmp(mode,"play"))screen=SCR_PLAY;else if(!strcmp(mode,"title")){has_save=1;preview_save=G;screen=SCR_TITLE;}
  else if(!strcmp(mode,"tech"))screen=SCR_TECH;else if(!strcmp(mode,"map")){mapx=64;mapy=64;screen=SCR_MAP;}
  else if(!strcmp(mode,"inv"))screen=SCR_INV;else if(!strcmp(mode,"rec"))screen=SCR_REC;
  else if(!strcmp(mode,"menu"))screen=SCR_MENU;else if(!strcmp(mode,"help"))screen=SCR_HELP;
  render();dump_ppm(out);
}
int main(int argc,char**argv){
  if(argc>1&&!strcmp(argv[1],"--install"))return do_install(argv[0]);
  if(argc>1&&!strcmp(argv[1],"--icon")&&argc>2)return write_icon_png(argv[2]);
  if(argc>2&&!strcmp(argv[1],"--test")){selftest(argv[2],argc>3?argv[3]:"play");return 0;}
  signal(SIGINT,onsig);signal(SIGTERM,onsig);signal(SIGHUP,onsig);
  if(fb_open()<0){fprintf(stderr,"cannot open framebuffer (try sudo)\n");return 1;}
  open_inputs();if(!nk){fprintf(stderr,"no keyboard found in /dev/input (try sudo)\n");return 1;}
  load_language();has_save=peek_save(&preview_save);
  if(argc>1&&!strcmp(argv[1],"--new")){newgame();screen=SCR_PLAY;msgf("PRESS H FOR HELP");}
  else{newgame();screen=SCR_TITLE;smi=has_save?0:1;}
  int64_t next=now_ms();
  while(run){
    next+=1000/FPS;for(;;){int64_t rem=next-now_ms();if(rem<=0)break;pump((int)rem);}
    if(now_ms()>next+200)next=now_ms();
    step_input();memset(edge,0,sizeof edge);
    if(screen==SCR_TITLE)G.ticks++;else if(!paused&&screen==SCR_PLAY)sim();
    if(msgt>0)msgt--;
    camera();render();present();
    if(screen==SCR_PLAY&&G.ticks>0&&G.ticks-autosaved_tick>=1200){save();autosaved_tick=G.ticks;}
  }
  if(screen!=SCR_TITLE)save();
  rect(0,0,SW,SH,0);present();return 0;
}