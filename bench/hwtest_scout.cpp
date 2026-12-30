// Cardputer ADV + Pingequa Scout Cap (ESP32-C5 + AT6668 GNSS) bring-up probe.
// Nothing is flashed or saved on the cap. G4 is never touched: the cap wants it left as an input.
//   1. Listen on G15 for the cap's GNSS (115200; the wiki says G13, where a Hydra RF has a
//      radio chip select). NMEA there means a cap with a GPS; the C5 answering means a Scout Cap.
//   2. Only then talk to the C5: UART on G5 (to the cap) and G6 (from it), 115200.
// Serial: pins, edges, c5 (open the link without waiting for NMEA), ext 0|1, gps (echo NMEA 5 s), send <line> (to the C5), baud <n>, raw 0|1, report, sniff <ch> (8 s, frames sent by the cap itself).
#ifdef FUD_HWTEST_SCOUT
#include <Arduino.h>
#include <M5Unified.h>
#include <WiFi.h>
#include <esp_wifi.h>
static int gpin = 15;   // GNSS data measured on G15 (the wiki says G13)
static bool ok = false, cap = false, raw = true;
static uint32_t nmea = 0, bad = 0, c5n = 0, gpsEcho = 0;
static char gl[128]; static int gn = 0;
static String cmd, cl;
static bool sum(const char* s) { if (*s != '$') return false; const char* e = strchr(s, '*'); if (!e) return false;
  uint8_t c = 0; for (const char* p = s + 1; p < e; p++) c ^= *p; return c == strtol(e + 1, 0, 16); }
static void gpsPoll() { while (Serial1.available()) { char c = Serial1.read(); if (c == '\r') continue;
    if (c == '\n') { gl[gn] = 0; if (gn) { if (sum(gl)) { if (!nmea++) Serial.printf("[scout] first NMEA at %lu ms: %s\n", millis(), gl); } else bad++;
        if (millis() < gpsEcho) Serial.printf("[gnss] %s\n", gl); } gn = 0; }
    else if (gn < 126) gl[gn++] = c; else gn = 0; } }
static void c5Begin() { cap = true; Serial2.setRxBufferSize(8192); Serial2.begin(115200, SERIAL_8N1, 6, 5); delay(20);
  Serial2.print("\n#HELLO\n"); Serial.println("[scout] C5 UART open, sent #HELLO"); }
// What does the cap itself transmit? Listen on one channel for management frames from its MAC (from @H).
static uint8_t capMac[6]; static volatile uint32_t fProbe, fAction, fOther, fAll; static uint32_t sniffEnd = 0; static bool sniffing = false;
static void onPkt(void* b, wifi_promiscuous_pkt_type_t t) { const uint8_t* f = ((wifi_promiscuous_pkt_t*)b)->payload; fAll++;
  if (memcmp(f + 10, capMac, 6)) return; if (f[0] == 0x40) fProbe++; else if (f[0] == 0xD0) fAction++; else fOther++; }
static void sniff(int ch, int secs) { fProbe = fAction = fOther = fAll = 0; WiFi.mode(WIFI_STA); WiFi.disconnect();
  esp_wifi_set_promiscuous(true); esp_wifi_set_promiscuous_rx_cb(onPkt); esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE); sniffing = true; sniffEnd = millis() + secs * 1000UL; }
static void sniffTick() { if (!sniffing || millis() < sniffEnd) return; sniffing = false; esp_wifi_set_promiscuous(false);
  Serial.printf("[sniff] from cap %02x:%02x:%02x:%02x:%02x:%02x: probe requests %lu, action (ESP-NOW) %lu, other %lu; all frames heard %lu\n",
    capMac[0], capMac[1], capMac[2], capMac[3], capMac[4], capMac[5], fProbe, fAction, fOther, fAll); }
static void report() { Serial.printf("[report] board_ok=%d cap=%d nmea=%lu bad=%lu c5lines=%lu heap=%u up=%lu G4=%d\n",
    ok, cap, nmea, bad, c5n, ESP.getFreeHeap(), millis(), digitalRead(4)); }
// Every header pin as an input, with the weak pull each way: 1/1 = driven high, 0/0 = driven low, 1/0 = nothing there.
static void pins() { static const uint8_t P[] = {3, 4, 5, 6, 13, 15};
  Serial1.end(); if (cap) { Serial2.end(); cap = false; }
  for (uint8_t p : P) { pinMode(p, INPUT_PULLUP); delay(5); int u = 0, d = 0; for (int i = 0; i < 200; i++) { u += digitalRead(p); delayMicroseconds(50); }
    pinMode(p, INPUT_PULLDOWN); delay(5); for (int i = 0; i < 200; i++) { d += digitalRead(p); delayMicroseconds(50); } pinMode(p, INPUT);
    Serial.printf("[pins] G%-2u  pullup %3d/200  pulldown %3d/200\n", p, u, d); }
  Serial1.begin(115200, SERIAL_8N1, gpin, -1); nmea = 0; }
// Raw activity: edges and shortest pulse on each line over 2.5 s (shortest pulse = one bit: 8.7 us at 115200).
static void edges() { static const uint8_t P[] = {13, 15, 6, 4}; Serial1.end(); if (cap) { Serial2.end(); cap = false; }
  for (uint8_t p : P) { pinMode(p, INPUT); uint32_t n = 0, mn = 1e9, t0 = millis(), last = micros(); int v = digitalRead(p);
    while (millis() - t0 < 2500) { int w = digitalRead(p); if (w != v) { uint32_t u = micros(); if (n && u - last < mn) mn = u - last; last = u; v = w; n++; } }
    Serial.printf("[edges] G%-2u %lu edges, shortest %lu us\n", p, n, n > 1 ? mn : 0); }
  Serial1.begin(115200, SERIAL_8N1, gpin, -1); nmea = 0; }
void setup() { auto c = M5.config(); M5.begin(c); Serial.begin(115200); Serial.setTxTimeoutMs(20);
  ok = M5.getBoard() == m5::board_t::board_M5CardputerADV;
  if (!ok) return;
  pinMode(4, INPUT);
  Serial1.setRxBufferSize(1024); Serial1.begin(115200, SERIAL_8N1, gpin, -1); }
void loop() { if (!ok) { Serial.println("not a Cardputer ADV, halted"); delay(2000); return; }
  gpsPoll(); sniffTick(); if (nmea >= 2 && !cap) c5Begin();
  while (cap && Serial2.available()) { char c = Serial2.read(); if (c == '\r') continue;
    if (c == '\n') { c5n++; if (cl.startsWith("@H,1,")) for (int i = 0; i < 6; i++) capMac[i] = strtol(cl.substring(5 + i * 2, 7 + i * 2).c_str(), 0, 16);
      if (raw) Serial.printf("[c5 %lu] %s\n", millis(), cl.c_str()); cl = ""; } else if (cl.length() < 300) cl += c; }
  while (Serial.available()) { char c = Serial.read(); if (c == '\r') continue; if (c != '\n') { cmd += c; continue; }
    if (cmd == "gps") gpsEcho = millis() + 5000; else if (cmd == "report") report();
    else if (cmd == "pins") pins(); else if (cmd == "edges") edges(); else if (cmd == "c5") c5Begin(); else if (cmd == "ext 1" || cmd == "ext 0") { M5.Power.setExtOutput(cmd == "ext 1"); Serial.printf("[ext] now %d\n", (int)M5.Power.getExtOutput()); }
    else if (cmd.startsWith("sniff ")) sniff(cmd.substring(6).toInt(), 8); else if (cmd == "raw 0") raw = false; else if (cmd == "raw 1") raw = true;
    else if (cmd.startsWith("send ") && cap) { String s = cmd.substring(5); s.replace("\\t", "\t"); Serial2.print(s + "\n"); }
    else if (cmd.startsWith("baud ") && cap) Serial2.updateBaudRate(cmd.substring(5).toInt());
    cmd = ""; }
}
#endif
