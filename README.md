# ESP32 Drone

Kendi uçuş kontrolcüsünü öğrenmek için ESP32-S3 + MPU6050 mini drone yazılımı ve React tabanlı web yer istasyonu.

> **Durum: deneysel.** Bu yazılım gerçek donanımda henüz denenmedi ve uçmadı. PID kazançları yalnızca başlangıç tahminidir. Motorlar varsayılan olarak kapalıdır. Önce [güvenlik notlarını](docs/safety.md) oku.

## Özellikler

- 250 Hz kontrol döngüsü, complementary filter, açı + açısal hız kontrolü, X quad mikser
- Disarm: acil durdurma, 300 ms bağlantı kaybı, sensör hatası, 60° üstü eğim
- Drone'un kendi Wi-Fi ağı üzerinden WebSocket
- Yer istasyonu: telemetri, klavye kontrolü, PID ayarı, simülasyon modu

Yok: GPS, otonom görev, irtifa veya konum tutma.

## Klasörler

| Klasör | İçerik |
| --- | --- |
| `firmware/lib/flightcore` | Donanımdan bağımsız uçuş mantığı |
| `firmware/src` | ESP32 ve sensör kodu |
| `firmware/test` | Bilgisayarda çalışan testler |
| `ground-station` | React + TypeScript paneli |
| `docs` | Bağlantılar, protokol, güvenlik |

## Başlangıç

### 1. Donanımsız: panel

Node.js 20 veya üstü gerekir.

```bash
cd ground-station
npm install
npm run dev
```

Açılan adreste **Simülasyon**'a bas. Simülasyon yalnızca arayüzü gösterir; uçuş fiziğini veya PID'i doğrulamaz.

### 2. Testler

`g++` ve `make` gerekir.

```bash
make -C firmware test
```

### 3. Yalnız ESP32 + MPU6050

Motor ve LiPo bağlama; kartı USB'den besle. [PlatformIO](https://platformio.org/) gerekir.

```bash
cd firmware
cp include/secrets.example.h include/secrets.h   # parolayı değiştir
pio run -t upload
pio device monitor
```

[Bağlantıları](docs/wiring.md) yap ve açılışta kartı hareketsiz tut. Sonra bilgisayarı drone'un Wi-Fi ağına bağla, paneli yerelde çalıştır ve `ws://192.168.4.1:81` adresine bağlan.

Paneli `http://localhost` üzerinden aç. HTTPS ile yayınlanan bir sayfa (ör. GitHub Pages) şifresiz `ws://` bağlantısı kuramaz.

Kartı elinle eğerek yönleri doğrula: sağ taraf aşağı → roll pozitif, burun aşağı → pitch pozitif, sola dönüş → yaw hızı pozitif. Uymuyorsa motorlara geçme; sensör yönünü düzelt.

## Lisans

MIT
