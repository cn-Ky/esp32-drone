# WebSocket protokolü

Adres: `ws://192.168.4.1:81`

## Panel → drone (metin)

| Mesaj | Anlamı |
| --- | --- |
| `C gaz roll pitch yaw` | 20 Hz kontrol. gaz 0..1, diğerleri -1..1 |
| `ARM` | Gaz sıfır, eğim 10° altı, sensör, bağlantı ve pil uygunsa arm |
| `DISARM` | Disarm |
| `KILL` | Acil durdurma; her istemciden kabul edilir |
| `G döngü kp ki kd` | döngü 0: roll/pitch, 1: yaw. Yalnız disarm iken uygulanır; yeniden başlatınca sıfırlanır |

İlk `C` gönderen istemci kontrolü alır. Bağlantısı kopar veya 2 sn susarsa yetki devredilebilir.

## Drone → panel (JSON, 10 Hz)

`roll`, `pitch`, `yawRate`, `armed`, `imu`, `motorsEnabled`, `vbat`, `lowBattery`, `motors[4]`, `fault`
