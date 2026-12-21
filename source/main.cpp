#include <nds.h>
#include <fat.h>
#include <filesystem.h>
#include <maxmod9.h>
#include "soundbank.h"
#include "soundbank_bin.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>

// ---------------- data ----------------
struct StatDef { const char *n; int lo, hi, drift; };
struct ActDef  { const char *n; int stat, delta, cost, sp; };
struct TypeDef { const char *name, *spec; StatDef st[3]; ActDef act[5]; int grow, maxOcc, cont, unlock; };
struct SpDef   { const char *name; int rar, price, fl; }; // fl: 1 aggressive, 2 small/prey

static const TypeDef TD[10] = {
 {"Terrarium","Canopy",{{"Humid",40,75,-6},{"Light",40,80,-4},{"Mold",0,25,4}},
  {{"Mist",0,25,0,0},{"Lamp",1,25,0,0},{"Anti-mold",2,-25,2,0},{"Add soil",-1,0,5,5},{0,0,0,0,0}},3,3,100,0},
 {"Aquarium","Fry",{{"Temp",40,70,-3},{"pH",35,65,3},{"Waste",0,30,6}},
  {{"Heater",0,20,0,0},{"pH Buffer",1,-20,2,0},{"Water change",2,-35,0,0},{"Feed",-1,0,3,6},{0,0,0,0,0}},4,3,150,0},
 {"Paludarium","Flow",{{"Water",40,80,-5},{"Humid",50,90,-5},{"Waste",0,30,4}},
  {{"Add water",0,25,0,0},{"Mist",1,20,0,0},{"Clean filter",2,-30,2,0},{"Tune waterfall",-1,0,4,6},{0,0,0,0,0}},3,3,260,2},
 {"Vivarium","Bond",{{"Heat",40,70,-4},{"Humid",40,80,-4},{"Hunger",0,50,7}},
  {{"Heat lamp",0,25,0,0},{"Mist",1,25,0,0},{"Feed",2,-40,4,0},{"Enrich",-1,0,2,6},{0,0,0,0,0}},3,2,300,4},
 {"Riparium","Roots",{{"Water",50,90,-4},{"Nutrient",30,70,-3},{"Algae",0,25,4}},
  {{"Top up",0,25,0,0},{"Fertilize",1,20,3,0},{"Scrub algae",2,-25,0,0},{"Prune roots",-1,0,0,6},{0,0,0,0,0}},3,3,200,2},
 {"Formicarium","Colony",{{"Moist",30,60,-4},{"Food",30,100,-8},{"Heat",40,70,-2}},
  {{"Drip water",0,25,0,0},{"Sugar water",1,35,3,0},{"Warm nest",2,20,0,0},{"Dig tunnel",-1,0,10,4},{0,0,0,0,0}},2,1,220,5},
 {"Mossarium","Carpet",{{"Humid",60,95,-7},{"Light",20,50,-3},{"Airflow",30,70,-4}},
  {{"Mist",0,30,0,0},{"Light",1,15,0,0},{"Vent",2,20,0,0},{"Propagate",-1,0,3,6},{0,0,0,0,0}},3,3,120,1},
 {"Orchidarium","Bloom",{{"Humid",50,80,-5},{"Light",50,80,-4},{"Fert",20,60,-3}},
  {{"Mist",0,25,0,0},{"Grow light",1,25,0,0},{"Fertilize",2,25,3,0},{"Mount/Repot",-1,0,6,5},{0,0,0,0,0}},3,3,350,6},
 {"Insectarium","Molts",{{"Humid",40,70,-4},{"Heat",40,70,-3},{"Food",30,100,-7}},
  {{"Mist",0,25,0,0},{"Heat pad",1,20,0,0},{"Feed",2,40,3,0},{"Help molt",-1,0,0,6},{0,0,0,0,0}},3,3,280,7},
 {"Bonsai","Shape",{{"Water",40,80,-9},{"Fertil",30,70,-3},{"Rootbound",0,30,2}},
  {{"Water",0,35,0,0},{"Fertilize",1,25,4,0},{"Repot",2,-40,8,0},{"Prune",-1,0,0,6},{"Wire/Style",-1,0,0,4}},2,1,200,3}
};
static const SpDef SP[40] = {
 {"Sheet Moss",1,30,0},{"Fittonia",1,45,0},{"Tillandsia",2,90,0},{"Pill Bugs",2,80,2},
 {"Guppy",1,40,2},{"Neon Tetra",1,50,2},{"Betta",2,90,1},{"Discus",4,400,0},
 {"Anubias",1,50,0},{"Tree Frog",2,220,2},{"Ornamental Crab",2,120,1},{"Bucephalandra",3,160,0},
 {"Leopard Gecko",2,200,0},{"Crested Gecko",3,300,0},{"Dart Frog",3,260,2},{"Green Anole",1,120,1},
 {"Pothos",1,30,0},{"Water Bamboo",2,70,0},{"Frogbit",1,35,0},{"Rasbora",2,80,2},
 {"Black Garden Ant",1,60,0},{"Harvester Ant",2,140,0},{"Leafcutter Ant",3,250,0},{"Weaver Ant",3,280,0},
 {"Cushion Moss",1,40,0},{"Mood Moss",2,70,0},{"Haircap Moss",2,80,0},{"Fern Moss",3,120,0},
 {"Phalaenopsis",1,80,0},{"Dendrobium",2,140,0},{"Cattleya",3,260,0},{"Vanda",4,420,0},
 {"Stick Insect",1,60,2},{"Praying Mantis",2,120,1},{"Leaf Insect",3,220,2},{"Tarantula",3,300,1},
 {"Ficus",1,100,0},{"Juniper",2,180,0},{"Japanese Maple",3,320,0},{"Sakura",4,600,0}
};
static const char *SEASON[4] = {"Spring","Summer","Autumn","Winter"};
static const char *STYLE[6]  = {"Formal Upright","Informal Upright","Cascade","Semi-Cascade","Windswept","Broom"};
static const char *DECO[6]   = {"Wood shelf","Japanese wallpaper","Wood floor","Warm lamp","Display table","Zen statue"};
static const int DECOP[6]    = {80,120,100,90,150,200};
static const char *NPCN[4]   = {"Mina (bonsai fan)","Joe (collector)","Lan (moss lover)","Dr Ant (expert)"};
static const char *ACH[5]    = {"Master Bonsai","Terrarium Expert","Aquarium Master","Nature Collector","Shop Owner"};

struct Item { short x, y; unsigned char kind, var, rot, scl; };
struct Dab { short x, y; unsigned char col, flag; };
struct Eco { int type, uid, occ[3], style, stat[3], health, special, age, count; Item items[16]; int nItems; Dab dabs[600]; int nDabs; };
struct Order { int on, type, minQ, reward, left; };
struct Offer { int sp, price, sold; };
struct Auction { int sp, bid, left, mine; };
struct Game {
  int magic, coins, day, nEco, maxEco, uid, sold, careToday, dailyDone, longDone, achv, sel;
  Eco eco[8]; int inv[40]; int book[40]; int soldBy[10]; int deco[6];
  Order ord[3]; Offer off[3]; Auction auc;
};
static Game G;
static const int MAGIC = 0x4E4C3032;

// ---------------- console / ui ----------------
static PrintConsole topC, botC;
static char msgS[64]; static int msgT = 0;
static int frames = 0, dayTimer = 0;
static const int DAYFRAMES = 1200;
static bool fatOk = false;

static int clampi(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
static void setMsg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(msgS, 64, f, a); va_end(a); msgT = 18; }
static void tl(int row, const char *f, ...) {
  char b[64]; va_list a; va_start(a, f); vsnprintf(b, 64, f, a); va_end(a); b[31] = 0;
  iprintf("\x1b[%d;0H%-31s", row, b);
}
static int occCount(const Eco &e) { int c = 0; for (int i = 0; i < 3; i++) if (e.occ[i] >= 0) c++; return c; }
static bool inR(const Eco &e, int i) { const StatDef &s = TD[e.type].st[i]; return e.stat[i] >= s.lo && e.stat[i] <= s.hi; }
static int quality(const Eco &e) { return e.health / 2 + e.special / 2; }
static int season() { return (G.day / 28) % 4; }
static int bookCount() { int c = 0; for (int i = 0; i < 40; i++) c += G.book[i] ? 1 : 0; return c; }
static void ecoName(const Eco &e, char *o) { snprintf(o, 32, "%s #%d", TD[e.type].name, e.uid); }
static bool unlocked(int t) { return G.sold >= TD[t].unlock; }

static int ecoValue(const Eco &e) {
  int sum = 0; for (int i = 0; i < 3; i++) if (e.occ[i] >= 0) sum += SP[e.occ[i]].price;
  int v = (TD[e.type].cont + sum) * (40 + quality(e)) / 100;
  int deco = 0; for (int i = 0; i < 6; i++) deco += G.deco[i];
  v = v * (100 + deco * 4) / 100;
  int demand = 100 + ((e.type * 7 + season() * 3 + G.day % 5) % 6) * 6;
  if (G.day % 28 == 27) demand += 20;
  v = v * demand / 100;
  v += clampi(e.age, 0, 100) * (e.type == 9 ? 4 : 1);
  v += e.nItems * 8 + clampi(e.nDabs, 0, 400) / 10;
  return v;
}


// ---------------- graphics / sound ----------------
static int bgTop = -1, bgSub = -1; static bool gfxOk = false, sndOk = false;
static u16 tbuf[256 * 192]; static u8 canvas[256 * 192], bgPix[256 * 192]; static u16 palTmp[256];
static u8 sprData[24][1024]; static u16 sprPal[256];
static u16 *mainGfx[24], *subGfx[20]; static int mainVar[24], subVar[20];
static int curScene = -1;
static bool readFile(const char *p, void *d, size_t n) { FILE *f = fopen(p, "rb"); if (!f) return false; size_t r = fread(d, 1, n, f); fclose(f); return r == n; }
static void sfx(int id) { if (sndOk) mmEffect(id); }
static void tintBuf(int lvl) {
  for (int i = 0; i < 256 * 192; i++) {
    u16 c = tbuf[i]; int r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31; int y = (r * 3 + g * 6 + b) / 10; int k = lvl == 1 ? 45 : 75;
    r += (y - r) * k / 100; g += (y - g) * k / 100; b += (y - b) * k / 100;
    if (lvl == 2) { r = r * 92 / 100; g = g * 80 / 100; b = b * 62 / 100; }
    tbuf[i] = 0x8000 | r | (g << 5) | (b << 10);
  }
}
static void showTopScene(int type, int stage, int tint) {
  if (!gfxOk) return; int key = type * 100 + stage * 10 + tint; if (key == curScene) return;
  char p[40]; snprintf(p, 40, "nitro:/scene_%d_%d.bin", type, stage);
  if (!readFile(p, tbuf, sizeof(tbuf))) return;
  if (tint > 0) tintBuf(tint);
  DC_FlushRange(tbuf, sizeof(tbuf)); dmaCopy(tbuf, bgGetGfxPtr(bgTop), sizeof(tbuf)); curScene = key;
}
static void pushCanvas() { DC_FlushRange(canvas, sizeof(canvas)); dmaCopy(canvas, bgGetGfxPtr(bgSub), sizeof(canvas)); }
static bool showSubBg(int id) { // -1 = UI leather, 0..9 = tank interior
  static u8 tmp[512 + 49152]; char p[40];
  if (id < 0) snprintf(p, 40, "nitro:/ui.bin"); else snprintf(p, 40, "nitro:/int_%d.bin", id);
  if (!readFile(p, tmp, sizeof(tmp))) return false;
  memcpy(palTmp, tmp, 512); palTmp[255] = RGB15(31, 31, 31); DC_FlushRange(palTmp, 512); dmaCopy(palTmp, BG_PALETTE_SUB, 512);
  memcpy(bgPix, tmp + 512, 49152); memcpy(canvas, bgPix, 49152); pushCanvas(); return true;
}
// sprite helper: slot = OAM id = affine matrix id. scale in percent, flip mirrors horizontally.
static void spr(OamState *o, u16 **gfx, int *vars, int slot, int var, int x, int y, int rotDeg, int scalePct, bool flip) {
  if (vars[slot] != var) { vars[slot] = var; DC_FlushRange(sprData[var], 1024); dmaCopy(sprData[var], gfx[slot], 1024); }
  int ang = ((rotDeg % 360) * 32768 / 360) & 0x7FFF; int inv = 256 * 100 / clampi(scalePct, 40, 250);
  oamRotateScale(o, slot, ang, flip ? -inv : inv, inv);
  oamSet(o, slot, x - 32, y - 32, 0, 0, SpriteSize_32x32, SpriteColorFormat_256Color, gfx[slot], slot, true, false, false, false, false);
}
// species -> sprite variant (-1 none) and motion (0 static, 1 swim, 2 crawl)
static const signed char SPRV[40] = {1,0,3,19, 13,13,13,13, 0,14,23,1, 15,15,14,15, 3,3,1,13, 18,18,18,18, 1,1,1,1, 21,21,21,21, 20,20,20,19, -1,-1,-1,-1};
static const unsigned char SPRM[40] = {0,0,0,2, 1,1,1,1, 0,0,2,0, 2,2,0,2, 0,0,0,1, 2,2,2,2, 0,0,0,0, 0,0,0,0, 0,0,0,2, 0,0,0,0};
static void updateTopSprites() {
  if (!gfxOk) return; int slot = 0;
  if (G.nEco > 0) {
    const Eco &e = G.eco[clampi(G.sel, 0, G.nEco - 1)];
    for (int k = 0; k < 3; k++) { if (e.occ[k] < 0) continue; int sp = e.occ[k]; int v = SPRV[sp]; if (v < 0) continue;
      int x, y, scl = 55 + e.special / 3; bool fl = false;
      if (SPRM[sp] == 1) { int a = frames * 150 + k * 12000; x = 128 + (sinLerp(a) >> 6); y = 72 + (sinLerp(frames * 90 + k * 7000) >> 7); fl = cosLerp(a) < 0; }
      else if (SPRM[sp] == 2) { int a = frames * 40 + k * 9000; x = 128 + (sinLerp(a) >> 6); y = (e.type == 5 ? 84 + k * 14 : 112); fl = cosLerp(a) < 0; scl = 45; }
      else { x = 70 + k * 62; y = 112; }
      spr(&oamMain, mainGfx, mainVar, slot++, v, x, y, 0, scl, fl); }
    for (int i = 0; i < e.nItems && slot < 22; i++) { const Item &it = e.items[i];
      spr(&oamMain, mainGfx, mainVar, slot++, it.var, 18 + it.x * 220 / 256, 20 + it.y * 122 / 168, it.rot * 30, it.scl * 7 / 10, false); }
  }
  for (; slot < 22; slot++) oamSetHidden(&oamMain, slot, true);
}
static void initGfx() {
  videoSetMode(MODE_5_2D); videoSetModeSub(MODE_5_2D);
  vramSetBankA(VRAM_A_MAIN_BG_0x06000000); vramSetBankB(VRAM_B_MAIN_BG_0x06020000);
  vramSetBankC(VRAM_C_SUB_BG_0x06200000); vramSetBankD(VRAM_D_SUB_SPRITE); vramSetBankE(VRAM_E_MAIN_SPRITE);
  consoleInit(&topC, 0, BgType_Text4bpp, BgSize_T_256x256, 31, 0, true, true);
  consoleInit(&botC, 0, BgType_Text4bpp, BgSize_T_256x256, 7, 0, false, true);
  bgTop = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 8, 0);
  bgSub = bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, 1, 0);
  oamInit(&oamMain, SpriteMapping_1D_32, false); oamInit(&oamSub, SpriteMapping_1D_32, false);
  static u8 sb[512 + 24 * 1024];
  bool ok = nitroFSInit(NULL) && readFile("nitro:/sprites.bin", sb, sizeof(sb));
  if (ok) {
    memcpy(sprPal, sb, 512); memcpy(sprData, sb + 512, 24 * 1024);
    DC_FlushRange(sprPal, 512); dmaCopy(sprPal, SPRITE_PALETTE, 512); dmaCopy(sprPal, SPRITE_PALETTE_SUB, 512);
    for (int i = 0; i < 24; i++) { mainGfx[i] = oamAllocateGfx(&oamMain, SpriteSize_32x32, SpriteColorFormat_256Color); mainVar[i] = -1; }
    for (int i = 0; i < 20; i++) { subGfx[i] = oamAllocateGfx(&oamSub, SpriteSize_32x32, SpriteColorFormat_256Color); subVar[i] = -1; }
    for (int i = 0; i < 24; i++) oamSetHidden(&oamMain, i, true);
    for (int i = 0; i < 20; i++) oamSetHidden(&oamSub, i, true);
    gfxOk = showSubBg(-1);
  }
  mmInitDefaultMem((mm_addr)soundbank_bin);
  mmLoad(MOD_AMBIENT); mmLoadEffect(SFX_WATER); mmLoadEffect(SFX_SNIP); mmLoadEffect(SFX_SPLASH);
  mmLoadEffect(SFX_BUBBLE); mmLoadEffect(SFX_COIN); mmLoadEffect(SFX_CLICK);
  mmStart(MOD_AMBIENT, MM_PLAY_LOOP); sndOk = true;
}

static void drawTop() {
  consoleSelect(&topC);
  tl(0, "ULTIMATE NATURE LIFE  %dc", G.coins);
  tl(1, "Day %d %s  Rooms %d/%d", G.day, SEASON[season()], G.nEco, G.maxEco);
  tl(2, G.day % 28 == 27 ? "Festival: +20%% sales" : "");
  if (G.nEco > 0) {
    G.sel = clampi(G.sel, 0, G.nEco - 1);
    const Eco &e = G.eco[G.sel]; const TypeDef &t = TD[e.type]; char nm[32]; ecoName(e, nm);
    int tint = e.health < 20 ? 2 : (e.health < 40 ? 1 : 0); int stage = e.special < 34 ? 0 : (e.special < 67 ? 1 : 2);
    showTopScene(e.type, stage, tint);
    tl(18, "%s %dd Q%d $%d", nm, e.age, quality(e), ecoValue(e));
    for (int i = 0; i < 3; i++) {
      char bar[11]; int f = e.stat[i] / 10; for (int k = 0; k < 10; k++) bar[k] = k < f ? '#' : '-'; bar[10] = 0;
      tl(19 + i, "%-8s%s %3d %s", t.st[i].n, bar, e.stat[i], inR(e, i) ? "ok" : (e.stat[i] < t.st[i].lo ? "LOW" : "HIGH"));
    }
    tl(22, "Health %d  %s %d", e.health, t.spec, e.special);
    if (msgT > 0) { tl(23, "%s", msgS); msgT--; }
    else {
      const char *hint = 0; char hb[40];
      for (int i = 0; i < 3 && !hint; i++) if (!inR(e, i)) { bool low = e.stat[i] < t.st[i].lo; const char *a = "?";
        for (int k = 0; k < 5; k++) if (t.act[k].n && t.act[k].stat == i && ((t.act[k].delta > 0) == low)) a = t.act[k].n;
        snprintf(hb, 40, "Hint: %s -> %s", t.st[i].n, a); hint = hb; }
      tl(23, "%s", hint ? hint : "");
    }
  } else { tl(19, "No ecosystems. Visit the Shop!"); if (msgT > 0) { tl(23, "%s", msgS); msgT--; } }
  consoleSelect(&botC);
}

static void nextDay();
static void waitFrame() {
  swiWaitForVBlank(); frames++;
  if (++dayTimer >= DAYFRAMES) { dayTimer = 0; nextDay(); }
  updateTopSprites(); oamUpdate(&oamMain); oamUpdate(&oamSub);
  if (frames % 10 == 0) drawTop();
}

struct ML { char s[48][36]; const char *p[48]; int n; ML() : n(0) {}
  void add(const char *f, ...) { if (n >= 48) return; va_list a; va_start(a, f); vsnprintf(s[n], 36, f, a); va_end(a); p[n] = s[n]; n++; } };

static int menu(const char *title, ML &m, int cur = 0) {
  if (m.n == 0) return -1;
  int off = 0; const int vis = 21;
  while (true) {
    cur = clampi(cur, 0, m.n - 1);
    if (cur < off) off = cur; if (cur >= off + vis) off = cur - vis + 1;
    consoleSelect(&botC); consoleClear();
    iprintf("%.31s\n", title);
    for (int i = off; i < m.n && i < off + vis; i++) iprintf("%c%.30s\n", i == cur ? '>' : ' ', m.p[i]);
    iprintf("\x1b[23;0HA:ok B:back  tap a row");
    bool redraw = false;
    while (!redraw) {
      waitFrame(); scanKeys(); u32 d = keysDown();
      if (d & KEY_UP) { cur = (cur + m.n - 1) % m.n; redraw = true; }
      else if (d & KEY_DOWN) { cur = (cur + 1) % m.n; redraw = true; }
      else if (d & KEY_A) { sfx(SFX_CLICK); return cur; }
      else if (d & KEY_B) return -1;
      else if (d & KEY_Y) { nextDay(); redraw = true; }
      else if (d & KEY_TOUCH) { touchPosition t; touchRead(&t); int row = t.py / 8 - 1 + off;
        if (row >= 0 && row < m.n && t.py / 8 >= 1 && t.py / 8 <= 21) { sfx(SFX_CLICK); return row; } }
    }
  }
}
static void note(const char *f, ...) {
  char b[300]; va_list a; va_start(a, f); vsnprintf(b, 300, f, a); va_end(a);
  consoleSelect(&botC); consoleClear(); iprintf("%s", b); iprintf("\x1b[23;0HA/B/tap: close");
  while (true) { waitFrame(); scanKeys(); if (keysDown() & (KEY_A | KEY_B | KEY_TOUCH)) break; }
}
static bool confirm(const char *q) { ML m; m.add("Yes"); m.add("No"); return menu(q, m, 1) == 0; }

// ---------------- save ----------------
static bool saveGame() {
  if (!fatOk) return false;
  FILE *f = fopen("fat:/natlife.tmp", "wb"); if (!f) return false;
  size_t w = fwrite(&G, sizeof(G), 1, f); fclose(f); if (w != 1) return false;
  remove("fat:/natlife.sav");
  return rename("fat:/natlife.tmp", "fat:/natlife.sav") == 0;
}
static bool loadGame() {
  if (!fatOk) return false;
  FILE *f = fopen("fat:/natlife.sav", "rb"); if (!f) return false;
  Game t; size_t r = fread(&t, sizeof(t), 1, f); fclose(f);
  if (r != 1 || t.magic != MAGIC) return false;
  G = t; return true;
}
static void newGame() {
  memset(&G, 0, sizeof(G)); G.magic = MAGIC; G.coins = 300; G.maxEco = 3; G.uid = 1;
  Eco &e = G.eco[0]; e.type = 0; e.uid = G.uid++; for (int i = 0; i < 3; i++) { e.occ[i] = -1; }
  e.stat[0] = 55; e.stat[1] = 60; e.stat[2] = 10; e.health = 60; G.nEco = 1;
  G.inv[0] = 1; G.book[0] = 1;
}

// ---------------- game logic ----------------
static void checkAch() {
  bool c[5];
  bool bon = false; for (int i = 0; i < G.nEco; i++) if (G.eco[i].type == 9 && G.eco[i].age >= 100 && quality(G.eco[i]) >= 70) bon = true;
  c[0] = bon; c[1] = G.soldBy[0] >= 3; c[2] = G.soldBy[1] >= 3; c[3] = bookCount() >= 25; c[4] = G.sold >= 25;
  for (int i = 0; i < 5; i++) if (c[i] && !(G.achv & (1 << i))) { G.achv |= 1 << i; G.coins += 200; setMsg("Achievement: %s! +200", ACH[i]); }
  if (!(G.longDone & 1) && G.sold >= 10) { G.longDone |= 1; G.coins += 300; setMsg("Quest: sell 10 items! +300"); }
  if (!(G.longDone & 2) && bookCount() >= 20) { G.longDone |= 2; G.coins += 300; setMsg("Quest: 20 species! +300"); }
  if (!(G.longDone & 4) && bon) { G.longDone |= 4; G.coins += 500; setMsg("Quest: 100-day bonsai! +500"); }
}
static void addInv(int sp, int n) { G.inv[sp] += n; G.book[sp] = 1; }
static void newOrder(Order &o) {
  int t, tries = 0; do { t = rand() % 10; } while (!unlocked(t) && ++tries < 30);
  o.on = 1; o.type = t; o.minQ = 30 + rand() % 50; o.reward = TD[t].cont * (100 + o.minQ) / 100 + 50; o.left = 10;
}
static void newOffers() {
  for (int i = 0; i < 3; i++) { int s; do { s = rand() % 40; } while (SP[s].rar < 3);
    G.off[i].sp = s; G.off[i].price = SP[s].price * (80 + rand() % 30) / 100; G.off[i].sold = 0; }
}
static void newAuction() {
  int s; do { s = rand() % 40; } while (SP[s].rar < 3);
  G.auc.sp = s; G.auc.bid = SP[s].price * 60 / 100; G.auc.left = 3; G.auc.mine = 0;
}
static void tickEco(Eco &e) {
  const TypeDef &t = TD[e.type];
  for (int i = 0; i < 3; i++) e.stat[i] = clampi(e.stat[i] + t.st[i].drift, 0, 100);
  int ok = 0; for (int i = 0; i < 3; i++) ok += inR(e, i) ? 1 : 0;
  bool live = occCount(e) > 0;
  if (live) e.health = clampi(e.health + (ok == 3 ? 5 : ok == 2 ? 0 : ok == 1 ? -5 : -10), 0, 100);
  e.age++;
  if (live && e.health >= 60) {
    int g = t.grow; if (e.type == 5) g += e.special / 15;
    e.special = clampi(e.special + g, 0, 100);
  }
  if (e.special >= 100 && live) {
    switch (e.type) {
      case 1: case 3: case 4: case 6: addInv(e.occ[0], 1); e.special = 55; setMsg("%s had offspring!", SP[e.occ[0]].name); break;
      case 7: e.count++; G.coins += 60 + SP[e.occ[0]].rar * 40; e.special = 0; setMsg("Orchid bloomed! +coins"); break;
      case 8: e.count++; e.health = clampi(e.health + 10, 0, 100); G.coins += 30; e.special = 0; setMsg("Successful molt! +30"); break;
      default: break;
    }
  }
  if (live && e.health <= 0) {
    for (int k = 2; k >= 0; k--) if (e.occ[k] >= 0) { setMsg("%s died...", SP[e.occ[k]].name); e.occ[k] = -1; break; }
    e.health = 35;
  }
}
static void nextDay() {
  G.day++; G.careToday = 0; G.dailyDone = 0;
  for (int i = 0; i < G.nEco; i++) tickEco(G.eco[i]);
  for (int i = 0; i < 3; i++) {
    if (G.ord[i].on) { if (--G.ord[i].left <= 0) G.ord[i].on = 0; }
    else if (rand() % 100 < 40) newOrder(G.ord[i]);
  }
  if (G.day % 7 == 0) newOffers();
  if (G.auc.left <= 0) newAuction();
  else {
    G.auc.left--;
    if (G.auc.mine && G.auc.left > 0 && rand() % 100 < 45) { G.coins += G.auc.bid; G.auc.mine = 0; G.auc.bid = G.auc.bid * 108 / 100 + 1; setMsg("You were outbid!"); }
    if (G.auc.left <= 0) { if (G.auc.mine) { addInv(G.auc.sp, 1); setMsg("Won: %s!", SP[G.auc.sp].name); } newAuction(); }
  }
  if (G.day % 28 == 0) setMsg("A new season: %s!", SEASON[season()]);
  else if (G.day % 28 == 27) setMsg("%s", season() == 0 ? "Spring Flower Festival!" : season() == 1 ? "Summer Aquarium Contest!" : season() == 2 ? "Autumn Bonsai Exhibition!" : "Winter Nature Market!");
  checkAch();
  saveGame();
}
static const char *canAdd(const Eco &e, int sp) {
  if (SP[sp].price < 0) return "bad";
  if (occCount(e) >= TD[e.type].maxOcc) return "No space left here";
  for (int j = 0; j < 3; j++) { int o = e.occ[j]; if (o < 0) continue;
    if (((SP[o].fl & 1) && (SP[sp].fl & 2)) || ((SP[o].fl & 2) && (SP[sp].fl & 1))) return "Incompatible: predator + small";
    if (e.type == 7 && o == sp) return "Already have this one";
  }
  return 0;
}
static void careAction(Eco &e, int k) {
  const ActDef &a = TD[e.type].act[k];
  if (G.coins < a.cost) { setMsg("Not enough coins"); return; }
  G.coins -= a.cost;
  if (a.stat >= 0) e.stat[a.stat] = clampi(e.stat[a.stat] + a.delta, 0, 100);
  if (a.sp && occCount(e) > 0) e.special = clampi(e.special + a.sp, 0, 100);
  if (e.type == 9 && k == 4) { e.style = (e.style + 1) % 6; setMsg("Style: %s", STYLE[e.style]); }
  else setMsg("%s done", a.n);
  if (strstr(a.n, "Prune")) sfx(SFX_SNIP); else if (strstr(a.n, "Water change") || strstr(a.n, "Add water") || strstr(a.n, "Top up")) sfx(SFX_SPLASH);
  else if (strstr(a.n, "Mist") || strstr(a.n, "Water") || strstr(a.n, "Drip")) sfx(SFX_WATER); else if (strstr(a.n, "Feed") || strstr(a.n, "Sugar")) sfx(SFX_BUBBLE); else sfx(SFX_CLICK);
  if (++G.careToday == 5 && !G.dailyDone) { G.dailyDone = 1; G.coins += 40; setMsg("Daily quest done! +40"); }
}


// ---------------- build mode (stylus) ----------------
struct Snap { Item it[16]; int n, nd; };
static Snap undoS[16], redoS[16]; static int nUndo = 0, nRedo = 0;
static void takeSnap(Snap &s, const Eco &e) { memcpy(s.it, e.items, sizeof(e.items)); s.n = e.nItems; s.nd = e.nDabs; }
static void putSnap(Eco &e, const Snap &s) { memcpy(e.items, s.it, sizeof(e.items)); e.nItems = s.n; e.nDabs = s.nd; }
static void pushUndo(Eco &e) { if (nUndo == 16) { memmove(undoS, undoS + 1, 15 * sizeof(Snap)); nUndo = 15; } takeSnap(undoS[nUndo++], e); nRedo = 0; }
static void doUndo(Eco &e) { if (!nUndo) return; if (nRedo < 16) takeSnap(redoS[nRedo++], e); putSnap(e, undoS[--nUndo]); }
static void doRedo(Eco &e) { if (!nRedo) return; if (nUndo < 16) takeSnap(undoS[nUndo++], e); putSnap(e, redoS[--nRedo]); }
static void dab(u8 *cv, int cx, int cy, int mat, int r) {
  for (int y = cy - r; y <= cy + r; y++) for (int x = cx - r; x <= cx + r; x++) {
    if (x < 0 || x > 255 || y < 0 || y > 167) continue; if ((x - cx) * (x - cx) + (y - cy) * (y - cy) > r * r) continue;
    unsigned h = (unsigned)((x * 73856093) ^ (y * 19349663)) >> 4; u8 c;
    switch (mat) { case 0: c = (h & 3) < 2 ? 248 : 249; break; case 1: c = (h & 3) == 0 ? 249 : 250; break;
      case 2: c = (h & 3) == 0 ? 248 : ((h & 3) == 1 ? 250 : 251); break; case 3: c = (h & 3) == 0 ? 248 : 252; break;
      default: c = ((x + y) & 1) ? 253 : 254; break; }
    cv[y * 256 + x] = c;
  }
}
static void replay(const Eco &e) { memcpy(canvas, bgPix, sizeof(canvas)); for (int i = 0; i < e.nDabs; i++) dab(canvas, e.dabs[i].x, e.dabs[i].y, e.dabs[i].col & 7, e.dabs[i].col >> 3); }
static void buildMode(int idx) {
  Eco &e = G.eco[idx];
  if (!gfxOk) { note("Graphics assets not found.\nAdd the nitrofs folder."); return; }
  showSubBg(e.type); replay(e); pushCanvas(); nUndo = nRedo = 0;
  const char *tn[16] = {"Brsh","Terr","Plnt","Watr","Rock","Wood","Deco","Anml","Lght","Undo","Redo","Rot ","Zm +","Zm -","Del ","Exit"};
  static const int vBase[9] = {0,0,0,0,4,7,10,13,17}, vCnt[9] = {3,2,4,1,3,3,3,4,1};
  static const char *matN[5] = {"soil","sand","gravel","moss","water"};
  static const int brushMats[3] = {3,2,1}, terrMats[2] = {0,1};
  int tool = 2, var[9] = {0}, sel = -1, lx = 0, ly = 0; bool down = false, drag = false, ui = true;
  while (true) {
    if (ui) { ui = false; consoleSelect(&botC); consoleClear(); iprintf("\x1b[21;0H");
      for (int i = 0; i < 16; i++) { char b[8]; snprintf(b, 8, "%s", tn[i]); if (i == tool) for (char *p = b; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32; iprintf("%s", b); }
      char inf[40];
      if (tool == 0) snprintf(inf, 40, "Brush %s | items %d/16", matN[brushMats[var[0] % 3]], e.nItems);
      else if (tool == 1) snprintf(inf, 40, "Terrain %s | items %d/16", matN[terrMats[var[1] % 2]], e.nItems);
      else if (tool == 3) snprintf(inf, 40, "Water paint | items %d/16", e.nItems);
      else snprintf(inf, 40, "Tap=place/select, drag=move %d/16", e.nItems);
      iprintf("\x1b[23;0H%-31.31s", inf); }
    waitFrame(); scanKeys(); u32 d = keysDown(), h = keysHeld(), up = keysUp();
    for (int i = 0; i < 16; i++) { if (i < e.nItems) { const Item &it = e.items[i]; spr(&oamSub, subGfx, subVar, i, it.var, it.x, it.y, it.rot * 30, it.scl, false); } else oamSetHidden(&oamSub, i, true); }
    if (d & KEY_B) break;
    if ((h & KEY_TOUCH)) { touchPosition t; touchRead(&t);
      if (d & KEY_TOUCH) {
        if (t.py >= 168) { int row = (t.py - 168) / 8, b = row * 8 + t.px / 32;
          if (row < 2) { sfx(SFX_CLICK); ui = true;
            if (b <= 8) { if (b == tool) var[b] = (var[b] + 1) % vCnt[b]; else tool = b; }
            else if (b == 9) { doUndo(e); sel = -1; replay(e); pushCanvas(); }
            else if (b == 10) { doRedo(e); sel = -1; replay(e); pushCanvas(); }
            else if (b == 11 && sel >= 0 && sel < e.nItems) { pushUndo(e); e.items[sel].rot = (e.items[sel].rot + 1) % 12; }
            else if (b == 12 && sel >= 0 && sel < e.nItems) { pushUndo(e); e.items[sel].scl = clampi(e.items[sel].scl + 25, 50, 200); }
            else if (b == 13 && sel >= 0 && sel < e.nItems) { pushUndo(e); e.items[sel].scl = clampi(e.items[sel].scl - 25, 50, 200); }
            else if (b == 14 && sel >= 0 && sel < e.nItems) { pushUndo(e); for (int i = sel; i < e.nItems - 1; i++) e.items[i] = e.items[i + 1]; e.nItems--; sel = -1; }
            else if (b == 15) break; } }
        else { down = true; lx = t.px; ly = t.py;
          if (tool <= 1 || tool == 3) { if (e.nDabs < 600) { pushUndo(e); int mat = tool == 0 ? brushMats[var[0] % 3] : (tool == 1 ? terrMats[var[1] % 2] : 4); int r = tool == 1 ? 8 : (tool == 3 ? 7 : 5);
              e.dabs[e.nDabs].x = t.px; e.dabs[e.nDabs].y = t.py; e.dabs[e.nDabs].col = mat | (r << 3); e.dabs[e.nDabs].flag = 1; e.nDabs++; dab(canvas, t.px, t.py, mat, r); pushCanvas(); } }
          else { int hit = -1; for (int i = e.nItems - 1; i >= 0; i--) { int dx = e.items[i].x - t.px, dy = e.items[i].y - t.py; if (dx * dx + dy * dy < 18 * 18) { hit = i; break; } }
            if (hit >= 0) { sel = hit; pushUndo(e); drag = true; }
            else if (e.nItems < 16) { pushUndo(e); Item &it = e.items[e.nItems]; it.x = t.px; it.y = t.py; it.kind = tool; it.var = vBase[tool] + var[tool] % vCnt[tool]; it.rot = 0; it.scl = 100; sel = e.nItems++; drag = true; sfx(SFX_CLICK); }
            else setMsg("Max 16 items"); } }
      } else if (down) {
        if (tool <= 1 || tool == 3) { int dx = t.px - lx, dy = t.py - ly;
          if (dx * dx + dy * dy >= 9 && e.nDabs < 600 && t.py < 168) { int mat = tool == 0 ? brushMats[var[0] % 3] : (tool == 1 ? terrMats[var[1] % 2] : 4); int r = tool == 1 ? 8 : (tool == 3 ? 7 : 5);
            e.dabs[e.nDabs].x = t.px; e.dabs[e.nDabs].y = t.py; e.dabs[e.nDabs].col = mat | (r << 3); e.dabs[e.nDabs].flag = 0; e.nDabs++; dab(canvas, t.px, t.py, mat, r); pushCanvas(); lx = t.px; ly = t.py; } }
        else if (drag && sel >= 0 && sel < e.nItems) { e.items[sel].x = clampi(t.px, 8, 247); e.items[sel].y = clampi(t.py, 8, 160); }
      }
    }
    if (up & KEY_TOUCH) { down = false; drag = false; }
  }
  for (int i = 0; i < 20; i++) oamSetHidden(&oamSub, i, true);
  showSubBg(-1); setMsg("Design saved to ecosystem");
}

// ---------------- screens ----------------
static void ecoMenu(int idx) {
  while (true) {
    G.sel = idx; Eco &e = G.eco[idx]; const TypeDef &t = TD[e.type]; ML m; int map[8]; int n = 0;
    for (int k = 0; k < 5; k++) if (t.act[k].n) { if (t.act[k].cost) m.add("%s (-%d)", t.act[k].n, t.act[k].cost); else m.add("%s", t.act[k].n); map[n++] = k; }
    m.add("Build / design (stylus)"); m.add("Add species"); m.add("Remove species"); m.add("Sell ecosystem"); m.add("Info");
    char nm[32]; ecoName(e, nm);
    int r = menu(nm, m); if (r < 0) return;
    if (r < n) { careAction(e, map[r]); continue; }
    int c = r - n;
    if (c == 0) { buildMode(idx); continue; }
    c--;
    if (c == 0) {
      ML s; int ids[40]; int cnt = 0;
      for (int i = 0; i < 4; i++) { int sp = e.type * 4 + i; if (G.inv[sp] > 0) { s.add("%s x%d", SP[sp].name, G.inv[sp]); ids[cnt++] = sp; } }
      if (!cnt) { setMsg("No species of this type in inventory"); continue; }
      int q = menu("Place which?", s); if (q < 0) continue;
      const char *err = canAdd(e, ids[q]);
      if (err) { note("Cannot add %s:\n%s", SP[ids[q]].name, err); continue; }
      for (int j = 0; j < 3; j++) if (e.occ[j] < 0) { e.occ[j] = ids[q]; break; }
      G.inv[ids[q]]--; setMsg("%s added", SP[ids[q]].name);
    } else if (c == 1) {
      ML s; int slot[3]; int cnt = 0;
      for (int j = 0; j < 3; j++) if (e.occ[j] >= 0) { s.add("%s", SP[e.occ[j]].name); slot[cnt++] = j; }
      if (!cnt) continue; int q = menu("Remove which?", s); if (q < 0) continue;
      addInv(e.occ[slot[q]], 1); e.occ[slot[q]] = -1;
    } else if (c == 2) {
      char q[40]; snprintf(q, 40, "Sell for %d coins?", ecoValue(e));
      if (confirm(q)) {
        G.coins += ecoValue(e); G.sold++; G.soldBy[e.type]++; sfx(SFX_COIN);
        for (int i = idx; i < G.nEco - 1; i++) G.eco[i] = G.eco[i + 1];
        G.nEco--; checkAch(); setMsg("Sold!"); return;
      }
    } else {
      note("%s\nNeeds:\n %s %d-%d\n %s %d-%d\n %s %d-%d\n\nSpecial: %s\nMax %d species here.\nQuality %d  Value %d%s%s",
           t.name, t.st[0].n, t.st[0].lo, t.st[0].hi, t.st[1].n, t.st[1].lo, t.st[1].hi, t.st[2].n, t.st[2].lo, t.st[2].hi,
           t.spec, t.maxOcc, quality(e), ecoValue(e), e.type == 9 ? "\nStyle: " : "", e.type == 9 ? STYLE[e.style] : "");
    }
  }
}
static void roomMenu() {
  while (true) {
    ML m; for (int i = 0; i < G.nEco; i++) { char nm[32]; ecoName(G.eco[i], nm); m.add("%s Q%d", nm, quality(G.eco[i])); }
    if (!m.n) { note("No ecosystems yet.\nBuy a container in the Shop."); return; }
    int r = menu("My ecosystems", m, G.sel); if (r < 0) return; ecoMenu(r);
    if (G.sel >= G.nEco) G.sel = 0;
  }
}
static void shopMenu() {
  while (true) {
    ML m; m.add("Containers"); m.add("Species"); m.add("Decoration"); m.add("Expand room (+1)");
    int r = menu("SHOP", m); if (r < 0) return;
    if (r == 0) {
      ML c; for (int t = 0; t < 10; t++) { if (unlocked(t)) c.add("%s  %d", TD[t].name, TD[t].cont); else c.add("%s (sell %d)", TD[t].name, TD[t].unlock); }
      int q = menu("Containers", c); if (q < 0) continue;
      if (!unlocked(q)) { note("Locked. Sell %d items\nto unlock.", TD[q].unlock); continue; }
      if (G.nEco >= G.maxEco) { note("Room is full. Expand it\nor sell an ecosystem."); continue; }
      if (G.coins < TD[q].cont) { note("Not enough coins."); continue; }
      G.coins -= TD[q].cont; Eco &e = G.eco[G.nEco]; memset(&e, 0, sizeof(e));
      e.type = q; e.uid = G.uid++; for (int i = 0; i < 3; i++) { e.occ[i] = -1; e.stat[i] = (TD[q].st[i].lo + TD[q].st[i].hi) / 2; }
      if (TD[q].st[2].hi <= 30 && q != 5 && q != 6 && q != 7) e.stat[2] = 5; // bad-stat bar starts low
      if (q == 5) { e.stat[1] = 60; } e.health = 60; G.sel = G.nEco; G.nEco++; setMsg("Bought %s", TD[q].name);
    } else if (r == 1) {
      ML c; for (int t = 0; t < 10; t++) c.add("%s%s", TD[t].name, unlocked(t) ? "" : " (locked)");
      int q = menu("Species for...", c); if (q < 0) continue;
      if (!unlocked(q)) { note("Locked."); continue; }
      while (true) {
        ML s; for (int i = 0; i < 4; i++) { int sp = q * 4 + i; s.add("%s R%d  %d", SP[sp].name, SP[sp].rar, SP[sp].price); }
        int b = menu("Buy species", s); if (b < 0) break;
        int sp = q * 4 + b; if (G.coins < SP[sp].price) { note("Not enough coins."); continue; }
        G.coins -= SP[sp].price; addInv(sp, 1); sfx(SFX_COIN); setMsg("Bought %s", SP[sp].name);
      }
    } else if (r == 2) {
      ML d; for (int i = 0; i < 6; i++) d.add("%s %s", DECO[i], G.deco[i] ? "(owned)" : ""); 
      int q = menu("Decoration (+4% sales)", d); if (q < 0) continue;
      if (G.deco[q]) note("Already owned."); else if (G.coins < DECOP[q]) note("Need %d coins.", DECOP[q]);
      else { G.coins -= DECOP[q]; G.deco[q] = 1; setMsg("Placed: %s", DECO[q]); }
    } else {
      int cost = 400 * (G.maxEco - 2);
      if (G.maxEco >= 8) { note("Room is at max size."); continue; }
      char q[40]; snprintf(q, 40, "Expand for %d?", cost);
      if (confirm(q)) { if (G.coins >= cost) { G.coins -= cost; G.maxEco++; } else note("Not enough coins."); }
    }
  }
}
static void inventoryMenu() {
  while (true) {
    ML m; int ids[40]; int n = 0;
    for (int i = 0; i < 40; i++) if (G.inv[i] > 0) { m.add("%s x%d", SP[i].name, G.inv[i]); ids[n++] = i; }
    if (!n) { note("Inventory is empty."); return; }
    int r = menu("INVENTORY (tap = sell 1)", m); if (r < 0) return;
    int sp = ids[r]; int price = SP[sp].price * 55 / 100; char q[40]; snprintf(q, 40, "Sell 1 for %d?", price);
    if (confirm(q)) { G.inv[sp]--; G.coins += price; G.sold++; checkAch(); }
  }
}
static void ordersMenu() {
  while (true) {
    ML m; for (int i = 0; i < 3; i++) { if (G.ord[i].on) m.add("%s Q%d+ %dc %dd", TD[G.ord[i].type].name, G.ord[i].minQ, G.ord[i].reward, G.ord[i].left); else m.add("(no customer)"); }
    m.add("Quests & achievements");
    int r = menu("CUSTOMER ORDERS", m); if (r < 0) return;
    if (r == 3) {
      note("Daily: care x5 (%d/5) %s\nSell 10 items %s\n20 species %s\n100d Bonsai %s\n\nAchievements:\n%s %s\n%s %s\n%s %s\n%s %s\n%s %s",
           G.careToday, G.dailyDone ? "DONE" : "", (G.longDone & 1) ? "DONE" : "", (G.longDone & 2) ? "DONE" : "", (G.longDone & 4) ? "DONE" : "",
           ACH[0], (G.achv & 1) ? "*" : "-", ACH[1], (G.achv & 2) ? "*" : "-", ACH[2], (G.achv & 4) ? "*" : "-", ACH[3], (G.achv & 8) ? "*" : "-", ACH[4], (G.achv & 16) ? "*" : "-");
      continue;
    }
    Order &o = G.ord[r]; if (!o.on) continue;
    int best = -1; for (int i = 0; i < G.nEco; i++) if (G.eco[i].type == o.type && quality(G.eco[i]) >= o.minQ && (best < 0 || quality(G.eco[i]) > quality(G.eco[best]))) best = i;
    if (best < 0) { note("No %s with quality %d+.", TD[o.type].name, o.minQ); continue; }
    char q[40]; snprintf(q, 40, "Deliver Q%d for %dc?", quality(G.eco[best]), o.reward);
    if (confirm(q)) { G.coins += o.reward; G.sold++; G.soldBy[o.type]++; o.on = 0;
      for (int i = best; i < G.nEco - 1; i++) G.eco[i] = G.eco[i + 1]; G.nEco--; checkAch(); setMsg("Order complete!"); }
  }
}
static void marketMenu() {
  while (true) {
    ML m; m.add("Sell to NPC buyers"); m.add("Buy rare from NPCs"); m.add("Trade with NPC"); m.add("Auction"); m.add("Wireless (not in build)");
    int r = menu("MARKETPLACE (offline)", m); if (r < 0) return;
    if (r == 0) {
      ML n; for (int i = 0; i < 4; i++) n.add("%s +%d%% %s", NPCN[i], 120 + i * 10, TD[(G.day / 7 + i * 3) % 10].name);
      int q = menu("Who buys?", n); if (q < 0) continue; int fav = (G.day / 7 + q * 3) % 10;
      ML e; int ids[8]; int c = 0; for (int i = 0; i < G.nEco; i++) if (G.eco[i].type == fav) { e.add("#%d  %d coins", G.eco[i].uid, ecoValue(G.eco[i]) * (120 + q * 10) / 100); ids[c++] = i; }
      if (!c) { note("%s wants a %s.\nYou have none.", NPCN[q], TD[fav].name); continue; }
      int s = menu("Sell which?", e); if (s < 0) continue; Eco &x = G.eco[ids[s]];
      G.coins += ecoValue(x) * (120 + q * 10) / 100; G.sold++; G.soldBy[x.type]++;
      for (int i = ids[s]; i < G.nEco - 1; i++) G.eco[i] = G.eco[i + 1]; G.nEco--; checkAch(); setMsg("Sold to %s", NPCN[q]);
    } else if (r == 1) {
      ML o; for (int i = 0; i < 3; i++) { if (G.off[i].sold) o.add("(sold)"); else o.add("%s %dc", SP[G.off[i].sp].name, G.off[i].price); }
      int q = menu("Rare offers", o); if (q < 0 || G.off[q].sold) continue;
      if (G.coins < G.off[q].price) { note("Not enough coins."); continue; }
      G.coins -= G.off[q].price; G.off[q].sold = 1; addInv(G.off[q].sp, 1); setMsg("Bought %s", SP[G.off[q].sp].name);
    } else if (r == 2) {
      ML m2; int ids[40]; int n = 0; for (int i = 0; i < 40; i++) if (G.inv[i] > 0) { m2.add("%s x%d", SP[i].name, G.inv[i]); ids[n++] = i; }
      if (!n) { note("Nothing to trade."); continue; }
      int q = menu("Give which?", m2); if (q < 0) continue; int give = ids[q];
      int t = give / 4; int want; int tries = 0; do { want = t * 4 + rand() % 4; } while ((want == give || SP[want].rar > SP[give].rar + 1) && ++tries < 40);
      if (want == give) { note("NPC has no offer now."); continue; }
      char b[44]; snprintf(b, 44, "Get %s?", SP[want].name);
      if (confirm(b)) { G.inv[give]--; addInv(want, 1); setMsg("Traded for %s", SP[want].name); }
    } else if (r == 3) {
      int nb = G.auc.bid * 110 / 100 + 1;
      note("Auction: %s\nCurrent bid: %d %s\nEnds in %d days\nNext bid: %d", SP[G.auc.sp].name, G.auc.bid, G.auc.mine ? "(YOURS)" : "", G.auc.left, nb);
      if (!G.auc.mine) { char b[44]; snprintf(b, 44, "Bid %d coins?", nb);
        if (confirm(b)) { if (G.coins >= nb) { G.coins -= nb; G.auc.bid = nb; G.auc.mine = 1; } else note("Not enough coins."); } }
    } else note("Wireless trading needs two\nconsoles; not in this build.\nUse NPC market instead.");
  }
}
static void bookMenu() {
  int cur = 0;
  while (true) {
    ML m; for (int i = 0; i < 40; i++) m.add("%s %s", G.book[i] ? "*" : "-", G.book[i] ? SP[i].name : "???");
    int r = menu("COLLECTION BOOK", m, cur); if (r < 0) return; cur = r;
    if (!G.book[r]) { note("Not discovered yet."); continue; }
    const TypeDef &t = TD[r / 4];
    note("%s\nHabitat: %s\nRarity: %d/4\nValue: %d\nNeeds: %s %d-%d,\n %s %d-%d, %s %d-%d\n%s%s", SP[r].name, t.name, SP[r].rar, SP[r].price,
         t.st[0].n, t.st[0].lo, t.st[0].hi, t.st[1].n, t.st[1].lo, t.st[1].hi, t.st[2].n, t.st[2].lo, t.st[2].hi,
         (SP[r].fl & 1) ? "Aggressive: keep away\nfrom small species." : "", (SP[r].fl & 2) ? "Small: can be prey." : "");
  }
}

int main(void) {
  initGfx();
  srand((unsigned)time(NULL));
  fatOk = fatInitDefault();
  if (!loadGame()) { newGame(); newOffers(); newAuction(); for (int i = 0; i < 3; i++) newOrder(G.ord[i]); setMsg(fatOk ? "New game" : "No SD: saving disabled"); }
  else setMsg("Game loaded");
  while (true) {
    ML m; m.add("My Ecosystems"); m.add("Shop"); m.add("Inventory"); m.add("Marketplace"); m.add("Orders & Quests");
    m.add("Collection Book"); m.add("Next Day (Y)"); m.add("Save game");
    int r = menu("ULTIMATE NATURE LIFE", m);
    switch (r) {
      case 0: roomMenu(); break; case 1: shopMenu(); break; case 2: inventoryMenu(); break;
      case 3: marketMenu(); break; case 4: ordersMenu(); break; case 5: bookMenu(); break;
      case 6: nextDay(); break; case 7: setMsg(saveGame() ? "Saved!" : "Save failed (no SD?)"); break;
      default: break;
    }
  }
  return 0;
}
