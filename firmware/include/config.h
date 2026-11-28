#pragma once

// GÜVENLİK: 0 iken motor pinleri hep LOW kalır. 1 yapmadan önce
// docs/safety.md dosyasını oku. İlk testlerde pervaneler sökülü olmalı.
#define ENABLE_MOTORS 0

// Gerilim bölücü bağlandıysa 1 yap. Motorlar açıkken zorunlu.
#define BATTERY_SENSE 0

// Pinler: kendi kartının pin şemasından doğrula
#define PIN_SDA 8
#define PIN_SCL 9
#define PIN_M1 4  // ön-sağ, CCW
#define PIN_M2 5  // arka-sağ, CW
#define PIN_M3 6  // arka-sol, CCW
#define PIN_M4 7  // ön-sol, CW
#define PIN_VBAT 1

#define VBAT_DIVIDER 2.0f   // iki eşit direnç için 2.0; multimetreyle doğrula
#define VBAT_MIN_ARM 3.6f   // bunun altında arm edilmez
#define VBAT_WARN 3.4f      // uçuşta panel uyarısı

#define LOOP_HZ 250
#define LINK_TIMEOUT_MS 300
#define MAX_MOTOR_OUTPUT 0.60f  // 0..1
#define MAX_ANGLE_DEG 15.0f
#define MAX_YAW_RATE 90.0f      // derece/s

#if ENABLE_MOTORS && !BATTERY_SENSE
#error "Motorlar için BATTERY_SENSE 1 olmalı"
#endif
