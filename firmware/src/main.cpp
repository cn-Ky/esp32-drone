// Deneysel uçuş yazılımı. Önce docs/safety.md dosyasını oku.
#include <Arduino.h>
#include <WiFi.h>
#include <WebSocketsServer.h>
#include <esp_task_wdt.h>

#include "config.h"
#include "secrets.h"
#include "flightcore.h"
#include "protocol.h"
#include "mpu6050.h"

static_assert(sizeof(WIFI_PASSWORD) >= 9, "WIFI_PASSWORD en az 8 karakter olmali");

static const int MOTOR_PINS[4] = {PIN_M1, PIN_M2, PIN_M3, PIN_M4};

// Ağ görevi (çekirdek 0) ile kontrol döngüsü (çekirdek 1) arasında paylaşılan veri.
// Yalnızca lock altında erişilir.
struct Shared {
  float thr = 0, roll = 0, pitch = 0, yaw = 0;
  uint32_t lastControlMs = 0;
  bool hasControl = false;
  bool armReq = false, disarmReq = false, killReq = false;
  fc::PidGains rpGains = {0.0012f, 0.0010f, 0.000015f};
  fc::PidGains yawGains = {0.0020f, 0.0010f, 0.0f};
  bool gainsDirty = false;
  char telemetry[320] = "";
};
static Shared shared;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

static Mpu6050 imu;
static bool imuReady = false;
static fc::ComplementaryFilter filter;
static fc::Safety safety;
static fc::Pid pidRoll({0.0012f, 0.0010f, 0.000015f}, 0.10f, 0.30f);
static fc::Pid pidPitch({0.0012f, 0.0010f, 0.000015f}, 0.10f, 0.30f);
static fc::Pid pidYaw({0.0020f, 0.0010f, 0.0f}, 0.10f, 0.20f);

static WebSocketsServer ws(81);
static int controller = -1;  // komut verme yetkisi olan istemci

static void writeMotors(const fc::Motors &m) {
  for (int i = 0; i < 4; i++) {
#if ENABLE_MOTORS
    ledcWrite(i, (uint32_t)(m.m[i] * 1023.0f));
#else
    (void)m;
    digitalWrite(MOTOR_PINS[i], LOW);
#endif
  }
}

static void setupMotors() {
  for (int i = 0; i < 4; i++) {
    pinMode(MOTOR_PINS[i], OUTPUT);
    digitalWrite(MOTOR_PINS[i], LOW);
#if ENABLE_MOTORS
    ledcSetup(i, 20000, 10);
    ledcAttachPin(MOTOR_PINS[i], i);
    ledcWrite(i, 0);
#endif
  }
}

static void onWsEvent(uint8_t id, WStype_t type, uint8_t *payload, size_t len) {
  if (type == WStype_DISCONNECTED) {
    if (id == controller) {
      controller = -1;
      portENTER_CRITICAL(&lock);
      shared.hasControl = false;
      portEXIT_CRITICAL(&lock);
    }
    return;
  }
  if (type != WStype_TEXT || len >= 64) return;
  char buf[64];
  memcpy(buf, payload, len);
  buf[len] = '\0';
  fc::Command c = fc::parseCommand(buf);
  if (c.type == fc::CmdType::Invalid) return;

  // KILL her istemciden kabul edilir
  if (c.type != fc::CmdType::Kill) {
    // Sahibi 2 sn sustuysa (yarım kalmış bağlantı) yetki devredilebilir.
    // O ana kadar drone bağlantı zaman aşımıyla çoktan disarm olmuştur.
    bool ownerSilent = millis() - shared.lastControlMs > 2000;
    if (c.type == fc::CmdType::Control && (controller < 0 || ownerSilent)) controller = id;
    if (id != controller) return;
  }

  portENTER_CRITICAL(&lock);
  switch (c.type) {
    case fc::CmdType::Control:
      shared.thr = c.v[0];
      shared.roll = c.v[1];
      shared.pitch = c.v[2];
      shared.yaw = c.v[3];
      shared.lastControlMs = millis();
      shared.hasControl = true;
      break;
    case fc::CmdType::Arm: shared.armReq = true; break;
    case fc::CmdType::Disarm: shared.disarmReq = true; break;
    case fc::CmdType::Kill: shared.killReq = true; shared.armReq = false; break;
    case fc::CmdType::Gains: {
      fc::PidGains g = {c.v[0], c.v[1], c.v[2]};
      if (c.loop == 0) shared.rpGains = g; else shared.yawGains = g;
      shared.gainsDirty = true;
      break;
    }
    default: break;
  }
  portEXIT_CRITICAL(&lock);
}

static void networkTask(void *) {
  uint32_t lastSend = 0;
  for (;;) {
    ws.loop();
    if (millis() - lastSend >= 100) {
      lastSend = millis();
      char out[sizeof(shared.telemetry)];
      portENTER_CRITICAL(&lock);
      memcpy(out, shared.telemetry, sizeof(out));
      portEXIT_CRITICAL(&lock);
      if (out[0]) ws.broadcastTXT(out);
    }
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

void setup() {
  setupMotors();  // her şeyden önce motorları kapat
  Serial.begin(115200);
  delay(500);

  imuReady = imu.begin(PIN_SDA, PIN_SCL);
  if (imuReady) {
    Serial.println("MPU6050 bulundu. Drone'u düz ve hareketsiz tut...");
    imuReady = imu.calibrateGyro();
  }
  Serial.println(imuReady ? "IMU hazır" : "IMU HATASI: arm edilemez. Bağlantıyı kontrol edip resetle.");

  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Wi-Fi IP: ");
  Serial.println(WiFi.softAPIP());
  ws.begin();
  ws.onEvent(onWsEvent);
  xTaskCreatePinnedToCore(networkTask, "net", 8192, nullptr, 1, nullptr, 0);

  esp_task_wdt_init(1, true);  // döngü 1 sn takılırsa kart resetlenir
  esp_task_wdt_add(nullptr);
}

void loop() {
  static uint32_t lastUs = micros();
  static uint32_t lastTelemetryMs = 0;
  static int imuErrors = 0;
  static ImuSample s = {0, 0, 1, 0, 0, 0};
  static float vbat = 0;

  const uint32_t periodUs = 1000000UL / LOOP_HZ;
  if (micros() - lastUs < periodUs) return;
  uint32_t now = micros();
  float dt = (now - lastUs) * 1e-6f;
  lastUs = now;
  esp_task_wdt_reset();

  bool readOk = imuReady && imu.read(s);
  imuErrors = readOk ? 0 : min(imuErrors + 1, 100);
  fc::Attitude att = filter.update(s.ax, s.ay, s.az, s.gx, s.gy, dt);

#if BATTERY_SENSE
  float v = analogReadMilliVolts(PIN_VBAT) * 0.001f * VBAT_DIVIDER;
  vbat = vbat == 0 ? v : vbat * 0.98f + v * 0.02f;
#endif

  portENTER_CRITICAL(&lock);
  float thr = shared.thr, stickR = shared.roll, stickP = shared.pitch, stickY = shared.yaw;
  bool linkOk = shared.hasControl && (millis() - shared.lastControlMs) < LINK_TIMEOUT_MS;
  bool armReq = shared.armReq, disarmReq = shared.disarmReq, killReq = shared.killReq;
  shared.armReq = shared.disarmReq = shared.killReq = false;
  bool gainsDirty = shared.gainsDirty && !safety.armed();  // kazançlar yalnız disarm iken
  fc::PidGains rp = shared.rpGains, yg = shared.yawGains;
  shared.gainsDirty = false;
  portEXIT_CRITICAL(&lock);

  if (gainsDirty) {
    pidRoll.setGains(rp);
    pidPitch.setGains(rp);
    pidYaw.setGains(yg);
  }

  fc::SafetyInput in;
  in.imuOk = imuReady && filter.ready() && imuErrors < 3 && dt < 0.02f;
  in.linkOk = linkOk;
  in.batteryOk = !ENABLE_MOTORS || vbat >= VBAT_MIN_ARM;
  in.throttle = thr;
  in.att = att;

  safety.check(in);
  if (armReq && !safety.armed()) {
    pidRoll.reset(); pidPitch.reset(); pidYaw.reset();
    safety.arm(in);
  }
  if (disarmReq) safety.disarm(fc::Fault::User);
  if (killReq) safety.disarm(fc::Fault::Kill);

  fc::Motors motors = {{0, 0, 0, 0}};
  if (safety.armed() && thr > 0.02f) {
    // Dış döngü: açı hatası -> hedef açısal hız. İç döngü: hız PID.
    const float angleKp = 4.0f;
    float rollRate = angleKp * (stickR * MAX_ANGLE_DEG - att.roll);
    float pitchRate = angleKp * (stickP * MAX_ANGLE_DEG - att.pitch);
    float r = pidRoll.update(rollRate, s.gx, dt);
    float p = pidPitch.update(pitchRate, s.gy, dt);
    float y = pidYaw.update(stickY * MAX_YAW_RATE, s.gz, dt);
    motors = fc::mix(thr, r, p, y, MAX_MOTOR_OUTPUT);
  } else {
    pidRoll.reset(); pidPitch.reset(); pidYaw.reset();
  }
  writeMotors(motors);

  if (millis() - lastTelemetryMs >= 100) {
    lastTelemetryMs = millis();
    char out[sizeof(shared.telemetry)];
    snprintf(out, sizeof(out),
             "{\"roll\":%.1f,\"pitch\":%.1f,\"yawRate\":%.1f,\"armed\":%s,\"imu\":%s,"
             "\"motorsEnabled\":%s,\"vbat\":%.2f,\"lowBattery\":%s,"
             "\"motors\":[%.2f,%.2f,%.2f,%.2f],\"fault\":\"%s\"}",
             att.roll, att.pitch, imuReady ? s.gz : 0.0f,
             safety.armed() ? "true" : "false", in.imuOk ? "true" : "false",
             ENABLE_MOTORS ? "true" : "false", vbat,
             (BATTERY_SENSE && vbat < VBAT_WARN) ? "true" : "false",
             motors.m[0], motors.m[1], motors.m[2], motors.m[3],
             fc::faultName(safety.lastFault()));
    portENTER_CRITICAL(&lock);
    memcpy(shared.telemetry, out, sizeof(out));
    portEXIT_CRITICAL(&lock);
  }
}
