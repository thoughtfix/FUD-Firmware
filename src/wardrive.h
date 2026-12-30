// Wardriving: Status > Wardrive on boards with an SD slot and a Grove GPS (Cardputer ADV, StickS3
// with the S3-RF924, Cardputer ADV with a Scout Cap: 5 GHz too, see scout.h). Every
// Wi-Fi network and Bluetooth LE device heard, with the GPS position, saved to the SD card as a
// WiGLE CSV (WigleWifi-1.6, the layout SquachWatch-CYD writes and wigle.net accepts as is; this
// code is ours).
//
// A mode, not a background setting: it runs only while the Wardrive screen is open, after the
// privacy warning, and stops (file flushed) when you leave. Nothing extra is transmitted: the
// scans stay passive while Silent is ON. Nothing is uploaded; the owner takes the card to WiGLE.
// A row is written only with a current GPS fix and a GPS-set clock (WiGLE needs both).
// Position and time are those of the moment it was heard, not of the moment the scan ended.
// Each device once per session (by MAC), and again when heard clearly stronger (8 dB): WiGLE
// places a network from its strongest sightings. One file per session: /fud/wigle_YYYYMMDD_HHMMSS.csv.
//
// The scan task captures records during its scans (capture, captureBle) and writes them between
// scans (service), with Wi-Fi off. The record buffer exists only while the mode is open.
// Included from main.cpp after sdlog.h and gps.h.
#pragma once

namespace wd {

enum : uint8_t { K_WIFI = 0, K_BLE = 1 };
// Position in microdegrees: exact to the 6 decimals written, half the size of doubles.
struct Rec { uint8_t mac[6]; char name[33]; uint8_t kind, auth, ch; int8_t rssi; uint16_t mfgr; bool hasMfgr, wps;
             uint32_t epoch; int32_t lat, lon; int16_t alt; uint16_t acc; };
static const int WN = 128, SEEN_N = 2048;  // 8 KB ring + 10 KB seen, only while the mode is open
static const int LOUDER_DB = 8;
struct Buf { Rec ring[WN]; uint32_t seen[SEEN_N]; int8_t best[SEEN_N]; };   // seen: MAC hashes this session (0 = empty)

static bool avail = false, on = false;
static Buf* buf = nullptr;
static volatile int qHead = 0, qTail = 0;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static char path[40] = "";
static uint32_t written = 0, dropped = 0, seenCount = 0, louder = 0, noPos = 0;
static SemaphoreHandle_t lock = nullptr;   // the scan task and the loop (Scout Cap) both add records
// Live counts for the Wardrive screen (this session).
static volatile uint32_t nWifi = 0, nBle = 0, n5 = 0;   // n5: the 5 GHz part of nWifi
static uint32_t startMs = 0;
static const int MINUTE_BINS = 6;                       // new devices in the last minute, 10 s bins
static volatile uint16_t bins[MINUTE_BINS]; static volatile uint32_t binAt = 0;
static char lastName[33] = "";

static int queued() { return (qHead - qTail + WN) % WN; }
static void begin() { avail = sdlog::avail && B->groveA >= 0; on = false; if (!lock) lock = xSemaphoreCreateMutex(); }
static void setOn(bool v) {
  v = v && avail; if (v == on) return;
  on = v;
  if (v) { nWifi = nBle = n5 = 0; louder = noPos = 0; startMs = millis(); for (int i = 0; i < MINUTE_BINS; i++) bins[i] = 0; binAt = millis() / 10000; lastName[0] = 0; }
}
static uint32_t lastMinute() {
  uint32_t now = millis() / 10000, s = 0;                // bins for the 10 s slots now-5 .. now
  for (uint32_t k = 0; k < (uint32_t)MINUTE_BINS; k++) { uint32_t slot = now - k;
    if (slot <= binAt && binAt - slot < (uint32_t)MINUTE_BINS) s += bins[slot % MINUTE_BINS]; }
  return s;
}

static uint32_t macHash(const uint8_t* m, uint8_t kind) {
  uint32_t h = 2166136261u ^ kind; for (int i = 0; i < 6; i++) { h ^= m[i]; h *= 16777619u; } return h ? h : 1;
}
// Heard before? NEW and LOUDER are worth a row (and are remembered now). Open addressing; when
// nearly full, start over.
enum Sight : uint8_t { AGAIN, LOUDER, NEW };
static Sight sight(const uint8_t* m, uint8_t kind, int8_t rssi) {
  uint32_t h = macHash(m, kind);
  if (seenCount > SEEN_N * 3 / 4) { memset(buf->seen, 0, sizeof(buf->seen)); seenCount = 0; }
  for (int k = 0; k < SEEN_N; k++) {
    int i = (h + k) % SEEN_N; uint32_t& s = buf->seen[i];
    if (s == h) { if (rssi < buf->best[i] + LOUDER_DB) return AGAIN; buf->best[i] = rssi; return LOUDER; }
    if (!s) { s = h; buf->best[i] = rssi; seenCount++; return NEW; }
  }
  return AGAIN;
}
static bool ready() { return on && gps::S.found && clk::trusted(); }
// Any task. x: everything but place and time. heard: millis() when it was. Cheap: no card access.
static void add(Rec& x, uint32_t heard) {
  if (!ready()) return;
  gps::Fix p; if (!gps::at(heard, p)) { noPos++; return; }   // not marked seen: saved once there is a fix
  x.lat = p.lat; x.lon = p.lon; x.alt = p.alt; x.acc = p.acc; x.epoch = clk::epochRaw() - (millis() - heard) / 1000;
  if (xSemaphoreTake(lock, pdMS_TO_TICKS(50)) != pdTRUE) { dropped++; return; }
  bool fresh = false;
  if (on && buf) {
    int nx = (qHead + 1) % WN;
    if (nx == qTail) dropped++;                              // full: not marked seen, retried
    else { Sight s = sight(x.mac, x.kind, x.rssi);
      if (s != AGAIN) { buf->ring[qHead] = x; portENTER_CRITICAL(&mux); qHead = nx; portEXIT_CRITICAL(&mux); }
      fresh = s == NEW; if (s == LOUDER) louder++; }
  }
  if (fresh) {
    if (x.kind == K_BLE) nBle++; else { nWifi++; if (x.ch > 14) n5++; }
    uint32_t b = millis() / 10000;                           // count it for "new in the last minute"
    if (b != binAt) { for (uint32_t i = binAt + 1; i <= b && i - binAt <= (uint32_t)MINUTE_BINS; i++) bins[i % MINUTE_BINS] = 0; binAt = b; }
    bins[b % MINUTE_BINS]++;
    if (x.name[0]) memcpy(lastName, x.name, sizeof lastName);
  }
  xSemaphoreGive(lock);
}
static void captureNet(const uint8_t* bssid, const char* ssid, uint8_t auth, uint8_t ch, int8_t rssi, uint32_t heard, bool wps) {
  if (!on) return;
  Rec x{}; x.kind = K_WIFI; memcpy(x.mac, bssid, 6); strncpy(x.name, ssid, 32);
  x.auth = auth; x.ch = ch; x.rssi = rssi; x.wps = wps; add(x, heard);
}
// Scan task, Wi-Fi scan: one result. The scan goes up the channels, so the channel tells when.
static void capture(const wifi_ap_record_t* r, uint32_t t0, uint32_t dur) {
  if (!r || !on) return;
  char ss[33]; memcpy(ss, r->ssid, 32); ss[32] = 0; int c = r->primary < 1 ? 1 : r->primary > 13 ? 13 : r->primary;
  captureNet(r->bssid, ss, (uint8_t)r->authmode, r->primary, r->rssi, t0 + dur * (2 * c - 1) / 26, r->wps);
}
// BLE scan: one advertiser (name and manufacturer ID when it sends them).
static void captureBle(const uint8_t* mac, const char* name, int8_t rssi, int mfgr, uint32_t heard) {
  if (!on) return;
  Rec x{}; x.kind = K_BLE;
  for (int i = 0; i < 6; i++) x.mac[i] = mac[5 - i];    // NimBLE keeps the address little-endian
  if (name) strncpy(x.name, name, 32);
  x.rssi = rssi; x.hasMfgr = mfgr >= 0; x.mfgr = mfgr >= 0 ? (uint16_t)mfgr : 0; add(x, heard);
}

// Numbers as in ESP-IDF 5.5, which the Scout Cap sends; the ones this core knows are the same.
static const char* authStr(uint8_t a) {
  switch (a) {
    case WIFI_AUTH_OPEN: return "[ESS]";
    case WIFI_AUTH_WEP: return "[WEP][ESS]";
    case WIFI_AUTH_WPA_PSK: return "[WPA-PSK-CCMP+TKIP][ESS]";
    case WIFI_AUTH_WPA2_PSK: return "[WPA2-PSK-CCMP][ESS]";
    case WIFI_AUTH_WPA_WPA2_PSK: return "[WPA-PSK-CCMP+TKIP][WPA2-PSK-CCMP+TKIP][ESS]";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "[WPA2-EAP-CCMP][ESS]";
    case WIFI_AUTH_WPA3_PSK: return "[WPA3-SAE-CCMP][ESS]";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "[WPA2-PSK-CCMP][WPA3-SAE-CCMP][ESS]";
    case 8: return "[WAPI-PSK][ESS]";
    case 9: return "[RSN-OWE-CCMP][ESS]";
    case 10: return "[RSN-EAP_SUITE_B_192-GCMP-256][ESS]";
    case 14: return "[WPA3-EAP-CCMP][ESS]";
    case 15: return "[WPA2-EAP-CCMP][WPA3-EAP-CCMP][ESS]";
    case 16: return "[WPA-EAP-TKIP][ESS]";
    default: return "[UNKNOWN][ESS]";       // never call a network open that is not
  }
}
static int chanMHz(uint8_t ch) { return ch == 14 ? 2484 : (ch >= 1 && ch <= 13) ? 2407 + 5 * ch : ch >= 36 ? 5000 + 5 * ch : 0; }

// Scan task, between scans with Wi-Fi off: allocate or free the buffer to match the mode, then
// write what is queued.
static void service() {
  if (!avail) return;
  if (on && !buf) {
    buf = (Buf*)calloc(1, sizeof(Buf));
    qHead = qTail = 0; seenCount = 0; path[0] = 0;
    if (!buf) { Serial.println("[wardrive] no memory, off"); on = false; }
    return;
  }
  if (!on && buf) { xSemaphoreTake(lock, portMAX_DELAY); if (!queued()) { free(buf); buf = nullptr; } xSemaphoreGive(lock); }   // flush first, then free
  if (!buf || !queued()) return;
  if (!sdlog::cardOk && millis() - sdlog::lastTry < 30000) return;
  if (!sdlog::mount()) return;
  if (!path[0]) {   // new session file, named by the UTC time of its first row
    time_t e = (time_t)buf->ring[qTail].epoch; tm t; gmtime_r(&e, &t);
    snprintf(path, sizeof(path), "%s/wigle_%04d%02d%02d_%02d%02d%02d.csv", sdlog::DIR,
             t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
  }
  File f = SD.open(path, FILE_APPEND);
  if (!f) { Serial.println("[wardrive] write failed, will retry"); sdlog::cardOk = false; sdlog::unmount(); return; }
  if (f.size() == 0) {
    f.printf("WigleWifi-1.6,appRelease=%s,model=%s,release=%s,device=FUD,display=FUD,board=ESP32-S3,brand=M5Stack,star=Sol,body=3,subBody=0\n",
             FUD_VERSION, B->name, FUD_VERSION);
    f.println("MAC,SSID,AuthMode,FirstSeen,Channel,Frequency,RSSI,CurrentLatitude,CurrentLongitude,AltitudeMeters,AccuracyMeters,RCOIs,MfgrId,Type");
  }
  while (queued()) {
    const Rec& x = buf->ring[qTail];
    char ss[70]; int j = 0;                                     // quote names with , or ", double any quote
    bool q = false; for (int i = 0; x.name[i]; i++) if (x.name[i] == ',' || x.name[i] == '"') q = true;
    if (q) ss[j++] = '"';
    for (int i = 0; x.name[i] && j < 66; i++) { char c = x.name[i]; if (c == '"') ss[j++] = '"'; ss[j++] = (c < 0x20) ? ' ' : c; }
    if (q) ss[j++] = '"';
    ss[j] = 0;
    time_t e = (time_t)x.epoch; tm t; gmtime_r(&e, &t);
    auto deg = [](char* o, size_t n, int32_t u) { snprintf(o, n, "%s%ld.%06ld", u < 0 ? "-" : "", (long)(labs(u) / 1000000), (long)(labs(u) % 1000000)); };
    char la[16], lo[16]; deg(la, sizeof la, x.lat); deg(lo, sizeof lo, x.lon);
    char mac[18]; snprintf(mac, sizeof mac, "%02x:%02x:%02x:%02x:%02x:%02x", x.mac[0], x.mac[1], x.mac[2], x.mac[3], x.mac[4], x.mac[5]);
    char ts[20]; snprintf(ts, sizeof ts, "%04d-%02d-%02d %02d:%02d:%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
    if (x.kind == K_WIFI)
      f.printf("%s,%s,%s%s,%s,%d,%d,%d,%s,%s,%d,%u,,,WIFI\n", mac, ss, x.wps ? "[WPS]" : "", authStr(x.auth), ts, x.ch, chanMHz(x.ch), x.rssi, la, lo, (int)x.alt, (unsigned)x.acc);
    else if (x.hasMfgr)
      f.printf("%s,%s,Misc [LE],%s,0,,%d,%s,%s,%d,%u,,%u,BLE\n", mac, ss, ts, x.rssi, la, lo, (int)x.alt, (unsigned)x.acc, (unsigned)x.mfgr);
    else
      f.printf("%s,%s,Misc [LE],%s,0,,%d,%s,%s,%d,%u,,,BLE\n", mac, ss, ts, x.rssi, la, lo, (int)x.alt, (unsigned)x.acc);
    portENTER_CRITICAL(&mux); qTail = (qTail + 1) % WN; portEXIT_CRITICAL(&mux);
    written++;
  }
  f.close();
  sdlog::unmount();
}

}  // namespace wd
