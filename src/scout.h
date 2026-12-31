// Pingequa Scout Cap on the Cardputer ADV: an ESP32-C5 with 2.4 and 5 GHz Wi-Fi (and Bluetooth LE
// in newer cap firmware), plus a GNSS that gps.h reads on its own. This file is the link to the C5.
//
// It speaks the Quartermaster node protocol v1 that the cap's stock firmware understands (text
// lines, "#" to the cap, "@" from it, XOR checksum), over a UART at 115200. The protocol is
// ValleyTech's, the cap firmware is Pingequa's (esp32-c5-companion, MIT); this code is ours.
// Nothing is saved on the cap and nothing is flashed.
//
// What the cap transmits, measured with bench/hwtest_scout.cpp on cap firmware 0.2.0:
//   no host talking to it   it scans on its own and broadcasts results over ESP-NOW (~9 a second)
//   an idle session         nothing
//   passive channels only   nothing
//   all channels            probe requests, like any active Wi-Fi scan
// So FUD keeps a session open all the time the cap is there, which is what keeps it silent, and
// scans only while wardriving with a GPS position: every allowed channel of both bands, about 3 s a
// round. Fitting the cap is the choice to scan with it, so FUD's Silent setting does not limit it:
// Silent is about FUD's own radio. The screen shows TX while the cap scans.
//
// In companion mode (node.h) it scans the 5 GHz channels of the host's plan and what it hears goes to the host.
//
// The loop runs this (tick). Networks go to wd::captureNet and to FUD's own matching (netMatch).
// Included from main.cpp after wardrive.h, gps.h and netMatch.
#pragma once

namespace scout {

enum Plan : uint8_t { P_IDLE = 0, P_FULL = 1, P_HOST = 2 };   // P_HOST: companion mode, the 5 GHz part of the host's plan
static bool open = false;                    // the UART is ours
static bool present = false;                 // a C5 answered and still does
static bool hasBle = false;                  // its firmware can scan Bluetooth LE
static char fw[12] = "";
static uint8_t mac[6];
static Plan want = P_IDLE, run = P_IDLE;     // asked for, and confirmed by the cap
static bool regionUs = true;
static uint32_t lines = 0, bad = 0, nets = 0, bles = 0, sweeps = 0, sweepMs = 0, capDropped = 0;
static uint32_t lastLine = 0, lastSend = 0, askedAt = 0, openAt = 0;
static uint32_t planVer = 0, askedVer = 0; static Plan asked = P_IDLE; static bool askedUs = true;
static char line[256]; static int len = 0; static bool over = false;

static void send(const char* s) { Serial2.print(s); Serial2.print('\n'); lastSend = millis(); }

// Only after the header's GNSS was heard: that rules out an RF board, which has radio pins here.
static void begin() {
  if (open || B->capTx < 0) return;
  Serial2.setRxBufferSize(4096);             // ~0.35 s of lines, for a loop busy drawing
  Serial2.begin(115200, SERIAL_8N1, B->capRx, B->capTx);
  open = true; openAt = millis(); len = 0; send("\n#HELLO");
}
static void close() { Serial2.end(); pinMode(B->capTx, INPUT); pinMode(B->capRx, INPUT); open = present = false; run = P_IDLE; }

static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static bool macOf(const char* s, uint8_t* out, bool colons) {
  for (int i = 0; i < 6; i++) { int h = hexv(s[0]), l = h < 0 ? -1 : hexv(s[1]); if (l < 0) return false;
    out[i] = (uint8_t)(h << 4 | l); s += 2; if (colons && i < 5 && *s++ != ':') return false; }
  return *s == 0;
}
// Names travel as hex. Returns false on an odd or bad digit.
static bool nameOf(const char* s, char* out, int cap) {
  int n = 0; for (; s[0] && n < cap - 1; s += 2) { int h = hexv(s[0]), l = h < 0 ? -1 : hexv(s[1]); if (l < 0) return false; out[n++] = (char)(h << 4 | l); }
  out[n] = 0; return true;
}
static bool sumOk(char* s) {                 // checks and cuts off "*hh"
  char* star = strrchr(s, '*'); if (!star || strlen(star) != 3) return false;
  uint8_t c = 0; for (const char* p = s + 1; p < star; p++) c ^= (uint8_t)*p;
  int h = hexv(star[1]), l = hexv(star[2]); if (h < 0 || l < 0 || c != (h << 4 | l)) return false;
  *star = 0; return true;
}
static void handle(char* s) {
  if (s[0] != '@') return;                   // the cap's boot text and other protocols: not ours
  if (!sumOk(s)) { bad++; return; }
  lines++; lastLine = millis();
  char* f[16]; int n = 0; f[n++] = s + 1;
  for (char* p = s; *p && n < 16; p++) if (*p == ',') { *p = 0; f[n++] = p + 1; }
  switch (f[0][0]) {
    case 'H':                                // 1,id,fw,rev,flash,psram,board,abilities,country,plan,state
      if (n < 12 || strcmp(f[1], "1")) break;
      macOf(f[2], mac, false); snprintf(fw, sizeof fw, "%s", f[3]); hasBle = strstr(f[8], "+ble") != nullptr;
      if (!present) { present = true; Serial.printf("[scout] cap found: %s fw %s, %s\n", f[7], fw, f[8]); uiDirty = true; }
      if (!strcmp(f[11], "idle") && run != P_IDLE && millis() - askedAt > 1000) run = P_IDLE;   // it restarted, or timed out: ask again
      break;
    case 'A':                                // seq,command,ok|err,detail
      if (n < 4) break;
      if (!strcmp(f[2], "START") && !strcmp(f[3], "ok")) run = asked;
      else if (!strcmp(f[2], "STOP") && !strcmp(f[3], "ok") && asked == P_IDLE) run = P_IDLE;
      else if (!strcmp(f[3], "err")) Serial.printf("[scout] cap refused %s: %s\n", f[2], n > 4 ? f[4] : "");
      break;
    case 'S':                                // seq,uptime,sweeps,last sweep ms,networks,devices,dropped,plan,heap,state
      if (n < 11) break;
      sweeps = strtoul(f[3], nullptr, 10); sweepMs = strtoul(f[4], nullptr, 10); capDropped = strtoul(f[7], nullptr, 10);
      break;
    case 'W': {                              // seq,age,bssid,rssi,ch,MHz,auth,pairwise,group,flags,ssid
      if (n < 12) break;
      uint8_t b[6]; char ss[33]; if (!macOf(f[3], b, true) || !nameOf(f[11], ss, sizeof ss)) { bad++; break; }
      nets++; int rssi = atoi(f[4]); uint32_t age = strtoul(f[2], nullptr, 10), fl = strtoul(f[10], nullptr, 16);
      if (node::want) {                      // the cap says how old it is, give or take half its sweep: not exact
        node::net(b, (const uint8_t*)ss, strlen(ss), atoi(f[7]), atoi(f[8]), atoi(f[9]), fl & 0x1ff, atoi(f[5]), rssi, millis() - age, millis() - age, false);
        if (pclink::on && ss[0] && !isIgnoredSSID(ss)) netMatch(b, ss, (int8_t)rssi);
        break; }
      wd::captureNet(b, ss, (uint8_t)atoi(f[7]), (uint8_t)atoi(f[5]), (int8_t)rssi, millis() - age, fl & 2);
      if (ss[0] && !isIgnoredSSID(ss)) netMatch(b, ss, (int8_t)rssi);
      break; }
    case 'B': {                              // seq,age,address,random,rssi,flags,maker,name
      if (n < 9) break;
      uint8_t b[6]; char nm[65]; if (!macOf(f[3], b, true) || !nameOf(f[8], nm, sizeof nm)) { bad++; break; }
      bles++; uint8_t le[6]; for (int i = 0; i < 6; i++) le[i] = b[5 - i];
      wd::captureBle(le, nm, (int8_t)atoi(f[5]), f[7][0] ? (int)strtol(f[7], nullptr, 16) : -1, millis() - strtoul(f[2], nullptr, 10));
      break; }
    case 'L': if (n > 2) Serial.printf("[scout] cap says: %s\n", f[2]); break;
  }
}

// The channels and the country's rules: the Americas as US, elsewhere as Germany (the narrower set).
static void apply(Plan p, bool us) {
  char b[64]; asked = p; askedUs = us; askedAt = millis();
  send("#STOP"); if (p == P_IDLE) return;
  if (p == P_HOST) {                         // ours has Bluetooth and 2.4 GHz: the cap keeps to 5
    const node::Plan& h = node::plan; askedVer = h.ver;
    snprintf(b, sizeof b, "#PLAN,%lu,%s,1,%lx,%u,%u,%u,0", (unsigned long)++planVer, h.cc, (unsigned long)h.g5, h.amin, h.amax, h.pas);
    send(b); send("#START"); return; }
  snprintf(b, sizeof b, "#PLAN,%lu,%s,0,0,30,80,110,%d", (unsigned long)++planVer, us ? "US" : "DE", hasBle ? 1 : 0);   // 0,0 = every allowed channel of both bands
  send(b); send("#START");
}
static void tick() {
  node::hasCap5 = present;
  if (!open) return;
  // Queue nearly full: leave the lines in the UART buffer until the card has caught up.
  while (Serial2.available() && (!wd::on || wd::queued() < wd::WN - 8)) {
    char c = Serial2.read(); if (c == '\r') continue;
    if (c == '\n') { line[len] = 0; if (len && !over) handle(line); else if (over) bad++; len = 0; over = false; }
    else if (len < (int)sizeof(line) - 1) line[len++] = c; else over = true;
  }
  uint32_t now = millis();
  if (!present) {                            // it may still be starting. Some other cap with a GPS: give the pins back
    if (now - openAt > 45000) { close(); return; }
    if (now - lastSend > 2000) send("#HELLO");
    return;
  }
  if (now - lastLine > 25000) { Serial.println("[scout] cap stopped answering"); present = false; run = P_IDLE; openAt = now; uiDirty = true; return; }
  if (gps::S.hasPos) regionUs = gps::S.lon > -170 && gps::S.lon < -30;
  // Wait for the first position (nothing could be saved, and the region is not known), then keep going through gaps.
  if (node::want) want = node::plan.g5 & 1 ? P_IDLE : P_HOST;
  else want = !wd::on || !gps::S.hasPos ? P_IDLE : P_FULL;
  bool same = want == run && (want == P_IDLE || (want == P_HOST ? askedVer == node::plan.ver : regionUs == askedUs));
  if (!same && (want != asked || (want == P_HOST ? askedVer != node::plan.ver : regionUs != askedUs) || now - askedAt > 2000)) apply(want, regionUs);
  if (now - lastSend > 8000) send("#HELLO"); // the cap leaves the session after 30 quiet seconds
}

}  // namespace scout
// Something here may be sending probe requests: FUD's own scans (Silent OFF), the cap's, or a host's plan.
static bool txOn() { return !silentMode || scout::run != scout::P_IDLE || node::running; }
