// Battery test log (boards with an SD slot): Settings > Bat Test. While it is on, one CSV row a
// minute goes to /fud/battest.csv, plus a row the moment USB is pulled or plugged back in. Leave it
// on and run the battery flat: the last row is the runtime, to the minute. The idea and the
// elapsed-since-unplug clock follow FUD-X3's Battery Test (thoughtfix, GPL-3.0).
//
// The StickS3's PMIC (M5PM1) reports battery mV, % and VBUS but not current, so each row also says
// what was drawing power at the time (screen, mode, radio, wardrive, GPS, Grove 5V), and
// bench/tools/battest.py splits the drain by state. It runs in the background in any mode, so a
// run measures real use: leave it on Home, or go wardriving.
//
// elapsed_s counts from the unplug (or from boot, if it booted on battery); on USB it reads 0.
// tick() samples on the UI side and only queues lines; service() writes them from the scan task,
// between radio phases, like the detection log. While a radio toy is open nothing is written and
// rows wait in the queue (16 minutes' worth).
// Included from main.cpp after sdlog.h, gps.h and wardrive.h.
#pragma once

namespace bt {

static const char* PATH = "/fud/battest.csv";
static const char* HEADER = "time,run,elapsed_s,usb,vbus_mv,pct,mv,screen,mode,radio,wardrive,gps_fix,sats,ext5v,heap_kb,dets";
static const char* MODE_N[] = {"idle","status","zoom","list","item","attack","waterfall","settings",
                               "toys","ssid","traffic","tvbg","finder","gps","help","wardrive"};
static const int QN = 16, QW = 128;
static const uint32_t ROW_MS = 60000, POLL_MS = 2000;
static const int USB_MV = 4000;                  // VBUS above this = on USB power

static bool on = false;
static char ring[QN][QW]; static volatile int qHead = 0, qTail = 0;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static uint32_t lastRow = 0, lastPoll = 0, unplugMs = 0, rows = 0, dropped = 0;
static int8_t usbWas = -1;                       // -1 = not sampled yet
static int vbus = 0, pct = -1, mv = 0;

static int queued() { return (qHead - qTail + QN) % QN; }
static bool usb() { return vbus > USB_MV; }
static uint32_t elapsedS() { return (!on || usb()) ? 0 : (millis() - unplugMs) / 1000; }
static void setOn(bool v) { on = v && sdlog::avail; prefs.putBool("battest", on); lastRow = 0; usbWas = -1; }
static void begin() { on = sdlog::avail && prefs.getBool("battest", false); }

static void sample() { vbus = M5.Power.getVBUSVoltage(); pct = M5.Power.getBatteryLevel(); mv = M5.Power.getBatteryVoltage(); }

static void queueRow() {
  int nd = 0; for (auto& d : dets) if (d.used && !d.ignored) nd++;
  char ts[24]; clk::stamp(ts, sizeof(ts));
  char line[QW];
  snprintf(line, sizeof(line), "%s,%u,%lu,%d,%d,%d,%d,%d,%s,%c,%d,%d,%d,%d,%u,%d",
           ts, sdlog::bootNo, (unsigned long)elapsedS(), usb() ? 1 : 0, vbus, pct, mv, displayOn ? 1 : 0,
           (unsigned)mode < sizeof(MODE_N) / sizeof(MODE_N[0]) ? MODE_N[mode] : "?", activeRadio == '-' ? '_' : activeRadio,
           wd::on ? 1 : 0, gps::fixed() ? 1 : 0, gps::S.sats < 0 ? 0 : gps::S.sats, M5.Power.getExtOutput() ? 1 : 0,
           (unsigned)(ESP.getFreeHeap() / 1024), nd);
  portENTER_CRITICAL(&mux);
  int nx = (qHead + 1) % QN;
  if (nx == qTail) dropped++;                    // full (a long toy session): drop rather than block
  else { memcpy(ring[qHead], line, QW); qHead = nx; }
  portEXIT_CRITICAL(&mux);
  rows++;
}

// UI side (loop): sample every 2 s, queue a row each minute and on every USB change.
static void tick() {
  if (!on) return;
  uint32_t now = millis();
  if (lastPoll && now - lastPoll < POLL_MS) return;
  lastPoll = now; sample();
  int8_t u = usb() ? 1 : 0;
  bool changed = (usbWas >= 0 && u != usbWas);
  if (usbWas < 0 && !u) unplugMs = 0;            // booted on battery: the clock runs from boot
  if (changed && !u) unplugMs = now;             // just unplugged: start the clock
  usbWas = u;
  if (changed || !lastRow || now - lastRow >= ROW_MS) { lastRow = now; queueRow(); }
}

// Scan task, between radio phases, next to sdlog::service().
static void service() {
  if (!on || !queued()) return;
  if (!sdlog::cardOk && millis() - sdlog::lastTry < 30000) return;
  if (!sdlog::mount()) return;
  File f = SD.open(PATH, FILE_APPEND);
  if (f) {
    if (f.size() == 0) f.println(HEADER);
    while (queued()) {
      if (!f.println(ring[qTail])) break;
      portENTER_CRITICAL(&mux); qTail = (qTail + 1) % QN; portEXIT_CRITICAL(&mux);
    }
    f.close();
  } else Serial.println("[battest] write failed, will retry");
  sdlog::unmount();
}

}  // namespace bt
