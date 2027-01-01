// Pocket Jumbotron firmware. Boards (board.h): Huidu HD-WF2 (ESP32-S3, 8 MB flash, no PSRAM) and Waveshare
// ESP32-S3-RGB-Matrix. Every screen draws one 128x64 picture; wall.cpp puts it on the panels.
// Arduino joins the .ino files into one program: this file
// first, then the others in name order, so shared types, globals and includes live here. One file per job:
//   pocket_jumbotron.ino  config, shared state, setup(), loop(), S1 button
//   canvas.ino    drawing helpers (canvas text, fonts, pixels, panel text colors)
//   effects.ino   effects library (snow, fireworks, fire...) and effect-only items
//   clockchip.ino the board's clock chip: the time after a power cut and without WiFi
//   checkin.ino   once a day: this card is running (id, software, panels, crashes), or without the id
//   netwatch.ino  is the WiFi still working? Joins again, restarts, and says so on the panel
//   net.ino       WiFi, settings (NVS), hotspot setup mode, address/QR screen
//   gate.ino      every request to the internet: which addresses, how many
//   sites.ino     the website's addresses (own, built in, backup), the app's copy on the card
//   online.ino    HTTPS from the website, the market quotes, automatic location + time zone
//   quotes.ino    prices no older than 5 minutes while the stock market is open
//   panel.ino     panel driver setup: chip registers, fast scan (QR), restart
//   player.ino    GIF and full-color .pjm players, canvas push
//   radar.ino     radar weather screen (RainViewer tiles + the page's map)
//   screens.ino   text, clock and countdown items
//   sensors.ino   HAS_SENSORS boards: sound (ES8311 codec, I2S) and shake detection (QMI8658 IMU)
//   timer.ino     HAS_SENSORS boards: the kitchen timer (rings by itself, goes on after a power cut)
//   vstore.ino    HAS_VSTORE boards: raw flash partition for videos
//   fine.h/.cpp   walls of 256x128 LEDs: letters, icons, pictures and video in full detail
//   xfull.ino     fuller clock and weather screens for those walls
//   xfworks.ino   fireworks on July 4th and New Year's Eve: behind the clock and "now", and a short show on the hour
//   wall.h/.cpp   panel types and walls of several panels: where each pixel of the picture goes
//   tune.ino      Color tune test screens (color balance per brightness)
//   show.ino      the show list (/show.txt format), schedule, time and night mode
//   skyart.ino    the sun and the clouds of every weather screen, worked out LED by LED (copy: web/app/2-skyart.js)
//   weather.ino   weather (Open-Meteo) and its extra pages (hours, days, details, air, sun/moon), US weather alerts
//   xlook.ino     the buddy looks in big, for those with a large drawing
//   xwind.ino     wind: a still screen with the buddy
//   xwindow.ino   "Open the windows?": dew point, humidity and the buddy in a window that is open or shut
//   xair.ino      air quality: the buddy walks the air of the next 12 hours
//   web.ino       web API, the starter page that loads the app, built-in app at /local
//   xsmall.ino    clock, weather, countdown... laid out for walls of 64x32 (one P5) and 64x64 (two P5) LEDs
//   xsmallfx.ino  the effects' own small pictures for one P5, the flag for both
//   xrain.ino     rain or snow on the way: the buddy's screen for the next 2 hours, and the nudge
//   xscenes.ino   effects as whole scenes when they play on their own: reef, winter night, space, flag...
//   xstocks.ino   stocks: all of them on one screen, each one with the buddy walking its day
//   xsun.ino      sunrise, sunset and the moon: the buddy walks through the day or the night
//   xsmallwalk.ino the walking buddy's 12 hours on one P5
//   xwsmall.ino   one P5: rain on the way, wind, humidity, air, sunrise and sunset with the small buddy
//   xsmallmsg.ino start-up, WiFi, address and message screens on small walls
//   wxfetch.ino   when to ask for new weather, stocks and the location, and the task on the other core that gets them
#include <LittleFS.h>
#include <AnimatedGIF.h>
#include <JPEGDEC.h>
#include <functional>
#include <memory>
#include "png_rows.h"                         // radar tiles (radar.ino)
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <vector>
#include <deque>
#include <algorithm>
#include "soc/gpio_struct.h"
#include "driver/gpio.h"
#include "intro_gif.h"
#include <time.h>
#include <sys/time.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_private/system_internal.h>          // esp_restart_noos (hangCheck)
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <WiFi.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include "pj_font.h"
#include "wx_icons.h"
#include "fx_sprites.h"

// ---- Hardware (board.h: pins and features per board) ----
#if !__has_include("site_url.h")
#error "First run: node tools/build-web.mjs (it writes site_url.h, the website your cards will use)"
#endif
#include "site_url.h"                          // PJ_SITE: this copy's website (tools/site.mjs)
#include "signed.h"                            // updates must be made with this copy's key
#include "site_ca.h"
#include "google_ca.h"
#include "board.h"
#include "wall.h"                              // the panels: type, how many, how they are chained
#include "fine.h"                              // walls of 256x128 LEDs in full detail
#if HAS_FINE
#include "pj_font2.h"                          // letters and weather icons at twice the size
#include "wx_icons2.h"
#endif
static const HUB75_I2S_CFG::i2s_pins PINS = HUB75_PINS;
static const uint8_t BUTTON_PIN = BUTTON_GPIO;
static const int W = 128, H = 64;
// The part of the picture a screen lays itself out in: all of it, or 64x32 / 64x64 in the top left corner while a
// SmallView is up on a small wall (wall.h). A SmallView switches back by itself however the screen ends.
int vW = W, vH = H;
struct SmallView {
  int w = vW, h = vH; bool n = wallNative;
  explicit SmallView(bool on = true) { if (wallSmall()) set(on ? 64 : W, on ? wallH() : H, on); }
  ~SmallView() { if (n != wallNative) set(w, h, n); }
  static void set(int w, int h, bool native);     // xsmall.ino
};
static const int SM_COL = 21;                    // small walls: one hour or day of the weather strips, three in view
static const bool SM_FLIP_HOURS = true, SM_FLIP_DAYS = false;   // small walls: three at a time with a quick slide, instead of a steady scroll
static const uint32_t SM_GOLD = 0xFFBE3C, SM_SKY = 0x5AC8FF, SM_WHITE = 0xE6E6E6, SM_GREEN = 0x4EE08A, SM_PINK = 0xFF5A6E;   // the app's colors
struct SmDirect {                                 // drawing straight on a small wall, LED by LED (xsmallmsg.ino)
  SmDirect() { wallDirect = true; }
  ~SmDirect() { wallDirect = false; }
};
struct SmArt { uint8_t w; const char *d; };   // a small picture: width, one letter per LED (xsmallfx.ino)

// ---- Tuning ----
static const char *FW_VERSION = "1.6.7-beta1";
// Double buffering costs ~100 KB of RAM (no PSRAM); single buffering leaves room for WiFi.
static const bool USE_DOUBLE_BUFFER = false;   // both boards: the Waveshare's ~66 KB goes to the H.264 decoder's IRAM code
static const uint8_t MAX_BRIGHTNESS = 140;    // ~55% of full: protects barrel jack / supply. 100% in the app = this.
static const uint8_t fastBits = 2;             // color bits in fast scan for the QR screen (~650 Hz; 2-6 tried, 2 reads best)
uint8_t brightnessPct = 100;                   // user setting, saved in NVS
uint8_t themeIx = 3;                           // color theme (canvas.ino THEMES), saved in NVS
String wxHome;                                 // last weather town picked on the page ("lat,lon,place" or "auto"), NVS
bool checkIn = true;                           // the daily check-in (checkin.ino) says which card it is; saved in NVS
bool autoUpdate = true;                        // daily update check from the website (online.ino), saved in NVS
bool updEarly = false;                         // this card gets new versions first, the others a few days later; saved in NVS
extern bool updateNow;
uint8_t wxMatchFx();                           // weather.ino: snow / rain / none for "match the weather"
// The HUB75 library already applies CIE1931 brightness correction (lumConvTab), so no extra gamma here.
static const float GAMMA = 1.0f;
static const uint32_t MIN_SHOW_MS = 8000;     // short GIFs loop until this long
static const uint32_t MAX_SHOW_MS = 20000;    // long GIFs get cut off here (at a loop end)

enum ButtonAction { BTN_NONE, BTN_SHORT, BTN_LONG, BTN_NEXT, BTN_ADDR };   // BTN_NEXT = end this item now (taps, laid down); BTN_ADDR = front double tap
volatile ButtonAction buttonAction = BTN_NONE;
bool portalActive = false;                     // WiFi setup hotspot running
uint32_t holdIdleMs = 2UL * 60 * 1000;           // resume playing after this long with no request (10 s after an interrupted upload)
bool holdPlayback = false;                     // phone is replacing pictures: stop playing
bool playing = false;                          // a GIF file is open
bool showNew = false;                          // a new show was saved while a picture or video plays: loop() reads it once that has let go of its memory
uint32_t addrUntil = 0;                        // showing the web address on the panel until then
size_t playIdx = 0;
WallPanel *panel = nullptr;
bool doubleBuffered = false;
// microSD = extra room for videos (HAS_SD; 1-bit SDMMC, pins from Waveshare's examples). Mounted BEFORE the panel's
// DMA starts (Waveshare warns the card stops working once the display DMA runs). Videos (.pjv) sent from the phone are
// stored in /gifs on the card when one is mounted, everything else stays in flash. Insert the card before power-on.
// Boards without a slot get constants instead, so the storage code needs no board checks (the compiler drops it).
#if HAS_SD
#include <SD_MMC.h>
#include "driver/sdmmc_host.h"
#include "sdmmc_cmd.h"
static const int SD_CLK = 1, SD_CMD = 44, SD_D0 = 17;
bool sdOk = false;
const char *sdWhy = "none";                            // /api/info "sd": ok / none / unreadable
uint64_t sdTotal = 0;                                  // card size in bytes
#define SD_FS SD_MMC
#else
static const bool sdOk = false;
static const uint64_t sdTotal = 0;
#define SD_FS LittleFS                                 // never used: sdOk is always false
#endif
#if HAS_VSTORE
#include <esp_partition.h>                      // vstore.ino: raw "video" partition
#endif
#if HAS_PSRAM
#include <tinyh264.h>                           // player.ino: H.264 from IRAM (here so Arduino's generated prototypes see its types)
#else
#include <tinyh264_wf2.h>                       // player.ino: H.264 (PJV3 1x); the decoder runs from flash
#endif
// sensors.ino (HAS_SENSORS; other boards get do-nothing stand-ins there): sound and shake detection.
extern bool soundOk, imuOk;
extern volatile float imuAgit;                         // read by the snow globe (effects.ino)
void soundPlayPcm(const int16_t *d, uint32_t n);       // video sound: 24 kHz mono, played by the sound task
void soundStopPcm();
void soundTinkle();
void soundNudge();                                     // rain or snow is close (xrain.ino): three soft falling notes
void soundAlarm();                                     // kitchen timer alarm (rings even when muted)
// Motion controls (sensors.ino, HAS_SENSORS): double taps, then single ones for 10 s; laid down flat = screen off
// until it stands up again. gestureService() runs from pollButton(), so every screen and player reacts.
void gestureService();
bool soundMuted = false;                               // three taps on top toggle it (NVS "mute"); every sound but the mute blips is silent
bool motionAsleep = false;                             // laid down: screen dark, nothing plays (applyBrightness, loop)
uint32_t kTimerEnd = 0;                                 // kitchen timer (timer.ino): millis() when it rings; 0 = none
int8_t motionSideways = 0;                             // turned on its side: 1 / -1 (which way), 0 = normal; tall clock
uint32_t helloUntil = 0;                               // picked up: the little character says hi until then
bool kTimerRinging = false;                            // time's up: DONE is on the screen until a tap
uint32_t kTimerPaused = 0;                             // timer paused: ms that were left (kTimerEnd means nothing then, but isn't 0)
uint32_t kTimerTotal = 0;                              // the full bar: ms
uint32_t kTimerRangAt = 0, kTimerDoneAt = 0;           // millis() when the ringing began, and when the time was up (earlier after a restart)
uint32_t tapsAt = 0;                                   // the last tap that counted (0 = none): single taps on the sides work for 10 s after it
bool weatherPeek = false;                              // front double tap: show the show's weather now, then carry on
bool noBuddy = false;                                 // no cartoon buddy anywhere: the same screens with nobody in them (settings nobud, NVS "nobud")
bool inWeather = false;                                // a weather item is playing: right/left taps step its screens
int8_t wxNav = 0;                                      // +1 / -1: the tap's step (weather.ino playWeather)
bool weatherQuick = false;                             // the peek: use the cached forecast (up to 3 h old), no waiting
void tlsMemBegin();                                    // tls_mem.cpp: big HTTPS buffers in PSRAM (PSRAM boards)
void dmaWriteBackBegin(); void dmaWriteBackEnd();   // dma_writeback.cpp: one cache flush per picture (PSRAM panel buffers)
bool goBack = false;                                   // left tap: BTN_NEXT goes to the previous item instead                             // it rang: DONE screen until a tap, the button or 2 minutes
bool soundStreamOpen(uint32_t n);                      // streamed video sound (long PJV4 videos): ring of n samples
uint32_t soundStreamRoom();
void soundStreamWrite(const int16_t *d, uint32_t n);
void soundStreamPlay();
uint32_t soundStreamClose();                           // returns how many times the ring ran dry
#if HAS_PSRAM
// Last video played (player.ino), for /api/info "vid": format, file bytes, frames, ms, late frames, decode (or copy)
// time per frame avg/max in us, CPU share in per mille, decoder RAM taken (internal / PSRAM bytes), decode errors.
struct VidStats { const char *fmt; uint32_t bytes, frames, ms, late, decAvgUs, decMaxUs, cpuPm, decInt, decPs; char name[24]; uint32_t errs, noPic; };
extern VidStats vidStats;
#endif
// Player memory is allocated on the heap so setup mode can hand it to WiFi (which needs ~70 KB more).
AnimatedGIF *gifp = nullptr;
#define gif (*gifp)
uint8_t gammaLut[256];
uint8_t gammaLutR[256], gammaLutG[256], gammaLutB[256];   // per color, from the color balance: applyBrightness
uint16_t linR[256], linG[256], linB[256];      // same, as exact panel levels (8.8 fixed, after the CIE curve): dark-shade smoothing
bool pushDither = false;                       // pictures and video: smooth dark shades (panel_rows.cpp)
bool panelPushFast(const uint8_t *rgb, uint64_t changed, const uint8_t *lr, const uint8_t *lg, const uint8_t *lb,
                   const uint16_t *linR, const uint16_t *linG, const uint16_t *linB);   // panel_rows.cpp
// Color balance per brightness, tuned by eye on the Color tune screens: red, green, blue percent at 5 panel levels
// out of 255, blended in between. NVS "cal". Levels: night 10% and 25% of 50%, normal 25%, 50%, 100%.
static const uint8_t CAL_N = 5;
static const float CAL_LEVEL[CAL_N] = {7.0f, 17.5f, 35.0f, 70.0f, 140.0f};
static const uint8_t CAL_DEFAULT[CAL_N][3] = {{95, 100, 156}, {95, 100, 113}, {100, 100, 100}, {100, 100, 100}, {100, 100, 100}};   // card 2, 11-25
uint8_t calGain[CAL_N][3];
uint32_t tuneUntil = 0;                        // a Color tune screen is up until then: tune.ino
int8_t tuneLevel = -1;                         // the level being tuned, shown on the panel whatever the time of day
uint8_t hwMin = 12;                            // lowest panel level used; dimmer than that is done in the colors: NVS hwmin
typedef uint8_t PixRow[W][3];
static const size_t CANVAS_BYTES = sizeof(PixRow) * H;
PixRow *canvas = nullptr;                      // composited frame (RGB888)
int offX = 0, offY = 0;                        // centers GIFs smaller than the panel
// The show (see show.ino). Declared here because Arduino joins the .ino files in name order.
struct ShowItem {
  char type = 'p';                // p picture, t text, c clock, d countdown, f effect, w weather, s stocks, b dates
  uint16_t sec = 0;
  String file, text, extra;       // extra: clock 12/24, countdown MM-DD / holiday key / next / baby:YYYY-MM-DD, weather "F,lat,lon"
  uint32_t fg = 0xFFFFFF, bg = 0;
  bool rainbow = false;
  uint8_t font = 2, effect = 0;   // font: 1 tiny, 2-4 classic S/M/B, 8-12 PJ (canvas.ino). effect: FX_NAMES index
  // When it plays (show.ino itemActive): yearly date range MMDD (0 = any), weekdays bit 0 = Sunday,
  // hours [hFrom, hTo) (-1 = any), countdown only within `lead` days (-1 = always). wxPages: weather extra screens (WXP_*).
  uint16_t dFrom = 0, dTo = 0;
  uint8_t days = 0x7F;
  int8_t hFrom = -1, hTo = -1;
  int16_t lead = -1;
  uint16_t wxPages = 0;
  uint8_t rzoom = 6;              // weather radar range: LED zoom 7 close, 6 normal, 5 wide, 4 regional, 0 Auto (show.txt rzoom=)
  uint8_t look = 0;               // clock: LK_*, one of the big clocks (xlive.ino); 0 = the plain one. stocks: SV_*
  uint8_t alerts = 0;             // weather: 1 = show weather alerts (US, weather.gov), 2 = demo alerts (testing)
  bool themed = false;            // color "theme": fg follows the card's theme
};
// Weather screens after "now" (show.txt options, checkboxes on the page), in the order they play.
enum { WXP_RAINSOON = 1, WXP_HOURLY = 2, WXP_DAYS5 = 8, WXP_DETAILS = 32, WXP_AIR = 64, WXP_SUN = 128, WXP_RADAR = 256, WXP_RADAR_ALWAYS = 512, WXP_DOG = 1024, WXP_NONUDGE = 2048 };   // radar=always: testing
extern volatile bool rdLoading, rdShowing;      // radar.ino
extern volatile bool cuOn;                      // xlook.ino: the large buddy has its picture in memory
extern uint32_t wxLow[4][2];                    // wxfetch.ino: free memory before and the lowest during the last alerts, stocks, check-in, live prices download
extern uint32_t stoFs;                          // web.ino: storage in use
// Radar (radar.ino): pictures of one town at one range on the flash; what a weather item asks for; one background load.
static const uint8_t RD_NF = 7;                 // pictures in the loop: the last hour
struct RdSet { float lat = 0, lon = 0; uint8_t z = 0, n = 0; bool whole = false; uint32_t t[RD_NF] = {}, used = 0; int8_t v[RD_NF - 1][2] = {}; };   // v = how the rain moves to the next one
struct RdTown {
  float lat = 0, lon = 0; uint8_t rz = 0;        // rz: the range asked for, 0 = Auto
  uint8_t z = 0, want = 0, again = 0;            // the range that plays, the one Auto picked, looks in a row that wanted another
  uint32_t lookT = 0, at = 0, failAt = 0, used = 0;
};
struct RdJob { RdTown town; RdSet out; bool ok = false; volatile bool stop = false; uint32_t ms = 0; uint8_t got = 0; };
struct RdCut { uint8_t *to = nullptr; int x0 = 0, y0 = 0; uint8_t f = 1; };
struct RdTile { RdCut cut[2]; NetworkClient *net = nullptr; int left = 0; volatile bool *stop = nullptr; };
struct RdStat { uint32_t loadMs = 0, waitMs = 0, gapMs = 0; uint8_t got = 0, z = 0; };
extern RdStat rdStat;
typedef std::function<bool(int, uint8_t *, uint8_t *)> RdPair;   // reads the two pictures of a pair   // the last load, the last "RADAR" screen, the longest stop of another screen
typedef void (*WxDraw)(const ShowItem &, uint32_t frame, uint32_t ms);   // draws one weather screen (weather.ino)
// The big clocks (xlive.ino): their looks (show.txt look=), what one shows, a line of what matters next.
enum { LK_PLAIN, LK_MIX, LK_BUDDY, LK_SKY, LK_CLEAN };
struct ScFish { uint32_t a, b; uint8_t kind; };       // xscenes.ino: a fish: its color, its bands, 0 round with bands, 1 slim, 2 tall
struct HlIn {
  String line; uint32_t lineC = 0, ink = 0, acc = 0, dim = 0;   // what matters next; the digits' color, accent, dim
  bool wx = false, day = true, sleep = false, party = false;    // is there a forecast; the buddy sleeps, celebrates
  int temp = 0, dow = 0, date = 1, mon = 0, sec = 0; float sun = -1;   // sun: from sunrise 0 to sunset 1, -1 = night
  uint8_t kind = 0, clothes = 0; int8_t outfit = -1;            // the sky (WX_*), what the buddy wears (HC_*, HO_*)
};
// One quote (xstocks.ino): the texts as shown, when the price was made, how much of the trading day is over, the day's line 0-63.
struct StkQ {
  String name, price, chg, pct; float p = 0; bool up = true, closed = false; time_t at = 0;
  uint8_t part = 100, prev = 0, n = 0, v[60] = {};                // prev: the close before
  bool more = false; float wk = 0, yt = 0, span[3] = {};          // the week and the year in %; span: how much of the price (in %) the 63 levels of the day's, week's, year's line are
  uint8_t nw = 0, ny = 0, wv[40] = {}, yv[56] = {};
};
// How long the weather's and the big clocks' pictures take (/api/info drawMs), since the screen came up.
static struct { uint32_t ms, n, worst; } drawn = {};
extern uint32_t stkMs, stkSteps; extern uint16_t stkWorst;   // how long its pictures took: all, how many, the slowest (/api/info stocksMs)
enum { SV_BOTH, SV_BOARD, SV_EACH };             // stocks: ShowItem.look (show.txt view=)
struct LiveQ { char sym[12]; float price, prev; uint32_t at; };   // a stock's price right from the quote service (quotes.ino); prev: the close before
struct HlSay { String s; uint32_t c; };
struct DateHit { int days; int years; char kind; String name; };   // a birthday/date coming up (screens.ino)
#include "wx_stations.h"                        // US airports and their reports (weather.ino reportGet)
#include "wx_report.h"
#include "stk_art.h"                            // pictures of the stocks screens (xstocks.ino)
struct StkInk { uint32_t main, low, side; };   // a big number's color, what it deepens to at the bottom, its dark side
// One picture of a stock's scene: the line's row in every column, up: above the close before there, the color behind every row,
// endX: the column of now, n: the picture's number, tall: the buddy wears a hat or has ears, s: how the buddy looks.
struct StkScene { uint8_t g[W]; bool up[W]; uint32_t row[H]; int endX; uint32_t n; bool tall; HlIn s; };
struct WxAlert { char title[32]; uint8_t level; time_t until; };   // a weather alert (weather.ino): level 1-3
struct Theme { uint32_t main, acc, dim, low, side; };   // color theme: main text, accent, dim, big digits' bottom and side (canvas.ino THEMES)
std::deque<ShowItem> playlist;                 // (a vector would need one big piece of memory for a long show)
std::vector<uint16_t> playOrder;               // play order: playlist indexes, shuffled each round in shuffle mode
bool shuffleShow = false;                      // show.txt "order shuffle" line (show.ino)
struct Flake { int16_t x, y; uint8_t spd, bri; };   // effect particles (show.ino)
// Effect names in show lines (show.ino); index = ShowItem.effect.
const char *const FX_NAMES[] = {"none", "snow", "sparkle", "hearts", "confetti", "fireworks", "stars", "fire", "matrix",
                               "sleigh", "balloons", "fish", "rain", "auto", "lights", "turkey", "bunny", "bats", "shamrocks", "flag", "baby", "snowglobe"};
                               // snowglobe: full screen only, Waveshare (shake it); elsewhere plays as snow
                               // auto: weather items snow or rain to match; countdowns the holiday's own effect (baby: the stork)
enum { FX_NONE, FX_SNOW, FX_SPARKLE, FX_HEARTS, FX_CONFETTI, FX_FIREWORKS, FX_STARS, FX_FIRE, FX_MATRIX,
       FX_SLEIGH, FX_BALLOONS, FX_FISH, FX_RAIN, FX_AUTO, FX_LIGHTS, FX_TURKEY, FX_BUNNY, FX_BATS, FX_SHAMROCKS, FX_FLAG, FX_BABY, FX_SNOWGLOBE, FX_COUNT };
// ---------- Settings: time zone + night mode (NVS, see net.ino settingsLoad) ----------
static Preferences prefs;
String tzString = "UTC0";
String geoTz;                                  // the time zone that goes with the card's location (online.ino)
bool tzAuto = true;                           // no time zone from the page yet: guessed from the location (online.ino)
int8_t nightFrom = -1, nightTo = -1;          // hours 0-23; -1 = night mode off
uint8_t nightLevel = 0;                        // % of normal brightness at night (0 = dark)
bool nightNow = false;
static bool fwArmed = false;                  // a show item is on: waitMs may end it for the fireworks (xfworks.ino)
struct FwFlash { float f; int x, y; uint32_t c; };              // fireworks: a burst's light
struct FwSky { uint32_t every; const uint32_t *cols; int yLo, ySpan, rLo, rSpan; };   // and how they come

// Declared here for setup(): the auto-made declarations skip functions with default arguments.
bool startPanel(bool dbl, bool fast = false);   // panel.ino
void alertsBetweenItems();                      // weather.ino: warnings come back every few items
// Player state (player.ino), here because the panel restart (panel.ino) resets it too.
static uint32_t pushes = 0;                    // pictures shown so far (loop: did this item show anything?)
static bool shownValid = false;                // the panel shows the last pushed picture: only changed rows are drawn (pushCanvas)
static uint8_t *saved = nullptr;               // canvas snapshot for disposal 3 (allocated only if a GIF uses it)

// ---------- Health: quiet restarts and the numbers for /api/info ----------
// Days of downloads chop free memory into smaller pieces. A quiet restart puts it back: every night at 4 am (after
// 20 h up), or at once if the biggest free piece gets small (normal while playing: ~32 KB). RTC_NOINIT memory
// survives a software restart, so the card then skips the intro and the address screen and keeps the clock (night
// mode stays right). It also counts quiet restarts and crashes since power-on, for the soak test.
RTC_NOINIT_ATTR static uint32_t rtcMagic, rtcQuiet, rtcWhy, rtcTime, rtcQuietN, rtcCrashN, rtcHang, rtcNoNet, rtcNetWhy;
static const uint32_t RTC_MAGIC = 0x50A11E59,   // (another number whenever the list above or the one below changes)
                      QUIET_MAGIC = 0x51E7B007;
static const uint32_t LOWMEM_BLOCK = 12000;    // restart below this biggest free block (between items)
enum { BOOT_POWER, BOOT_SOFT, BOOT_CRASH, BOOT_NIGHTLY, BOOT_LOWMEM, BOOT_PANEL, BOOT_HANG, BOOT_NET };
static const char *const BOOT_NAME[] = {"power", "restart", "crash", "nightly", "lowmem", "panel", "hang", "network"};
static volatile uint8_t netWhy = 0;              // why the WiFi went or joining failed last (wifi_err_reason_t; 201 = network not found, 15 and 204 = password), 0 = never
static uint8_t bootKind = BOOT_POWER;
static const char *bootDetail = "";            // esp_reset_reason in words
bool quietBoot = false;                        // this start was a quiet restart: no intro, no address screen
// Card report (for helping a tester): starts and crashes over the card's whole life, kept in NVS so they survive
// unplugging. lifeLast = reason and software of the last crash ("" = never).
static uint32_t lifeBoots = 0, lifeCrashes = 0;
static char lifeLast[48] = "";

static bool timerOn() { return HAS_SENSORS && (kTimerEnd || kTimerRinging); }
static void tapsOpen() { tapsAt = millis() | 1; }
static bool tapsAwake() { return tapsAt && (int32_t)(millis() - tapsAt) < 10000; }
static uint32_t upSec() { return (uint32_t)(esp_timer_get_time() / 1000000); }
static void quietArm(uint8_t why) {             // the next software restart is a quiet one
  rtcQuiet = QUIET_MAGIC; rtcWhy = why; rtcTime = timeValid() ? (uint32_t)time(nullptr) : 0; rtcQuietN++;
}
static void quietRestart(uint8_t why) {
  quietArm(why);
  if (why == BOOT_LOWMEM || why == BOOT_PANEL) esp_unregister_shutdown_handler(markAppValid);   // a fresh update that gets here in its first minute doesn't work: back to the old version
  Serial.printf("Quiet restart (%s): up %u s, free %u, largest block %u, lowest free %u\n", BOOT_NAME[why], (unsigned)upSec(),
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap(), (unsigned)ESP.getMinFreeHeap());
  delay(100);
  ESP.restart();
}
// ---- An item that crashes the card, again and again ----
// A picture damaged in a way its decoder can't take, or an item that needs more than the power supply gives: the card would
// start, play it, crash and start again, for ever. So the item that plays is noted here. Three crashes in a row with the
// same one, each within an hour of the start: it is left out (/api/info "skipped") until a new show is sent, the nightly
// restart, or the power goes off.
RTC_NOINIT_ATTR static uint32_t rtcItem, rtcItemUp, rtcBad, rtcBadN, rtcSkip[3];   // items as itemKey(); 0 = none
static uint32_t itemKey(const ShowItem &it) {
  uint32_t h = 2166136261u ^ (uint8_t)it.type ^ it.effect << 8;
  for (const String *s : {&it.file, &it.text, &it.extra}) for (unsigned i = 0; i < s->length(); i++) h = (h ^ (uint8_t)(*s)[i]) * 16777619u;
  return h ? h : 1;
}
static bool itemSkipped(const ShowItem &it) {
  if (!(rtcSkip[0] | rtcSkip[1] | rtcSkip[2])) return false;
  const uint32_t k = itemKey(it);
  return k == rtcSkip[0] || k == rtcSkip[1] || k == rtcSkip[2];
}
unsigned itemsSkipped() { unsigned n = 0; for (uint32_t k : rtcSkip) n += k != 0; return n; }
void itemsForgive() { rtcBad = rtcBadN = 0; for (uint32_t &k : rtcSkip) k = 0; }
static void itemBegins(const ShowItem &it) { rtcItemUp = upSec(); rtcItem = itemKey(it); }
static void itemEnds() { rtcItem = 0; }
static void itemCrashed() {                      // healthBoot, after a crash
  if (!rtcItem || rtcItemUp > 3600) { rtcBad = rtcBadN = 0; return; }
  if (rtcItem != rtcBad) { rtcBad = rtcItem; rtcBadN = 0; }
  if (++rtcBadN < 3) return;
  rtcSkip[2] = rtcSkip[1]; rtcSkip[1] = rtcSkip[0]; rtcSkip[0] = rtcBad;
  rtcBad = rtcBadN = 0;
  Serial.println("Three crashes with the same item: leaving it out for now");
}
// ---- Freeze guard: the drawing loop itself hangs ----
// The chip's own watchdogs only see crashes and a busy core 0. If the loop gets stuck, the picture and the web page stand
// still until someone pulls the plug. So the loop leaves a sign of life (hangBeat) at every turn and every wait, and a
// timer on the other core restarts the card when there was none for HANG_MS. It comes back like after a quiet restart, but
// counts as a crash ("hang", with what was playing: /api/info boot, bootWhy, lastCrash).
// Work that keeps the loop busy for long must call hangBeat() as it gets on: uploads, updates, sending files, reading
// videos, waiting for a download. It starts after setup(), so the first format of the storage doesn't count.
// Test: POST /api/hang-test.
static const int32_t HANG_MS = 120000;
static volatile uint32_t hangBeatAt = 0;
static volatile char hangItem = 0;               // the type of the item that plays (ShowItem.type), 0 = none
static volatile bool hangWeb = false;            // the loop is answering the phone
static TaskHandle_t hangLoop = nullptr;
void hangBeat() { if (xTaskGetCurrentTaskHandle() == hangLoop) hangBeatAt = millis(); }   // only the loop's own signs count
static void hangCheck(void *) {                  // timer task, core 0. Takes no locks: the stuck loop may hold any of them
  const uint32_t at = hangBeatAt;
  if ((int32_t)(millis() - at) < HANG_MS) return;   // (signed: a newer sign may have come in between)
  rtcQuiet = QUIET_MAGIC; rtcWhy = BOOT_HANG; rtcTime = timeValid() ? (uint32_t)time(nullptr) : 0;
  rtcHang = (uint8_t)hangItem | (hangWeb ? 256 : 0);
  esp_restart_noos();                            // as after a crash: esp_restart would first ask the WiFi to stop, which can hang too
}
static void hangBegin() {                        // end of setup()
  hangLoop = xTaskGetCurrentTaskHandle();
  hangBeat();
  esp_timer_create_args_t a = {};
  a.callback = hangCheck; a.name = "hang";
  esp_timer_handle_t t = nullptr;
  if (esp_timer_create(&a, &t) != ESP_OK || esp_timer_start_periodic(t, 10000000) != ESP_OK) Serial.println("Freeze guard: no timer");
}
static const char *hangText() {                  // what hung, from the start before this one
  static char b[40];
  const char c = rtcHang & 255;
  snprintf(b, sizeof(b), "picture hung (%s%s)", c == 'p' ? "picture" : c == 't' ? "text" : c == 'c' ? "clock" : c == 'd' ? "countdown" :
           c == 'f' ? "effect" : c == 'w' ? "weather" : c == 's' ? "stocks" : c == 'b' ? "dates" : "no item", rtcHang & 256 ? ", web" : "");
  return b;
}
static void healthBoot() {                     // setup(), after settingsLoad (needs tzString)
  esp_reset_reason_t r = esp_reset_reason();
  bool crash = r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT || r == ESP_RST_BROWNOUT;
  bootDetail = r == ESP_RST_POWERON ? "power on" : r == ESP_RST_SW ? "software" : r == ESP_RST_PANIC ? "panic" :
               r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT ? "watchdog" : r == ESP_RST_BROWNOUT ? "brownout" :
               r == ESP_RST_EXT ? "reset pin" : r == ESP_RST_USB ? "usb" : "other";
  if (r == ESP_RST_POWERON || rtcMagic != RTC_MAGIC) { rtcMagic = RTC_MAGIC; rtcQuietN = 0; rtcCrashN = 0; rtcQuiet = 0; rtcItem = 0; rtcNoNet = 0; rtcNetWhy = 0; itemsForgive(); }
  const bool hang = r == ESP_RST_SW && rtcQuiet == QUIET_MAGIC && rtcWhy == BOOT_HANG;   // the freeze guard
  if (hang) { rtcCrashN++; bootDetail = hangText(); }
  if (crash) { rtcCrashN++; bootKind = BOOT_CRASH; }
  else if (r == ESP_RST_SW && rtcQuiet == QUIET_MAGIC && (rtcWhy == BOOT_NIGHTLY || rtcWhy == BOOT_LOWMEM || rtcWhy == BOOT_PANEL || rtcWhy == BOOT_NET || hang)) {
    bootKind = rtcWhy; quietBoot = true;
    if (rtcTime) {                               // keep the clock until NTP answers again
      timeval tv = {(time_t)rtcTime + 2, 0}; settimeofday(&tv, nullptr);
      setenv("TZ", tzString.c_str(), 1); tzset();
    }
  } else if (r != ESP_RST_POWERON) bootKind = BOOT_SOFT;
  rtcQuiet = 0;
  if (crash || hang) itemCrashed();
  if (bootKind == BOOT_NIGHTLY) itemsForgive();   // the next try: it may have been the weather's numbers
  rtcItem = 0;
  Preferences life;                            // its own namespace: one small write per start
  if (life.begin("pjlife", false)) {
    lifeBoots = life.getUInt("boots", 0) + 1; life.putUInt("boots", lifeBoots);
    lifeCrashes = life.getUInt("crashes", 0);
    if (crash || hang) {
      lifeCrashes++; life.putUInt("crashes", lifeCrashes);
      snprintf(lifeLast, sizeof(lifeLast), "%s, %s", bootDetail, FW_VERSION); life.putString("last", lifeLast);
    } else life.getString("last", lifeLast, sizeof(lifeLast));
    life.end();
  }
  Serial.printf("Start: %s (%s), quiet restarts %u, crashes %u since power-on\n", BOOT_NAME[bootKind], bootDetail,
                (unsigned)rtcQuietN, (unsigned)rtcCrashN);
}
void healthService() {                         // loop(), between items
  uint32_t up = upSec();
  if (netWantsRestart() && !timerOn()) { rtcNoNet++; rtcNetWhy = netWhy; quietRestart(BOOT_NET); }   // netwatch.ino
  if (up > 600 && ESP.getMaxAllocHeap() < LOWMEM_BLOCK) quietRestart(BOOT_LOWMEM);
  if (up < 20UL * 3600) return;
  if (!timeValid()) { if (up > 72UL * 3600) quietRestart(BOOT_NIGHTLY); return; }   // no clock: every 3 days
  time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
  uint8_t mac[6]; WiFi.macAddress(mac);            // (each card at its own minute, or all would ask the weather service at once)
  if (lt.tm_hour == 4 && lt.tm_min >= mac[5] % 50) quietRestart(BOOT_NIGHTLY);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\nPocket Jumbotron - GIF player");
  tlsMemBegin();
  for (int i = 0; i < 256; i++) gammaLutR[i] = gammaLutG[i] = gammaLutB[i] = gammaLut[i] = (uint8_t)(powf(i / 255.0f, GAMMA) * 255.0f + 0.5f);

#if HAS_SD
  // Try normal speed, then the slow 400 kHz probing speed (some cards and long traces only answer slowly).
  // sdWhy goes to /api/info: "ok", "none" (no answer: no card, not seated) or "unreadable" (answers but no FAT32/FAT
  // file system, e.g. a new big card that came as exFAT: format it as FAT32 on a PC).
  // After a failed mount: does a card answer at all? (yes = it is there but has no FAT file system it can read)
  auto sdCardAnswers = []() -> bool {
    sdmmc_host_t host = SDMMC_HOST_DEFAULT(); host.max_freq_khz = SDMMC_FREQ_PROBING;
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = 1; slot.clk = (gpio_num_t)SD_CLK; slot.cmd = (gpio_num_t)SD_CMD; slot.d0 = (gpio_num_t)SD_D0;
    slot.d1 = slot.d2 = slot.d3 = slot.d4 = slot.d5 = slot.d6 = slot.d7 = GPIO_NUM_NC;
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
    if (sdmmc_host_init() != ESP_OK) return false;
    bool ok = false;
    if (sdmmc_host_init_slot(host.slot, &slot) == ESP_OK) { sdmmc_card_t card; ok = sdmmc_card_init(&host, &card) == ESP_OK; }
    sdmmc_host_deinit();
    return ok;
  };
  SD_MMC.setPins(SD_CLK, SD_CMD, SD_D0);
  for (int f : {SDMMC_FREQ_DEFAULT, SDMMC_FREQ_PROBING}) {
    if (SD_MMC.begin("/sdcard", true, false, f)) { sdOk = true; Serial.printf("SD card mounted at %d kHz\n", f); break; }
    SD_MMC.end();
  }
  if (!sdOk) sdWhy = sdCardAnswers() ? "unreadable" : "none";
  if (sdOk) {
    sdWhy = "ok";
    sdTotal = SD_MMC.totalBytes();
    if (!SD_MMC.exists("/gifs")) SD_MMC.mkdir("/gifs");
    Serial.printf("SD card: %llu MB\n", SD_MMC.cardSize() / (1024 * 1024));
  } else Serial.printf("SD card: %s\n", sdWhy);
#endif
  esp_reset_reason_t rr = esp_reset_reason();
  wallLoad(rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT);
  bool panelOk = wallBegin() && fineBegin() && (startPanel(USE_DOUBLE_BUFFER) || startPanel(false));
  if (!panelOk && !wallStd()) { Serial.println("Panel layout doesn't fit in memory: one 128x64 panel for now"); wall = WallCfg(); wallBegin(); fineEnd(); panelOk = startPanel(false); }
  if (!panelOk) { Serial.println("Panel init FAILED"); for (;;) delay(1000); }
  settingsLoad();
  panelRegInit();                  // every panel (FM6124C ignores these; RUL6024 needs them)
  applyBrightness();
  healthBoot();
  clockChipBegin();                // the time, before the WiFi is up or without it
  if (quietBoot) forceNightCheck();           // the clock came along: dark at once if it is night
  panel->clearScreen();
  Serial.printf("Panel ok, %d-bit color, double buffer: %s, free heap %u\n", PIXEL_COLOR_DEPTH_BITS,
                doubleBuffered ? "yes" : "no", (unsigned)ESP.getFreeHeap());
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  sensorsBegin();                  // sound + motion sensor (sensors.ino); never blocks the show if they are missing

  if (!LittleFS.begin(true)) {   // formats an empty/blank storage area on first boot
    Serial.println("LittleFS mount failed");
    showMessage("NO STORAGE", "flash media");
    for (;;) delay(1000);
  }
  vsBegin();                       // raw video store (vstore.ino; nothing on boards without one)
  budBegin();                      // another weather buddy, if one was picked (buddy.ino); removes a half-received one, so before the count
  appMeasure(); stoCount();        // for /api/info: now, while nothing moves yet (web.ino)
  Serial.printf("LittleFS %u / %u KB used\n", (unsigned)(stoFs / 1024), (unsigned)(LittleFS.totalBytes() / 1024));
  playerAlloc();
  showRestore();                   // the power went while a new show came in
  loadPlaylist();
  Serial.printf("%u GIFs in playlist\n", (unsigned)playlist.size());
  if (esp_register_shutdown_handler(markAppValid) != ESP_OK) Serial.println("No restart hook");   // a restart on purpose is no failed start (a crash doesn't come through here)
  if (!quietBoot) playIntro();
  if (playlist.empty()) showMessage("POCKET", "JUMBOTRON");
  netBegin();
  hangBegin();                    // from here on the loop has to show signs of life
}

// ---- S1 button: short press = show the web address, hold 2 s = WiFi setup hotspot ----
void pollButton() {
  hangBeat();
  // Debounced (the level must hold 30 ms), and a press only counts after the button was let go for 300 ms, so a
  // long hold, a shaky thumb or noise while the WiFi starts can never fire a second action (Hog, 2026-12-11:
  // holding on after WiFi setup came up restarted the card).
  static bool down = false, longFired = false, armed = true;
  static uint32_t downAt = 0, upAt = 0, changeAt = 0;
  static bool raw = false;
  gestureService();
  panelWatch();                                      // the panel's refresh stopped? start it again (panel.ino)
  bool r = digitalRead(BUTTON_PIN) == LOW;
  uint32_t now = millis();
  if (r != raw) { raw = r; changeAt = now; }
  if (now - changeAt < 30) return;
  bool pressed = raw;
  if (!pressed && !down && !armed && now - upAt >= 300) armed = true;
  if (pressed && !down) {
    down = true; longFired = !armed; downAt = now;     // not armed yet: this press does nothing
  } else if (pressed && down && !longFired && now - downAt >= (portalActive ? 3000u : 2000u)) {
    longFired = true; buttonAction = BTN_LONG; armed = false;
  } else if (!pressed && down) {
    down = false; upAt = now;
    if (!longFired && now - downAt >= 40) buttonAction = BTN_SHORT;
    if (longFired) armed = false;
  }
}
// Waits up to ms while serving the network and watching the button.
// Returns true if something should interrupt the current picture. Always serves at least once, so a GIF whose
// frames take longer to draw than their delay can't starve the web page and the button.
bool waitMs(uint32_t ms) {
  uint32_t end = millis() + ms;
  do {
    pollButton();
    netService();
    filePump(end);                                   // a picture for the phone goes out in the time that is left
    checkNight();
    wxTakeGeo();                                     // the location is in: the right time zone at once
    if (buttonAction != BTN_NONE || holdPlayback || showNew || addrUntil || tuneUntil || fwCut()) return true;
#if HAS_SENSORS
    timerTick();                                     // timer.ino
#endif
    const int32_t left = (int32_t)(end - millis());
    if (left > 0) delay(std::min<int32_t>(3, left));   // never past the end: every step of an animation takes the same time
  } while ((int32_t)(end - millis()) > 0);
  return false;
}

void loop() {
  hangItem = 0;
  cuFree();                                        // the large buddy's picture, when its screen was cut short
  pollButton();
  clockChipService();
  netService();
  filePump(millis() + 10);
  if (buttonAction == BTN_LONG) { buttonAction = BTN_NONE; portalActive ? portalStop() : portalStart(); }
  if (portalActive) { buttonAction = BTN_NONE; delay(2); return; }
  if (buttonAction == BTN_ADDR) { buttonAction = BTN_NONE; if (!addrUntil) showAddress(10000); }   // front double tap
  if (buttonAction == BTN_NEXT) {                    // the item already ended: go on to the next one (or back)
    buttonAction = BTN_NONE;
    if (goBack && !playlist.empty() && playOrder.size() == playlist.size()) {
      size_t n = playlist.size();                    // playIdx is one past the item that just played: find the active one before it
      for (size_t k = 2; k <= n + 1; k++) { size_t i = (playIdx + 2 * n - k) % n; if (itemActive(playlist[playOrder[i]])) { playIdx = i; break; } }
    }
    goBack = false;
  }
  if (buttonAction == BTN_SHORT && motionAsleep) {   // laid down but someone pressed the button: wake up
    buttonAction = BTN_NONE; motionAsleep = false; applyBrightness();
  }
  if (buttonAction == BTN_SHORT && timerOn()) {   // press during the kitchen timer: stop it
    buttonAction = BTN_NONE; timerClear();
  }
  if (buttonAction == BTN_SHORT) {                   // press: show the address; press again: back to the show
    buttonAction = BTN_NONE;
    if (addrUntil) addrUntil = 1;               // already up: let it expire now
    else showAddress(10000);
  }
  if (addrUntil) {                                   // address screen is up
    if ((int32_t)(millis() - addrUntil) < 0) { geoService(nullptr); addressTick(); delay(5); return; }   // (a good moment: no picture needs the memory)
    addrUntil = 0;
    panelSetFast(false);                             // back to full color after the QR screen
    applyBrightness();                               // the QR screen sets its own brightness
  }
  if (tuneUntil) { tuneTick(); delay(5); return; }   // Color tune screen (tune.ino)
  static bool wallKept = false;
  if (!wallKept && upSec() > 60) { wallKept = true; wallStable(); markAppValid(); }   // a new panel layout or a fresh update has run fine: keep it
  checkinNight();                                    // 3 am: shows with nothing but pictures check in here (checkin.ino)
  gateTick();
  updateService();                                   // 3 am: newer firmware on the website? (online.ino)
  if (wxStuck()) quietRestart(BOOT_NET);
  if (!wxBusy() && !holdPlayback) healthService();   // 4 am quiet restart, or at once if memory gets tight (a weather download is a dip, not a leak). Not while a new show comes in
  if (holdPlayback) { delay(5); return; }
  if (showNew) showStart();
#if HAS_SENSORS
  if (timerBig()) { playTimer(); return; }  // the kitchen timer takes the screen (screens.ino); rings even laid down. Otherwise the show goes on under it (timerOverlay)
#endif
  if (motionAsleep) { delay(5); return; }
#if HAS_SENSORS
  if (motionSideways) { playTallClock(); return; }   // on its side: tall clock (screens.ino)
  if (helloUntil) { playHello(); return; }           // just picked up: hi!
  if (weatherPeek) {                                 // front double tap: the first weather item of the show, now
    weatherPeek = false;
    for (const ShowItem &w : playlist) if (w.type == 'w') { ShowItem c = w; weatherQuick = true; playItem(c); weatherQuick = false; return; }
  }
#endif
  if (fwPlay()) return;                              // July 4th and New Year's Eve: the fireworks show (xfworks.ino)
  if (wsDemoPlay()) return;                          // trying out the rain screen and the nudge (xrain.ino)
  if (wsNudge()) return;                             // rain or snow is close: its screen breaks in, once
  if (wwDemoPlay()) return;                          // trying out the walking buddy (wxwalk.ino)
  if (hlDemoPlay()) return;                          // trying out the big clocks (xlive.ino)
  if (stkDemoPlay()) return;                         // trying out the stocks (xstocks.ino)
  if (zsDemoPlay()) return;                          // trying out sunrise and sunset (xsun.ino)
  if (xaDemoPlay()) return;                          // trying out the air quality (xair.ino)
  if (rdDemoPlay()) return;                          // trying out the radar (radar.ino)
  if (wnDemoPlay()) return;                          // trying out wind and humidity (xwind.ino)
  if (skDemoPlay()) return;                          // trying out the sun and the clouds (weather.ino)
  if (playlist.empty()) { delay(5); return; }
  if (playOrder.size() != playlist.size()) shuffleOrder();
  if (playIdx >= playlist.size()) { playIdx = 0; shuffleOrder(); }   // next round (a new random order in shuffle mode)
  geoService(&playlist[playOrder[playIdx]]);         // once per start: where am I (in the background)
  static size_t skipped = 0;                         // items in a row that didn't show anything: off schedule, or nothing to show
  static bool broken = false;                        // one of them should have
  const ShowItem &it = playlist[playOrder[playIdx++]];
  const bool off = !itemActive(it), left = !off && itemSkipped(it);
  if (off || left) {
    broken |= left;
    if (++skipped >= playlist.size()) { idleScreen(broken); skipped = 0; broken = false; }
    return;
  }
  wxService(it);                                     // new weather in the background while this item plays (wxfetch.ino)
  char type = it.type;                               // (the show may be replaced while it plays)
  hangItem = type;
  const uint32_t before = pushes;
  itemBegins(it);
  fwArmed = true;
  playItem(it);
  fwArmed = false;
  itemEnds();
  if (pushes != before) { skipped = 0; broken = false; }
  else if (!holdPlayback && !showNew && !addrUntil && !tuneUntil && buttonAction == BTN_NONE) {   // no time for the clock, no forecast, a picture that can't be read
    broken |= type == 'p';
    if (++skipped >= playlist.size()) { idleScreen(broken); skipped = 0; broken = false; }
  }
  if (type != 'w') alertsBetweenItems();
}
