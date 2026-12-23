/*
 * Zakat & Tax Calculator  |  PF LAB 1J
 * Prepared by FASTIANS
 */
#include<iostream>
#include<fstream>
#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
using namespace std;

extern "C" int msstat(const char*, void*) __asm__("_stat");
extern "C" int stat64i32(const char *p, void *s) { return msstat(p, s); }

#define SCREEN_W 960
#define SCREEN_H 640
#define MAX_COINS 24
#define MAX_SPARKS 128
#define NISAB 135000.0

struct TextBox {
  Rectangle rect;
  char text[64];
  int len;
  bool active;
};

struct Coin {
  Vector2 start, end;
  float t, spin;
  bool active;
};

struct Spark {
  Vector2 pos, vel;
  float life, max, size, grav;
  int kind;
  Color col;
  bool active;
};

enum Mood { MOOD_IDLE, MOOD_GIVING, MOOD_CALM };

static Coin coins[MAX_COINS];
static Spark sparks[MAX_SPARKS];
static Font font, bold;
static float pr1 = 12, pr2 = 4, pl1 = -150, pl2 = -172;
static float wave = 1, toss = 0, happy = 0;
static float bump = 0, glow = 0, bAge = 0;
static Vector2 hand = {0, 0};
static char msg1[64] = "Assalamu Alaikum!";
static char msg2[96] = "Enter your details below.";

double CalculateZakat(double wealth) {
  return wealth >= NISAB ? wealth * 0.025 : 0.0;
}

double CalculateTax(double inc) {
  if (inc <= 600000) return 0.0;
  if (inc <= 1200000) return (inc - 600000) * 0.05;
  if (inc <= 2400000) return 30000.0 + (inc - 1200000) * 0.10;
  return 150000.0 + (inc - 2400000) * 0.15;
}

void UpdateTextBox(TextBox *tb) {
  for (int key = GetCharPressed(); key > 0; key = GetCharPressed()) {
    bool digit = key >= '0' && key <= '9';
    bool dot = key == '.' && !strchr(tb->text, '.');
    if ((digit || dot) && tb->len < 15) {
      tb->text[tb->len++] = (char)key;
      tb->text[tb->len] = '\0';
    }
  }
  if (IsKeyPressed(KEY_BACKSPACE) && tb->len > 0) tb->text[--tb->len] = '\0';
}

static float Clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static float Lerpf(float a, float b, float t) { return a + (b - a) * t; }
static float EaseOut(float t) {
  t = 1 - Clamp01(t);
  return 1 - t * t * t;
}

static Color LerpColor(Color a, Color b, float t) {
  t = Clamp01(t);
  return (Color){(unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                 (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t)};
}

static const char *FormatAmount(double val) {
  static char out[4][64];
  static int idx = 0;
  char *buf = out[idx];
  idx = (idx + 1) % 4;
  char raw[64];
  snprintf(raw, sizeof(raw), "%.2f", val);
  char *dot = strchr(raw, '.');
  int n = (int)(dot - raw);
  int pos = snprintf(buf, 64, "PKR ");
  for (int i = 0; i < n; i++) {
    if (i > 0 && (n - i) % 3 == 0 && pos < 62) buf[pos++] = ',';
    if (pos < 62) buf[pos++] = raw[i];
  }
  snprintf(buf + pos, 64 - pos, "%s", dot);
  return buf;
}

static void DrawTri(Vector2 a, Vector2 b, Vector2 c, Color col) {
  float cr = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
  if (cr > 0) DrawTriangle(a, c, b, col);
  else DrawTriangle(a, b, c, col);
}

static void DrawQuad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col) {
  DrawTri(a, b, c, col);
  DrawTri(a, c, d, col);
}

static void DrawStar(Vector2 c, float r, float rot, Color col) {
  DrawPoly(c, 4, r, rot, col);
  DrawPoly(c, 4, r, rot + 45, col);
}

static void DrawHeart(Vector2 c, float s, Color col) {
  DrawCircleV((Vector2){c.x - s * 0.5f, c.y - s * 0.3f}, s * 0.58f, col);
  DrawCircleV((Vector2){c.x + s * 0.5f, c.y - s * 0.3f}, s * 0.58f, col);
  DrawTri((Vector2){c.x - s * 1.04f, c.y - s * 0.12f}, (Vector2){c.x + s * 1.04f, c.y - s * 0.12f},
          (Vector2){c.x, c.y + s * 1.1f}, col);
}

static void DrawRoundBox(Rectangle r, float rad, Color fill, Color edge, float th) {
  float m = r.width < r.height ? r.width : r.height;
  if (th > 0) DrawRectangleRounded(r, rad * 2 / m, 10, edge);
  Rectangle in = {r.x + th, r.y + th, r.width - th * 2, r.height - th * 2};
  float n = in.width < in.height ? in.width : in.height;
  float k = rad > th ? rad - th : 0;
  DrawRectangleRounded(in, k * 2 / n, 10, fill);
}

static float Spacing(Font f, float sz) { return f.texture.id == GetFontDefault().texture.id ? sz / 10 : 0; }

static void DrawLabel(Font f, const char *s, float x, float y, float sz, Color c) {
  DrawTextEx(f, s, (Vector2){x, y}, sz, Spacing(f, sz), c);
}

static float LabelWidth(Font f, const char *s, float sz) { return MeasureTextEx(f, s, sz, Spacing(f, sz)).x; }

static void DrawFitted(Font f, const char *s, float x, float y, float sz, float max, Color c) {
  while (sz > 10 && LabelWidth(f, s, sz) > max) sz--;
  DrawLabel(f, s, x, y, sz, c);
}

static void DrawCentered(Font f, const char *s, float cx, float y, float sz, Color c) {
  DrawLabel(f, s, cx - LabelWidth(f, s, sz) / 2, y, sz, c);
}

static Font LoadUiFont(const char *const *p, int n) {
  for (int i = 0; i < n; i++) {
    if (!FileExists(p[i])) continue;
    Font f = LoadFontEx(p[i], 64, 0, 0);
    GenTextureMipmaps(&f.texture);
    SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
    return f;
  }
  return GetFontDefault();
}

static void SpawnSparks(Vector2 pos, int n, Color col, int kind, float spd, float grav) {
  for (int i = 0; i < MAX_SPARKS && n > 0; i++) {
    Spark &s = sparks[i];
    if (s.active) continue;
    float ang = GetRandomValue(0, 359) * DEG2RAD;
    float v = GetRandomValue(30, 100) / 100.0f * spd;
    s.pos = pos;
    s.vel = (Vector2){cosf(ang) * v, sinf(ang) * v - spd * 0.3f};
    s.max = s.life = 0.7f + GetRandomValue(0, 60) / 100.0f;
    s.size = kind == 1 ? 5 + GetRandomValue(0, 30) / 10.0f : 3 + GetRandomValue(0, 40) / 10.0f;
    s.grav = grav;
    s.kind = kind;
    s.col = col;
    s.active = true;
    n--;
  }
}

static void UpdateSparks(float dt) {
  for (int i = 0; i < MAX_SPARKS; i++) {
    Spark &s = sparks[i];
    if (!s.active) continue;
    s.life -= dt;
    if (s.life <= 0) { s.active = false; continue; }
    s.vel.y += s.grav * dt;
    s.pos.x += s.vel.x * dt;
    s.pos.y += s.vel.y * dt;
  }
}

static void DrawSparks() {
  for (int i = 0; i < MAX_SPARKS; i++) {
    Spark &s = sparks[i];
    if (!s.active) continue;
    float a = s.life / s.max;
    if (s.kind == 1) DrawHeart(s.pos, s.size * (0.5f + 0.5f * a), Fade(s.col, a));
    else DrawStar(s.pos, s.size * (0.4f + 0.6f * a), s.life * 240, Fade(s.col, a));
  }
}

static void SetBubble(const char *a, const char *b) {
  snprintf(msg1, sizeof(msg1), "%s", a);
  snprintf(msg2, sizeof(msg2), "%s", b);
  bAge = 0;
}

static void DrawCoins() {
  for (int i = 0; i < MAX_COINS; i++) {
    Coin &c = coins[i];
    if (!c.active) continue;
    Vector2 p = {Lerpf(c.start.x, c.end.x, c.t), Lerpf(c.start.y, c.end.y, c.t) - sinf(c.t * PI) * 70};
    float w = fabsf(cosf(c.spin));
    if (w < 0.28f) w = 0.28f;
    DrawCircleV(p, 17, Fade((Color){255, 214, 90, 255}, 0.14f));
    DrawEllipse((int)p.x, (int)p.y, 10 * w, 10, (Color){176, 128, 14, 255});
    DrawEllipse((int)p.x, (int)p.y, 8 * w, 8, (Color){247, 203, 70, 255});
    DrawEllipse((int)p.x, (int)p.y, 4.5f * w, 4.5f, (Color){255, 231, 130, 255});
  }
}

static void DrawZakatBox(float x, float bottom) {
  float w = 86, h = 108, cx = x + w / 2;
  float top = bottom - h + (bump > 0 ? sinf((bump / 0.3f) * PI) * 3 : 0);
  Color gold = {201, 162, 39, 255}, green = {17, 102, 76, 255};
  if (glow > 0)
    for (int g = 0; g < 5; g++) DrawCircle((int)cx, (int)(top + 54), 84.0f - g * 13, Fade(gold, 0.05f * glow));
  DrawEllipse((int)cx, (int)bottom + 2, 54, 9, Fade(BLACK, 0.35f));
  DrawRoundBox((Rectangle){x, top + 14, w, h - 14}, 8, green, gold, 3);
  DrawRoundBox((Rectangle){x - 5, top, w + 10, 18}, 6, gold, (Color){150, 115, 20, 255}, 2);
  DrawRectangleRounded((Rectangle){cx - 22, top + 6, 44, 6}, 1, 6, (Color){40, 30, 10, 255});
  DrawCircle((int)cx - 2, (int)top + 54, 18, gold);
  DrawCircle((int)cx + 6, (int)top + 51, 15, green);
  DrawStar((Vector2){cx + 11, top + 48}, 4.5f, 0, gold);
  DrawCentered(bold, "ZAKAT", cx, top + 78, 16, gold);
}

static void DrawMinaret(float x, float base, float top) {
  Color sil = {9, 24, 50, 255}, gold = {201, 162, 39, 255};
  DrawRectangle((int)x - 7, (int)top + 20, 14, (int)(base - top - 20), sil);
  DrawRectangle((int)x - 11, (int)top + 44, 22, 6, sil);
  DrawRectangle((int)x - 6, (int)top + 14, 12, 8, sil);
  DrawTri((Vector2){x - 7, top + 16}, (Vector2){x + 7, top + 16}, (Vector2){x, top - 8}, sil);
  DrawCircle((int)x, (int)top - 11, 3, gold);
  DrawRectangleRounded((Rectangle){x - 2.5f, top + 62, 5, 11}, 0.8f, 6, (Color){255, 214, 120, 255});
}

static void DrawPolyFan(const Vector2 *p, int n, Color col) {
  Vector2 c = {0, 0};
  for (int i = 0; i < n; i++) { c.x += p[i].x; c.y += p[i].y; }
  c.x /= n;
  c.y /= n;
  for (int i = 0; i < n; i++) DrawTri(c, p[i], p[(i + 1) % n], col);
}

static void DrawPolyOutline(const Vector2 *p, int n, float th, Color col) {
  for (int i = 0; i < n; i++) DrawLineEx(p[i], p[(i + 1) % n], th, col);
}

static void DrawHalfEllipse(float cx, float cy, float rx, float ry, Color col) {
  for (int i = 0; i < 24; i++) {
    float a = PI + PI * i / 24, b = PI + PI * (i + 1) / 24;
    DrawTri((Vector2){cx, cy}, (Vector2){cx + cosf(a) * rx, cy + sinf(a) * ry},
            (Vector2){cx + cosf(b) * rx, cy + sinf(b) * ry}, col);
  }
}

static Vector2 DrawArm(Vector2 sh, float a1, float a2) {
  Color line = {184, 176, 158, 255}, cloth = {248, 244, 231, 255}, skin = {238, 193, 152, 255};
  Vector2 el = {sh.x + sinf(a1 * DEG2RAD) * 44, sh.y + cosf(a1 * DEG2RAD) * 44};
  Vector2 hd = {el.x + sinf(a2 * DEG2RAD) * 40, el.y + cosf(a2 * DEG2RAD) * 40};
  Vector2 cuff = {el.x + (hd.x - el.x) * 0.72f, el.y + (hd.y - el.y) * 0.72f};
  DrawLineEx(sh, el, 21, line);
  DrawCircleV(sh, 10.5f, line);
  DrawCircleV(el, 10.5f, line);
  DrawLineEx(el, cuff, 21, line);
  DrawCircleV(cuff, 10.5f, line);
  DrawLineEx(sh, el, 18, cloth);
  DrawCircleV(sh, 9, cloth);
  DrawCircleV(el, 9, cloth);
  DrawLineEx(el, cuff, 18, cloth);
  DrawCircleV(cuff, 9, cloth);
  DrawLineEx(cuff, hd, 9, skin);
  DrawCircleV(hd, 9, skin);
  return hd;
}

static void DrawCharacter(float cx, float fy, float t) {
  Color line = {184, 176, 158, 255}, suit = {248, 244, 231, 255}, skin = {238, 193, 152, 255};
  Color dark = {38, 28, 26, 255}, gold = {201, 162, 39, 255}, vest = {20, 94, 58, 255};
  Color edge = {10, 58, 35, 255}, cap = {252, 250, 244, 255};
  float hb = sinf(t * 2.4f) * 1.5f;
  DrawEllipse((int)cx, (int)fy + 4, 66, 10, Fade(BLACK, 0.35f));

  for (int s = -1; s <= 1; s += 2) {
    Vector2 leg[6] = {{cx + s * 42, fy - 68}, {cx + s * 47, fy - 36}, {cx + s * 35, fy - 9},
                      {cx + s * 11, fy - 9},  {cx + s * 6, fy - 36},  {cx + s * 4, fy - 68}};
    DrawEllipse((int)(cx + s * 23), (int)fy - 1, 16, 6, (Color){104, 66, 36, 255});
    DrawEllipse((int)(cx + s * 25), (int)fy - 6, 10, 4.5f, skin);
    DrawLineEx((Vector2){cx + s * 23 - 10, fy - 5}, (Vector2){cx + s * 23 + 10, fy - 5}, 3, (Color){140, 92, 52, 255});
    DrawPolyFan(leg, 6, suit);
    DrawPolyOutline(leg, 6, 1.5f, line);
    DrawLineEx((Vector2){cx + s * 30, fy - 62}, (Vector2){cx + s * 27, fy - 16}, 1.2f, Fade(line, 0.7f));
    DrawLineEx((Vector2){cx + s * 34, fy - 13}, (Vector2){cx + s * 12, fy - 13}, 2, Fade(line, 0.9f));
  }

  Vector2 rim[4] = {{cx - 40, fy - 152}, {cx + 40, fy - 152}, {cx + 50, fy - 58}, {cx - 50, fy - 58}};
  Vector2 body[4] = {{cx - 38, fy - 150}, {cx + 38, fy - 150}, {cx + 48, fy - 60}, {cx - 48, fy - 60}};
  DrawPolyFan(rim, 4, line);
  DrawCircleV((Vector2){cx - 34, fy - 140}, 17, line);
  DrawCircleV((Vector2){cx + 34, fy - 140}, 17, line);
  DrawPolyFan(body, 4, suit);
  DrawCircleV((Vector2){cx - 34, fy - 140}, 15, suit);
  DrawCircleV((Vector2){cx + 34, fy - 140}, 15, suit);
  DrawQuad((Vector2){cx + 18, fy - 150}, (Vector2){cx + 26, fy - 60}, (Vector2){cx + 48, fy - 60},
           (Vector2){cx + 38, fy - 150}, Fade(line, 0.25f));
  DrawLineEx((Vector2){cx - 47, fy - 61}, (Vector2){cx - 45, fy - 86}, 1.5f, line);
  DrawLineEx((Vector2){cx + 47, fy - 61}, (Vector2){cx + 45, fy - 86}, 1.5f, line);
  DrawLineEx((Vector2){cx - 47, fy - 64}, (Vector2){cx + 47, fy - 64}, 1.5f, Fade(gold, 0.9f));
  DrawLineEx((Vector2){cx, fy - 150}, (Vector2){cx, fy - 112}, 1.5f, line);

  for (int s = -1; s <= 1; s += 2) {
    Vector2 pan[5] = {{cx + s * 35, fy - 146}, {cx + s * 12, fy - 149}, {cx + s * 3, fy - 112},
                      {cx + s * 3, fy - 84},   {cx + s * 45, fy - 84}};
    DrawPolyFan(pan, 5, vest);
    DrawPolyOutline(pan, 5, 1.8f, edge);
    DrawLineEx((Vector2){cx + s * 34, fy - 101}, (Vector2){cx + s * 20, fy - 99}, 2, edge);
  }
  for (int i = 0; i < 3; i++) DrawCircle((int)cx + 9, (int)(fy - 104 + i * 8), 2.3f, gold);
  DrawCircle((int)cx - 25, (int)fy - 126, 4.6f, WHITE);
  DrawCircle((int)cx - 23, (int)fy - 127, 3.9f, vest);
  DrawStar((Vector2){cx - 19, fy - 128}, 1.8f, 0, WHITE);

  DrawRectangle((int)cx - 9, (int)(fy - 158 + hb), 18, 16, (Color){222, 172, 132, 255});
  DrawRectangleRounded((Rectangle){cx - 16, fy - 161, 32, 15}, 0.5f, 8, line);
  DrawRectangleRounded((Rectangle){cx - 15, fy - 160, 30, 13}, 0.5f, 8, suit);
  DrawCircle((int)cx, (int)fy - 150, 1.8f, gold);

  DrawArm((Vector2){cx - 36, fy - 138 + hb * 0.5f}, pl1, pl2 + wave * sinf(t * 7) * 16);
  hand = DrawArm((Vector2){cx + 36, fy - 138 + hb * 0.5f}, pr1, pr2 + toss * sinf(t * 12) * 10);

  Vector2 pc = {hand.x + 1, hand.y + 22};
  Color bag = {156, 104, 56, 255};
  DrawCircleV(pc, 15, (Color){120, 78, 40, 255});
  DrawCircleV(pc, 13.5f, bag);
  DrawCircleV((Vector2){pc.x - 4, pc.y - 4}, 5, Fade(WHITE, 0.18f));
  DrawQuad((Vector2){pc.x - 6, pc.y - 18}, (Vector2){pc.x - 9, pc.y - 9}, (Vector2){pc.x + 9, pc.y - 9},
           (Vector2){pc.x + 6, pc.y - 18}, bag);
  DrawLineEx((Vector2){pc.x - 8, pc.y - 10}, (Vector2){pc.x + 8, pc.y - 10}, 3, gold);
  DrawStar((Vector2){pc.x, pc.y + 3}, 4, 0, gold);
  DrawCircleV(hand, 9, skin);

  float hy = fy - 206 + hb;
  DrawCircle((int)cx - 31, (int)hy + 2, 6, skin);
  DrawCircle((int)cx + 31, (int)hy + 2, 6, skin);
  DrawCircle((int)cx, (int)hy + 10, 34, dark);
  DrawCircle((int)cx, (int)hy, 31, skin);
  DrawEllipse((int)cx - 29, (int)hy - 9, 5, 9, dark);
  DrawEllipse((int)cx + 29, (int)hy - 9, 5, 9, dark);

  float cy = hy - 20;
  DrawHalfEllipse(cx, cy, 36, 27.5f, line);
  DrawHalfEllipse(cx, cy, 34.5f, 26, cap);
  for (int r = 0; r < 3; r++) {
    for (int i = -4; i <= 4; i++) {
      float px = cx + i * 7.5f + (r % 2 ? 3.75f : 0);
      float py = cy - 6 - r * 7.5f;
      float ex = (px - cx) / 31, ey = (py - cy) / 23;
      if (ex * ex + ey * ey < 0.8f) DrawPoly((Vector2){px, py}, 4, 2.4f, 0, Fade(line, 0.85f));
    }
  }
  DrawRectangleRounded((Rectangle){cx - 36, cy - 7, 72, 8}, 0.5f, 8, (Color){226, 222, 208, 255});

  float blink = fmodf(t, 3.6f) > 3.46f ? 0.12f : 1.0f;
  for (int s = -1; s <= 1; s += 2) {
    float ex = cx + s * 12;
    if (happy > 0.5f) DrawRing((Vector2){ex, hy + 1}, 4, 6.5f, 195, 345, 14, dark);
    else {
      DrawEllipse((int)ex, (int)hy - 1, 4.2f, 5.6f * blink, dark);
      if (blink > 0.5f) DrawCircle((int)ex + 1, (int)hy - 3, 1.5f, WHITE);
    }
    DrawRing((Vector2){ex, hy + 2 - happy * 2.5f}, 11, 13.5f, 238, 302, 12, dark);
  }

  Color blush = {232, 120, 120, 255}, lip = {120, 28, 40, 255};
  DrawCircle((int)cx, (int)hy + 8, 3.8f, (Color){222, 168, 128, 255});
  DrawCircle((int)cx - 21, (int)hy + 12, 6, Fade(blush, 0.4f));
  DrawCircle((int)cx + 21, (int)hy + 12, 6, Fade(blush, 0.4f));
  if (happy > 0.5f) {
    DrawCircleSector((Vector2){cx, hy + 17}, 11, 0, 180, 18, lip);
    DrawEllipse((int)cx, (int)hy + 24, 6, 3.5f, (Color){224, 110, 120, 255});
  } else DrawRing((Vector2){cx, hy + 14}, 6, 8, 20, 160, 12, lip);
  DrawEllipse((int)cx - 7, (int)hy + 14, 8, 3.2f, dark);
  DrawEllipse((int)cx + 7, (int)hy + 14, 8, 3.2f, dark);
}

static void DrawScene(Rectangle ar, float t) {
  Color top = {7, 19, 50, 255}, low = {46, 96, 134, 255}, sil = {9, 24, 50, 255};
  Color gold = {201, 162, 39, 255}, warm = {255, 214, 120, 255}, land = {27, 54, 70, 255};
  float x = ar.x, y = ar.y, gy = y + 420;
  BeginScissorMode((int)x, (int)y, (int)ar.width, (int)ar.height);
  DrawRectangleGradientV((int)x, (int)y, (int)ar.width, 421, top, low);

  static const float star[][3] = {{22, 34, 3},     {70, 90, 2},   {112, 28, 2.5f}, {160, 66, 2},
                                  {205, 22, 3},    {252, 76, 2},  {300, 40, 2.5f}, {392, 24, 2},
                                  {40, 150, 2},    {96, 176, 2.5f}, {150, 130, 2}, {268, 150, 2.5f},
                                  {330, 118, 2},   {396, 150, 3}, {236, 196, 2},   {18, 226, 2}};
  for (int i = 0; i < 16; i++) {
    float tw = 0.45f + 0.55f * (0.5f + 0.5f * sinf(t * 2 + i * 1.7f));
    DrawStar((Vector2){x + star[i][0], y + star[i][1]}, star[i][2], i * 11.0f, Fade((Color){255, 240, 200, 255}, tw));
  }

  float mx = x + 352, my = y + 62, mr = 28;
  DrawCircle((int)mx, (int)my, mr, (Color){247, 218, 120, 255});
  DrawCircle((int)(mx + mr * 0.5f), (int)(my - mr * 0.2f), mr * 0.86f, LerpColor(top, low, (my - y) / (gy - y)));
  for (int g = 0; g < 5; g++)
    DrawRing((Vector2){mx, my}, mr * (1 + g * 0.22f), mr * 2.1f, 0, 360, 48, Fade(gold, 0.018f));
  DrawStar((Vector2){mx + 36, my + 6}, 6, t * 20, (Color){255, 236, 160, 255});
  DrawRectangleGradientV((int)x, (int)gy - 70, (int)ar.width, 70, Fade(warm, 0), Fade(warm, 0.16f));

  DrawRectangle((int)x + 8, (int)gy - 40, 70, 42, sil);
  DrawCircleSector((Vector2){x + 43, gy - 40}, 18, 180, 360, 20, sil);
  DrawRectangleRounded((Rectangle){x + 20, gy - 24, 7, 13}, 0.8f, 6, warm);
  DrawRectangleRounded((Rectangle){x + 58, gy - 24, 7, 13}, 0.8f, 6, warm);

  float m = x + 240;
  DrawMinaret(m - 58, gy + 2, gy - 150);
  DrawMinaret(m + 58, gy + 2, gy - 150);
  DrawRectangle((int)m - 48, (int)gy - 62, 96, 64, sil);
  DrawCircleSector((Vector2){m, gy - 62}, 40, 180, 360, 28, sil);
  DrawRectangle((int)m - 2, (int)gy - 112, 4, 14, sil);
  DrawCircle((int)m, (int)gy - 116, 4, gold);
  DrawCircleSector((Vector2){m - 36, gy - 52}, 13, 180, 360, 16, sil);
  DrawCircleSector((Vector2){m + 36, gy - 52}, 13, 180, 360, 16, sil);
  for (int i = 0; i < 3; i++)
    DrawRectangleRounded((Rectangle){m - 26 + i * 21, gy - 40, 10, 22}, 0.9f, 6, Fade(warm, 0.85f));
  DrawRectangle((int)x + 330, (int)gy - 26, 100, 28, sil);

  DrawRectangleGradientV((int)x, (int)gy, (int)ar.width, (int)(ar.height - 420), land, (Color){12, 28, 42, 255});
  DrawEllipse((int)x + 60, (int)gy + 4, 170, 16, land);
  DrawEllipse((int)x + 330, (int)gy + 6, 190, 14, land);
  DrawRectangle((int)x, (int)gy, (int)ar.width, 2, Fade(gold, 0.45f));

  DrawZakatBox(x + 318, y + 462);
  DrawCharacter(x + 130, y + 458, t);
  DrawCoins();
  DrawSparks();

  if (msg1[0]) {
    float a = EaseOut(bAge / 0.35f), cx = x + 130;
    Rectangle b = {x + 22, y + 26 + (1 - a) * 12, 290, 88};
    DrawRectangleRounded((Rectangle){b.x + 3, b.y + 5, b.width, b.height}, 0.25f, 10, Fade(BLACK, 0.25f * a));
    DrawRectangleRounded(b, 0.25f, 10, Fade(WHITE, a));
    DrawTri((Vector2){cx - 8, b.y + 86}, (Vector2){cx + 20, b.y + 86}, (Vector2){cx + 8, b.y + 110}, Fade(WHITE, a));
    DrawFitted(bold, msg1, b.x + 18, b.y + 12, 22, 254, Fade((Color){17, 102, 76, 255}, a));
    DrawFitted(font, msg2, b.x + 18, b.y + 49, 17, 254, Fade((Color){15, 42, 74, 255}, a));
  }
  EndScissorMode();
  DrawRectangleLinesEx(ar, 3, gold);
}

int main() {
  SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
  InitWindow(SCREEN_W, SCREEN_H, "Zakat & Tax Calculator | PF LAB 1J");
  SetTargetFPS(60);

  const char *reg[] = {"fonts/Poppins-Regular.ttf", "C:/Windows/Fonts/segoeui.ttf",
                       "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                       "/System/Library/Fonts/Supplemental/Arial.ttf", "/Library/Fonts/Arial.ttf"};
  const char *heavy[] = {"fonts/Poppins-SemiBold.ttf", "C:/Windows/Fonts/segoeuib.ttf",
                         "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
                         "/System/Library/Fonts/Supplemental/Arial Bold.ttf", "/Library/Fonts/Arial Bold.ttf"};
  font = LoadUiFont(reg, 5);
  bold = LoadUiFont(heavy, 5);

  Color navy = {15, 42, 74, 255}, gold = {201, 162, 39, 255}, bg = {238, 241, 246, 255};
  Color green = {17, 102, 76, 255}, maroon = {140, 30, 50, 255}, ink = {45, 55, 72, 255};
  Color soft = {120, 130, 146, 255}, border = {205, 212, 224, 255}, hint = {165, 172, 184, 255};

  TextBox sal = {{60, 202, 390, 46}, "", 0, true};
  TextBox sav = {{60, 288, 390, 46}, "", 0, false};
  Rectangle btn = {60, 358, 250, 50}, rst = {325, 358, 125, 50};
  Rectangle card = {30, 110, 450, 490}, scene = {500, 110, 430, 490};

  double zakat = 0, tax = 0, atax = 0, net = 0;
  double sz = 0, st = 0, sa = 0, sn = 0;
  bool show = false;
  float rAge = 0, err = 0, mt = 0, ct = 0;
  int cnt = 0;
  Mood mood = MOOD_IDLE;

  while (!WindowShouldClose()) {
    Vector2 mp = GetMousePosition();
    float dt = GetFrameTime();
    float t = (float)GetTime();
    bool click = IsMouseButtonPressed(MOUSE_LEFT_BUTTON);

    if (click) {
      sal.active = CheckCollisionPointRec(mp, sal.rect);
      sav.active = CheckCollisionPointRec(mp, sav.rect);
    }
    if (IsKeyPressed(KEY_TAB)) {
      sav.active = sal.active;
      sal.active = !sal.active;
    }
    if (sal.active) UpdateTextBox(&sal);
    if (sav.active) UpdateTextBox(&sav);

    bool hover = CheckCollisionPointRec(mp, btn);
    bool hr = CheckCollisionPointRec(mp, rst);
    if (hover || hr) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    else if (CheckCollisionPointRec(mp, sal.rect) || CheckCollisionPointRec(mp, sav.rect)) SetMouseCursor(MOUSE_CURSOR_IBEAM);
    else SetMouseCursor(MOUSE_CURSOR_DEFAULT);

    if (hr && click) {
      sal.text[0] = sav.text[0] = '\0';
      sal.len = sav.len = 0;
      show = false;
      mood = MOOD_IDLE;
      err = 0;
      for (int i = 0; i < MAX_COINS; i++) coins[i].active = false;
      SetBubble("Assalamu Alaikum!", "Enter your details below.");
    }

    if ((hover && click) || IsKeyPressed(KEY_ENTER)) {
      if (!sal.len && !sav.len) err = 3;
      else {
        double ms = atof(sal.text);
        atax = CalculateTax(ms * 12);
        tax = atax / 12;
        zakat = CalculateZakat(atof(sav.text));
        net = ms - tax;
        show = true;
        rAge = err = mt = ct = 0;
        sz = st = sa = sn = 0;
        cnt = 0;
        for (int i = 0; i < MAX_COINS; i++) coins[i].active = false;
        if (zakat > 0) {
          mood = MOOD_GIVING;
          SetBubble("Jazakallah Khair!", TextFormat("Zakat: %s", FormatAmount(zakat)));
        } else {
          mood = MOOD_CALM;
          SetBubble("Alhamdulillah!", "Below the nisab: no zakat due.");
          SpawnSparks((Vector2){scene.x + 106, scene.y + 340}, 10, (Color){232, 90, 110, 255}, 1, 60, -40);
        }
      }
    }

    if (show && IsKeyPressed(KEY_S)) {
      ofstream f("receipt.txt");
      f << "Monthly salary: " << FormatAmount(net + tax) << "\n";
      f << "Monthly tax: " << FormatAmount(tax) << "\n";
      f << "Annual tax: " << FormatAmount(atax) << "\n";
      f << "Salary after tax: " << FormatAmount(net) << "\n";
      f << "Zakat due: " << FormatAmount(zakat) << "\n";
      f.close();
      if (f) SetBubble("Receipt saved!", "Check receipt.txt");
      else SetBubble("Save failed", "Could not write receipt.txt");
    }

    mt += dt;
    bAge += dt;
    if (err > 0) err -= dt;
    if (rAge < 5) rAge += dt;
    if (bump > 0) bump -= dt;
    if (glow > 0) glow -= dt * 1.4f;

    float k = Clamp01(dt * 5);
    sz += (zakat - sz) * k;
    if (fabs(zakat - sz) < 0.005) sz = zakat;
    st += (tax - st) * k;
    if (fabs(tax - st) < 0.005) st = tax;
    sa += (atax - sa) * k;
    if (fabs(atax - sa) < 0.005) sa = atax;
    sn += (net - sn) * k;
    if (fabs(net - sn) < 0.005) sn = net;

    if (mood == MOOD_GIVING) {
      if (mt > 0.6f && cnt < 10) {
        ct -= dt;
        if (ct <= 0) {
          for (int i = 0; i < MAX_COINS; i++) {
            if (coins[i].active) continue;
            coins[i].start = (Vector2){hand.x + 4, hand.y - 2};
            coins[i].end = (Vector2){scene.x + 361, scene.y + 363};
            coins[i].t = coins[i].spin = 0;
            coins[i].active = true;
            break;
          }
          SpawnSparks((Vector2){hand.x + 6, hand.y - 4}, 3, (Color){255, 226, 120, 255}, 0, 70, 60);
          cnt++;
          ct = 0.28f;
        }
      }
      bool busy = false;
      for (int i = 0; i < MAX_COINS; i++)
        if (coins[i].active) busy = true;
      if (mt > 3.4f && !busy && cnt >= 10) mood = MOOD_IDLE;
    }
    if (mood == MOOD_CALM && mt > 4.2f) mood = MOOD_IDLE;
    if (mood == MOOD_CALM) {
      ct -= dt;
      if (ct <= 0) {
        SpawnSparks((Vector2){scene.x + 100, scene.y + 330}, 1, (Color){232, 90, 110, 255}, 1, 40, -50);
        ct = 0.45f;
      }
    }

    for (int i = 0; i < MAX_COINS; i++) {
      if (!coins[i].active) continue;
      coins[i].t += dt / 0.85f;
      coins[i].spin += dt * 15;
      if (coins[i].t >= 1) {
        coins[i].active = false;
        bump = 0.3f;
        glow = 1;
        SpawnSparks(coins[i].end, 7, (Color){255, 220, 100, 255}, 0, 110, 160);
      }
    }
    UpdateSparks(dt);

    float tr1 = 12, tr2 = 4, tl1 = -150, tl2 = -172;
    if (mood == MOOD_GIVING) { tr1 = 68; tr2 = 88; tl1 = -35; tl2 = 115; }
    else if (mood == MOOD_CALM) { tl1 = -35; tl2 = 115; }
    float ka = Clamp01(dt * 7);
    pr1 += (tr1 - pr1) * ka;
    pr2 += (tr2 - pr2) * ka;
    pl1 += (tl1 - pl1) * ka;
    pl2 += (tl2 - pl2) * ka;
    wave += ((mood == MOOD_IDLE ? 1 : 0) - wave) * ka;
    toss += ((mood == MOOD_GIVING && mt > 0.5f ? 1 : 0) - toss) * ka;
    happy += ((mood != MOOD_IDLE ? 1 : 0) - happy) * ka;

    BeginDrawing();
    ClearBackground(bg);

    DrawRectangleGradientH(0, 0, SCREEN_W, 90, navy, (Color){29, 79, 130, 255});
    for (int r = 0; r < 2; r++)
      for (int c = 0; c < 26; c++)
        DrawStar((Vector2){c * 40.0f + (r % 2 ? 20 : 0), 22.0f + r * 40}, 13, 0, Fade(WHITE, 0.06f));
    DrawRectangle(0, 90, SCREEN_W, 4, gold);
    DrawCentered(bold, "Zakat & Tax Calculator", SCREEN_W / 2.0f, 14, 34, WHITE);
    const char *sub = "PREPARED BY FASTIANS   |   ALL AMOUNTS IN PKR";
    float sw = MeasureTextEx(bold, sub, 13, 3).x;
    DrawTextEx(bold, sub, (Vector2){(SCREEN_W - sw) / 2, 60}, 13, 3, (Color){226, 190, 80, 255});

    DrawRectangle((int)card.x + 4, (int)card.y + 6, (int)card.width, (int)card.height, Fade(navy, 0.10f));
    DrawRectangleRec(card, WHITE);
    DrawRectangleLinesEx(card, 1, border);
    DrawRectangle((int)card.x, (int)card.y, (int)card.width, 4, gold);
    DrawLabel(bold, "Your details", 60, 124, 22, navy);
    DrawLabel(font, "Fill in both boxes to see your zakat and tax.", 60, 152, 14, soft);

    DrawLabel(bold, "Monthly Salary in pkr:", 60, 178, 15, ink);
    if (sal.len) {
      const char *p = FormatAmount(atof(sal.text));
      DrawLabel(font, p, 450 - LabelWidth(font, p, 14), 179, 14, green);
    }
    DrawRoundBox(sal.rect, 9, WHITE, sal.active ? navy : border, sal.active ? 2 : 1);
    if (!sal.len) DrawLabel(font, "e.g. 150000", 74, 213, 20, hint);
    DrawLabel(font, sal.text, 74, 212, 22, navy);
    if (sal.active && (int)(t * 2) % 2 == 0)
      DrawRectangle((int)(76 + LabelWidth(font, sal.text, 22)), 212, 2, 26, gold);

    DrawLabel(bold, "Zakat Saving in pkr:", 60, 264, 15, ink);
    if (sav.len) {
      const char *p = FormatAmount(atof(sav.text));
      DrawLabel(font, p, 450 - LabelWidth(font, p, 14), 265, 14, green);
    }
    DrawRoundBox(sav.rect, 9, WHITE, sav.active ? navy : border, sav.active ? 2 : 1);
    if (!sav.len) DrawLabel(font, "e.g. 500000", 74, 299, 20, hint);
    DrawLabel(font, sav.text, 74, 298, 22, navy);
    if (sav.active && (int)(t * 2) % 2 == 0)
      DrawRectangle((int)(76 + LabelWidth(font, sav.text, 22)), 298, 2, 26, gold);

    Color fill = hover ? (IsMouseButtonDown(MOUSE_LEFT_BUTTON) ? (Color){160, 126, 24, 255} : gold) : navy;
    DrawRoundBox(btn, 10, fill, fill, 0);
    DrawCentered(bold, "Calculate", 185, 370, 22, hover ? navy : WHITE);
    DrawRoundBox(rst, 10, hr ? (Color){232, 236, 243, 255} : WHITE, border, 1);
    DrawCentered(bold, "Reset", 387.5f, 370, 20, navy);

    if (err > 0) DrawLabel(font, "Please enter your salary, your savings, or both.", 60, 414, 15, maroon);
    DrawLine(60, 434, 450, 434, border);

    if (show) {
      float a = EaseOut(rAge / 0.5f), off = (1 - a) * 10;
      int rate = atax <= 0 ? 0 : atax <= 30000 ? 5 : atax <= 150000 ? 10 : 15;
      const char *p = FormatAmount(sz);
      DrawLabel(font, "Zakat due", 60, 446 + off, 17, Fade(ink, a));
      DrawLabel(bold, p, 450 - LabelWidth(bold, p, 26), 440 + off, 26, Fade(green, a));
      p = FormatAmount(st);
      DrawLabel(font, "Monthly income tax", 60, 484 + off, 17, Fade(ink, a));
      DrawLabel(bold, p, 450 - LabelWidth(bold, p, 26), 478 + off, 26, Fade(maroon, a));
      p = FormatAmount(sa);
      DrawLabel(font, TextFormat("Annual income tax (%d%% slab)", rate), 60, 520 + off, 15, Fade(soft, a));
      DrawLabel(bold, p, 450 - LabelWidth(bold, p, 16), 518 + off, 16, Fade(ink, a));
      p = FormatAmount(sn);
      DrawLabel(font, "Salary after tax (monthly)", 60, 546 + off, 15, Fade(soft, a));
      DrawLabel(bold, p, 450 - LabelWidth(bold, p, 16), 544 + off, 16, Fade(ink, a));

      bool due = zakat > 0;
      DrawRectangleRounded((Rectangle){60, 568, 390, 22}, 0.5f, 8, due ? Fade(green, 0.12f * a) : Fade(soft, 0.14f * a));
      DrawCentered(font, due ? "Savings reached the nisab: zakat is payable." : "Savings are below the nisab: no zakat due.",
                   255, 570, 14, Fade(due ? green : ink, a));
    } else {
      DrawCentered(bold, "Your results will appear here", 255, 466, 18, (Color){150, 158, 172, 255});
      DrawCentered(font, "Tab switches boxes   |   Enter calculates", 255, 494, 14, hint);
    }

    DrawScene(scene, t);
    DrawCentered(font, TextFormat("Zakat is 2.5%% of savings at or above the nisab of %s. Press S to save a receipt.",
                                  FormatAmount(NISAB)),
                 SCREEN_W / 2.0f, 612, 13, soft);
    EndDrawing();
  }
  UnloadFont(font);
  UnloadFont(bold);
  CloseWindow();
  return 0;
}
