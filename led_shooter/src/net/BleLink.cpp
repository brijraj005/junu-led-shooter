// LED Shooter by Junu, https://junu.store (Instagram: @junu.store)
// Required Notice: Copyright 2026 Junu (https://junu.store) and contributors
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "BleLink.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include "host/ble_att.h"
#include "host/ble_gatt.h"
#include "host/ble_hs_mbuf.h"

namespace {
BleLink *self = nullptr;

class ServerCb : public BLEServerCallbacks {
  void onConnect(BLEServer *, ble_gap_conn_desc *desc) override { self->onConnect(desc->conn_handle); }
  void onDisconnect(BLEServer *, ble_gap_conn_desc *desc) override { self->onDisconnect(desc->conn_handle); }
};

class RxCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c, ble_gap_conn_desc *desc) override {
    String v = c->getValue();
    self->onWrite(desc->conn_handle, reinterpret_cast<const uint8_t *>(v.c_str()), v.length());
  }
};

class TxCb : public BLECharacteristicCallbacks {
  void onSubscribe(BLECharacteristic *, ble_gap_conn_desc *desc, uint16_t subValue) override {
    self->onSubscribe(desc->conn_handle, subValue & 1);
  }
};

ServerCb serverCb;
RxCb rxCb;
TxCb txCb;

constexpr size_t OUT_MAX = 6144;  // a phone that stops reading can't eat the heap
constexpr int CHUNKS_PER_LOOP = 4;
}  // namespace

void BleLink::begin(const char *name, Input &in) {
  self = this;
  in_ = &in;
  BLEDevice::init(name);
  BLEDevice::setMTU(247);  // fits a whole state message in one notification
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(&serverCb);
  server->advertiseOnDisconnect(true);

  BLEService *svc = server->createService(PA_BLE_SERVICE);
  BLECharacteristic *rx =
      svc->createCharacteristic(PA_BLE_RX, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(&rxCb);
  BLECharacteristic *tx = svc->createCharacteristic(PA_BLE_TX, BLECharacteristic::PROPERTY_NOTIFY);
  tx->setCallbacks(&txCb);
  tx_ = tx;
  svc->start();

  // The 128-bit UUID fills most of the 31-byte advert, so the name goes in the scan response.
  BLEAdvertising *adv = BLEDevice::getAdvertising();
  BLEAdvertisementData ad, sr;
  ad.setFlags(0x06);  // general discoverable, BR/EDR not supported
  ad.setCompleteServices(BLEUUID(PA_BLE_SERVICE));
  sr.setName(name);
  adv->setAdvertisementData(ad);
  adv->setScanResponseData(sr);
  BLEDevice::startAdvertising();
  Serial.printf("[ble] advertising as \"%s\"\n", name);
}

BleLink::Slot *BleLink::find(uint16_t handle) {
  for (Slot &s : slots_)
    if (s.used && s.handle == handle) return &s;
  return nullptr;
}

int BleLink::count() const {
  int n = 0;
  for (const Slot &s : slots_) n += s.used;
  return n;
}

void BleLink::onConnect(uint16_t handle) {
  uint32_t id = 0;
  portENTER_CRITICAL(&mux_);
  for (Slot &s : slots_)
    if (!s.used) {
      id = BLE_ID_BIT | nextId_++;
      s.handle = handle;
      s.id = id;
      s.subscribed = false;
      s.inLen = 0;
      s.used = true;
      break;
    }
  portEXIT_CRITICAL(&mux_);
  if (id) in_->pushConnect(id, true);
  // NimBLE stops advertising on a connection; keep a seat open for another phone.
  if (count() < MAX_CONN) BLEDevice::startAdvertising();
}

void BleLink::onDisconnect(uint16_t handle) {
  uint32_t id = 0;
  portENTER_CRITICAL(&mux_);
  if (Slot *s = find(handle)) {
    id = s->id;
    s->used = false;
    s->subscribed = false;
  }
  portEXIT_CRITICAL(&mux_);
  if (id) in_->pushConnect(id, false);
}

void BleLink::onSubscribe(uint16_t handle, bool on) {
  if (Slot *s = find(handle)) s->subscribed = on;
}

void BleLink::onWrite(uint16_t handle, const uint8_t *data, size_t len) {
  Slot *s = find(handle);
  if (!s) return;
  s->subscribed = true;  // a phone only writes once it's listening
  for (size_t i = 0; i < len; i++) {
    char c = char(data[i]);
    if (c == '\n' || c == '\r') {
      if (s->inLen) in_->pushLine(s->in, s->inLen, s->id);
      s->inLen = 0;
    } else if (s->inLen + 1 < sizeof s->in) {
      s->in[s->inLen++] = c;
    }
  }
}

void BleLink::queue(Slot &s, const char *text) {
  if (s.outId != s.id) {  // a new connection reused this slot: drop the old backlog
    s.outId = s.id;
    s.out.clear();
  }
  size_t n = strlen(text);
  if (s.out.size() + n + 1 > OUT_MAX) s.out.clear();  // too far behind: start over from fresh state
  s.out.append(text, n);
  s.out.push_back('\n');
}

void BleLink::sendTo(uint32_t id, const char *text) {
  for (Slot &s : slots_)
    if (s.used && s.id == id) queue(s, text);
}

void BleLink::sendAll(const char *text) {
  for (Slot &s : slots_)
    if (s.used) queue(s, text);
}

void BleLink::loop() {
  if (!txHandle_ && tx_) txHandle_ = static_cast<BLECharacteristic *>(tx_)->getHandle();
  for (Slot &s : slots_) {
    if (!s.used) {
      if (!s.out.empty()) s.out.clear();
      continue;
    }
    if (s.outId != s.id) {
      s.outId = s.id;
      s.out.clear();
    }
    if (!s.subscribed || !txHandle_) continue;  // keep it until the phone listens
    uint16_t handle = s.handle;
    size_t mtu = ble_att_mtu(handle);
    size_t chunk = mtu > 3 ? mtu - 3 : 20;
    size_t off = 0;
    for (int i = 0; i < CHUNKS_PER_LOOP && off < s.out.size(); i++) {
      size_t n = std::min(chunk, s.out.size() - off);
      os_mbuf *om = ble_hs_mbuf_from_flat(s.out.data() + off, n);
      if (!om) break;  // out of buffers: try again next loop
      if (ble_gatts_notify_custom(handle, txHandle_, om) != 0) break;  // the mbuf is consumed either way
      off += n;
    }
    if (off) s.out.erase(0, off);
  }
}
