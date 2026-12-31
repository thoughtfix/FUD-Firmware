// Companion mode (node.h), the part that drives the radios. Runs in the scan task.
// Bluetooth nonstop next to Wi-Fi, one channel at a time so that each network's time is known to about
// a tenth of a second. FUD's own matching runs only for a computer that also follows the PC link.
#pragma once

class NodeScanCb: public NimBLEScanCallbacks { void onResult(const NimBLEAdvertisedDevice* d) override {
  std::string m=d->getManufacturerData(); int mf=m.size()>=2?((uint8_t)m[0]|((uint8_t)m[1]<<8)):-1;
  node::dev(d->getAddress().getBase()->val,d->getAddressType()!=0,d->getName().c_str(),d->getRSSI(),(d->isConnectable()?1:0)|(d->isScannable()?2:0),mf,millis());
  if(pclink::on) classifyBle(d); } };
static NodeScanCb nodeScanCb;
// One channel's networks, told a moment later. A host widens our times for clock drift, so a network
// told the instant it was heard would seem to come from the future, and is refused.
static const uint32_t NODE_HOLD_MS=150;
struct NodeHeld { uint8_t mac[6], ssid[32], sl, auth, pair, grp, ch; uint16_t fl; int8_t rssi; };
static void nodeTell(NodeHeld* h,int& n,uint32_t a,uint32_t z){
  if(!n) return;
  while(millis()-z<NODE_HOLD_MS) vTaskDelay(pdMS_TO_TICKS(5));
  for(int i=0;i<n;i++) node::net(h[i].mac,h[i].ssid,h[i].sl,h[i].auth,h[i].pair,h[i].grp,h[i].fl,h[i].ch,h[i].rssi,a,z,true);
  n=0;
}
static void nodeRun(NimBLEScan* s){
  RadioLock L(portMAX_DELAY); if(!node::want) return;
  activeRadio='C'; wifiUp();
  node::seen=(node::Seen*)calloc(node::SN,sizeof(node::Seen));
  if(!node::seen){ Serial.println("[node] no memory"); node::stop("no memory"); WiFi.mode(WIFI_OFF); return; }
  s->setScanCallbacks(&nodeScanCb,false); s->setMaxResults(0);
  static NodeHeld held[32]; int heldN=0; uint32_t ha=0, hz=0;
  node::running=true; hostWaits=false; uint32_t bleAt=0, sdAt=millis(); char cc[3]="";
  while(node::want){
    node::Plan p=node::plan; uint32_t t=millis(); int did=0;
    if(strcmp(cc,p.cc)){ strcpy(cc,p.cc); esp_wifi_set_country_code(cc,false); }
    if(!p.ble && s->isScanning()) s->stop();
    for(int ch=1; ch<=13 && node::want && p.ver==node::plan.ver; ch++){
      if(p.ble && (!s->isScanning() || millis()-bleAt>6000)){ s->stop(); s->start(0,false,true); bleAt=millis(); }   // each device once per scan: start over often
      if((p.g2&1) || !(p.g2>>ch&1)) continue;
      const bool passive=ch>=12; did++;                       // as the protocol has it: 12 and 13 are only listened to
      WiFi.setScanActiveMinTime(p.amin);
      uint32_t a=millis(); int n=WiFi.scanNetworks(false,true,passive,passive?p.pas:p.amax,ch); uint32_t z=millis();
      nodeTell(held,heldN,ha,hz); ha=a; hz=z;                 // the channel before this one
      for(int i=0;i<n&&heldN<32;i++){ const wifi_ap_record_t* r=(const wifi_ap_record_t*)WiFi.getScanInfoByIndex(i); if(!r) continue;
        int sl=strnlen((const char*)r->ssid,32);
        NodeHeld& h=held[heldN++]; memcpy(h.mac,r->bssid,6); memcpy(h.ssid,r->ssid,32); h.sl=sl; h.auth=r->authmode; h.pair=r->pairwise_cipher; h.grp=r->group_cipher;
        h.fl=(r->wps?2:0)|(r->phy_11b?4:0)|(r->phy_11g?8:0)|(r->phy_11n?16:0); h.ch=r->primary; h.rssi=r->rssi;
        if(pclink::on && sl){ char ss[33]; memcpy(ss,r->ssid,32); ss[32]=0; if(!isIgnoredSSID(ss)) netMatch(r->bssid,ss,r->rssi); } }
      WiFi.scanDelete();
    }
    nodeTell(held,heldN,ha,hz);
    if(did){ node::sweepMs=millis()-t; node::sweeps=node::sweeps+1; } else vTaskDelay(pdMS_TO_TICKS(100));
    if(sdlog::pending() && millis()-sdAt>30000){               // the card needs the room Wi-Fi takes, as in ALL
      sdAt=millis(); WiFi.mode(WIFI_OFF); { SpiLock S(portMAX_DELAY); sdlog::service(); } wifiUp(); cc[0]=0; }
  }
  node::running=false; s->stop(); s->setScanCallbacks(nullptr); s->setMaxResults(0xFF);
  xSemaphoreTake(node::seenLock,portMAX_DELAY); free(node::seen); node::seen=nullptr; xSemaphoreGive(node::seenLock);
  WiFi.setScanActiveMinTime(100); esp_wifi_set_country_code("01",true);   // as they were
  WiFi.mode(WIFI_OFF); activeRadio='-';
}
