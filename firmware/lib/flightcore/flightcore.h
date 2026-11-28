// Donanımdan bağımsız uçuş mantığı. Bilgisayarda test edilebilir.
// Eksenler: X ileri, Y sol, Z yukarı.
// roll+ = sağ taraf aşağı, pitch+ = burun aşağı, yaw+ = sola dönüş.
#pragma once
#include <math.h>
#include <stdint.h>

namespace fc {

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

struct Attitude { float roll = 0, pitch = 0; };  // derece

class ComplementaryFilter {
 public:
  explicit ComplementaryFilter(float tau = 0.5f) : tau_(tau) {}
  void reset() { ready_ = false; att_ = Attitude(); }
  // ivme: g, jiroskop: derece/s, dt: saniye
  Attitude update(float ax, float ay, float az, float gx, float gy, float dt) {
    const float k = 57.29578f;
    float accRoll = atan2f(ay, az) * k;
    float accPitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * k;
    float norm = sqrtf(ax * ax + ay * ay + az * az);
    bool accOk = norm > 0.7f && norm < 1.3f;
    if (!ready_) {
      if (accOk) { att_.roll = accRoll; att_.pitch = accPitch; ready_ = true; }
      return att_;
    }
    att_.roll += gx * dt;
    att_.pitch += gy * dt;
    if (accOk) {  // sert ivmelenmede ivmeölçere güvenme
      float a = tau_ / (tau_ + dt);
      att_.roll = a * att_.roll + (1 - a) * accRoll;
      att_.pitch = a * att_.pitch + (1 - a) * accPitch;
    }
    return att_;
  }
  bool ready() const { return ready_; }

 private:
  float tau_;
  bool ready_ = false;
  Attitude att_;
};

struct PidGains { float kp, ki, kd; };

class Pid {
 public:
  Pid(PidGains g, float iLimit, float outLimit) : g_(g), iLimit_(iLimit), outLimit_(outLimit) {}
  void setGains(PidGains g) { g_ = g; reset(); }
  PidGains gains() const { return g_; }
  void reset() { integral_ = 0; hasPrev_ = false; }
  float update(float target, float measured, float dt) {
    if (dt <= 0) return 0;
    float error = target - measured;
    integral_ = clampf(integral_ + g_.ki * error * dt, -iLimit_, iLimit_);
    // D terimi ölçümden alınır: komut değişince sıçrama olmaz
    float d = hasPrev_ ? -g_.kd * (measured - prev_) / dt : 0;
    prev_ = measured;
    hasPrev_ = true;
    return clampf(g_.kp * error + integral_ + d, -outLimit_, outLimit_);
  }

 private:
  PidGains g_;
  float iLimit_, outLimit_;
  float integral_ = 0, prev_ = 0;
  bool hasPrev_ = false;
};

// M1 ön-sağ (CCW), M2 arka-sağ (CW), M3 arka-sol (CCW), M4 ön-sol (CW)
struct Motors { float m[4]; };

inline Motors mix(float thr, float roll, float pitch, float yaw, float maxOut) {
  Motors out = {{0, 0, 0, 0}};
  if (!(thr > 0.02f)) return out;
  out.m[0] = thr - roll - pitch - yaw;
  out.m[1] = thr - roll + pitch + yaw;
  out.m[2] = thr + roll + pitch - yaw;
  out.m[3] = thr + roll - pitch + yaw;
  for (float &v : out.m) v = isfinite(v) ? clampf(v, 0.0f, maxOut) : 0.0f;
  return out;
}

enum class Fault : uint8_t { None, Kill, LinkLost, ImuError, Tilt, User };

inline const char *faultName(Fault f) {
  switch (f) {
    case Fault::None: return "none";
    case Fault::Kill: return "kill";
    case Fault::LinkLost: return "link_lost";
    case Fault::ImuError: return "imu_error";
    case Fault::Tilt: return "tilt";
    case Fault::User: return "disarm";
  }
  return "unknown";
}

struct SafetyInput {
  bool imuOk;
  bool linkOk;
  bool batteryOk;  // yalnızca arm sırasında bakılır
  float throttle;
  Attitude att;
};

class Safety {
 public:
  static constexpr float kArmMaxTilt = 10.0f;
  static constexpr float kCutTilt = 60.0f;

  bool armed() const { return armed_; }
  Fault lastFault() const { return fault_; }

  bool arm(const SafetyInput &in) {
    if (armed_) return true;
    if (!in.imuOk || !in.linkOk || !in.batteryOk) return false;
    if (!(in.throttle <= 0.02f)) return false;
    if (!(fabsf(in.att.roll) <= kArmMaxTilt && fabsf(in.att.pitch) <= kArmMaxTilt)) return false;
    armed_ = true;
    fault_ = Fault::None;
    return true;
  }
  void disarm(Fault why) {
    if (armed_ || why == Fault::Kill) fault_ = why;
    armed_ = false;
  }
  // Her kontrol döngüsünde çağrılır. Disarm sonrası kendiliğinden arm olmaz.
  void check(const SafetyInput &in) {
    if (!armed_) return;
    if (!in.imuOk) disarm(Fault::ImuError);
    else if (!in.linkOk) disarm(Fault::LinkLost);
    else if (!(fabsf(in.att.roll) <= kCutTilt && fabsf(in.att.pitch) <= kCutTilt)) disarm(Fault::Tilt);
  }

 private:
  bool armed_ = false;
  Fault fault_ = Fault::None;
};

}  // namespace fc
