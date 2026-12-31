// Companion mode: FUD as a radio for a host on USB. It answers as a Quartermaster node (serial
// protocol v1, the one esp32-c5-companion speaks), so Quartermaster, WindRF or any host that reads
// a Scout Cap or a C5 board reads a StickS3 or Cardputer the same way. See docs/companion.md.
//
// Asked "#HELLO", FUD says what it is and stays FUD. On "#START" it is no longer a FUD: the host's
// plan decides, probe requests included, whatever Silent says (the red TX shows). After "#STOP", or
// 30 s without a word from the host, it is a FUD again. Nothing is saved.
//
// Who does what: this board Bluetooth LE and 2.4 GHz, a Scout Cap 5 GHz. The CC1101, nRF24 and GPS
// are not in the node protocol: they come over the PC link ("link on"), on the same port, meanwhile.
//
// Never here: #BOOTLOADER. A host must not be able to put its own firmware over FUD.
// Protocol: Quartermaster's firmware/PROTOCOL.md and esp32-c5-companion's docs. This code is ours.
// Included from main.cpp after wardrive.h and gps.h, before scout.h.
#pragma once
#include <esp_mac.h>
#include "usbroom.h"

namespace node {

static const uint32_t SILENCE_MS = 30000, STATUS_MS = 2000, HELLO_MS = 10000, AGAIN_S = 30;
struct Plan { uint32_t ver, g2, g5; uint16_t amin, amax, pas; bool ble; char cc[3]; };
static const Plan ALL = {0, 0x0ffe, 0, 30, 80, 110, false, "01"};   // #START without a plan: channels 1 to 11
static Plan plan = ALL;
static volatile bool want = false;       // the host said start
static volatile bool running = false;    // the scan task is doing it
static uint32_t heard = 0, helloAt = 0, statusAt = 0;   // heard: the host's last line, 0 = none yet
static uint32_t seq = 0;
static volatile uint32_t sweeps = 0, sweepMs = 0, nets = 0, devs = 0, dropped = 0;
static bool hasCap5 = false;             // a Scout Cap answers (set by scout.h)
static volatile uint32_t asked = 0, unsent = 0;   // lines from the host, lines it had no room for
static SemaphoreHandle_t lock = nullptr; // one line at a time, numbered in the order sent
static char session[17] = ""; static uint32_t sessionAt = 0, bootId = 0;   // obsclock1

// ---- lines out ----
static bool put(char* b, int n, uint32_t wait) {   // b: "@body", room for "*HH\n"
  uint8_t x = 0; for (int i = 1; i < n; i++) x ^= (uint8_t)b[i];
  n += snprintf(b + n, 5, "*%02X\n", x);
  if (!usbRoom(n, wait)) { unsent = unsent + 1; return false; }
  return Serial.write((const uint8_t*)b, n) == (size_t)n;
}
// kind, sequence number, then the rest. False: no room, and the number is not used up.
static bool line(uint32_t wait, const char* head, char kind, const char* fmt, ...) {
  char b[241];
  if (!lock || xSemaphoreTake(lock, pdMS_TO_TICKS(200)) != pdTRUE) return false;
  int n = snprintf(b, sizeof b, "@%s%c,%lu,", head, kind, (unsigned long)seq);
  va_list ap; va_start(ap, fmt); int m = vsnprintf(b + n, sizeof b - n, fmt, ap); va_end(ap);
  bool ok = m >= 0 && n + m <= 235 && put(b, n + m, wait);
  if (ok) seq++;
  xSemaphoreGive(lock); return ok;
}
static void bare(const char* body) {               // @H and @T have no number
  char b[241]; int n = snprintf(b, sizeof b - 5, "@%s", body);
  if (n > 235 || !lock || xSemaphoreTake(lock, pdMS_TO_TICKS(200)) != pdTRUE) return;
  put(b, n, 100); xSemaphoreGive(lock);
}
static void ack(const char* cmd, bool ok, const char* detail = "") { line(100, "", 'A', "%s,%s,%s", cmd, ok ? "ok" : "err", detail); }
static const char* state() { return want ? "run" : "idle"; }
static void hello() {
  uint8_t m[6]; esp_efuse_mac_get_default(m); int rev = ESP.getChipRevision(); char b[230];
  // compat, noled: another project's firmware that speaks this protocol, no status LED to set.
  snprintf(b, sizeof b, "H,1,%02x%02x%02x%02x%02x%02x,%s,%d.%d,%u,%u,fud-s3,wifi24%s+ble+compat+noled+obsclock1+fud%s%s%s,%s,%lu,%s",
           m[0], m[1], m[2], m[3], m[4], m[5], FUD_VERSION + 1, rev / 100, rev % 100, (unsigned)(ESP.getFlashChipSize() >> 20), (unsigned)(ESP.getPsramSize() >> 20),
           hasCap5 ? "+wifi5" : "", ccPresent ? "+cc1101" : "", nrfPresent ? "+nrf24" : "", gps::S.seen ? "+gps" : "", plan.cc, (unsigned long)plan.ver, state());
  bare(b); helloAt = millis();
}
static void status() {
  statusAt = millis();
  line(200, "", 'S', "%lu,%lu,%lu,%lu,%lu,%lu,%lu,%u,%s", (unsigned long)millis(), (unsigned long)sweeps, (unsigned long)sweepMs, (unsigned long)nets,
       (unsigned long)devs, (unsigned long)dropped, (unsigned long)plan.ver, (unsigned)ESP.getFreeHeap(), state());
}

// ---- what was reported already ----
// Worth a line: new, stronger than ever told, weaker than ever told (not below -92), or 30 s later.
struct Seen { uint32_t h; int8_t hi, lo; uint16_t at; };
static const int SN = 1024; static Seen* seen = nullptr;   // 8 KB, only while running
static Seen* find(const uint8_t* mac, uint8_t kind) {      // its place, or the one to give it (the oldest of 8)
  uint32_t h = wd::macHash(mac, kind); uint16_t now = millis() / 1000; Seen* old = nullptr;
  for (int k = 0; k < 8; k++) { Seen* s = &seen[(h + k) % SN]; if (s->h == h) return s;
    if (!old || (old->h && (!s->h || (uint16_t)(now - s->at) > (uint16_t)(now - old->at)))) old = s; }
  return old;
}
static bool worth(const Seen* s, uint32_t h, int8_t rssi) {
  return s->h != h || rssi > s->hi || (rssi < s->lo && rssi >= -92) || (uint16_t)(millis() / 1000 - s->at) >= AGAIN_S;
}
static void told(Seen* s, uint32_t h, int8_t rssi, bool ble) {
  if (s->h != h) { *s = {h, rssi, rssi, 0}; if (ble) devs = devs + 1; else nets = nets + 1; }
  if (rssi > s->hi) s->hi = rssi;
  if (rssi < s->lo) s->lo = rssi;
  s->at = millis() / 1000;
}
static SemaphoreHandle_t seenLock = nullptr;
static const char* hexOf(const uint8_t* s, int n, char* out) { for (int i = 0; i < n; i++) snprintf(out + 2 * i, 3, "%02x", s[i]); out[2 * n] = 0; return out; }

// A network. from, to: millis() it was heard between. exact: that is certain (our own scan), so it may
// carry the clock evidence hosts need to place it; otherwise only its age.
static void net(const uint8_t* m, const uint8_t* ssid, int slen, uint8_t auth, uint8_t pair, uint8_t grp, uint16_t flags, uint8_t ch, int8_t rssi,
                uint32_t from, uint32_t to, bool exact) {
  if (!running || xSemaphoreTake(seenLock, pdMS_TO_TICKS(300)) != pdTRUE) return;
  if (seen) {
    uint32_t h = wd::macHash(m, 0); Seen* s = find(m, 0);
    if (worth(s, h, rssi)) {
      char head[64] = "", nm[65]; uint32_t now = millis();
      if (exact && session[0] && (int32_t)(from - 1 - sessionAt) >= 0)
        snprintf(head, sizeof head, "O,1,%s,%08lx,%08lx,%08lx,", session, (unsigned long)bootId, (unsigned long)(from - 1), (unsigned long)(to + 1));
      if (line(200, head, 'W', "%lu,%02X:%02X:%02X:%02X:%02X:%02X,%d,%u,%d,%u,%u,%u,%x,%s", (unsigned long)(now - (from + (to - from) / 2)), m[0], m[1], m[2], m[3], m[4], m[5],
               rssi, ch, wd::chanMHz(ch), auth, pair, grp, flags | (slen ? 0 : 1), hexOf(ssid, slen, nm))) told(s, h, rssi, false);
      else dropped = dropped + 1;
    }
  }
  xSemaphoreGive(seenLock);
}
// A Bluetooth LE advertiser. mac: as NimBLE keeps it, back to front.
static void dev(const uint8_t* le, bool random, const char* name, int8_t rssi, uint8_t flags, int maker, uint32_t at) {
  if (!running || xSemaphoreTake(seenLock, pdMS_TO_TICKS(100)) != pdTRUE) return;
  if (seen) {
    uint8_t m[6]; for (int i = 0; i < 6; i++) m[i] = le[5 - i];
    uint32_t h = wd::macHash(m, 1); Seen* s = find(m, 1);
    if (worth(s, h, rssi)) {
      char nm[129], mk[5] = ""; int nl = strnlen(name, 64); if (maker >= 0) snprintf(mk, sizeof mk, "%04x", maker);
      if (line(20, "", 'B', "%lu,%02X:%02X:%02X:%02X:%02X:%02X,%d,%d,%x,%s,%s", (unsigned long)(millis() - at), m[0], m[1], m[2], m[3], m[4], m[5],
               random ? 1 : 0, rssi, flags, mk, hexOf((const uint8_t*)name, nl, nm))) told(s, h, rssi, true);
      else dropped = dropped + 1;
    }
  }
  xSemaphoreGive(seenLock);
}

// ---- lines in ----
static bool num(const char* s, int base, uint32_t max, uint32_t& out) {
  if (!*s || *s == '-' || *s == '+' || isspace((uint8_t)*s)) return false;
  char* e; errno = 0; unsigned long v = strtoul(s, &e, base); if (*e || errno || v > max) return false; out = v; return true;
}
static bool country(const char* c) {
  static const char* OK = "01 AT AU BE BG BR CA CH CN CY CZ DE DK EE ES FI FR GB GR HK HR HU IE IN IS IT JP KR LI LT LU LV MT MX NL NO NZ PL PT RO SE SI SK TW US ";
  char k[4]; if (strlen(c) != 2) return false; snprintf(k, sizeof k, "%s ", c); return strstr(OK, k) != nullptr;
}
static const char* setPlan(char** f, int n) {      // nullptr, or the first bad field
  if (n != 9) return "args";
  Plan p = ALL; uint32_t v, a, b, c;
  if (!num(f[1], 10, UINT32_MAX, v) || !v) return "version";
  if (!country(f[2])) return "country";
  if (!num(f[3], 16, 0xffff, p.g2) || !num(f[4], 16, 0x1fffffff, p.g5)) return "bitmap";
  if (!num(f[5], 10, 1500, a) || !num(f[6], 10, 1500, b) || !b || b < a || !num(f[7], 10, 1500, c) || !c) return "time";
  if (strcmp(f[8], "0") && strcmp(f[8], "1")) return "ble";
  if (!p.g2) p.g2 = !strcmp(f[2], "US") || !strcmp(f[2], "CA") || !strcmp(f[2], "01") ? 0x0ffe : 0x3ffe;   // 0 = every channel allowed
  p.ver = v; p.amin = a; p.amax = b; p.pas = c; p.ble = f[8][0] == '1'; strcpy(p.cc, f[2]);
  if (lock) xSemaphoreTake(lock, portMAX_DELAY); plan = p; session[0] = 0; if (lock) xSemaphoreGive(lock);
  return nullptr;
}
static bool hex16(const char* s) { if (strlen(s) != 16) return false; bool z = true; for (; *s; s++) { if (!((*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'f'))) return false; if (*s != '0') z = false; } return !z; }
// The person holding it goes first: its own Wardrive, Finder and radio toys keep the radios.
static bool busy() { return wardriving() || mode == MODE_WATERFALL || mode == MODE_SSID || mode == MODE_TRAFFIC || mode == MODE_FINDER; }
static void stop(const char* why) {
  if (!want) return;
  want = hostWaits = false; session[0] = 0; toast("FUD AGAIN"); uiDirty = true;
  if (why) line(100, "", 'L', "%s", why);
}
// Any line that starts with '#'.
static void command(const char* in) {
  char b[128]; snprintf(b, sizeof b, "%s", in + 1);
  char* star = strrchr(b, '*'); bool sum = true;
  if (star) { uint8_t x = 0; for (char* p = b; p < star; p++) x ^= (uint8_t)*p; uint32_t v; sum = strlen(star) == 3 && num(star + 1, 16, 255, v) && v == x; *star = 0; }
  char* f[12]; int n = 0; f[n++] = b; for (char* p = b; *p && n < 12; p++) if (*p == ',') { *p = 0; f[n++] = p + 1; }
  for (char* p = f[0]; *p; p++) if (!isalnum((uint8_t)*p)) *p = '_';
  char* c = f[0]; if (strlen(c) > 16) c[16] = 0;
  if (!sum) { ack(c, false, "checksum"); return; }
  heard = millis(); if (!heard) heard = 1;
  asked = asked + 1;
  if (!strcmp(c, "HELLO")) { ack(c, true); hello(); }
  else if (!strcmp(c, "PLAN")) { char d[12]; const char* bad = setPlan(f, n); snprintf(d, sizeof d, "%lu", (unsigned long)plan.ver); ack(c, !bad, bad ? bad : d); }
  else if (!strcmp(c, "START")) {
    if (busy()) { ack(c, false, "busy"); return; }
    if (!want) { sweeps = sweepMs = nets = devs = dropped = 0; toast("COMPANION"); uiDirty = true; }
    session[0] = 0; if (!want) hostWaits = true; want = true; ack(c, true); statusAt = millis(); }
  else if (!strcmp(c, "STOP")) { stop(nullptr); ack(c, true); status(); }
  else if (!strcmp(c, "CLOCK")) {                  // when is now, on our clock
    uint32_t now = millis();
    if (n != 3 || !hex16(f[1]) || !hex16(f[2])) { ack(c, false, "args"); return; }
    if (lock) xSemaphoreTake(lock, portMAX_DELAY);
    if (strcmp(session, f[1])) { sessionAt = now; strcpy(session, f[1]); }
    if (lock) xSemaphoreGive(lock);
    char t[80]; snprintf(t, sizeof t, "T,1,%s,%s,%08lx,%08lx", f[1], f[2], (unsigned long)bootId, (unsigned long)now); bare(t); }
  else if (!strcmp(c, "IDENT")) {
    uint32_t s = 5; if (n > 1 && (!num(f[1], 10, 60, s) || !s)) { ack(c, false, "seconds"); return; }
    wake(s * 1000); toast("THIS ONE"); char d[4]; snprintf(d, sizeof d, "%lu", (unsigned long)s); ack(c, true, d); }
  else if (!strcmp(c, "LED")) { bool none = n > 1 && !strcmp(f[1], "none"); ack(c, none, none ? "none" : "kind"); }
  else if (!strcmp(c, "REBOOT")) { ack(c, true); Serial.flush(); delay(50); ESP.restart(); }
  else if (!strcmp(c, "USB")) ack(c, true);        // already
  else ack(c, false, "unknown");                   // #BOOTLOADER too: see the top
}
static void begin() { lock = xSemaphoreCreateMutex(); seenLock = xSemaphoreCreateMutex(); do bootId = esp_random(); while (!bootId); }
static void tick() {                               // UI loop
  if (!heard) return;                              // no host: a plain serial monitor sees nothing new
  uint32_t now = millis();
  if (want && busy()) stop("busy: used by hand");
  if (now - heard > SILENCE_MS) { stop("host silent: stopped"); heard = 0; return; }
  if (want && now - statusAt >= STATUS_MS) status();
  if (now - helloAt >= (want ? 3 * HELLO_MS : HELLO_MS)) hello();
}

}  // namespace node
