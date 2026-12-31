// PC link: a computer on USB can follow what FUD hears. See docs/pc-link.md.
//
// Off until the computer sends "link on", so a charger or a plain serial monitor changes nothing.
// The computer repeats any link command at least every 10 s. When it stops, FUD goes back to exactly
// what it was doing, saved settings untouched. FUD keeps detecting and alarming by itself meanwhile.
// Listen only: nothing here transmits.
#pragma once
#include "usbroom.h"

namespace pclink {

static const int PROTO = 1;
static const uint32_t TIMEOUT_MS = 10000, STATUS_MS = 5000, REPEAT_MS = 1000;
volatile bool on = false;
static volatile uint32_t lost = 0;       // lines the computer was too slow for
static uint32_t heard = 0, statusAt = 0;
static int wfWant = -1;                  // the waterfall asked for: 0, 1, 2 as wfSource, -1 none
static bool radiosSet = false, radiosTo = false;   // what the computer chose, if it did

// "$body*XX", XX = XOR of the body. One write, so lines from two tasks do not mix.
static void send(const char* fmt, ...) {
  if (!on) return;
  char b[224]; b[0] = '$';
  va_list ap; va_start(ap, fmt); int n = vsnprintf(b + 1, sizeof(b) - 6, fmt, ap); va_end(ap);
  if (n < 0) return;
  if (n > (int)sizeof(b) - 7) n = sizeof(b) - 7;
  uint8_t x = 0; for (int i = 1; i <= n; i++) x ^= (uint8_t)b[i];
  n += 1 + snprintf(b + 1 + n, 5, "*%02x\n", x);
  if (!usbRoom(n, 20)) { lost = lost + 1; return; }
  Serial.write((const uint8_t*)b, n);
}

// Names come from strangers and can hold anything, so text travels as hex.
static const char* hex(const char* s, char* out, size_t cap) {
  size_t n = 0; for (; *s && n + 3 <= cap; s++, n += 2) snprintf(out + n, 3, "%02x", (uint8_t)*s);
  out[n] = 0; return out;
}

// What this board can do, as found at boot: names joined by "+". A computer can offer what is there.
static const char* abilities(char* out, size_t cap) {
  const char* parts[] = {"wifi", "ble", ccPresent ? "cc1101" : nullptr, ccPresent ? "433" : nullptr, ccPresent ? "915" : nullptr,
                         nrfPresent ? "nrf24" : nullptr, B->sdCs >= 0 && sdlog::cardOk ? "sd" : nullptr,
                         B->irTx >= 0 ? "ir" : nullptr, gps::S.seen ? "gps" : nullptr, B->cardputer ? "keyboard" : nullptr, "screen", "companion",
                         node::hasCap5 ? "scout" : nullptr};
  size_t n = 0; out[0] = 0;
  for (const char* p : parts) if (p) n += snprintf(out + n, n < cap ? cap - n : 0, "%s%s", n ? "+" : "", p);
  return out;
}

static void hello() {
  char a[112];
  send("H,fud,%s,%d,%s,%d,%d,%s", FUD_VERSION, PROTO, B->name, ccPresent ? 1 : 0, nrfPresent ? 1 : 0, abilities(a, sizeof a));
}

static void status() {
  send("S,%lu,%u,%u,%lu,%s,%d,%d", (unsigned long)(millis() / 1000), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(),
       (unsigned long)lost, radiosAll ? "all" : "cycle", (int)M5.Power.getBatteryLevel(), pcWf ? wfWant : -1);
}

// Everything the rules matched, at most once a second per device. Runs in the UI loop.
static void det(const Evt& e) {
  if (!on) return;
  static struct { uint32_t h, at; } seen[32];
  uint32_t h = 2166136261u ^ (uint32_t)e.cat; for (uint8_t k : e.key) h = (h ^ k) * 16777619u;
  auto& s = seen[(h ^ (h >> 16)) & 31];
  if (s.h == h && millis() - s.at < REPEAT_MS) return;
  s.h = h; s.at = millis();
  char l[2 * sizeof(e.label) + 1], n[2 * sizeof(e.name) + 1];
  uint8_t k[6]; for (int i = 0; i < 6; i++) k[i] = e.key[e.src == 'B' ? 5 - i : i];   // NimBLE keeps an address back to front
  send("D,%02x%02x%02x%02x%02x%02x,%c,%s,%c,%d,%d,%d,%s,%s", k[0], k[1], k[2], k[3], k[4], k[5], e.src, catTag[e.cat],
       e.conf, e.rssi, e.active ? 1 : 0, e.ssid ? 1 : 0, hex(e.label, l, sizeof l), hex(e.name, n, sizeof n));
}

// The levels of the sweep that just ended, one digit 0-8 each, with its frequencies in kHz.
static void row() {
  if (!on) return;
  static const char* const NAME[] = {"24", "433", "915"};
  uint32_t a = 2400000, z = 2400000 + (WFCOLS - 1) * 2000;
  if (wfSource) { uint32_t lo = wfLo() / 1000, span = wfHi() / 1000 - lo; a = lo; z = lo + span * (WFCOLS - 1) / WFCOLS; }
  char v[WFCOLS + 1]; for (int i = 0; i < WFCOLS; i++) v[i] = '0' + constrain((int)wfrow[i], 0, 8);
  v[WFCOLS] = 0;
  send("W,%s,%lu,%lu,%s", NAME[wfSource], (unsigned long)a, (unsigned long)z, v);
}

static void stop(const char* why) {
  if (!on) return;
  send("K,off,%s", why);
  on = false; wfWant = -1; pcWf = false; pcSpi = false;
  if (radiosSet && radiosAll == radiosTo) radiosAll = prefs.getBool("radios", false);   // unless it was changed by hand since
  radiosSet = false;
  toast("PC LINK OFF");
}

static void command(String a) {
  a.toLowerCase();
  if (a == "off") { stop("asked"); return; }
  const bool first = !on;
  if (first) {
    if (a != "on") { Serial.println("[link] off. Send \"link on\" first"); return; }
    lost = 0; radiosSet = false; wfWant = -1; statusAt = millis(); on = true;
    toast("PC LINK");
  }
  heard = millis();
  if (a == "on") { hello(); if (first) status(); return; }
  if (a == "wf off") wfWant = -1;
  else if (a == "wf 24" && nrfPresent) wfWant = 0;
  else if (a == "wf 433" && ccPresent) wfWant = 1;
  else if (a == "wf 915" && ccPresent) wfWant = 2;
  else if (a == "radios all" || a == "radios cycle") { radiosSet = true; radiosAll = radiosTo = a.endsWith("all"); }
  else { char h[49]; send("E,%s", hex(a.c_str(), h, sizeof h)); return; }
  send("K,%s", a.c_str());
}

// Where the GPS says we are, once a second. Without a position: P,0 and the satellites in use.
static uint32_t gpsAt = 0;
static void place() {
  const int sats = gps::S.sats < 0 ? 0 : gps::S.sats;
  if (!gps::fixed()) { send("P,0,,,,,%d,", sats); return; }
  char t[12] = ""; if (clk::trusted()) snprintf(t, sizeof t, "%lu", (unsigned long)clk::epochRaw());
  send("P,1,%.6f,%.6f,%.0f,%d,%d,%s", gps::S.lat, gps::S.lon, gps::S.altM, gps::S.hdop > 0 ? (int)(gps::S.hdop * 5 + 0.5f) : 50, sats, t);
}

// From the UI loop.
static void tick() {
  if (!on) return;
  const uint32_t now = millis();
  if (now - heard > TIMEOUT_MS) { stop("silence"); return; }
  if (now - statusAt >= STATUS_MS) { statusAt = now; status(); }
  if (gps::S.seen && now - gpsAt >= 1000) { gpsAt = now; place(); }
  // Companion mode: the ESP32's radio is the host's, but the RF board is free for a waterfall.
  pcSpi = node::running && wfWant >= 0;
  if (pcSpi) {
    pcWf = false; SpiLock S(0); if (!S.ok) return;
    const int was = wfSource; wfSource = wfWant; if (wfSource) ccSweepWF(); else nrfSweepWF();
    row(); wfSource = was; return;
  }
  // Whoever holds the device goes first: its own toys, Finder and Wardrive keep the radios.
  pcWf = wfWant >= 0 && mode != MODE_WATERFALL && mode != MODE_TRAFFIC && mode != MODE_SSID && mode != MODE_FINDER && !wardriving();
  if (!pcWf) return;
  RadioLock L(0); SpiLock S(0); if (!L.ok || !S.ok) return;   // a scan is finishing: next time round
  const int was = wfSource; wfSource = wfWant;
  if (wfSource) ccSweepWF(); else nrfSweepWF();
  row(); wfSource = was;
}

}  // namespace pclink
