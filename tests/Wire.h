#pragma once
#include "Arduino.h"
#include <vector>

struct FakeWire {
  bool startFails = false, running = false, pending = false;
  int starts = 0, ends = 0, dataBytes = 0, cutAfter = 0;
  int transfers = 0, busBytes = 0, tiltReads = 0;
  bool panelOn = false, gyroOn = false, motionAsleep = false;
  int gyroReads=0;
  int panelCommands = 0, contrast = -1;
  size_t capacity = 128;
  uint8_t ram[2048] = {};
  uint8_t oled = 0x3c, mpu = 0x68, id = 0x68, target = 0;
  std::vector<uint8_t> tx, rx;
  int16_t ax = 4096, ay = -8192;

  void tilt(float x, float y) {
    assert(x >= -1 && x <= 1 && y >= -1 && y <= 1);
    ax = int16_t(-y * 16384);
    ay = int16_t(-x * 16384);
  }

  size_t setBufferSize(size_t n) {
    assert(!running);
    return capacity = n;
  }
  bool begin(int sda, int scl, uint32_t hz) {
    assert(!running && board.isolated && !board.holds && digitalRead(D1) == slideOn);
    assert(sda == D4 && scl == D5 && hz == 400000);
    ++starts;
    board.isolated = false;
    running = true;  // Even a partial start must be cleaned up.
    return !startFails;
  }
  void setTimeOut(int ms) { assert(ms > 0 && ms <= 20); }
  bool end() {
    assert(running && !pending && !board.isolated);
    ++ends;
    running = false;
    return true;
  }
  void beginTransmission(uint8_t addr) {
    assert(running && !pending && digitalRead(D1) == slideOn);
    tx.clear();
    target = addr;
  }
  size_t write(uint8_t b) { tx.push_back(b); return 1; }
  size_t write(const uint8_t* data, size_t n) {
    tx.insert(tx.end(), data, data + n);
    return n;
  }
  uint8_t endTransmission(bool stop = true) {
    assert(tx.size() <= capacity);
    if (target != oled && target != mpu) return 2;
    pending = !stop;
    if (target==mpu && tx.size()==2 && tx[0]==0x6b) {
      assert(tx[1]==0x08 || tx[1]==0x48);
      motionAsleep=tx[1]==0x48;
    }
    if (target==mpu && tx.size()==2 && tx[0]==0x6c) {
      assert(tx[1]==0 || tx[1]==7);
      gyroOn=tx[1]==0;
    }
    if (target == oled && !tx.empty()) {
      ++transfers;
      busBytes += 1 + int(tx.size());  // Include the I2C slave address.
      if (tx[0] == 0x00) {
        assert(tx.size() >= 2);
        if (tx[1]==0x81) { assert(tx.size()==3); contrast=tx[2]; }
        if (tx[1] == 0xAE || tx[1] == 0xAF) {
          panelOn = tx[1] == 0xAF;
          ++panelCommands;
        }
        return 0;
      }
      assert(tx.size() >= 8 && tx[0] == 0x80 && tx[2] == 0x80 && tx[4] == 0x80);
      assert((tx[1] & 0xf0) == 0xb0 && tx[3] < 16 && (tx[5] & 0xf8) == 0x10);
      assert(tx[6] == 0x40);
      const int page = tx[1] & 15;
      int column = tx[3] + (tx[5] & 7) * 16;
      size_t offset = 7;
      assert(column + tx.size() - offset <= 128);
      dataBytes += int(tx.size() - offset);
      if (cutAfter && --cutAfter == 0) {
        board.slide(slideOff);  // The rail vanishes inside this transfer.
        return 2;
      }
      while (offset < tx.size()) ram[128 * page + column++] = tx[offset++];
    }
    return 0;
  }
  size_t requestFrom(uint8_t addr, size_t length, bool stop) {
    assert(pending && stop && addr == mpu && tx.size() == 1);
    pending = false;
    if (tx[0] == 0x75) rx = {id};
    else if (tx[0]==0x43) {
      assert(gyroOn);
      ++gyroReads;
      rx={0,131, 0xfe,0xfa, 0x33,0x2c};  // +1, -2, +100 degrees/s
    } else {
      assert(tx[0] == 0x3b && !motionAsleep);
      ++tiltReads;
      rx = {uint8_t(uint16_t(ax)>>8), uint8_t(ax),
            uint8_t(uint16_t(ay)>>8), uint8_t(ay), 0x35, 0};
    }
    assert(length == rx.size());
    return rx.size();
  }
  int read() {
    assert(!rx.empty());
    int b = rx.front();
    rx.erase(rx.begin());
    return b;
  }
};
inline FakeWire Wire;
