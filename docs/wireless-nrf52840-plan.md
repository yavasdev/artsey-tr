# Kablosuz Yükseltme Planı (v2 — nRF52840 Pro Micro & ZMK)

v1 kablolu prototipte kullanılan **9 pinlik çıkarılabilir DuPont soketi (`GND` + `Pin 2–9`)** sayesinde, mevcut 8 mekanik switch ve kredi kartı gövdesine lehim sökmeden doğrudan **SuperMini nRF52840 Pro Micro (nice!nano v2 uyumlu)** karta geçilebilir.

![9-Pin Modüler Fiş ile Pro Micro / nRF52840 Geçiş Şeması](assets/wiring-schematic-9pin.png)
*`9'lu fiş` mimarisi sayesinde mevcut kredi kartı switch gövdesi bozulmadan Pro Micro'dan nRF52840'a tak-çalıştır geçiş yapılabilir.*

---

## 1. Donanım Bileşenleri (v2)

| Bileşen | Özellik / Değer |
| :--- | :--- |
| **Mikrodenetleyici** | SuperMini nRF52840 Pro Micro (nice!nano v2 pinout uyumlu, BLE 5.0 + USB-C) |
| **Batarya** | 3.7V LiPo — `301230` (110 mAh) veya `402030` |
| **Dahili Şarj Devresi** | USB-C üzerinden dahili `TP4054` / `LTH7R` şarj entegresi (`100 mA` standart şarj akımı) |
| **Firmware** | ZMK Firmware (Bluetooth HID + düşük güç uyku modları) |
| **Bağlantı** | Mevcut 9-pin DuPont konnektörü (`GND` + `Pin 2–9`) doğrudan tak-çalıştır |

---

## 2. LiPo Batarya Lehimleme & Şarj Kuralları (`B+` / `B-`)

1. **Doğrudan `B+` / `B-` Bağlantısı:** 3.7V LiPo pilin pozitif (`+`, kırmızı) ucu `B+` pedine, negatif (`-`, siyah) ucu `B-` pedine lehimlenir.
   - **Dikkat:** Polarite ters bağlanmamalıdır; `RAW` veya `VCC` pinine doğrudan LiPo bağlanmaz.
2. **Şarj Akımı Limiti (`100 mA`):** SuperMini nRF52840 üzerindeki `TP4054` / `LTH7R` şarj devresi varsayılan olarak **100 mA** ile şarj eder.
   - `301230` (`110 mAh`) pil için `100 mA` yaklaşık `~0.9C` güvenli şarj oranına denk gelir (daha küçük kapasiteli piller için şarj akımı yükseltme köprüsü **kapatılmamalıdır**).
   - `402030` (~200 mAh) pilde de `100 mA` (`~0.5C`) uzun pil ömrü sağlar.
3. **Mekanik Güvenlik:** Pil, switch bacaklarının altına doğrudan temas etmeyecek şekilde yalıtım bandı veya ince koruyucu katmanla izole edilmelidir.
4. **Güç Anahtarı (İsteğe Bağlı):** Taşıma sırasında yanlış basışları önlemek için `B+` hattı arasına mikro sürgülü açma/kapama (slide switch) eklenebilir.

---

## 3. Pin Eşleme Geçişi (Arduino Pro Micro → nRF52840 / nice!nano v2)

Aynı 9 pinlik dişi header doğrudan takıldığında her Arduino pini karşılık gelen nRF52840 GPIO pinine oturur:

| Tuş | Kablo Rengi | Arduino Pro Micro Pini | nice!nano v2 / SuperMini nRF52840 GPIO |
| :---: | :--- | :---: | :---: |
| `A` | Sarı | Pin `4` | `P0.22` |
| `R` | Turuncu | Pin `3` | `P0.20` |
| `T` | Gri | Pin `8` | `P1.04` |
| `S` | Mavi | Pin `6` | `P1.00` |
| `E` | Yeşil | Pin `5` | `P0.24` |
| `Y` | Kırmızı | Pin `2` | `P0.17` |
| `I` | Beyaz | Pin `9` | `P1.06` |
| `O` | Mor | Pin `7` | `P0.11` |
| `GND` | Ayrı beyaz | `GND` | `GND` |

*(Not: Kullanılan SuperMini revizyonunun ipek baskısı takılmadan önce multimetre ile doğrulanmalıdır.)*

![Mevcut v1 Arduino Pro Micro 9-Pin Modüler DuPont Soketi](assets/pro-micro-pinout-wiring.jpg)
*Mevcut v1 kablolamadaki çıkarılabilir 9 pinlik DuPont bloğu; lehim sökmeden doğrudan nRF52840 pin header'larına aktarılır. Detaylı kablo renkleri için [docs/hardware-build.md](hardware-build.md) rehberine bakın.*

---

## 4. ZMK Firmware Geçiş Notları

- **Direct GPIO Kscan:** 8 tuş doğrudan pinlere bağlı olduğu için ZMK devicetree tarafında `zmk,kscan-gpio-direct` kullanılır (diyot matrisi gerekmez, `GPIO_ACTIVE_LOW | GPIO_PULL_UP`).
- **ARTSEY v0.9 + Türkçe Q Katmanları:**
  - Taban, Sayı (`S` Hold), Türkçe (`O` Hold), Parantez (`A` Hold), Sembol (`E` Hold), Kilitli Nav (`R+E+I`) ve Kilitli Mouse (`A+T+Y`) katmanları ZMK `combos`, `hold-tap` (`balanced` / `tap-preferred`) ve `sticky-key` davranışlarıyla birebir taşınabilir.
  - ZMK'nin dahili `CONFIG_ZMK_KSCAN_DEBOUNCE_PRESS_MS` ve `CONFIG_ZMK_KSCAN_DEBOUNCE_RELEASE_MS` ayarlarıyla v1'deki Eager-Edge hızlı bırakış hissi korunabilir.
- **BLE Çoklu Profil:** 5 adede kadar Bluetooth cihazı (`BT_SEL 0..4`) arasında geçiş için ek bir Sistem/BT katmanı atanabilir.
