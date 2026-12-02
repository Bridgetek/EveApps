#ifndef EVEHICLE_GRAPHICS_H
#define EVEHICLE_GRAPHICS_H
#include "evehicle.h"
#define NOMINMAX
#include "EVE_Hal.h"
#if !defined(EVE_GRAPHICS_IDM2040) || !defined(BT817_ENABLE)
#error evehicle now targets IDM2040-7A with BT817
#endif
#ifdef inline
#undef inline
#endif
#include <math.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>


#define PIXELS(x) ((int)((x) * 16))
#define F16(x) ((int32_t)((x) * 65536))
#define DEGREES(x) ((int)((x) * 65536 / 360))
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef min
#define min(a,b) ((a)<(b)?(a):(b))
#endif
#ifndef max
#define max(a,b) ((a)>(b)?(a):(b))
#endif
#define constrain(x,a,b) (min(max((x),(a)),(b)))
static long map(long x, long a, long b, long c, long d) { return c + (x-a)*(d-c)/(b-a); }
typedef struct { int handle, width, height, dummy; } shape_t;
static EVE_HalContext hal;
static uint8_t setupDl[EVEHICLE_SETUP_BYTES];
#define EVEHICLE_BUILD_ID "IDM2040-7A-BT817-R9-20261126"
static const char *startupStage = "HAL initialize";
static bool displayReady;
static uint32_t eveRomChipId;
static uint32_t firstPictureTimerMs;
static uint32_t diagnosticDl[512];
static unsigned diagnosticWords;
static uint32_t flashFastResult;
static uint32_t assetReadCrc;
static uint32_t flashBlobCrc;
static uint32_t setupReadCrc;
#ifdef BT8XXEMU_PLATFORM
static bool diagnosticTest;
#endif
static void diagnostic_word(uint32_t word) {
  if (diagnosticWords < 512) diagnosticDl[diagnosticWords++] = word;
}
static void diagnostic_text(int x, int y, const char *text) {
  /* ROM font 26: no asset load, custom font table or coprocessor is needed. */
  uint32_t table = EVE_Hal_rd32(&hal, ROMFONT_TABLEADDRESS);
  uint32_t metrics = table + (26 - 16) * 148;
  uint32_t format = EVE_Hal_rd32(&hal, metrics + 128);
  uint32_t stride = EVE_Hal_rd32(&hal, metrics + 132);
  uint32_t width = EVE_Hal_rd32(&hal, metrics + 136);
  uint32_t height = EVE_Hal_rd32(&hal, metrics + 140);
  uint32_t source = EVE_Hal_rd32(&hal, metrics + 144);
  if (!stride || stride > 128 || !height || height > 128 || !width || width > 128) return;
  diagnostic_word(BITMAP_HANDLE(15));
  diagnostic_word(BITMAP_LAYOUT(format, stride, height));
  diagnostic_word(BITMAP_SIZE(NEAREST, BORDER, BORDER, width, height));
  diagnostic_word(BEGIN(BITMAPS));
  for (; *text && x < 770; ++text) {
    unsigned ch = (unsigned char)*text;
    if (ch > 127) ch = '?';
    diagnostic_word(BITMAP_SOURCE(source + ch * stride * height));
    diagnostic_word(VERTEX2F(x * 16, y * 16));
    x += EVE_Hal_rd8(&hal, metrics + ch);
  }
}
static void show_error(const char *message) {
  char line[96];
  diagnosticWords = 0;
  diagnostic_word(CLEAR_COLOR_RGB(120, 0, 0));
  diagnostic_word(CLEAR(1, 1, 1));
  diagnostic_word(VERTEX_FORMAT(4));
  diagnostic_word(COLOR_RGB(255, 255, 255));
  diagnostic_word(BLEND_FUNC(SRC_ALPHA, ONE_MINUS_SRC_ALPHA));
  diagnostic_text(24, 40, "EVEHICLE R9 - startup stopped");
  diagnostic_text(24, 100, message);
  diagnostic_text(24, 150, startupStage);
  snprintf(line, sizeof(line), "Flash status %u; FAST result 0x%04lx",
    EVE_Hal_rd8(&hal, REG_FLASH_STATUS), (unsigned long)flashFastResult);
  diagnostic_text(24, 210, line);
  snprintf(line, sizeof(line), "Asset CRC %08lx; expected 248e3bab", (unsigned long)assetReadCrc);
  diagnostic_text(24, 260, line);
  diagnostic_text(24, 340, "USB serial stays active. Select the current Pico COM port.");
  diagnostic_word(DISPLAY());
  EVE_Hal_wrMem(&hal, RAM_DL, (const uint8_t *)diagnosticDl, diagnosticWords * 4);
  EVE_Hal_wr8(&hal, REG_DLSWAP, DLSWAP_FRAME);
  EVE_Hal_wr8(&hal, REG_PWM_DUTY, 128);
}
static uint32_t stageStart;
static bool firstPictureShown;
static struct { const char *name; uint32_t ms; } bootStages[16];
static unsigned bootStageCount;
static void stage(const char *name) {
  startupStage = name;
  stageStart = EVE_millis();
  if (!firstPictureShown && bootStageCount < 16) {
    bootStages[bootStageCount].name = name;
    bootStages[bootStageCount++].ms = stageStart;
  }
  if (!EVEHICLE_DEFER_BOOT_LOGS || firstPictureShown) {
    printf("EVEHICLE R9 stage: %s\n", name);
    fflush(stdout);
  }
}
static bool command_wait(EVE_HalContext *phost) {
  (void)phost;
  if ((uint32_t)(EVE_millis() - stageStart) > 10000) {
    printf("EVEHICLE R9 timeout: %s\n", startupStage);
    return false;
  }
  return true;
}
static void report_display(uint32_t frames) {
  printf("EVEHICLE R9 frames=%lu LCD_FRAMES=%lu ID=0x%02x PCLK=%u PCLK_FREQ=0x%04x PWM=%u GPIO=0x%02x size=%ux%u flash=%u boot_ms=%lu\n",
    (unsigned long)frames, (unsigned long)EVE_Hal_rd32(&hal, REG_FRAMES),
    EVE_Hal_rd8(&hal, REG_ID), EVE_Hal_rd8(&hal, REG_PCLK), EVE_Hal_rd16(&hal, REG_PCLK_FREQ),
    EVE_Hal_rd8(&hal, REG_PWM_DUTY), EVE_Hal_rd8(&hal, REG_GPIO),
    EVE_Hal_rd16(&hal, REG_HSIZE), EVE_Hal_rd16(&hal, REG_VSIZE),
    EVE_Hal_rd8(&hal, REG_FLASH_STATUS), (unsigned long)firstPictureTimerMs);
  fflush(stdout);
}
static void report_startup(void) {
  uint32_t ready = EVE_millis();
#ifdef RP2040_PLATFORM
  firstPictureTimerMs = to_ms_since_boot(get_absolute_time());
#else
  firstPictureTimerMs = ready;
#endif
  firstPictureShown = true;
  printf("Hardware IDM2040-7A / BT817; ROM_CHIPID=0x%08lx; SYSCLK=%lu\n",
    (unsigned long)eveRomChipId, (unsigned long)EVE_Hal_rd32(&hal, REG_FREQUENCY));
  printf("EVEHICLE options FAST_BOOT=%u HOST_ASSETS=%u DEFER_BOOT_LOGS=%u USB_NONBLOCKING=%u\n",
    EVEHICLE_FAST_BOOT, EVEHICLE_HOST_ASSETS, EVEHICLE_DEFER_BOOT_LOGS, EVEHICLE_USB_NONBLOCKING);
  printf("EVEHICLE build %s; assets=%s\n", EVEHICLE_BUILD_ID,
    EVEHICLE_HOST_ASSETS ? "Pico program flash cache" : "external EVE flash");
#ifdef RP2040_PLATFORM
  printf("EVEHICLE R9 first picture: %lu ms on MCU timer; %lu ms after HAL init\n",
    (unsigned long)firstPictureTimerMs, (unsigned long)ready);
#else
  printf("EVEHICLE R9 first picture: %lu ms after HAL init (emulator)\n", (unsigned long)ready);
#endif
  for (unsigned i=0; i<bootStageCount; ++i) {
    uint32_t end = i+1 < bootStageCount ? bootStages[i+1].ms : ready;
    printf("  startup %s: %lu ms\n", bootStages[i].name, (unsigned long)(end-bootStages[i].ms));
  }
  if (!EVEHICLE_HOST_ASSETS) {
    printf("EVE flash: FAST=0x%04lx; sector0 CRC=%08lx\n",
      (unsigned long)flashFastResult, (unsigned long)flashBlobCrc);
  }
  printf("Asset CRC %08lx; setup CRC %08lx\n", (unsigned long)assetReadCrc, (unsigned long)setupReadCrc);
  report_display(1);
}
static void fail(const char *message) {
  printf("EVEHICLE: %s\n", message);
  printf("EVEHICLE R9 stopped at: %s\n", startupStage);
  if (hal.Status == EVE_STATUS_OPENED) {
    report_display(0);
    if (displayReady) {
      show_error(message);
    }
  }
  fflush(stdout);
#ifdef RP2040_PLATFORM
  /* Keep interrupts and the SDK USB task active after a fault. exit() traps on Pico. */
  while (true) {
    EVE_sleep(1500);
    printf("EVEHICLE R9 ERROR: %s; stage=%s; FAST=0x%04lx; CRC=%08lx\n",
      message, startupStage, (unsigned long)flashFastResult, (unsigned long)assetReadCrc);
    fflush(stdout);
  }
#else
  if (diagnosticTest) {
    EVE_sleep(1800);
    printf("Diagnostic DL: %u bytes; LCD PWM=%u\n", diagnosticWords * 4,
      EVE_Hal_rd8(&hal, REG_PWM_DUTY));
  }
  exit(1);
#endif
}
#ifdef BT8XXEMU_PLATFORM
static int capture_frame(BT8XXEMU_Emulator *sender, void *context, int output,
  const argb8888 *buffer, uint32_t width, uint32_t height, BT8XXEMU_FrameFlags flags)
{
  static unsigned frames;
  (void)sender; (void)context;
  if (output && (flags & BT8XXEMU_FrameBufferComplete) && ++frames == (diagnosticTest ? 10U : 100U)) {
    FILE *file = fopen("evehicle-frame.ppm", "wb");
    if (!file) return 1;
    fprintf(file, "P6\n%u %u\n255\n", width, height);
    for (uint32_t i = 0; i < width * height; ++i) {
      uint8_t rgb[3] = { (uint8_t)(buffer[i] >> 16), (uint8_t)(buffer[i] >> 8), (uint8_t)buffer[i] };
      fwrite(rgb, 1, 3, file);
    }
    fclose(file);
  }
  return 1;
}
#endif
static void initialize(void) {
  EVE_HalParameters params;
  EVE_BootupParameters boot;
  EVE_ConfigParameters display;
  EVE_Hal_initialize();
  if (!EVEHICLE_DEFER_BOOT_LOGS) printf("EVEHICLE build %s: immediate startup logging\n", EVEHICLE_BUILD_ID);
  stage("HAL defaults");
  EVE_Hal_defaultsEx(&params, (size_t)-1);
  params.CbCmdWait = command_wait;
#ifdef BT8XXEMU_PLATFORM
  static BT8XXEMU_EmulatorParameters emu;
  static BT8XXEMU_FlashParameters flash;
  EVE_Util_emulatorDefaults(&params, &emu, (EVE_CHIPID_T)EVE_BT817);
  EVE_Util_emulatorFlashDefaults(&params, &emu, &flash, L"__Flash.bin");
  wcscpy_s(flash.DeviceType, 26, L"W25Q128JV");
  flash.SizeBytes = 0;
  wcscpy_s(flash.DataFilePath, 260, L"__Flash.bin");
  if (getenv("EVEHICLE_EMU_CAPTURE")) emu.Graphics = capture_frame;
  emu.Flags |= BT8XXEMU_EmulatorEnableRegPwmDutyEmulation;
  const char *imagePath = getenv("EVEHICLE_EMU_FLASH_IMAGE");
  if (imagePath) {
    size_t count;
    mbstowcs_s(&count, flash.DataFilePath, 260, imagePath, 259);
  }
  const char *device = getenv("EVEHICLE_EMU_FLASH_DEVICE");
  if (device) {
    size_t count; mbstowcs_s(&count, flash.DeviceType, 26, device, 25);
    flash.SizeBytes = 0;
  }
#endif
  stage("HAL open");
  if (!EVE_Hal_open(&hal, &params)) fail("HAL open failed");
  EVE_Util_bootupDefaults(&hal, &boot);
  /* Use the repository BT817 system-clock default. Pixel PLL is independent. */
  boot.SystemClock = EVE_SYSCLK_72M;
  boot.SpiChannels = EVE_SPI_SINGLE_CHANNEL;
  stage("IDM2040 BT817 boot");
  if (!EVE_Util_bootup(&hal, &boot)) fail("BT817 boot failed");
  eveRomChipId = EVE_Hal_rd32(&hal, ROM_CHIPID);
  if (EVE_extendedChipId(((eveRomChipId >> 8) & 255) | ((eveRomChipId & 255) << 8)) != EVE_BT817)
    fail("IDM2040-7A requires BT817");
  EVE_Util_configDefaults(&hal, &display, EVE_DISPLAY_WVGA_800x480_74Hz);
  display.Width=800; display.Height=480;
  display.HCycle=928; display.HOffset=88; display.HSync0=0; display.HSync1=48;
  display.VCycle=525; display.VOffset=32; display.VSync0=0; display.VSync1=3;
  /* Retain the working 800x480 canvas and LCD cycles, not the module preset's
     optional 860-column HSF canvas. PLL2 gives 6 MHz * 10 / 2 = 30 MHz. */
  display.PCLK=1; display.PClkFreq=0x8A2; display.PClk2X=false;
  display.HsfWidth=0; display.PCLKPol=1; display.Swizzle=0; display.CSpread=0; display.Dither=true;
  display.OutBitsR=6; display.OutBitsG=6; display.OutBitsB=6;
  display.AdaptiveFramerate=false;
  stage("LCD configure");
  if (!EVE_Util_config(&hal, &display)) fail("Display setup failed");
  EVE_Hal_wr16(&hal, REG_PWM_HZ, 1000);
  EVE_Hal_wr8(&hal, REG_GPIO_DIR, 0x83);
  EVE_Hal_wr8(&hal, REG_GPIO, 0x80);
  /* Explicitly restore the source demo's full backlight instead of relying on reset state. */
  EVE_Hal_wr8(&hal, REG_PWM_DUTY, 128);
  displayReady = true;
  if (EVE_Hal_rd8(&hal, REG_PCLK) != 1 ||
      EVE_Hal_rd16(&hal, REG_PCLK_FREQ) != 0x8A2 ||
      EVE_Hal_rd8(&hal, REG_PWM_DUTY) != 128 ||
      !(EVE_Hal_rd8(&hal, REG_GPIO) & 0x80)) fail("LCD enable readback failed");
  if (!EVEHICLE_DEFER_BOOT_LOGS) report_display(0);
}
// One application owner writes commands; all transport and FIFO buffering stay in EveApps.
// Rendering facade uses the existing EveApps FIFO and transport exclusively.
static void eve_cmd32(uint32_t v) { if (!EVE_Cmd_wr32(&hal,v)) fail("FIFO write failed"); }
static void eve_finish() { if (!EVE_Cmd_waitFlush(&hal)) fail("Coprocessor failed"); }
static void eve_swap() { eve_cmd32(DISPLAY()); EVE_CoCmd_swap(&hal); eve_finish(); }
static uint8_t eve_rd(uint32_t a) { return EVE_Hal_rd8(&hal,a); }
static uint32_t eve_rd32(uint32_t a) { return EVE_Hal_rd32(&hal,a); }
static void eve_wr(uint32_t a,uint8_t v) { EVE_Hal_wr8(&hal,a,v); }
static void eve_ColorRGB(uint32_t c) { eve_cmd32(COLOR_RGB(c>>16,c>>8,c)); }
static void eve_ColorRGB3(int r,int g,int b) { eve_cmd32(COLOR_RGB(r,g,b)); }
static void eve_ClearColorRGB(uint32_t c) { eve_cmd32(CLEAR_COLOR_RGB(c>>16,c>>8,c)); }
static void eve_Clear() { eve_cmd32(CLEAR(1,1,1)); }
static void eve_cmd_text(int x,int y,int f,int o,const char *s) { EVE_CoCmd_text(&hal,x,y,f,o,s); }
static void eve_cmd_number(int x,int y,int f,int o,int n) { EVE_CoCmd_number(&hal,x,y,f,o,n); }
static void eve_cmd_gradient(int x,int y,uint32_t c,int x1,int y1,uint32_t c1) { EVE_CoCmd_gradient(&hal,x,y,c,x1,y1,c1); }
static void eve_cmd_append(uint32_t a,uint32_t n) { EVE_CoCmd_append(&hal,a,n); }
static void eve_cmd_loadidentity() { EVE_CoCmd_loadIdentity(&hal); }
static void eve_cmd_translate(int32_t x,int32_t y) { EVE_CoCmd_translate(&hal,x,y); }
static void eve_cmd_rotate(int a) { EVE_CoCmd_rotate(&hal,a); }
static void eve_cmd_setmatrix() { EVE_CoCmd_setMatrix(&hal); }
static int16_t eve_rsin(int16_t r,uint16_t a) { return (int16_t)(r * sin(a * (6.283185307179586 / 65536))); }
static int16_t eve_rcos(int16_t r,uint16_t a) { return eve_rsin(r,(uint16_t)(a+16384)); }
static void eve_AlphaFunc(int a0,int a1) { eve_cmd32(ALPHA_FUNC(a0,a1)); }
static void eve_BitmapHandle(int a0) { eve_cmd32(BITMAP_HANDLE(a0)); }
static void eve_BitmapLayout(int a0,int a1,int a2) { eve_cmd32(BITMAP_LAYOUT(a0,a1,a2)); }
static void eve_BitmapSize(int a0,int a1,int a2,int a3,int a4) { eve_cmd32(BITMAP_SIZE(a0,a1,a2,a3,a4)); }
static void eve_BitmapSource(int a0) { eve_cmd32(BITMAP_SOURCE(a0)); }
static void eve_BlendFunc(int a0,int a1) { eve_cmd32(BLEND_FUNC(a0,a1)); }
static void eve_Cell(int a0) { eve_cmd32(CELL(a0)); }
static void eve_ColorA(int a0) { eve_cmd32(COLOR_A(a0)); }
static void eve_ColorMask(int a0,int a1,int a2,int a3) { eve_cmd32(COLOR_MASK(a0,a1,a2,a3)); }
static void eve_LineWidth(int a0) { eve_cmd32(LINE_WIDTH(a0)); }
static void eve_PaletteSource(int a0) { eve_cmd32(PALETTE_SOURCE(a0)); }
static void eve_PointSize(int a0) { eve_cmd32(POINT_SIZE(a0)); }
static void eve_RestoreContext() { eve_cmd32(RESTORE_CONTEXT()); }
static void eve_SaveContext() { eve_cmd32(SAVE_CONTEXT()); }
static void eve_ScissorSize(int a0,int a1) { eve_cmd32(SCISSOR_SIZE(a0,a1)); }
static void eve_ScissorXY(int a0,int a1) { eve_cmd32(SCISSOR_XY(a0,a1)); }
static void eve_StencilFunc(int a0,int a1,int a2) { eve_cmd32(STENCIL_FUNC(a0,a1,a2)); }
static void eve_StencilOp(int a0,int a1) { eve_cmd32(STENCIL_OP(a0,a1)); }
static void eve_Vertex2f(int a0,int a1) { eve_cmd32(VERTEX2F(a0,a1)); }
static void eve_Vertex2ii(int a0,int a1,int a2,int a3) { eve_cmd32(VERTEX2II(a0,a1,a2,a3)); }
static void eve_VertexTranslateX(int a0) { eve_cmd32(VERTEX_TRANSLATE_X(a0)); }
static void eve_VertexTranslateY(int a0) { eve_cmd32(VERTEX_TRANSLATE_Y(a0)); }
static void eve_Begin(int a0) { eve_cmd32(BEGIN(a0)); }
static void eve_BitmapTransformA(int a0) { eve_cmd32(BITMAP_TRANSFORM_A(a0)); }
static void eve_BitmapTransformC(int a0) { eve_cmd32(BITMAP_TRANSFORM_C(a0)); }
static void eve_BitmapTransformD(int a0) { eve_cmd32(BITMAP_TRANSFORM_D(a0)); }
static void eve_BitmapTransformE(int a0) { eve_cmd32(BITMAP_TRANSFORM_E(a0)); }
static void eve_BitmapTransformF(int a0) { eve_cmd32(BITMAP_TRANSFORM_F(a0)); }
#include "EvehicleGeometry.h"
#endif
