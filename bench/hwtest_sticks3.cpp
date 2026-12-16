// StickS3 + Pingequa RF pack (SD slot) + Grove GPS bring-up probe (env sticks3-hwtest).
// Diagnostic only, not FUD. Built alone: the env's build_src_filter leaves main.cpp out.
//
// Read only. CC1101: SRES and status reads. nRF24: register reads. SD: mount and list, or a raw
// read of sector 0 to name the format when FAT will not mount; nothing is written to the card.
// GPS: listen only on the Grove pins, nothing is sent to the module.
// Pins follow Bruce's StickS3 map: bus 5/4/6, SD CS 7, CC1101 CS 2, nRF24 CSN 8, Grove 9/10.
// Serial: report (rerun everything), gpsraw (echo NMEA for 5 s), ext0 / ext1 (Grove 5V off/on).
#ifdef FUD_HWTEST_STICKS3
#include <M5Unified.h>
#include <SPI.h>
#include <SD.h>
#include "sd_diskio.h"

static const int P_SCK = 5, P_MISO = 4, P_MOSI = 6;
static const int P_CC_CS = 2, P_NRF_CSN = 8, P_NRF_CE = 1;
static const int SD_CS_CANDIDATES[] = {7, 43, 44};
static const int GROVE[] = {9, 10};
static const uint32_t BAUDS[] = {9600, 115200, 38400, 57600, 4800};

SPIClass bus(FSPI);

static void allHigh() {
  for (int p : {P_CC_CS, P_NRF_CSN}) { pinMode(p, OUTPUT); digitalWrite(p, HIGH); }
  for (int p : SD_CS_CANDIDATES) { pinMode(p, OUTPUT); digitalWrite(p, HIGH); }
  pinMode(P_NRF_CE, OUTPUT); digitalWrite(P_NRF_CE, LOW);
}

static void ccProbe() {
  bus.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  auto sel = [] { digitalWrite(P_CC_CS, LOW); uint32_t t = micros(); while (digitalRead(P_MISO) && micros() - t < 5000) {} };
  digitalWrite(P_CC_CS, HIGH); delayMicroseconds(30); digitalWrite(P_CC_CS, LOW); delayMicroseconds(30); digitalWrite(P_CC_CS, HIGH); delayMicroseconds(45);
  sel(); bus.transfer(0x30); digitalWrite(P_CC_CS, HIGH); delay(2);   // SRES
  sel(); bus.transfer(0xF0); uint8_t part = bus.transfer(0); digitalWrite(P_CC_CS, HIGH);
  sel(); bus.transfer(0xF1); uint8_t ver = bus.transfer(0); digitalWrite(P_CC_CS, HIGH);
  bus.endTransaction();
  Serial.printf("[cc1101] PARTNUM=0x%02X VERSION=0x%02X -> %s\n", part, ver, (ver == 0x14 || ver == 0x04) ? "OK" : "NOT FOUND");
}

static void nrfProbe() {
  bus.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  auto rd = [](uint8_t r) { digitalWrite(P_NRF_CSN, LOW); bus.transfer(r & 0x1F); uint8_t v = bus.transfer(0xFF); digitalWrite(P_NRF_CSN, HIGH); return v; };
  uint8_t cfg = rd(0x00), aw = rd(0x03), rfch = rd(0x05);
  bus.endTransaction();
  Serial.printf("[nrf24] CONFIG=0x%02X SETUP_AW=0x%02X RF_CH=0x%02X -> %s\n", cfg, aw, rfch, (aw >= 1 && aw <= 3 && cfg != 0xFF) ? "OK" : "NOT FOUND");
}

static const char* partType(uint8_t t) {
  switch (t) { case 0x0B: case 0x0C: return "FAT32"; case 0x06: case 0x0E: case 0x04: return "FAT16";
    case 0x07: return "exFAT/NTFS"; case 0xEE: return "GPT"; case 0x83: return "Linux"; case 0: return "empty"; default: return "other"; }
}

static void sdRaw(int cs) {
  uint8_t pd = sdcard_init(cs, &bus, 4000000);
  if (pd == 0xFF) { Serial.println("[sd] raw: init failed"); return; }
  static uint8_t b[512];
  if (!sd_read_raw(pd, b, 0)) { Serial.println("[sd] raw: no card answered (sector 0 read failed)"); sdcard_uninit(pd); return; }
  Serial.printf("[sd] raw: card answered, %u sectors (%.1f GB), sig=%02X%02X\n", sdcard_num_sectors(pd),
                sdcard_num_sectors(pd) / 2097152.0, b[510], b[511]);
  if (!memcmp(b + 3, "EXFAT   ", 8)) Serial.println("[sd] raw: sector 0 is an exFAT boot sector (no partition table)");
  else if (!memcmp(b + 82, "FAT32   ", 8)) Serial.println("[sd] raw: sector 0 is a FAT32 boot sector (no partition table)");
  else for (int i = 0; i < 4; i++) {
    const uint8_t* e = b + 446 + i * 16; if (!e[4]) continue;
    uint32_t lba = e[8] | e[9] << 8 | e[10] << 16 | (uint32_t)e[11] << 24, n = e[12] | e[13] << 8 | e[14] << 16 | (uint32_t)e[15] << 24;
    Serial.printf("[sd] raw: partition %d type 0x%02X (%s) start %u size %.1f GB\n", i + 1, e[4], partType(e[4]), lba, n / 2097152.0);
    if (e[4] == 0x07 && sd_read_raw(pd, b, lba)) { Serial.printf("[sd] raw: partition %d boot sector OEM \"%.8s\"\n", i + 1, b + 3); break; }
  }
  sdcard_uninit(pd);
}

static void sdProbe() {
  for (int cs : SD_CS_CANDIDATES) {
    allHigh();
    bool ok = SD.begin(cs, bus, 20000000, "/sd", 2);
    if (!ok) { SD.end(); ok = SD.begin(cs, bus, 4000000, "/sd", 2); }
    if (ok) {
      static const char* T[] = {"NONE", "MMC", "SD", "SDHC", "UNKNOWN"};
      Serial.printf("[sd] CS=%d MOUNTED type=%s size=%.1f GB total=%.1f GB used=%.1f MB\n", cs, T[SD.cardType() > 4 ? 4 : SD.cardType()],
                    SD.cardSize() / 1e9, SD.totalBytes() / 1e9, SD.usedBytes() / 1e6);
      File r = SD.open("/"); int n = 0;
      for (File e = r.openNextFile(); e && n < 30; e = r.openNextFile(), n++) Serial.printf("[sd]   %s%s  %u\n", e.name(), e.isDirectory() ? "/" : "", (unsigned)e.size());
      Serial.printf("[sd] %d root entries listed\n", n);
      SD.end(); allHigh(); return;
    }
    SD.end(); allHigh();
    Serial.printf("[sd] CS=%d: FAT mount failed, trying a raw read\n", cs);
    sdRaw(cs); allHigh();
  }
}

static void gpsProbe() {
  Serial.printf("[gps] Grove 5V ext output = %d\n", M5.Power.getExtOutput());
  for (int pin : GROVE) for (uint32_t baud : BAUDS) {
    Serial1.end(); Serial1.begin(baud, SERIAL_8N1, pin, -1);
    uint32_t t = millis(), bytes = 0, dollars = 0; char buf[90] = ""; int bl = 0; bool got = false;
    while (millis() - t < 2200) while (Serial1.available()) {
      char c = Serial1.read(); bytes++; if (c == '$') { dollars++; bl = 0; }
      if (bl < 88 && c != '\r' && c != '\n') buf[bl++] = c; else if (c == '\n' && bl > 6 && buf[0] == '$' && !got) { buf[bl] = 0; got = true; }
    }
    Serial.printf("[gps] RX=G%d @%u: %u bytes, %u '$'%s%s\n", pin, baud, bytes, dollars, got ? "  e.g. " : "", got ? buf : "");
    if (dollars >= 3) { Serial.printf("[gps] FOUND NMEA on G%d at %u baud\n", pin, baud); return; }
  }
  Serial1.end(); Serial.println("[gps] no NMEA found on G9/G10");
}

static void gpsRaw() {
  uint32_t t = millis();
  while (millis() - t < 5000) while (Serial1.available()) Serial.write(Serial1.read());
  Serial.println();
}

static void report() {
  Serial.println("\n[hwtest] ===== StickS3 + RF pack probe =====");
  Serial.printf("[hwtest] board=%d psram=%u bat=%dmV\n", (int)M5.getBoard(), ESP.getPsramSize(), M5.Power.getBatteryVoltage());
  allHigh();
  ccProbe(); nrfProbe(); sdProbe();
  ccProbe(); nrfProbe();   // radios still answer after the card has been on the bus
  gpsProbe();
  Serial.println("[hwtest] ===== done =====");
}

void setup() {
  auto cfg = M5.config(); cfg.output_power = true; M5.begin(cfg);
  Serial.begin(115200);
  M5.Power.setExtOutput(true);   // Grove 5V for the GPS
  M5.Display.setRotation(1); M5.Display.fillScreen(TFT_BLACK); M5.Display.setTextSize(2);
  M5.Display.drawString("hwtest: see serial", 4, 4);
  allHigh(); bus.begin(P_SCK, P_MISO, P_MOSI);
  delay(1500);
  report();
}

void loop() {
  M5.update();
  static String cmd;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') { cmd += c; continue; }
    cmd.trim();
    if (cmd == "report") report();
    else if (cmd == "gpsraw") gpsRaw();
    else if (cmd == "ext0" || cmd == "ext1") { M5.Power.setExtOutput(cmd == "ext1"); Serial.printf("[hwtest] ext=%d\n", M5.Power.getExtOutput()); }
    else if (cmd.length()) Serial.println("[hwtest] commands: report, gpsraw, ext0, ext1");
    cmd = "";
  }
  delay(10);
}
#endif
