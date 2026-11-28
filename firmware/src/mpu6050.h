#pragma once
#include <Wire.h>
#include <math.h>

struct ImuSample { float ax, ay, az, gx, gy, gz; };

class Mpu6050 {
 public:
  bool begin(int sda, int scl) {
    Wire.begin(sda, scl, 400000);
    Wire.setTimeOut(5);
    delay(100);
    uint8_t id = 0;
    if (!readRegs(0x75, &id, 1) || id != 0x68) return false;
    if (!writeReg(0x6B, 0x01)) return false;  // uyandır, jiroskop saati
    delay(50);
    return writeReg(0x1A, 0x03)      // ~44 Hz alçak geçiren filtre
        && writeReg(0x1B, 0x08)      // jiroskop ±500 derece/s
        && writeReg(0x1C, 0x08);     // ivme ±4 g
  }

  bool read(ImuSample &s) {
    uint8_t b[14];
    if (!readRegs(0x3B, b, 14)) return false;
    auto w = [&](int i) { return (int16_t)((b[i] << 8) | b[i + 1]); };
    s.ax = w(0) / 8192.0f;
    s.ay = w(2) / 8192.0f;
    s.az = w(4) / 8192.0f;
    s.gx = w(8) / 65.5f - bias_[0];
    s.gy = w(10) / 65.5f - bias_[1];
    s.gz = w(12) / 65.5f - bias_[2];
    return true;
  }

  // Drone hareketsiz dururken çağır. Hareket algılanırsa false döner.
  bool calibrateGyro() {
    const int n = 500;
    float sum[3] = {0, 0, 0}, lo[3] = {1e6f, 1e6f, 1e6f}, hi[3] = {-1e6f, -1e6f, -1e6f};
    bias_[0] = bias_[1] = bias_[2] = 0;
    for (int i = 0; i < n; i++) {
      ImuSample s;
      if (!read(s)) return false;
      float g[3] = {s.gx, s.gy, s.gz};
      for (int k = 0; k < 3; k++) {
        sum[k] += g[k];
        lo[k] = fminf(lo[k], g[k]);
        hi[k] = fmaxf(hi[k], g[k]);
      }
      delay(3);
    }
    for (int k = 0; k < 3; k++)
      if (hi[k] - lo[k] > 6.0f) return false;
    for (int k = 0; k < 3; k++) bias_[k] = sum[k] / n;
    return true;
  }

 private:
  static const uint8_t ADDR = 0x68;
  float bias_[3] = {0, 0, 0};
  bool writeReg(uint8_t r, uint8_t v) {
    Wire.beginTransmission(ADDR);
    Wire.write(r);
    Wire.write(v);
    return Wire.endTransmission() == 0;
  }
  bool readRegs(uint8_t r, uint8_t *out, size_t n) {
    Wire.beginTransmission(ADDR);
    Wire.write(r);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)ADDR, (int)n) != (int)n) return false;
    for (size_t i = 0; i < n; i++) out[i] = Wire.read();
    return true;
  }
};
