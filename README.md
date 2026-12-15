# artsey-tr — ARTSEY.IO v0.9 (TR) DIY One-Handed Chording Keyboard

Sıfırdan el yapımı, **sağ el ARTSEY.IO v0.9 (Türkçe Q uyumlu)** 8 tuşlu chording (akorlu) klavye ve fare kontrol cihazı.

## Proje Özeti & Tasarım Felsefesi

- **Problem:** Masa başında olmadan (yatakta, koltukta, tek elle) tam klavye ve fare kontrolü sağlayabilen, elde taşınabilir, düşük maliyetli ve açık kaynaklı bir giriş cihazı ihtiyacı.
- **Çözüm:** Resmi **ARTSEY.IO v0.9 beta** sağ el düzenini temel alan, 8 adet mekanik anahtar (switch) ve 1 adet **Arduino Pro Micro (ATmega32U4)** ile kredi kartı boyutunda (`85 mm × 55 mm`) el yapımı bir chording klavye.
- **Temel İlkeler:**
  - **Tek Satır Harf Kuralı (ARTSEY v0.9):** Tüm alfabetik harf komboları ya üst (`A R T S`) ya da alt (`E Y I O`) sırada kalır; satırlar arası kombolar kontrol tuşlarına ve kısayollara ayrılır.
  - **Modüler Donanım:** 9 pinlik çıkarılabilir soket (`GND` + `Pin 2–9`) sayesinde mevcut kablolu Arduino Pro Micro, ileride lehim sökmeden kablosuz **nRF52840 Pro Micro (ZMK)** karta yükseltilebilir.

## Donanım Özellikleri & Pinout

| Bileşen | Özellik / Değer |
| :--- | :--- |
| **Mikrodenetleyici (v1)** | Arduino Pro Micro 5V (ATmega32U4, USB HID Keyboard + Mouse) |
| **Anahtarlar (Switches)** | 8× MX uyumlu Black lineer switch + keycap (Gamepower Overlord klavyeden söküm) |
| **Üst Plaka (Top Plate)** | Standart PVC kredi kartı (`85 mm × 55 mm`), `19 mm` tuş aralığı (pitch) |
| **Delik Koordinatları** | `4 mm` merkez delikleri: `X = 14, 33, 52, 71 mm` · `Y = 18, 37 mm` (üst/alt `11 mm` pay) |
| **Kablolama** | 8× renkli DuPont dişi kablo (Pin 2–9) + 1× ortak `GND` kablosu (`INPUT_PULLUP`) |

### Doğrulanmış Pin Haritası (`PINS[8] = {A, R, T, S, E, Y, I, O}`)

| Sıra | Tuş | Bit Maskesi | Pro Micro Pini | Kablo Rengi |
| :--- | :--- | :--- | :--- | :--- |
| Üst 1 | `A` | `1` (`0x01`) | Pin `4` | Sarı |
| Üst 2 | `R` | `2` (`0x02`) | Pin `3` | Turuncu |
| Üst 3 | `T` | `4` (`0x04`) | Pin `8` | Gri |
| Üst 4 | `S` | `8` (`0x08`) | Pin `6` | Mavi |
| Alt 1 | `E` | `16` (`0x10`) | Pin `5` | Yeşil |
| Alt 2 | `Y` | `32` (`0x20`) | Pin `2` | Kırmızı |
| Alt 3 | `I` | `64` (`0x40`) | Pin `9` | Beyaz |
| Alt 4 | `O` | `128` (`0x80`) | Pin `7` | Mor |
| Ortak | `GND` | — | `GND` (Pin 2 yanı) | Ayrı beyaz kablo |

## Depo Yapısı

```text
artsey-tr/
├── README.md
├── LICENSE
├── docs/
│   └── hardware-build.md        # Kredi kartı delik ölçüleri, lehimleme ve montaj rehberi
├── firmware/
│   ├── hardware_test/           # 8 switch + pin doğrulama kodu
│   └── artsey_tr_v09/           # Arduino Pro Micro USB HID firmware
└── simulator/                   # PC tabanlı C++17 kenar durum simülatörü
```

Detaylı donanım montajı için [docs/hardware-build.md](docs/hardware-build.md) belgesine bakın.

## Lisans

Bu proje [MIT Lisansı](LICENSE) ile lisanslanmıştır.
