# Bağlantılar

Pinler `firmware/include/config.h` içindedir. Kartının pin şemasından doğrula.

## Sensör (ilk aşama)

| GY-521 | ESP32-S3 |
| --- | --- |
| VCC | Modülün üzerinde regülatör varsa genellikle 5V; satıcı belgesinden doğrula |
| GND | GND |
| SDA | GPIO8 |
| SCL | GPIO9 |
| AD0 | GND (adres 0x68) |

SDA/SCL hattının 5 V'a çekilmediğini multimetreyle doğrula; ESP32 pinleri 5 V'a dayanıklı değildir.

Eksenler: sensörün X oku ileri, Y oku sola, Z yukarı bakmalı.

## Motorlar (sonraki aşama, devre henüz doğrulanmadı)

| Motor | Konum | Pervane yönü (üstten) | Pin |
| --- | --- | --- | --- |
| M1 | ön-sağ | saat yönü tersi | GPIO4 |
| M2 | arka-sağ | saat yönü | GPIO5 |
| M3 | arka-sol | saat yönü tersi | GPIO6 |
| M4 | ön-sol | saat yönü | GPIO7 |

Her kanal low-side anahtarlamadır:

- Motor (+) pil (+) hattına, motor (−) N-MOSFET drain'ine, source GND'ye.
- GPIO → yaklaşık 100 Ω → gate. Gate ile GND arasında yaklaşık 10 kΩ pull-down.
- Motora paralel ters Schottky diyot: katot pil (+) tarafında.
- MOSFET lojik seviyeli olmalı; akım ve 3,3 V gate'teki direnci veri sayfasından kontrol et.
- ESP32 ve güç katı ortak GND kullanır.

GPIO'dan motor besleme.

## Besleme ve pil ölçümü

- 1S LiPo motor yükünde gerilim düşürür. ESP32'nin resetlenmemesi için uygun regülatör ve kondansatör gerekir; **kesin parça seçimi henüz yapılmadı.**
- Pil ve USB'yi aynı anda bağlamadan önce kartının besleme şemasını kontrol et.
- Ölçüm: pil (+) → 100 kΩ → GPIO1 → 100 kΩ → GND. Sonucu multimetreyle karşılaştırıp `VBAT_DIVIDER` değerini ayarla, sonra `BATTERY_SENSE 1` yap.
