# Güvenlik

Bu deneysel bir yazılımdır. Disarm mantığı bir donanım güvenlik anahtarının yerini tutmaz.

- Yazılım yüklerken ve tüm masa testlerinde **pervaneler sökülü** olsun.
- Pili hemen ayırabileceğin bir bağlantı veya anahtar bulundur.
- `ENABLE_MOTORS 1` yapmadan önce: sensör yönleri doğrulandı, pull-down dirençleri takılı, pil ölçümü kalibre edildi.
- Pervanesiz kontrol: motor sırası, dönüş yönleri, eğince düzeltme yönü, Boşluk ile durma, Wi-Fi kesilince durma, kart resetlenince motorların kapalı kalması.
- PID ayarını sağlam, korumalı bir düzenekte yap. Drone'u elde tutma. Gözlük tak.
- Uçuşta disarm motorları keser ve drone düşer. Yalnız alçakta, korumalı alanda, insanlardan uzakta dene.
- Düşük pilde yazılım motorları kesmez, panelde uyarır. Hemen indir. 3,6 V altında arm edilmez.
- LiPo'yu gözetimsiz şarj etme; şişen veya hasarlı pili kullanma.
- Wi-Fi parolasını değiştir ve `secrets.h` dosyasını GitHub'a yükleme. Ağa bağlanan herkes drone'a bağlanabilir.
- Açık havada uçurmadan önce güncel SHGM SHT-İHA kurallarını resmî kaynaktan kontrol et.
