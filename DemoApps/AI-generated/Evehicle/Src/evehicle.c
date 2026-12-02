// Port of EVEHICLE VM816C demo. Original rendering and generated asset map retained.
#include "EvehicleGraphics.h"

#include "ev_assets.h"
#if EVEHICLE_HOST_ASSETS
#include "EvehicleHostAssets.h"
#endif
typedef char EvehicleAssetMapMatches[(ASSETS_END == EVEHICLE_ASSET_BYTES) ? 1 : -1];

#define XS(x)           (((x) * SCREEN_WIDTH) / 800)
#define YS(y)           (((y) * SCREEN_HEIGHT) / 480)

#define MS_IN_MINUTE  (60 * 1000)
#define MS_IN_HOUR    (60 * MS_IN_MINUTE)
#define MS_IN_DAY     (24 * MS_IN_HOUR)

int graph_handle;
Bitmap rdigit[10];

static void cold(void);

#define MASK_ALPHA()   eve_BlendFunc(ZERO, SRC_ALPHA)

static void bm_draw(Bitmap *bm, int x, int y)
{
  Bitmap_draw_xy(bm, XS(x), YS(y), 0);
}

void polar(float *x, float *y, float r, float th)
{
  *x = r * -sin(th);
  *y = r * -cos(th);
}

int lerp(int t, int a, int b)
{
  return a + ((b - a) * t / 255);
}

float flerp(float t, int a, int b)
{
  return a + ((b - a) * t);
}

typedef struct veh_t {

  uint32_t t;
  uint8_t phase;

  uint32_t t0;                // Last update time
  float power;                // in Watts
  float speed;                // Km/h

  uint32_t trip_time;         // in millis

  int mileage;
  uint16_t bearing;
  float batt;
  int range, recovery;
  uint32_t day_time;
  float odo, trip;
  struct veh_lamps_t {
    int haz;
    int abs;
    int warning;
    int high_beam;
    int eco;
    int ice;
  } lamps;
  int turn[2];
  int lamptest;
  int tu, anim;
  int high_beam;

  float
    px, pz,               // position
    cx, cz,               // camera position
    ct;                   // camera angle, radians

} veh_t;
static void veh_t_start(veh_t *self, uint32_t now) {

    self->t0 = now;
    self->odo = 8888.8;
    self->trip = 87.99;
    self->day_time = (9 * 60 + 47) * MS_IN_MINUTE;
    self->batt = 100;
    self->lamptest = 60;

}
static void veh_t_demo(veh_t *self) {

    self->power = (5000 + eve_rsin(2000, self->t * 163) + eve_rsin(2500, self->t * 137)) * 0.01;
    self->tu = eve_rsin(300, self->t * 71);
    self->turn[0] = self->tu < 80;
    self->turn[1] = self->tu > 80;
    self->anim = constrain(5 + (self->tu / 51), 0, 10);
    self->bearing += self->tu;
    self->recovery = self->t % 98;
    self->lamps.haz       = (self->lamptest > 1) || ((self->t +  33) % 181) < 45;
    self->lamps.abs       = (self->lamptest > 2) || ((self->t +  66) % 193) < 45;
    self->lamps.warning   = (self->lamptest > 3) || ((self->t +  99) % 197) < 45;
    self->lamps.high_beam = (self->lamptest > 4) || ((self->t + 133) % 199) < 45;
    self->lamps.eco       = (self->lamptest > 5) || ((self->t + 166) % 211) < 45;
    self->lamps.ice       = (self->lamptest > 6) || ((self->t + 199) % 223) < 45;

    self->t++;

}
static void veh_t_control(veh_t *self) {

    veh_t_demo(self);
    return;

}
static void veh_t_physics(veh_t *self, uint32_t now) {

    uint32_t t1 = now;
    uint32_t td = t1 - self->t0;
    self->t0 = t1;

    self->speed = self->speed * (119 / 120.) + self->power / 100;

    self->trip_time += td;
    self->day_time = (self->day_time + td) % MS_IN_DAY;
    float th = 2.3 * M_PI;
    float view_angle = 5.500;
    th = (M_PI * -self->bearing / 32768) - view_angle;
    float r = -1.442;
    polar(&self->cx, &self->cz, r, th);
    self->cx = -self->cx;
    self->cx += self->px;
    self->cz += self->pz;
    self->ct = -th;

    float vx, vz;
    polar(&vx, &vz, self->speed / 2000., M_PI * self->bearing / 32768);
    self->px += vx;
    self->pz += vz;

    float traveled = td * self->speed * (1.0 / MS_IN_HOUR);
    self->odo += traveled;
    self->trip += traveled;

    self->batt -= self->power * 1e-4;
    if (self->batt < 0)
      self->batt = 100;
    self->range = self->batt * .831;

    self->mileage = 45 - 23 * pow(self->speed * (1.0 / 120), 2);

    if (self->lamptest)
      self->lamptest--;

    self->phase += 7;

}
static veh_t veh;

//
// ============================== Asset loading ==============================
//

void bitmap_from_char(Bitmap *b, int font, int ch)
{
  uint32_t font_addr = eve_rd32(0x309074 + 4 * font);
  int w = eve_rd(font_addr + ch);

  int fmt     = eve_rd32(font_addr + 128);
  int stride  = eve_rd32(font_addr + 132);
  int width   = eve_rd32(font_addr + 136);
  int height  = eve_rd32(font_addr + 140);
  int source  = eve_rd32(font_addr + 144);

  b->size.x = width;
  b->size.y = height;
  b->source = source + ch * stride * height;
  b->format = fmt;
  b->handle = -1;
  b->center.x = w / 2;
  b->center.y = height / 2;
}

#if EVEHICLE_HOST_ASSETS
static void cold(void)
{
  /* Lossless cache avoids BASIC flash reads and sends 163 KB instead of 1 MB.
     The shared BT817 CMD_INFLATE helper uses the HAL FIFO; no flash is programmed. */
  stage("host compressed upload and inflate");
  if (!EVE_CoCmd_inflate_progMem(&hal, 0, evehicle_host_bitmaps, evehicle_host_bitmap_bytes))
    fail("Host asset inflate failed");
  stage("bitmap CRC");
  if (!EVE_CoCmd_memCrc(&hal, 0, EVEHICLE_ASSET_BYTES, &assetReadCrc) ||
      assetReadCrc != ASSETS_CRC) fail("Asset CRC mismatch");
  stage("host setup upload and CRC");
  EVE_Hal_wrMem(&hal, EVEHICLE_RAM_SETUP, evehicle_host_setup, EVEHICLE_SETUP_BYTES);
  if (!EVE_CoCmd_memCrc(&hal, EVEHICLE_RAM_SETUP, EVEHICLE_SETUP_BYTES, &setupReadCrc) ||
      setupReadCrc != EVEHICLE_SETUP_CRC) fail("Setup stream CRC mismatch");
}
#else
static void cold(void)
{
  uint32_t result = 0, crc = 0;
  uint8_t status = EVE_Hal_rd8(&hal, REG_FLASH_STATUS);
  if (status == FLASH_STATUS_DETACHED) EVE_CoCmd_flashAttach(&hal);
  if (!EVE_Cmd_waitFlush(&hal)) fail("Flash attach failed");
  EVE_CoCmd_flashFast(&hal, &result);
  flashFastResult = result;
  if (!EVE_Cmd_waitFlush(&hal)) fail("Flash command failed");
  status = EVE_Hal_rd8(&hal, REG_FLASH_STATUS);
  if (!EVEHICLE_DEFER_BOOT_LOGS) printf("Flash status %u, fast result 0x%lx\n", status, (unsigned long)result);
  /* BT81x programming guide section 2.9, table 5 permits FLASHREAD in BASIC
     and FULL. This application renders entirely from RAM_G, not from flash.
     Preserve sector 0 even when its driver cannot enter FULL mode. */
  if (status != FLASH_STATUS_BASIC && status != FLASH_STATUS_FULL)
    fail("Flash is neither BASIC nor FULL");
  if (!EVEHICLE_DEFER_BOOT_LOGS) printf("EVEHICLE R9 flash read mode: %s\n", status == FLASH_STATUS_BASIC ? "BASIC" : "FULL");
  if (result && !EVEHICLE_DEFER_BOOT_LOGS) printf("FLASHFAST warning 0x%04lx; verifying existing bytes using BASIC reads\n", (unsigned long)result);

  stage("flash sector 0 check");
  if (!EVE_CoCmd_flashRead_flush(&hal, 0, 0, 4096) ||
      !EVE_CoCmd_memCrc(&hal, 0, 4096, &flashBlobCrc))
    fail("Flash sector 0 read failed");
  if (!EVEHICLE_DEFER_BOOT_LOGS) printf("Flash sector 0 CRC %08lx; source image %08lx\n",
    (unsigned long)flashBlobCrc, (unsigned long)EVEHICLE_BLOB_CRC);

  stage("bitmap asset read");
  if (!EVE_CoCmd_flashRead_flush(&hal, 0, EVEHICLE_FLASH_BITMAPS, EVEHICLE_ASSET_BYTES))
    fail("Asset flash read failed");
  stage("bitmap asset CRC");
  bool crcOk = EVE_CoCmd_memCrc(&hal, 0, ASSETS_END, &crc);
  assetReadCrc = crc;
  if (!crcOk || crc != ASSETS_CRC) fail("Asset CRC mismatch");
  if (!EVEHICLE_DEFER_BOOT_LOGS) printf("Asset CRC 0x%08lx verified\n", (unsigned long)crc);

  stage("setup stream read and CRC");
  if (!EVE_CoCmd_flashRead_flush(&hal, EVEHICLE_RAM_SETUP, EVEHICLE_FLASH_SETUP, EVEHICLE_SETUP_BYTES))
    fail("Setup stream read failed");
  if (!EVE_CoCmd_memCrc(&hal, EVEHICLE_RAM_SETUP, EVEHICLE_SETUP_BYTES, &setupReadCrc) ||
      setupReadCrc != EVEHICLE_SETUP_CRC) fail("Setup stream CRC mismatch");
  if (!EVEHICLE_DEFER_BOOT_LOGS) printf("Setup CRC 0x%08lx verified\n", (unsigned long)setupReadCrc);
}

#endif

// ============================== 3D grid ==============================
//

#define GRID_X XS(286)
#define GRID_Y YS(281)

void draw_grid()
{
  float tx0, ty0;       // texture start
  float tx1, ty1;       // texture start
  float vx0, vy0;
  float vx1, vy1;

  float s = 320 / 1;
  float s2 = 256 * s;
  float s1 = s2 / 228;

  float th = .4;
  polar(&vx0, &vy0, 1., veh.ct - th);
  polar(&vx1, &vy1, 1., veh.ct + th);
  // printf("vx0 = %f,%f\n", vx0, vy0);
  // printf("vx1 = %f,%f\n", vx1, vy1);

  float nearPlane = 1.344, farPlane = 3.229;
  float rr = 1 / (farPlane - nearPlane);

  eve_Begin(BITMAPS);
  eve_SaveContext();
  eve_VertexTranslateX(16 * GRID_X);
  eve_VertexTranslateY(16 * GRID_Y);
  eve_BlendFunc(SRC_ALPHA, 0);
  eve_ColorRGB(0xffd687);

  static float t_t[135];
  static uint32_t vx_t[135];
  {
    static int cold = 1;
    if (cold) {
      cold = 0;
      for (int y = 0; y < 135; y++) {
        t_t[y] = 1 / ((y / 228.) + .2);
        int lod = min(31, (int)(2 + 29 * (t_t[y] - nearPlane) * rr));
        vx_t[y] = VERTEX2II(0, y, GRID_HANDLE, lod);
      }
    }
  }

  for (int y = 4; y < 125; y++) {
    float t = t_t[y];
    tx0 = veh.cx + vx0 * t;
    ty0 = veh.cz + vy0 * t;
    tx1 = veh.cx + vx1 * t;
    ty1 = veh.cz + vy1 * t;

    float txm = (tx0 + tx1) / 2;
    float tym = (ty0 + ty1) / 2;
#if 0
    if (y == 100)
      printf("line 100 (%6.3f %6.3f %6.3f) -> (%6.3f, %6.3f) + (%6.3f, %6.3f) -> (%6.3f, %6.3f)\n",
        veh.cx, veh.cz, veh.ct,
        tx0,ty0,  tx1,ty1,
        txm, tym);
#endif

#if 1
    int dx = (int)(0.5 + s1 * (tx1 - tx0));
    int dy = (int)(0.5 + s1 * (ty1 - ty0));
    eve_BitmapTransformA(dx);
    eve_BitmapTransformC((int)(0.5 + s2 * txm) - 114 * dx);
    eve_BitmapTransformD(dy);
    eve_BitmapTransformF((int)(0.5 + s2 * tym) - 114 * dy);
    eve_cmd32(vx_t[y]);
#endif
  }
  eve_RestoreContext();
  eve_SaveContext();
  eve_BlendFunc(0, SRC_ALPHA);
  eve_Vertex2ii(GRID_X, GRID_Y - 27, GRIDMASK_HANDLE, 0);
  eve_RestoreContext();
}

//
// ============================== Centre dial ==============================
//

#define R6 PIXELS(235.5)
#define TH0 0x2380
#define TH1 (0x10000 - TH0)

void ondial(int *x, int *y, int r, int th)
{
#if SCREEN_WIDTH == 800
  *x = PIXELS(398.5) - eve_rsin((236 * r) >> 8, th);
  *y = PIXELS(286) + eve_rcos(r, th);
#else
  int r2 = (r * 295) >> 8;
  *x = XS(PIXELS(398)) - eve_rsin(r2, th);
  *y = YS(PIXELS(286)) + eve_rcos(r2, th);
#endif
}

void vertexP(int r, int th)
{
  int x, y;
  ondial(&x, &y, r, th);
  eve_Vertex2f(x, y);
}

void arc(int r, int th0, int th1)
{
  Poly p;
  int x, y;
  int R = (r * 375) >> 8;   // = 256 / cos 45

  Poly_begin(&p);
  ondial(&x, &y, 0, 0);
  Poly_v(&p, x, y);
  for (int t = th0; t < th1; t += 0x4000) {
    ondial(&x, &y, R, t);
    Poly_v(&p, x, y);
  }
  ondial(&x, &y, R, th1);
  Poly_v(&p, x, y);
  Poly_paint(&p);    // Now poly is in stencil
  eve_ColorMask(1,1,1,1);
  eve_StencilFunc(EQUAL, 255, 255);
}

void speed_glow(int th)
{

  eve_SaveContext();
  arc(R6, TH0 - DEGREES(5), th);
  eve_cmd_append(SPEED_GLOW, SPEED_GLOW_LEN);
  eve_RestoreContext();
}

void speed_needle(int th)
{
  eve_SaveContext();
  eve_ScissorSize(800, 436);
  eve_LineWidth(PIXELS(1.5));
  eve_Begin(LINE_STRIP);
  vertexP(R6 - PIXELS(32), th);
  vertexP(R6, th);
  eve_LineWidth(PIXELS(1.25));
  vertexP(R6, th - 300);
  eve_RestoreContext();
}

void draw_speed(float sp) // in km/h
{
  eve_ColorRGB((veh.lamps.high_beam == 2) ? 0x678de9 : 0xff0000);

  int th = min(TH1, TH0 + (int)(sp * (TH1 - TH0) * 1 / 120.));
  speed_glow(th);
  speed_needle(th);
}

//
// ============================== All gauges ==============================
//

static void vxf(int x, int y)
{
  eve_Vertex2f(XS(x), YS(y));
}

void rect(int x0, int y0, int x1, int y1)
{
  x0 <<= 4;
  y0 <<= 4;
  x1 <<= 4;
  y1 <<= 4;

  int r = 16 * 12;
  eve_Begin(RECTS);
  eve_ColorRGB(0x063247);
  eve_LineWidth(16 * 14);
  vxf(x0 + r, y0 + r);
  vxf(x1 - r, y1 - r);

  eve_ColorRGB(0x051522);
  eve_LineWidth(16 * 11);
  vxf(x0 + r, y0 + r);
  vxf(x1 - r, y1 - r);
}

void cmd_printf(int x, int y, int font, int o, const char *fmt, ...)
{
  char buf[30];
  va_list ap;

  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  eve_cmd_text(XS(x), YS(y), font, o, buf);
}

typedef struct NumberGauge {

  int16_t x0, y0, x1, y1;
  int16_t value_font;
  const char *label;


} NumberGauge;
static void NumberGauge_draw_fixed(NumberGauge *self) {

    rect(self->x0, self->y0, self->x1, self->y1);
    eve_ColorRGB(0xaccdcb);
    eve_cmd_text(XS((self->x0 + self->x1) / 2), YS(self->y0 + 16), FONT0_HANDLE, OPT_CENTER, self->label);

}
static void NumberGauge_draw_value(NumberGauge *self, const char *fmt, ...) {

    char buf[20];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    eve_cmd_text(XS(1 + (self->x0 + self->x1) / 2), YS(self->y0 + 41), self->value_font, OPT_CENTER, buf);

}

#define NOVAL -999999

typedef struct RulerGauge {

  int16_t x0, y0, x1, y1;
  float scale;
  float avg;
  const char *label;
  xy pp;

 } RulerGauge;
static xy *RulerGauge_pos(RulerGauge *self,int x,float n) {
 int yhi=self->y0+34,ylo=self->y1-10;
 xy_set(&self->pp,x-PIXELS(GRAPH_DOT_WIDTH)/2,PIXELS(ylo+(yhi-ylo)*self->scale*n)-PIXELS(GRAPH_DOT_HEIGHT)/2);
 return &self->pp;
}
static void RulerGauge_draw_fixed(RulerGauge *self) {

    rect(self->x0, self->y0, self->x1, self->y1);
    eve_ColorRGB(0xaccdcb);
    eve_cmd_text(XS((self->x0 + self->x1) / 2    ), YS(self->y0 + 10), FONT0_HANDLE, OPT_CENTER, self->label);
    eve_cmd_text(XS((self->x0 + self->x1) / 2 - 1), YS(self->y0 + 27), FONT0_HANDLE, OPT_CENTER, "AVG CUR");
    eve_ColorRGB(0xffffff);
    bm_draw(&bitmaps.ruler, (self->x0 + self->x1) / 2, 377);

}
static void RulerGauge_draw_value(RulerGauge *self, float n) {

    eve_ColorRGB(0x0b87dd);
    if (self->avg == NOVAL)
      self->avg = n;
    else
      self->avg += .003 * (n - self->avg);
    eve_Begin(BITMAPS);
    eve_BitmapHandle(GRAPH_DOT_HANDLE);
    xy_draw(RulerGauge_pos(self, XS(PIXELS(self->x0 + 21)), YS(self->avg)), 0);
    xy_draw(RulerGauge_pos(self, XS(PIXELS(self->x0 + 42)), YS(n)), 0);

}

typedef struct GraphGauge {

  int16_t x0, y0, x1, y1, id;
  const char *label;
  int t;


} GraphGauge;
static void GraphGauge_draw_fixed(GraphGauge *self) {

    rect(self->x0, self->y0, self->x1, self->y1);
    eve_ColorRGB(0xaccdcb);
    eve_cmd_text(XS((self->x0 + self->x1) / 2),     YS(self->y1 + 8), FONT0_HANDLE, OPT_CENTER, self->label);
    eve_ColorRGB(0x738887);
    bm_draw(&bitmaps.graph_grid, (self->x0 + self->x1) / 2, 146);
    eve_SaveContext();
    eve_ColorMask(0, 0, 0, 1);
    eve_BlendFunc(1, 0);
    eve_ColorA(128);
    eve_BitmapHandle(graph_handle);
    eve_BitmapSize(BILINEAR, REPEAT, BORDER, XS(174), 50);
    eve_BitmapTransformA(512);
    eve_BitmapTransformC(43 + self->t * 85);
    eve_BitmapTransformE(512);
    eve_BitmapTransformF(128);
    eve_Cell(self->id);
    vxf(PIXELS(self->x0 + 6), PIXELS(self->y0 + 6));
    eve_RestoreContext();
    eve_SaveContext();
    eve_BlendFunc(DST_ALPHA, ONE_MINUS_DST_ALPHA);
    eve_ColorRGB(0xffffff);
    eve_BitmapHandle(GRAPHGRAD_HANDLE);
    vxf(PIXELS(self->x0 + 6), PIXELS(self->y0 + 6));
    eve_RestoreContext();

}
static void GraphGauge_draw_value(GraphGauge *self, float f) {

    // The host owns both 512-byte graph rings. Rendering uses the next sample.
    // Keep the fractional 85/256 texture phase periodic without signed overflow.
    uint32_t a = ASSETS_END + 512 * self->id;
    // Right-hand edge is x=174
    uint32_t bx = ((174 * 512 + 43 + self->t * 85) >> 8) & 511;
    eve_wr(a + bx, (int)(100 * (1 - f)));
    self->t = (self->t + 1) & 131071;

}

NumberGauge
  ng_dist       = { 78, 256, 159, 319, FONT3_HANDLE, "DIST Km"},
  ng_mileage    = { 78, 332, 169, 395, FONT3_HANDLE, "MILEAGE"},
  ng_trip_time  = { 78, 408, 199, 470, FONT2_HANDLE, "TRIP TIME"},
  ng_batt       = {639, 256, 720, 319, FONT3_HANDLE, "BATT %"},
  ng_range      = {630, 332, 720, 395, FONT3_HANDLE, "RANGE Km"},
  ng_recovery   = {600, 408, 720, 470, FONT3_HANDLE, "PWR USED"};

RulerGauge
  rg_speed      = {  7, 257,  69, 472, 1.f/120, NOVAL, "SPEED"},
  rg_power      = {730, 257, 792, 472, 1.f/100, NOVAL, "PWR"};

GraphGauge
  gr_speed      = {  7, 115, 193, 177, 0, "SPEED GRAPH THIS TRIP"},
  gr_power      = {606, 115, 792, 177, 1, "POWER GRAPH THIS TRIP"};

//
// ============================== Lamps ==============================
//

typedef struct Lamp {

  int16_t x, y;
  int32_t color;
  Bitmap *bm;


} Lamp;
static void Lamp_draw_fixed(Lamp *self) {

}
static void Lamp_draw_value(Lamp *self, int lit) {

    if (lit) {
      eve_ColorRGB(self->color);
      bm_draw(self->bm, self->x, self->y);
      bm_draw(&bitmaps.glow, self->x, self->y);
    } else {
      eve_ColorRGB(0x063247);
      bm_draw(self->bm, self->x, self->y);
    }

}

struct lamps_t {
  Lamp haz, abs, warning, high_beam, eco, ice;
} lamps = {
  { 45, 84, 0xff2000, &bitmaps.haz },
  {116, 84, 0xff2000, &bitmaps.abs },
  {190, 84, 0xff2000, &bitmaps.warning },
  {621, 84, 0x002080, &bitmaps.high_beam },
  {696, 85, 0x208040, &bitmaps.eco },
  {765, 84, 0x2080c0, &bitmaps.ice }
};

//
// ============================== ODO and TRIP ==============================
//

const int
  ANGLE_ODO = DEGREES(139.0),
  ANGLE_TRIP =  DEGREES(197.0);

void draw_six(int a, uint32_t v)
{
  char buf[7];
  xy p;

  snprintf(buf, sizeof(buf), "%06lu", (unsigned long)(v % 1000000));
  for (int i = 0; i < 6; i++) {
    ondial(&p.x, &p.y, R6 + PIXELS(22.5), a);
    Bitmap_draw(&rdigit[buf[i] - '0'], &p, a + 0x8000);
    a += DEGREES(5);
  }
}

//
// ============================== Drawing loop ==============================
//

void draw_bg_fixed()
{
  eve_ClearColorRGB(0x051522);
  eve_Clear();

  NumberGauge_draw_fixed(&ng_dist);
  NumberGauge_draw_fixed(&ng_mileage);
  NumberGauge_draw_fixed(&ng_trip_time);
  NumberGauge_draw_fixed(&ng_batt);
  NumberGauge_draw_fixed(&ng_range);
  NumberGauge_draw_fixed(&ng_recovery);

  RulerGauge_draw_fixed(&rg_speed);
  RulerGauge_draw_fixed(&rg_power);

  eve_ColorRGB(0xaccdcb);
  eve_cmd_text  (XS(710), YS(219), FONT1_HANDLE, OPT_CENTER, "POWER");
  eve_cmd_text  (XS(710), YS(234), FONT1_HANDLE, OPT_CENTER, "STATISTICS");
  eve_cmd_text  (XS( 88), YS(219), FONT1_HANDLE, OPT_CENTER, "TRIP");
  eve_cmd_text  (XS( 88), YS(234), FONT1_HANDLE, OPT_CENTER, "STATISTICS");

  GraphGauge_draw_fixed(&gr_speed);
  GraphGauge_draw_fixed(&gr_power);

  eve_ColorRGB(0x063247);
  bm_draw(&bitmaps.indicator_frame, 637, 29);
  bm_draw(&bitmaps.indicator_frame_flop, 162, 29);
  bm_draw(&bitmaps.power_icon, 400, 457);

  Lamp_draw_fixed(&lamps.haz);
  Lamp_draw_fixed(&lamps.abs);
  Lamp_draw_fixed(&lamps.warning);
  Lamp_draw_fixed(&lamps.high_beam);
  Lamp_draw_fixed(&lamps.eco);
  Lamp_draw_fixed(&lamps.ice);
}

#define SETMATTE(n) do {\
  eve_ScissorXY(MATTE##n##_X, MATTE##n##_Y); \
  eve_ScissorSize(MATTE##n##_W, MATTE##n##_H); \
  eve_Begin(BITMAPS); \
  eve_SaveContext(); \
  eve_AlphaFunc(GREATER, 0); \
  eve_StencilFunc(ALWAYS, n + 1, 0xff); \
  eve_StencilOp(REPLACE, REPLACE); \
  eve_BitmapHandle(MATTE##n##_HANDLE); \
  eve_Vertex2f(PIXELS(MATTE##n##_X), PIXELS(MATTE##n##_Y)); \
  eve_RestoreContext(); \
  eve_StencilFunc(EQUAL, n + 1, 0xff); \
  } while (0)

void dial_backlights()
{
  eve_SaveContext();
  eve_Begin(POINTS);
  eve_ScissorXY(230, 105);
  eve_ScissorSize(340, 295);

  eve_SaveContext();
  eve_ColorMask(0, 0, 0, 1);
  eve_BlendFunc(1, 0);
  eve_PointSize(PIXELS(177));
  eve_Vertex2f(PIXELS(400), PIXELS(284));
  eve_BlendFunc(0, 0);
  eve_PointSize(PIXELS(150));
  eve_Vertex2f(PIXELS(400), PIXELS(284));
  eve_RestoreContext();
  eve_SaveContext();
  eve_BlendFunc(DST_ALPHA, ONE_MINUS_DST_ALPHA);
  {
    int bf = constrain((int)(255 * veh.power * 0.01), 0, 255);
    uint8_t r = lerp(bf, 0x39, 0xff);
    uint8_t g = lerp(bf, 0x4d, 0x01);
    uint8_t b = lerp(bf, 0x80, 0x03);
    eve_ColorRGB3(r, g, b);
  }
  eve_PointSize(PIXELS(177));
  eve_Vertex2f(PIXELS(400), PIXELS(284));
  eve_RestoreContext();

  xy p;
  bitmaps.box.center.x = 0;
  SETMATTE(1);
  eve_cmd_gradient(293, 412, 0x0dacb6, 377, 451, 0x37d413);
  {
    eve_ColorA(190);
    eve_ColorRGB(0x303030);
    int angle = map(veh.recovery, 0, 100, DEGREES(43), DEGREES(7));
    ondial(&p.x, &p.y, PIXELS(165), angle);
    Bitmap_draw(&bitmaps.box, &p, angle);
    eve_ColorA(255);
  }
  SETMATTE(2);
  eve_cmd_gradient(421, 454, 0xd31900, 503, 410, 0x09b500);
  {
    eve_ColorA(190);
    eve_ColorRGB(0x303030);
    int angle = (int)(flerp(veh.batt * (1. / 100), DEGREES(350), DEGREES(316)));
    ondial(&p.x, &p.y, PIXELS(165), angle);
    Bitmap_draw(&bitmaps.box, &p, angle);
  }
  eve_RestoreContext();
}

static const uint8_t lumcycle[256] = { LUMCYCLE };

/* The original asset pack supplies MATTE0 for this circular indicator window.
   Isolate bitmap, alpha and stencil state; transparent texels and the rectangle
   surrounding the bolt must not overwrite the recovery gauge artwork. */
static void draw_recovery_indicator(void)
{
  eve_SaveContext();
  eve_ScissorXY(MATTE0_X, MATTE0_Y);
  eve_ScissorSize(MATTE0_W, MATTE0_H);
  eve_cmd32(CLEAR_STENCIL(0));
  eve_cmd32(CLEAR(0, 1, 0));
  eve_BitmapTransformA(256);
  eve_cmd32(BITMAP_TRANSFORM_B(0));
  eve_BitmapTransformC(0);
  eve_BitmapTransformD(0);
  eve_BitmapTransformE(256);
  eve_BitmapTransformF(0);
  eve_Cell(0);

  eve_ColorMask(0, 0, 0, 0);
  eve_AlphaFunc(GREATER, 0);
  eve_StencilFunc(ALWAYS, 1, 255);
  eve_StencilOp(KEEP, REPLACE);
  eve_BitmapHandle(MATTE0_HANDLE);
  eve_Begin(BITMAPS);
  eve_Vertex2f(PIXELS(MATTE0_X), PIXELS(MATTE0_Y));

  eve_ColorMask(1, 1, 1, 1);
  eve_BlendFunc(SRC_ALPHA, ONE_MINUS_SRC_ALPHA);
  eve_StencilFunc(EQUAL, 1, 255);
  eve_StencilOp(KEEP, KEEP);
  eve_ColorRGB(0x010101 * map(constrain(veh.recovery, 0, 10), 0, 10, 0, 255));
  bm_draw(&bitmaps.recoverylight, 286, 405);

  /* Do not leave a stencil reference for the later speed-glow wedge. */
  eve_cmd32(CLEAR(0, 1, 0));
  eve_RestoreContext();
}

void draw_all()
{
  draw_bg_fixed();

#ifdef SPIDRIVER
  veh.speed = 56;
#endif
  draw_grid();

  // dial_backlights();
  eve_ColorRGB(0xffffff);
  eve_cmd_append(CENTRE_UNLIT, CENTRE_UNLIT_LEN);
  draw_recovery_indicator();

  RulerGauge_draw_value(&rg_speed, veh.speed);
  RulerGauge_draw_value(&rg_power, (veh.power > 0) ? veh.power : 0);

  eve_ColorRGB(0xaccdcb);
  bm_draw(&bitmaps.odo, 368, 34);
  bm_draw(&bitmaps.trip, 431, 33);
  bm_draw(&bitmaps.recovery, 312, 448);
  bm_draw(&bitmaps.battlvl, 482, 451);

  int ispeed = (int)(veh.speed);
  // if (ispeed == 119) { setup(); return; }
  if (ispeed < 100) {
    eve_cmd_number(XS(400), YS(168), FONT9_HANDLE, OPT_CENTERX, ispeed);
  } else {
    eve_cmd_number(XS(327), YS(168), FONT9_HANDLE, 0, 1);
    eve_cmd_number(XS(367), YS(168), FONT9_HANDLE, 2, ispeed - 100);
  }
  {
    eve_SaveContext();
    eve_BitmapTransformC(-102 * 256 + (veh.bearing * 2));
    eve_Vertex2ii(XS(290), YS(232), COMPASS_GRAPHIC_HANDLE, 0);
    eve_RestoreContext();
  }

  NumberGauge_draw_value(&ng_dist, "%d", (int)(veh.trip) % 1000);
  NumberGauge_draw_value(&ng_mileage, "%d", veh.mileage);
  {
    uint32_t tt = veh.trip_time / 1000;
#ifdef SPIDRIVER
    tt = 79218;
#endif
    int ss = tt % 60;
    int mm = (tt / 60) % 60;
    int hh = (tt / 3600) % 99;
    NumberGauge_draw_value(&ng_trip_time, "%d:%02d:%02d", hh, mm, ss);
  }
  NumberGauge_draw_value(&ng_batt, "%d", (int)(veh.batt));
  NumberGauge_draw_value(&ng_range, "%d", veh.range);
  NumberGauge_draw_value(&ng_recovery, "%d", (int)(veh.power));
  int minutes = veh.day_time / MS_IN_MINUTE;
  cmd_printf(400, 12, FONT2_HANDLE, OPT_CENTER, "%d:%02d", (minutes / 60), minutes % 60);
  draw_six(ANGLE_ODO,   (int)(veh.odo));
  draw_six(ANGLE_TRIP,  (int)(veh.trip));

  draw_speed(veh.speed);
  GraphGauge_draw_value(&gr_speed, veh.speed / 120.);
  GraphGauge_draw_value(&gr_power, veh.power / 100.);

  eve_ColorRGB(0xffffff);
  eve_Cell(veh.anim);
  bm_draw(&bitmaps.lightcycle, 400, 367);
  eve_Cell(0);

  eve_BlendFunc(SRC_ALPHA, 1);
  Lamp_draw_value(&lamps.haz, veh.lamps.haz      );
  Lamp_draw_value(&lamps.abs, veh.lamps.abs      );
  Lamp_draw_value(&lamps.warning, veh.lamps.warning  );
  if (veh.lamps.high_beam == 1)
    lamps.high_beam.color = 0x008020;
  else
    lamps.high_beam.color = 0x002080;
  Lamp_draw_value(&lamps.high_beam, veh.lamps.high_beam);
  Lamp_draw_value(&lamps.eco, veh.lamps.eco      );
  Lamp_draw_value(&lamps.ice, veh.lamps.ice      );

  eve_SaveContext();
  eve_ColorMask(0,0,0,1);
  eve_BlendFunc(1, 0);
  bm_draw(&bitmaps.indicator_bar, 635, 29);
  bm_draw(&bitmaps.indicator_bar_flop, 165, 29);
  eve_RestoreContext();

  if (veh.lamps.haz)
    eve_ColorRGB(0xff8135);
  else
    eve_ColorRGB(0x76ff35);
  eve_PaletteSource(PALETTE + 4 * veh.phase);
  eve_BlendFunc(DST_ALPHA, ONE_MINUS_DST_ALPHA);
  if (veh.turn[0])
    eve_Vertex2ii(17, 0, INDICATOR_FIELD_HANDLE, 0);
  if (veh.turn[1])
    eve_Vertex2ii(491, 0, INDICATOR_FIELD_HANDLE, 1);

  eve_BlendFunc(SRC_ALPHA, 1);
  eve_ColorA(lumcycle[veh.phase]);
  if (veh.turn[0])
    bm_draw(&bitmaps.glow, 85, 28);
  if (veh.turn[1])
    bm_draw(&bitmaps.glow, 800 - 85, 28);
}

#ifdef BT8XXEMU_PLATFORM
static int self_test(void)
{
  veh_t test = {0};
  uint32_t now = 0xfffffff0U;
  unsigned animMask = 0, lampMask = 0, lampOffMask = 0, turnMask = 0;
  bool batteryWrapped = false;
  veh_t_start(&test, now);
  for (unsigned i = 0; i < 24000; ++i) {
    float previousBattery = test.batt;
    float previousTrip = test.trip;
    now += 16; /* Includes unsigned millisecond wraparound. */
    veh_t_control(&test);
    veh_t_physics(&test, now);
    if (!isfinite(test.speed) || test.speed < 0 || test.speed > 120 ||
        test.power < 0 || test.power > 100 || test.anim < 0 || test.anim > 10 ||
        test.batt < 0 || test.batt > 100 || test.trip < previousTrip ||
        test.day_time >= MS_IN_DAY) return 1;
    animMask |= 1U << test.anim;
    turnMask |= test.turn[0] | (test.turn[1] << 1);
    unsigned lampsNow = test.lamps.haz | (test.lamps.abs << 1) |
      (test.lamps.warning << 2) | (test.lamps.high_beam << 3) |
      (test.lamps.eco << 4) | (test.lamps.ice << 5);
    lampMask |= lampsNow;
    lampOffMask |= (~lampsNow) & 0x3f;
    batteryWrapped |= test.batt > previousBattery;
  }
  if (animMask != 0x7ff || lampMask != 0x3f || lampOffMask != 0x3f || turnMask != 3 ||
      !batteryWrapped || test.lamptest || test.trip_time != 24000U * 16U) return 1;
  puts("Self-test PASS: vehicle bounds, 11 sprite cells, six lamps, both indicators, battery cycle, timer wrap");
  return 0;
}

#endif
#if defined(RP2040_PLATFORM)
/* Pico crt0 calls main without argc/argv. Never inspect incoming registers as arguments. */
int main(void)
{
  const bool smoke = false;
#else
int main(int argc, char **argv)
{
  if (argc > 1 && !strcmp(argv[1], "--self-test")) return self_test();
#ifdef BT8XXEMU_PLATFORM
  if (argc > 1 && !strcmp(argv[1], "--list-flash")) {
    BT8XXEMU_FlashDevice devices[128];
    int n = BT8XXEMU_Flash_list(BT8XXEMU_VERSION_API, NULL, devices, 128);
    for (int i=0; i < n && i < 128; ++i) printf("%ls %ls %lld\n", devices[i].PartName, devices[i].FamilyName, (long long)devices[i].SizeBytes);
    return 0;
  }
#endif
  diagnosticTest = argc > 1 && !strcmp(argv[1], "--diagnostic-screen");
  bool smoke = argc > 1 && !strcmp(argv[1], "--smoke");
#endif
  initialize();
#ifdef BT8XXEMU_PLATFORM
  if (diagnosticTest) {
    stage("diagnostic screen test");
    hal.CmdFault = true; /* Check the error screen without relying on the FIFO. */
    fail("Diagnostic screen test");
  }
#endif
  stage("flash assets");
  cold();
  stage("bitmap and font setup");
#if EVEHICLE_HOST_ASSETS
  memcpy(setupDl, evehicle_host_setup, sizeof(setupDl));
#else
  EVE_Hal_rdMem(&hal, setupDl, EVEHICLE_RAM_SETUP, sizeof(setupDl));
#endif
  // Setup font descriptors before extracting digit metrics.
  EVE_CoCmd_dlStart(&hal);
  EVE_Cmd_wrMem(&hal, setupDl, sizeof(setupDl));
  if (!EVE_Cmd_waitFlush(&hal)) fail("Setup stream failed");
  for (int i = 0; i < 10; ++i) bitmap_from_char(&rdigit[i], FONT2_HANDLE, '0' + i);
  graph_handle = ASSETS_HANDLE;
  EVE_CoCmd_memSet(&hal, EVEHICLE_RAM_GRAPHS, 100, EVEHICLE_GRAPH_BYTES);
  veh_t_start(&veh, EVE_millis());
  uint32_t lastReport = EVE_millis();
  uint32_t maxDl = 0;
  uint32_t frames = EVE_Hal_rd32(&hal, REG_FRAMES);
  /* Continuous redraw: moving grid, gauges, lamps and graph samples change each frame.
     EVE swap paces this single FIFO owner to the configured LCD frame rate. */
  stage("rendering");
  for (uint32_t frame = 0; !smoke || frame < 120; ++frame) {
    stageStart = EVE_millis();
    EVE_CoCmd_dlStart(&hal);
    EVE_Cmd_wrMem(&hal, setupDl, sizeof(setupDl));
    eve_BitmapHandle(graph_handle);
    EVE_CoCmd_setBitmap(&hal, ASSETS_END, BARGRAPH, 512, 1);
    eve_BitmapSize(BILINEAR, REPEAT, BORDER, 174, 50);
    veh_t_control(&veh);
    veh_t_physics(&veh, EVE_millis());
    draw_all();
    eve_swap();
    if (frame == 0) {
      uint32_t waitStart = EVE_millis();
      while (EVE_Hal_rd8(&hal, REG_DLSWAP)) {
        if ((uint32_t)(EVE_millis()-waitStart) > 1000) fail("First picture swap timed out");
        EVE_sleep(1);
      }
      report_startup();
    }
    uint32_t dl = EVE_Hal_rd32(&hal, REG_CMD_DL);
    if (dl > maxDl) maxDl = dl;
    if (dl > 8192) fail("Display list overflow");
    if (!smoke && (uint32_t)(EVE_millis() - lastReport) >= 2000) {
      report_display(frame + 1);
      lastReport = EVE_millis();
    }
  }
  stage("final asset verification");
  uint32_t crc;
  if (!EVE_CoCmd_memCrc(&hal, 0, ASSETS_END, &crc) || crc != ASSETS_CRC)
    fail("Asset memory changed during rendering");
  uint32_t elapsed = EVE_Hal_rd32(&hal, REG_FRAMES) - frames;
  printf("Smoke: 120 frames, scanout advanced %lu frames\n", (unsigned long)elapsed);
  printf("Maximum display list: %lu / 8192 bytes\n", (unsigned long)maxDl);
  if (!elapsed) fail("No scanout progress");
  EVE_Hal_close(&hal);
  EVE_Hal_release();
  return 0;
}
