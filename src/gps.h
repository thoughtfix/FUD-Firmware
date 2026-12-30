// GPS on the Grove port (Cardputer ADV, StickS3) or on the Cardputer ADV's 14-pin header (Pingequa
// Scout Cap). Listen only: nothing is ever written to the module.
// Finds it on its own: the header pins at 115200, then each Grove pin as RX at 115200, 9600 and
// 38400, 1.6 s per try, without blocking the loop. Once NMEA with a good checksum arrives it stays put. If the data stops for
// 15 s it starts looking again. Parses RMC (time, date, fix, position, speed) and GGA (quality,
// satellites in use, HDOP, altitude). Positions are decimal degrees. Keeps the last 16 s of fixes, so
// a device heard a few seconds ago can be saved where it was heard (at).
#pragma once
#include <Arduino.h>
#include "clock.h"

namespace gps {

struct State {
  bool enabled = false;       // board has a Grove UART to listen on
  bool found = false;         // NMEA seen on the current pin and rate
  bool seen = false;          // a GPS has answered since boot (menus show GPS and Wardrive from then on)
  int8_t pin = -1; uint32_t baud = 0;
  uint32_t bytes = 0, good = 0, bad = 0, lastGood = 0, lastFixMs = 0;
  char status = '-';          // RMC: A = valid fix, V = no fix
  uint8_t quality = 0;        // GGA: 0 none, 1 GPS, 2 DGPS, ...
  int sats = -1; float hdop = 0, altM = 0, kmh = 0;
  double lat = 0, lon = 0; bool hasPos = false;
  char utc[9] = "", date[9] = "";
};
static State S;

struct Cand { int8_t pin; uint32_t baud; };
static Cand cands[8]; static int candN = 0;
static bool onHeader = false;   // the GPS that answered is on the 14-pin header, not the Grove port
static int8_t hdr[2] = {-1, -1};
static int cand = 0; static uint32_t candT = 0, candGood0 = 0;
static char line[100]; static int len = 0;

// Fixes by the time they arrived (millis). The loop writes, the scan task reads.
struct Fix { uint32_t ms; int32_t lat, lon; int16_t alt; uint16_t acc; };   // microdegrees, metres
static const int HN = 16; static Fix hist[HN]; static int histN = 0, histAt = 0;
static portMUX_TYPE histMux = portMUX_INITIALIZER_UNLOCKED;
static const uint32_t NEAR_MS = 3000;       // no fix this close to the moment = position not known
static void remember() {
  Fix f{millis(), (int32_t)lround(S.lat * 1e6), (int32_t)lround(S.lon * 1e6), (int16_t)S.altM,
        (uint16_t)(S.hdop > 0 ? S.hdop * 5.0f + 0.5f : 50)};                 // rough: HDOP x 5 m
  portENTER_CRITICAL(&histMux); hist[histAt] = f; histAt = (histAt + 1) % HN; if (histN < HN) histN++; portEXIT_CRITICAL(&histMux);
}
// Where we were at a moment (millis): between the fixes on each side of it, or the nearest one.
static bool at(uint32_t ms, Fix& out) {
  Fix a{}, b{}; bool ha = false, hb = false;                                  // a: last fix before, b: first fix after
  portENTER_CRITICAL(&histMux);
  for (int i = 0; i < histN; i++) { const Fix& f = hist[i]; int32_t d = (int32_t)(f.ms - ms);
    if (d <= 0) { if (!ha || (int32_t)(f.ms - a.ms) > 0) { a = f; ha = true; } }
    else if (!hb || (int32_t)(f.ms - b.ms) < 0) { b = f; hb = true; } }
  portEXIT_CRITICAL(&histMux);
  uint32_t da = ha ? ms - a.ms : UINT32_MAX, db = hb ? b.ms - ms : UINT32_MAX;
  if (da > NEAR_MS && db > NEAR_MS) return false;
  if (ha && hb && b.ms - a.ms <= 2 * NEAR_MS && labs(b.lon - a.lon) < 1000000) {   // not across the date line
    float k = (float)da / (float)(b.ms - a.ms); out = da <= db ? a : b;
    out.lat = a.lat + (int32_t)((b.lat - a.lat) * k); out.lon = a.lon + (int32_t)((b.lon - a.lon) * k);
  } else out = da <= db ? a : b;
  out.ms = ms; return true;
}
#ifdef FUD_BENCH
// Bench: pretend the live sentences carry a fix, moving slowly north (indoors there is none).
static bool fake = false; static double fakeLat = 0, fakeLon = 0;
#endif

static void tryCand() {
  S.pin = cands[cand].pin; S.baud = cands[cand].baud;
  Serial1.end(); Serial1.setRxBufferSize(1024);                    // one second of sentences: a busy loop drops none
  Serial1.begin(S.baud, SERIAL_8N1, S.pin, -1);                    // TX unused: listen only
  candT = millis(); candGood0 = S.good; len = 0;
}
static void poll();
// Before anything drives the 14-pin header: is a GPS talking on it? Waits up to ms, returns as
// soon as one good sentence is in. Only listens, so any other board on the header is safe.
static bool headerProbe(int8_t pin, uint32_t ms) {
  cands[0] = {pin, 115200}; candN = 1; cand = 0; S.enabled = true; tryCand();
  for (uint32_t t = millis(); millis() - t < ms && !S.found;) { poll(); delay(2); }
  onHeader = S.found; return S.found;
}
// Grove pins, plus the header pins when no RF board uses them (-1 = none).
static void begin(int8_t pinA, int8_t pinB, int8_t hdrA = -1, int8_t hdrB = -1) {
  candN = 0; hdr[0] = hdrA; hdr[1] = hdrB;
  for (int8_t p : hdr) if (p >= 0) cands[candN++] = {p, 115200};
  for (uint32_t b : {115200, 9600, 38400}) { if (pinA >= 0) cands[candN++] = {pinA, b}; if (pinB >= 0) cands[candN++] = {pinB, b}; }
  S.enabled = candN > 0; cand = 0;
  if (S.enabled && !S.found) tryCand();                            // the header probe may have found it already
}

static bool sumOk(const char* s) {
  if (s[0] != '$') return false;
  const char* star = strchr(s, '*'); if (!star || strlen(star) < 3) return false;
  uint8_t c = 0; for (const char* p = s + 1; p < star; p++) c ^= (uint8_t)*p;
  return c == (uint8_t)strtol(star + 1, nullptr, 16);
}
static double nmeaDeg(const char* v, const char* hemi) {   // ddmm.mmmm -> decimal degrees
  if (!v[0]) return 0;
  double x = atof(v); int d = (int)(x / 100); double m = x - d * 100;
  double r = d + m / 60.0;
  return (hemi[0] == 'S' || hemi[0] == 'W') ? -r : r;
}
static void sentence(char* s) {
  if (!sumOk(s)) { S.bad++; return; }
  S.good++; S.lastGood = millis();
  char* f[20]; int n = 0; f[n++] = s;
  for (char* p = s; *p && n < 20; p++) if (*p == ',' || *p == '*') { *p = 0; f[n++] = p + 1; }
  if (strlen(f[0]) < 6) return;
  const char* t = f[0] + 3;                                  // $GPRMC, $GNRMC, ...
  if (!strcmp(t, "RMC") && n > 9) {
    if (strlen(f[1]) >= 6) snprintf(S.utc, sizeof S.utc, "%.2s:%.2s:%.2s", f[1], f[1] + 2, f[1] + 4);
    if (strlen(f[9]) >= 6) snprintf(S.date, sizeof S.date, "%.2s/%.2s/%.2s", f[9] + 4, f[9] + 2, f[9]);
    S.status = f[2][0] ? f[2][0] : '-';
#ifdef FUD_BENCH
    if (fake) { fakeLat += 0.0001; S.lat = fakeLat; S.lon = fakeLon; S.status = 'A'; S.hdop = 1; S.hasPos = true; S.lastFixMs = millis();
      remember(); clk::fromGps(clk::epochFromNmea(f[1], f[9]), 0); return; }
#endif
    if (S.status == 'A' && f[3][0] && f[5][0]) {
      S.lat = nmeaDeg(f[3], f[4]); S.lon = nmeaDeg(f[5], f[6]); S.hasPos = true; S.lastFixMs = millis();
      S.kmh = atof(f[7]) * 1.852f; remember();
      clk::fromGps(clk::epochFromNmea(f[1], f[9]), 0);   // a valid fix carries trusted UTC
    }
  } else if (!strcmp(t, "GGA") && n > 9) {
    S.quality = (uint8_t)atoi(f[6]); S.sats = atoi(f[7]); S.hdop = atof(f[8]); S.altM = atof(f[9]);
  }
}
static void poll() {
  if (!S.enabled) return;
  while (Serial1.available()) {
    char c = Serial1.read(); S.bytes++;
    if (c == '\r') continue;
    if (c == '\n') { line[len] = 0; if (len) sentence(line); len = 0; }
    else if (len < (int)sizeof(line) - 1) line[len++] = c;
    else len = 0;
  }
  uint32_t now = millis();
  if (!S.found) {
    if (S.good > candGood0) { S.found = true; S.seen = true; onHeader = S.pin == hdr[0] || S.pin == hdr[1];
      Serial.printf("[gps] NMEA on %s G%d @ %lu\n", onHeader ? "header" : "Grove", S.pin, (unsigned long)S.baud); }
    else if (candN > 1 && now - candT > 1600) { cand = (cand + 1) % candN; tryCand(); }
  } else if (now - S.lastGood > 15000) {
    S.found = false; Serial.println("[gps] data stopped, searching"); cand = (cand + 1) % candN; tryCand();
  }
}
// A fix that is current: RMC said A within the last 5 s.
static bool fixed() { return S.found && S.status == 'A' && S.hasPos && millis() - S.lastFixMs < 5000; }

}  // namespace gps
