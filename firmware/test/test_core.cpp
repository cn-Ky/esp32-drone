// Bilgisayarda çalışan testler: make -C firmware test
#include <cstdio>
#include "../lib/flightcore/flightcore.h"
#include "../lib/flightcore/protocol.h"

using namespace fc;
static int failed = 0, total = 0;
#define CHECK(x) do { ++total; if (!(x)) { ++failed; printf("HATA satır %d: %s\n", __LINE__, #x); } } while (0)

int main() {
  // Filtre
  ComplementaryFilter f;
  Attitude a = f.update(0, 0, 1, 0, 0, 0.004f);
  CHECK(f.ready() && fabsf(a.roll) < 0.01f && fabsf(a.pitch) < 0.01f);
  for (int i = 0; i < 2000; i++) a = f.update(0, 0.5f, 0.866f, 0, 0, 0.004f);
  CHECK(fabsf(a.roll - 30) < 0.5f);
  for (int i = 0; i < 2000; i++) a = f.update(-0.5f, 0, 0.866f, 0, 0, 0.004f);
  CHECK(fabsf(a.pitch - 30) < 0.5f);
  f.reset();
  f.update(0, 0, 3, 0, 0, 0.004f);
  CHECK(!f.ready());

  // PID
  Pid p({1, 1, 0}, 0.5f, 2);
  CHECK(p.update(1, 0, 0.1f) > 1.0f);
  for (int i = 0; i < 1000; i++) p.update(100, 0, 0.1f);
  CHECK(p.update(0, 0, 0.1f) <= 0.5f);  // integral sınırı
  CHECK(p.update(1, 0, 0) == 0);

  // Mikser yönleri
  Motors m = mix(0.4f, 0.1f, 0, 0, 1);
  CHECK(m.m[2] > m.m[0] && m.m[3] > m.m[1]);  // roll+: sol motorlar artar
  m = mix(0.4f, 0, 0.1f, 0, 1);
  CHECK(m.m[1] > m.m[0] && m.m[2] > m.m[3]);  // pitch+: arka motorlar artar
  m = mix(0.4f, 0, 0, 0.1f, 1);
  CHECK(m.m[1] > m.m[0] && m.m[3] > m.m[2]);  // yaw+: CW motorlar artar
  m = mix(0, 1, 1, 1, 1);
  for (float v : m.m) CHECK(v == 0);  // gaz sıfırken motor dönmez
  m = mix(0.9f, 1, 1, 1, 0.6f);
  for (float v : m.m) CHECK(v >= 0 && v <= 0.6f);
  m = mix(0.4f, NAN, 0, 0, 0.6f);
  for (float v : m.m) CHECK(v == 0);

  // Güvenlik
  SafetyInput ok{true, true, true, 0, {0, 0}};
  Safety s;
  SafetyInput bad = ok; bad.throttle = 0.3f; CHECK(!s.arm(bad));
  bad = ok; bad.linkOk = false; CHECK(!s.arm(bad));
  bad = ok; bad.imuOk = false; CHECK(!s.arm(bad));
  bad = ok; bad.batteryOk = false; CHECK(!s.arm(bad));
  bad = ok; bad.att.roll = 20; CHECK(!s.arm(bad));
  CHECK(s.arm(ok));
  bad = ok; bad.linkOk = false; s.check(bad);
  CHECK(!s.armed() && s.lastFault() == Fault::LinkLost);
  s.check(ok); CHECK(!s.armed());
  CHECK(s.arm(ok));
  bad = ok; bad.att.pitch = -75; s.check(bad);
  CHECK(!s.armed() && s.lastFault() == Fault::Tilt);
  CHECK(s.arm(ok));
  bad = ok; bad.imuOk = false; s.check(bad); CHECK(!s.armed());
  CHECK(s.arm(ok)); s.disarm(Fault::Kill); CHECK(!s.armed());

  // Protokol
  CHECK(parseCommand("ARM").type == CmdType::Arm);
  CHECK(parseCommand("KILL").type == CmdType::Kill);
  CHECK(parseCommand("C 0.2 0 -0.5 1").type == CmdType::Control);
  CHECK(parseCommand("C 2 0 0 0").type == CmdType::Invalid);
  CHECK(parseCommand("C nan 0 0 0").type == CmdType::Invalid);
  CHECK(parseCommand("C 0.1 0 0").type == CmdType::Invalid);
  CHECK(parseCommand("C 0.1 0 0 0 x").type == CmdType::Invalid);
  CHECK(parseCommand("G 0 0.002 0.001 0.00002").type == CmdType::Gains);
  CHECK(parseCommand("G 0 9 0 0").type == CmdType::Invalid);
  CHECK(parseCommand("ARMX").type == CmdType::Invalid);

  printf("%d kontrol, %d hata\n", total, failed);
  return failed ? 1 : 0;
}
