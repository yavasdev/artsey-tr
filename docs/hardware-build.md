# Donanım Kurulumu ve Montaj Rehberi (`85 mm × 55 mm`)

Bu rehber, 8 adet mekanik switch ve bir **Arduino Pro Micro (ATmega32U4)** kullanarak standart kredi kartı boyutunda (`85 mm × 55 mm`) sağ el ARTSEY.IO v0.9 chording klavye oluşturma adımlarını belgeler.

---

## 1. Malzeme Listesi (BOM)

| Bileşen | Adet | Notlar |
| :--- | :---: | :--- |
| Arduino Pro Micro 5V (ATmega32U4) | 1 | USB HID Keyboard + Mouse desteği |
| MX Uyumlu Black Lineer Switch + Keycap | 8 | Gamepower Overlord mekanik klavyeden söküm |
| PVC Kredi Kartı (`85 mm × 55 mm`) | 1 | Üst plaka (Top Plate) |
| Renkli DuPont Dişi Kablo | 9 | 8 sinyal (`Pin 2–9`) + 1 ortak `GND` |
| Lehim teli, havya, makaron / elektrik bandı | — | Kasa ve izolasyon montajı |

---

## 2. Kredi Kartı Üst Plaka Delik Ölçüleri

Standart MX keycap aralığı (`19 mm` pitch) korunarak kart üzerine 2 satır × 4 sütun düzeninde `4 mm` merkez delikleri (switch gövde çıkıntısı ve bacak yerleşimi için) işaretlenir:

- **Kart Boyutu:** `85 mm` (genişlik) × `55 mm` (yükseklik)
- **Tuş Aralığı (Pitch):** `19 mm` (yatay ve dikey)
- **Kenar Payları:** Üst ve alttan `11 mm` pay
- **X Koordinatları (Soldan Sağa):** `14 mm`, `33 mm`, `52 mm`, `71 mm`
- **Y Koordinatları (Üstten Alta):** `18 mm` (Üst sıra: `A R T S`), `37 mm` (Alt sıra: `E Y I O`)

![Kredi Kartı Üst Plaka Ölçüleri (85 × 55 mm)](assets/plate-dimensions-85x55mm.png)
*Üst plaka teknik çizimi: `85 × 55 mm` kart üzerinde `19 mm` tuş aralığı, `4 mm` delik merkezleri ve üst/alt `~8 mm` strafor destek bölgeleri.*

![Tamamlanmış 8 tuşlu ARTSEY.IO v0.9 üst görünüm](assets/artsey-tr-top-view.jpg)
*PVC kredi kartı üst plakaya monte edilmiş 8× MX switch (`A R T S` / `E Y I O`) ve 9-pin şerit kablo çıkışı.*

---

## 3. Kablolama & Doğrulanmış Pin Haritası

Her switch'in bir bacağı ortak `GND` hattında birleştirilir, diğer bacağı doğrudan ilgili Pro Micro dijital pinine bağlanır. Dahili pull-up dirençleri (`INPUT_PULLUP`) kullanıldığı için harici direnç veya diyot matrisi gerekmez (8 tuş = 8 bağımsız pin, %100 NKRO, ghosting yok).

![9-Pin Modüler Kablolama Şeması](assets/wiring-schematic-9pin.png)
*Modüler 9-pin bağlantı topolojisi: arka yüzde ortak `GND` hattı + her switch'ten ayrı izoleli 8 sinyal kablosu (`9'lu fiş` ile Pro Micro / nRF52840 arası `Tak / Çıkar`). Fiziksel prototipte doğrulanan gerçek pin sıralaması aşağıdaki tabloda verilmiştir.*

| Sıra | Tuş | Bit Maskesi | Pro Micro Pini | Kablo Rengi |
| :--- | :---: | :---: | :---: | :--- |
| Üst 1 | `A` | `1` (`0x01`) | Pin `4` | Sarı |
| Üst 2 | `R` | `2` (`0x02`) | Pin `3` | Turuncu |
| Üst 3 | `T` | `4` (`0x04`) | Pin `8` | Gri |
| Üst 4 | `S` | `8` (`0x08`) | Pin `6` | Mavi |
| Alt 1 | `E` | `16` (`0x10`) | Pin `5` | Yeşil |
| Alt 2 | `Y` | `32` (`0x20`) | Pin `2` | Kırmızı |
| Alt 3 | `I` | `64` (`0x40`) | Pin `9` | Beyaz |
| Alt 4 | `O` | `128` (`0x80`) | Pin `7` | Mor |
| Ortak | `GND` | — | `GND` (Pin 2 yanı) | Ayrı beyaz kablo |

Firmware dizisi:
```cpp
const uint8_t PINS[8] = {4, 3, 8, 6, 5, 2, 9, 7}; // A, R, T, S, E, Y, I, O
```

| Alt Yüzey Lehimleme Yakın Çekim | Kart ve Pro Micro Tam Alt Görünüm |
| :---: | :---: |
| ![Switch bacakları, ortak GND hattı ve renkli kablolar](assets/underside-soldering-closeup.jpg) | ![Tam alt görünüm ve şerit kablo yönlendirmesi](assets/artsey-tr-bottom-view.jpg) |

---

## 4. Modüler 9-Pin Soket & Kasa Montajı

1. 8 switch bacağının ortak toprak hattını tek bir hat üzerinde birleştirip ayrı beyaz `GND` kablosuna lehimleyin.
2. Her switch'in sinyal bacağını tablodaki renkli DuPont dişi kabloya lehimleyip makaron/bant ile yalıtın.
3. Pro Micro pin header'larına DuPont dişi konnektörleri (`GND` + `Pin 2–9`) takarak **çıkarılabilir 9 pinlik modüler bağlantı** elde edin. Bu sayede ileride lehim sökmeden [nRF52840 Pro Micro (Bluetooth/ZMK)](wireless-nrf52840-plan.md) yükseltmesine geçilebilir.
4. Alt yüzeyi kısa devreye karşı yalıtarak kredi kartı gövdesine sabitleyin ve ilk açılışta [firmware/hardware_test/hardware_test.ino](../firmware/hardware_test/hardware_test.ino) ile tüm switch'leri doğrulayın.

![Arduino Pro Micro 9-Pin DuPont Bağlantısı](assets/pro-micro-pinout-wiring.jpg)
*USB bağlı Arduino Pro Micro üzerinde 8 renkli sinyal kablosu (`Pin 2–9`) ve ortak beyaz `GND` konnektörü.*
