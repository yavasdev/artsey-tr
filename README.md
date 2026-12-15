# artsey-tr — ARTSEY.IO v0.9 (TR) DIY One-Handed Chording Keyboard

Sıfırdan el yapımı, **sağ el ARTSEY.IO v0.9 (Türkçe uyumlu)** 8 tuşlu chording (akorlu) klavye ve fare kontrol cihazı.

![ARTSEY.IO v0.9 (TR) Sağ El Referans Posteri](docs/assets/layout-tr-v0.9.jpg)

---

## 1. Proje Özeti & Tasarım Felsefesi

- **Problem:** Masa başında olmadan (yatakta, koltukta, tek elle) klavye ve fare kontrolü sağlayabilen, elde taşınabilir, düşük maliyetli ve açık kaynaklı bir giriş cihazı ihtiyacı.
- **Çözüm:** Resmi **ARTSEY.IO v0.9 beta** sağ el düzenini temel alan, 8 adet mekanik anahtar (switch) ve 1 adet **Arduino Pro Micro (ATmega32U4)** ile kredi kartı boyutunda (`85 mm × 55 mm`) el yapımı bir chording klavye.
- **Temel İlkeler:**
  - **Tek Satır Harf Kuralı (ARTSEY v0.9):** Tüm alfabetik harf komboları ya üst (`A R T S`) ya da alt (`E Y I O`) sırada kalır; satırlar arası kombolar kontrol tuşlarına ve kısayollara ayrılır.
  - **Immediate Action After Release:** Tuş bırakıldığı milisaniyede sıfır ek gecikmeyle (asimetrik Eager-Edge + Lockout debounce: `12 ms` basış / `8 ms` bırakış) çıktı üretilir; basılı tutulan Hold tuşlarında ise yalnızca eşik süresi dolunca katman açılır.
  - **Modüler Donanım:** 9 pinlik çıkarılabilir soket (`GND` + `Pin 2–9`) sayesinde mevcut kablolu Arduino Pro Micro, ileride lehim sökmeden **nRF52840 Pro Micro (nice!nano v2 uyumlu)** kablosuz karta yükseltilebilir.
  - **Simülasyonla Doğrulama:** Her firmware değişikliği fiziksel karta yüklenmeden önce PC üzerinde çalışan C++17 mock-Arduino simülatörüyle milisaniye hassasiyetinde test edilir.

---

## 2. Öne Çıkan Özellikler

- **52 çakışmasız (0 collision) taban kombosu:** 26 harf (`a–z`), Space, Enter, Backspace, Delete, Esc, Tab, noktalama (`, . / ' ! ?`), One-Shot/Lock modifier'lar ve kısayollar.
- **Türkçe Scancode Çevirisi (`TURKISH_Q_OS 1`):** US QWERTY HID scancode'ları Türkçe düzenine otomatik eşlenir.
- **Dinamik Hold Katmanları (Tuşa Özel Süreler):**
  - `O` Hold (`150 ms`) → Türkçe Harfler (`ç ğ ı ö ş ü`) — kaydırmalı (rolling) basış
  - `S` Hold (`160 ms`) → Sayılar (`1–6` tek tuş, `7–0` iki tuş)
  - `A` Hold (`180 ms`) → Parantezler (`( [ { ) ] }`) — dinamik anlık basış
  - `E` Hold (`180 ms`) → Semboller (``# ` ; \ @ - =``) — dinamik anlık basış
  - Boş bırakılan Hold tuşu kendi harfini (`o / s / a / e`) yazar; `ignoreMask` rollover koruması fazladan harf sızmasını engeller.
- **7 Günlük Sağ-El Güç Kısayolu:**
  - `E + R + Y` → `Ctrl + Backspace` (Kelime Sil) · `A + E + Y` → `Shift + Enter` (Yeni Satır)
  - `A + E + R` → `Ctrl + A` · `O + S` → `Ctrl + Z` · `T + O` → `Ctrl + Y` · `R + Y` → `Ctrl + C` · `T + Y` → `Ctrl + V`
- **Seri Silme & Kilitli Modlar:**
  - `E + R` uzun basışta (`320 ms` / `60 ms`) sürekli `Backspace`
  - **LOCK NAV (`R + E + I`):** Yön tuşları, `Home`, `End`, `PgUp`, `PgDn` (bırakış-tetiklemeli + `280 ms` / `55 ms` tekrar)
  - **LOCK MOUSE (`A + T + Y`):** Sol/sağ tık basılı tutarak sürükleyip seçme (drag-select), `50 ms` / `45 ms` güvenlik kalkanı ve 4+ tuşta dondurma
- **Dost Canlısı Panic / Clear (`5+ tuş`):** Hangi modda olursanız olun 5+ tuşa basıldığında tüm kilitli modlar, fare/klavye basılı durumları ve modifier'lar sıfırlanır.

---

## 3. Donanım Prototipi & Doğrulanmış Pin Haritası (`PINS[8] = {A, R, T, S, E, Y, I, O}`)

| Üst Görünüm (`A R T S / E Y I O`) | Alt Görünüm & Kablo Düzeni |
| :---: | :---: |
| [![ARTSEY.IO v0.9 (TR) Üst Görünüm](docs/assets/artsey-tr-top-view.jpg)](docs/hardware-build.md#2-kredi-kartı-üst-plaka-delik-ölçüleri) | [![ARTSEY.IO v0.9 (TR) Alt Görünüm](docs/assets/artsey-tr-bottom-view.jpg)](docs/hardware-build.md#3-kablolama--doğrulanmış-pin-haritası) |
| **Pro Micro 9-Pin Modüler Soket** | **Switch Alt Yüzey Lehimleme** |
| [![Arduino Pro Micro 9-Pin DuPont Bağlantısı](docs/assets/pro-micro-pinout-wiring.jpg)](docs/hardware-build.md#4-modüler-9-pin-soket--kasa-montajı) | [![Alt Yüzey Lehimleme Yakın Çekim](docs/assets/underside-soldering-closeup.jpg)](docs/hardware-build.md#3-kablolama--doğrulanmış-pin-haritası) |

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

---

## 4. Kurulum & Simülatör

### Arduino Pro Micro'ya Yükleme
1. İlk lehim sonrası [firmware/hardware_test/hardware_test.ino](firmware/hardware_test/hardware_test.ino) kodunu yükleyip Serial Monitor (`115200` baud) üzerinden 8 switch'i doğrulayın.
2. Ardından [firmware/artsey_tr_v09/artsey_tr_v09.ino](firmware/artsey_tr_v09/artsey_tr_v09.ino) dosyasını Arduino IDE ile **Arduino Leonardo / SparkFun Pro Micro (5V, 16MHz)** hedefiyle yükleyin.

### PC Kenar Durum (Edge-Case) Simülatörü
```bash
g++ -std=c++17 -Wall -Wextra -O2 simulator/artsey_simulator.cpp -o simulator/artsey_simulator
./simulator/artsey_simulator
```
Her `push` ve `pull_request` üzerinde [.github/workflows/simulator-ci.yml](.github/workflows/simulator-ci.yml) bu test paketini otomatik çalıştırır.

---

## 5. Depo Yapısı & Belgeler

```text
artsey-tr/
├── README.md                        # Proje tanıtımı, pinout, kurulum ve Türkçe düzen posteri
├── LICENSE                          # MIT Lisansı
├── docs/
│   ├── assets/
│   │   ├── artsey-tr-top-view.jpg          # Tamamlanmış prototip üst görünüm (A R T S / E Y I O)
│   │   ├── artsey-tr-bottom-view.jpg       # Alt yüzey kablolama ve Pro Micro bağlantısı
│   │   ├── plate-dimensions-85x55mm.png    # 85×55 mm kredi kartı üst plaka ölçü çizimi
│   │   ├── pro-micro-pinout-wiring.jpg     # 9-pin çıkarılabilir DuPont soketi (Pin 2-9 + GND)
│   │   ├── underside-soldering-closeup.jpg # Ortak GND hattı ve switch lehimleme yakın çekim
│   │   └── wiring-schematic-9pin.png       # 9-pin modüler fiş & Pro Micro / nRF52840 şeması
│   ├── hardware-build.md            # Kredi kartı delik ölçüleri, lehimleme, kasa/bant montajı
│   ├── assets/layout-tr-v0.9.jpg           # Türkçe ARTSEY v0.9 referans posteri
│   └── wireless-nrf52840-plan.md    # nRF52840 Pro Micro, LiPo B+/B- şarj ve ZMK geçiş notları
├── firmware/
│   ├── hardware_test/
│   │   └── hardware_test.ino        # 8 switch + pin doğrulama (Serial Monitor 115200 baud)
│   └── artsey_tr_v09/
│       └── artsey_tr_v09.ino        # Asıl Arduino Pro Micro USB HID firmware'i
├── simulator/
│   └── artsey_simulator.cpp         # PC tabanlı C++17 mock-Arduino ve 11+ kenar durum testi
└── .github/
    └── workflows/
        └── simulator-ci.yml         # Her push/PR'da g++ ile simülatörü derleyip çalıştıran CI
```

- Donanım kurulumu ve ölçüler: [docs/hardware-build.md](docs/hardware-build.md)
- Kablosuz nRF52840 & ZMK yükseltme planı: [docs/wireless-nrf52840-plan.md](docs/wireless-nrf52840-plan.md)

## Lisans

Bu proje [MIT Lisansı](LICENSE) ile lisanslanmıştır.
