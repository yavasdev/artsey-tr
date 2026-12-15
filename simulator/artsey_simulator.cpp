/**
 * ============================================================================
 * ARTSEY.IO v0.9 (Sağ El - Türkçe Q) Firmware & Kenar Durum (Edge-Case) Simülatörü
 * ============================================================================
 *
 * AMAÇ:
 *   Bu dosya iki parçadan oluşur:
 *   1) Mock (Sahte) Arduino Donanım & USB HID Katmanı:
 *      Gerçek Arduino Pro Micro (ATmega32U4) kartı olmadan PC üzerinde
 *      milisaniye hassasiyetinde pin okuma, mekanik tuş sekmesi (bounce)
 *      ve USB Klavye/Fare olaylarını taklit eder.
 *   2) Asıl ARTSEY Firmware Mantığı (FIRMWARE UNDER TEST):
 *      Arduino IDE'ye doğrudan kopyalanabilecek çekirdek durum makinesi.
 *   3) Otomatik Test Senaryoları (TEST HARNESS):
 *      Maske çakışmaları, hızlı art arda yazım, mekanik sekme (bounce),
 *      dinamik Hold katmanları, Hold bırakma taşması (rollover leak),
 *      fare sürükleyip seçme ve kademeli 5+ tuş Panic/Clear senaryolarını
 *      milisaniye bazında simüle edip doğrular.
 *
 * DERLEME VE ÇALIŞTIRMA (Linux / macOS / MinGW-WSL):
 *   g++ -std=c++17 -Wall -Wextra -O2 artsey_simulator.cpp -o artsey_simulator
 *   ./artsey_simulator
 *
 * MİMARİ ÖZETİ ("Immediate Action After Release" Felsefesi):
 *   - Asimetrik Hızlı Kenar Debounce (Eager-Edge with Lockout):
 *     Klasik debounce, tuş bırakıldıktan sonra 20 ms daha bekler. Bu da hızlı
 *     art arda yazarken iki harfin tek kombo gibi birleşmesine yol açar.
 *     Burada kullanılan "Eager + Lockout" yöntemi, ilk kenar değişimini
 *     0 ms gecikmeyle anında kabul eder, ardından yalnızca mekanik yay
 *     sekmesi (bounce) süresince (basışta 12 ms, bırakışta 8 ms) o pini
 *     kilitleyerek gürültüyü yutar. Sonuç: Parmağı çektiğin milisaniyede
 *     aksiyon anında tetiklenir.
 *   - Tuşa Özel Hold Süreleri:
 *     O (Türkçe harfler: 150 ms) ve S (Sayılar: 160 ms) daha hızlı tepki
 *     verirken, taban kombolarda sık kullanılan A ve E (180 ms) yanlışlıkla
 *     katman açmayı engeller.
 *   - Rollover Leak (Taşma) Koruması (`ignoreMask`):
 *     Örneğin O basılıyken A'ya basıp 'ç' yazdıktan sonra, kullanıcı O'yu
 *     A'dan 10 ms önce bırakırsa, hâlâ basılı kalan A'nın taban katmana
 *     sızıp fazladan 'a' yazmasını engeller.
 */

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// ============================================================================
// BÖLÜM 1: MOCK (SAHTE) ARDUINO DONANIM & USB HID KATMANI
// Bu bölüm Arduino IDE'de bulunmaz; sadece PC simülasyonu için vardır.
// ============================================================================
#define INPUT_PULLUP 2
#define LOW 0
#define HIGH 1

// Arduino Keyboard.h kütüphanesindeki standart tuş kodları
#define KEY_LEFT_CTRL  0x80
#define KEY_LEFT_SHIFT 0x81
#define KEY_LEFT_ALT   0x82
#define KEY_LEFT_GUI   0x83
#define KEY_RIGHT_ALT  0x86
#define KEY_UP_ARROW   0xDA
#define KEY_DOWN_ARROW 0xD9
#define KEY_LEFT_ARROW 0xD8
#define KEY_RIGHT_ARROW 0xD7
#define KEY_BACKSPACE  0xB2
#define KEY_TAB        0xB3
#define KEY_RETURN     0xB0
#define KEY_ESC        0xB1
#define KEY_DELETE     0xD4
#define KEY_PAGE_UP    0xD3
#define KEY_PAGE_DOWN  0xD6
#define KEY_HOME       0xD2
#define KEY_END        0xD5
#define MOUSE_LEFT     1
#define MOUSE_RIGHT    2

// Simülasyonun sanal zamanlayıcısı ve fiziksel pin durumu
static unsigned long g_millis = 0;            // Sanal saat (ms)
static uint8_t g_pinMask = 0;                 // 8 bitlik fiziksel tuş durumu (1 = basılı/LOW)
static bool g_mouseLeftHeld = false;          // Fare sol tuşu basılı mı?
static bool g_mouseRightHeld = false;         // Fare sağ tuşu basılı mı?
static std::vector<std::string> g_events;     // Yakalanan tüm HID çıktıları (zaman damgasız)
static std::vector<unsigned long> g_eventTs;  // Her olayın gerçekleştiği milisaniye (gecikme ölçümü için)
static std::vector<uint8_t> g_pressedKeys;    // Anlık basılı tutulan klavye tuşları

unsigned long millis() { return g_millis; }
void delay(unsigned long ms) { g_millis += ms; }

// Kullanıcının fiziksel olarak lehimleyip Serial Monitor ile doğruladığı Pro Micro pin dizilimi:
// Sıra: {A, R, T, S, E, Y, I, O}
const uint8_t PINS[8] = {4, 3, 8, 6, 5, 2, 9, 7};

// INPUT_PULLUP mantığı: Tuşa basıldığında pin GND'ye çekilir (LOW), bırakılınca HIGH olur.
int digitalRead(uint8_t pin) {
  for (int i = 0; i < 8; i++) {
    if (PINS[i] == pin) return (g_pinMask & (1 << i)) ? LOW : HIGH;
  }
  return HIGH;
}
void pinMode(uint8_t, uint8_t) {}

// Log çıktılarının okunabilir olması için tuş kodlarını metne çevirir.
std::string keyName(uint8_t k) {
  switch (k) {
    case KEY_LEFT_CTRL:  return "CTRL";
    case KEY_LEFT_SHIFT: return "SHIFT";
    case KEY_LEFT_ALT:   return "ALT";
    case KEY_LEFT_GUI:   return "GUI";
    case KEY_RIGHT_ALT:  return "ALTGR";
    case KEY_RETURN:     return "ENTER";
    case KEY_BACKSPACE:  return "BS";
    case KEY_DELETE:     return "DEL";
    case KEY_ESC:        return "ESC";
    case KEY_TAB:        return "TAB";
    case KEY_UP_ARROW:   return "UP";
    case KEY_DOWN_ARROW: return "DOWN";
    case KEY_LEFT_ARROW: return "LEFT";
    case KEY_RIGHT_ARROW:return "RIGHT";
    case KEY_HOME:       return "HOME";
    case KEY_END:        return "END";
    case KEY_PAGE_UP:    return "PGUP";
    case KEY_PAGE_DOWN:  return "PGDN";
    case ' ':            return "SPACE";
    default:             return std::string(1, (char)k);
  }
}

// Olay kaydedici yardımcı fonksiyon
void recordEvent(const std::string& ev) {
  g_events.push_back(ev);
  g_eventTs.push_back(g_millis);
}

// Sahte Keyboard nesnesi: basılan tuşları biriktirir, releaseAll() çağrılınca olay olarak yazar.
struct MockKeyboard {
  void begin() {}
  void press(uint8_t k) { g_pressedKeys.push_back(k); }
  void releaseAll() {
    if (!g_pressedKeys.empty()) {
      std::string s = "KEY:";
      for (size_t i = 0; i < g_pressedKeys.size(); i++) {
        if (i) s += "+";
        s += keyName(g_pressedKeys[i]);
      }
      recordEvent(s);
      g_pressedKeys.clear();
    }
  }
} Keyboard;

// Sahte Mouse nesnesi: sol/sağ tık basılı tutma durumunu ve hareket sırasında L=1 bilgisini kaydeder.
struct MockMouse {
  void begin() {}
  void press(uint8_t b) {
    if (b == MOUSE_LEFT && !g_mouseLeftHeld) {
      g_mouseLeftHeld = true;
      recordEvent("M:L_DOWN");
    }
    if (b == MOUSE_RIGHT && !g_mouseRightHeld) {
      g_mouseRightHeld = true;
      recordEvent("M:R_DOWN");
    }
  }
  void release(uint8_t b) {
    if (b == MOUSE_LEFT && g_mouseLeftHeld) {
      g_mouseLeftHeld = false;
      recordEvent("M:L_UP");
    }
    if (b == MOUSE_RIGHT && g_mouseRightHeld) {
      g_mouseRightHeld = false;
      recordEvent("M:R_UP");
    }
  }
  void move(int dx, int dy, int wh) {
    char buf[64];
    snprintf(buf, sizeof(buf), "M:MOVE(%d,%d,%d,L=%d)", dx, dy, wh, g_mouseLeftHeld ? 1 : 0);
    recordEvent(buf);
  }
} Mouse;

// ============================================================================
// BÖLÜM 2: ASIL ARTSEY FIRMWARE MANTIĞI (ARDUINO'YA GİDEN ÇEKİRDEK KOD)
// ============================================================================

// İşletim sistemi Türkçe Q ise 1, US QWERTY ise 0 yapılır.
// Arduino Keyboard.h her zaman US scancode gönderdiği için, Türkçe Q'da
// doğru karakterin çıkması adına tuş eşleme (mapping) katmanı kullanılır.
#define TURKISH_Q_OS 1

// 8 tuşun bit maskeleri (Her tuş 1 bit -> 256 olası kombinasyon, O(1) bit işlemi)
#define B_A 1    // 0b00000001 - Üst sıra, 1. tuş (Pin 4)
#define B_R 2    // 0b00000010 - Üst sıra, 2. tuş (Pin 3)
#define B_T 4    // 0b00000100 - Üst sıra, 3. tuş (Pin 8)
#define B_S 8    // 0b00001000 - Üst sıra, 4. tuş (Pin 6)
#define B_E 16   // 0b00010000 - Alt sıra, 1. tuş (Pin 5)
#define B_Y 32   // 0b00100000 - Alt sıra, 2. tuş (Pin 2)
#define B_I 64   // 0b01000000 - Alt sıra, 3. tuş (Pin 9)
#define B_O 128  // 0b10000000 - Alt sıra, 4. tuş (Pin 7)

// Zamanlama Sabitleri (Milisaniye) — "Immediate Action After Release" için optimize edildi
const unsigned long DEBOUNCE_PRESS_LOCKOUT_MS   = 12;  // Basış sonrası mekanik sekme kilidi (0 ms ilk tepki!)
const unsigned long DEBOUNCE_RELEASE_LOCKOUT_MS = 8;   // Bırakış sonrası mekanik sekme kilidi (0 ms ilk tepki!)
const unsigned long TAP_HOLD_MS                 = 3;   // USB HID paketinin OS tarafından okunması için kısa bekleme

// Tuşa özel Hold (basılı tutma) eşikleri:
// - O (TR harfler) ve S (Sayılar) daha seri yazım için kısa tutuldu.
// - A ve E sık kullanılan 2'li kombolarda (A+E, E+R) yer aldığı için biraz daha güvenli eşikte.
const unsigned long HOLD_O_MS = 150;
const unsigned long HOLD_S_MS = 160;
const unsigned long HOLD_A_MS = 180;
const unsigned long HOLD_E_MS = 180;

// Tekrar (Auto-Repeat) ve Fare/Nav Güvenlik Gecikmeleri
const unsigned long BS_REPEAT_DELAY_MS  = 320; // E+R basılı tutulunca seri silmeye başlama süresi
const unsigned long BS_REPEAT_RATE_MS   = 60;  // Seri silme aralığı
const unsigned long NAV_REPEAT_DELAY_MS = 280; // Nav modunda yön tuşu basılı tutulunca tekrar başlangıcı
const unsigned long NAV_REPEAT_RATE_MS  = 55;  // Nav tekrar aralığı
const unsigned long MOUSE_CLICK_GUARD_MS= 50;  // 5+ tuş Panic basarken yanlışlıkla tıklamayı önleyen kalkan
const unsigned long MOUSE_MOVE_GUARD_MS = 45;  // 5+ tuş Panic basarken imlecin sıçramasını önleyen kalkan
const unsigned long MOUSE_TICK_MS       = 12;  // Fare hareket yenileme aralığı (~83 Hz)

// Katman (Layer) Kimlikleri
#define L_BASE  0
#define L_NUM   1
#define L_PAREN 2
#define L_SYM   3
#define L_TR    4
#define L_NAV   5
#define L_MOUSE 6

// Modifier Bayrakları
#define M_NONE  0
#define M_SHIFT 1
#define M_ALTGR 2

// Veri odaklı (Data-Driven) Kombo Tablosu Yapısı:
// Uzun if/else zincirleri yerine kompakt tablo taraması (daha az Flash, sıfır bakım hatası).
struct Chord { uint8_t mask; uint8_t key; uint8_t mod; };

// 1) TABAN KATMAN (ARTSEY v0.9 Sağ El Resmi Düzeni)
// Felsefe: Tüm harfler tek sırada kalır (üst veya alt). Satırlar arası kombolar
// noktalama, kontrol (Space/Enter/BS) ve kısayollar içindir.
const Chord BASE_TBL[] = {
  // 8 ana tekil tuş
  {B_A,'a',0},{B_R,'r',0},{B_T,'t',0},{B_S,'s',0},{B_E,'e',0},{B_Y,'y',0},{B_I,'i',0},{B_O,'o',0},
  // Tek satır harf komboları (B-Z)
  {B_E|B_O,'b',0},{B_E|B_Y,'c',0},{B_A|B_R|B_T,'d',0},{B_A|B_R,'f',0},{B_R|B_T,'g',0},{B_E|B_I,'h',0},
  {B_T|B_S,'j',0},{B_Y|B_O,'k',0},{B_E|B_Y|B_I,'l',0},{B_Y|B_I|B_O,'m',0},{B_I|B_O,'n',0},{B_E|B_I|B_O,'p',0},
  {B_A|B_T|B_S,'q',0},{B_Y|B_I,'u',0},{B_R|B_S,'v',0},{B_A|B_S,'w',0},{B_R|B_T|B_S,'x',0},{B_A|B_R|B_T|B_S,'z',0},
  // Temel kontrol tuşları
  {B_E|B_Y|B_I|B_O,' ',0},{B_A|B_E,KEY_RETURN,0},{B_E|B_R,KEY_BACKSPACE,0},{B_I|B_R,KEY_DELETE,0},
  {B_A|B_R|B_O,KEY_ESC,0},{B_A|B_R|B_T|B_O,KEY_TAB,0},
  // Noktalama işaretleri
  {B_A|B_Y,',',0},{B_A|B_I,'.',0},{B_A|B_O,'/',0},{B_A|B_Y|B_I,'\'',0},{B_T|B_I,'!',0},{B_A|B_T|B_I,'?',0}
};

// 2) SAYI KATMANI (S Basılı Tutulurken)
// 1-6 tek tuş; 7, 8, 9, 0 ise ARTSEY standardı gereği komşu 2 tuş kombosudur.
const Chord NUM_TBL[] = {
  {B_A,'1',0},{B_R,'2',0},{B_T,'3',0},{B_E,'4',0},{B_Y,'5',0},{B_I,'6',0},
  {B_A|B_R,'7',0},{B_R|B_T,'8',0},{B_E|B_Y,'9',0},{B_Y|B_I,'0',0}
};

// 3) TÜRKÇE HARF KATMANI (O Basılı Tutulurken)
// US scancode -> Türkçe Q karşılıkları:
// '.' -> ç | '[' -> ğ | 'i' -> ı | ',' -> ö | ';' -> ş | ']' -> ü
const Chord TR_TBL[] = {
  {B_A,'.',0},{B_R,'[',0},{B_T,'i',0},{B_E,',',0},{B_Y,';',0},{B_I,']',0}
};

// 4) PARANTEZ KATMANI (A Basılı Tutulurken)
const Chord PAREN_TBL[] = {
#if TURKISH_Q_OS
  // Türkçe Q'da ( = Shift+8, [ = AltGr+8, { = AltGr+7, ) = Shift+9, ] = AltGr+9, } = AltGr+0
  {B_R,'8',M_SHIFT},{B_T,'8',M_ALTGR},{B_S,'7',M_ALTGR},{B_Y,'9',M_SHIFT},{B_I,'9',M_ALTGR},{B_O,'0',M_ALTGR}
#else
  {B_R,'(',0},{B_T,'[',0},{B_S,'{',0},{B_Y,')',0},{B_I,']',0},{B_O,'}',0}
#endif
};

// 5) SEMBOL KATMANI (E Basılı Tutulurken)
const Chord SYM_TBL[] = {
#if TURKISH_Q_OS
  // Türkçe Q'da # = AltGr+3, ` = AltGr+\, ; = Shift+\, \ = AltGr+-, @ = AltGr+q, - = '=', = = Shift+0
  {B_A,'3',M_ALTGR},{B_R,'\\',M_ALTGR},{B_T,'\\',M_SHIFT},{B_S,'-',M_ALTGR},{B_Y,'q',M_ALTGR},{B_I,'=',0},{B_O,'0',M_SHIFT}
#else
  {B_A,'#',0},{B_R,'`',0},{B_T,';',0},{B_S,'\\',0},{B_Y,'@',0},{B_I,'-',0},{B_O,'=',0}
#endif
};

// --- Durum Makinesi Değişkenleri ---
bool stableSt[8] = {1,1,1,1,1,1,1,1};          // Kabul edilmiş son pin durumları (1=HIGH/bırakılı, 0=LOW/basılı)
unsigned long lockoutUntil[8] = {0};           // Eager-Edge debounce için her pinin kilit bitiş zamanı
unsigned long holdStart = 0, lastMouse = 0, bsStart = 0, bsLast = 0;
unsigned long lBtnT = 0, rBtnT = 0, mouseMoveT = 0, navHoldT = 0, navRepT = 0;
uint8_t prevM = 0;                             // Bir önceki loop() turundaki etkin maske
uint8_t chordM = 0;                            // O an biriktirilen kombo maskesi
uint8_t holdBit = 0;                           // Basılı tutulan Hold tuşunun biti (A, E, S veya O)
uint8_t ignoreMask = 0;                        // Rollover leak koruması: bırakılana kadar yoksayılacak tuşlar
uint8_t navM = 0;                              // Nav modunda biriktirilen maske
uint8_t lockedL = L_BASE, activeL = L_BASE;    // Kilitli mod (NAV/MOUSE) ve geçici katman (HOLD)
bool holdAct = 0, holdUsed = 0, panicWait = 0, bsRep = 0, lDown = 0, rDown = 0, navRep = 0;
bool osShift = 0, shiftLock = 0, osCtrl = 0, osAlt = 0, osGui = 0;

// 8-bitlik maskede kaç tuşun aynı anda basılı olduğunu sayar (Popcount)
uint8_t bitCount(uint8_t x) {
  uint8_t c = 0;
  while (x) { c += (x & 1); x >>= 1; }
  return c;
}

// Hangi Hold tuşunun kaç ms sonra katman açacağını döndürür
unsigned long holdThresholdFor(uint8_t bit) {
  if (bit == B_O) return HOLD_O_MS;
  if (bit == B_S) return HOLD_S_MS;
  if (bit == B_A) return HOLD_A_MS;
  if (bit == B_E) return HOLD_E_MS;
  return 180;
}

// Tüm modları, kilitli modifier'ları ve fare basılı durumlarını güvenli biçimde sıfırlar (Panic/Clear)
void clearAll() {
  Keyboard.releaseAll();
  Mouse.release(MOUSE_LEFT);
  Mouse.release(MOUSE_RIGHT);
  lDown = rDown = 0;
  lBtnT = rBtnT = mouseMoveT = 0;
  osShift = shiftLock = osCtrl = osAlt = osGui = 0;
  lockedL = activeL = L_BASE;
  holdAct = holdUsed = bsRep = navRep = 0;
  holdBit = chordM = navM = ignoreMask = 0;
}

// Sabit kısayollar için tek seferlik modifier + tuş gönderimi (örn. Ctrl+Z, Shift+Enter)
void tapCombo(uint8_t modKey, uint8_t k) {
  Keyboard.press(modKey);
  Keyboard.press(k);
  delay(TAP_HOLD_MS);
  Keyboard.releaseAll();
}

// Ham USB HID tuş gönderimi + aktif One-Shot modifier'ları uygular ve tüketir
void tapRaw(uint8_t k, uint8_t mod) {
  if (mod == M_ALTGR) Keyboard.press(KEY_RIGHT_ALT);
  else if (osShift || shiftLock || mod == M_SHIFT) Keyboard.press(KEY_LEFT_SHIFT);
  if (osCtrl) Keyboard.press(KEY_LEFT_CTRL);
  if (osAlt)  Keyboard.press(KEY_LEFT_ALT);
  if (osGui)  Keyboard.press(KEY_LEFT_GUI);
  Keyboard.press(k);
  delay(TAP_HOLD_MS);
  Keyboard.releaseAll();
  // One-Shot (tek kullanımlık) modifier'lar bir karakter yazıldıktan sonra kapanır
  osShift = osCtrl = osAlt = osGui = 0;
}

// Taban katmandaki noktalama ve 'i' harfini Türkçe Q işletim sistemine çevirir
void sendMapped(uint8_t k, uint8_t mod) {
#if TURKISH_Q_OS
  if (k == 'i')  { tapRaw('\'', mod);     return; } // US '\'' -> TR Q 'i'
  if (k == '.')  { tapRaw('/',  0);       return; } // US '/'  -> TR Q '.'
  if (k == ',')  { tapRaw('\\', 0);       return; } // US '\'  -> TR Q ','
  if (k == '/')  { tapRaw('7',  M_SHIFT); return; } // Shift+7 -> TR Q '/'
  if (k == '!')  { tapRaw('1',  M_SHIFT); return; } // Shift+1 -> TR Q '!'
  if (k == '?')  { tapRaw('-',  M_SHIFT); return; } // Shift+- -> TR Q '?'
  if (k == '\'') { tapRaw('2',  M_SHIFT); return; } // Shift+2 -> TR Q '\''
#endif
  tapRaw(k, mod);
}

// Verilen tabloda maskeyi arar ve bulursa ilgili tuşu gönderir
void runTable(const Chord* t, size_t n, uint8_t m, bool raw) {
  for (size_t i = 0; i < n; i++) {
    if (t[i].mask == m) {
      if (raw) tapRaw(t[i].key, t[i].mod);
      else sendMapped(t[i].key, t[i].mod);
      return;
    }
  }
}

// Taban katmanda (L_BASE) kombo bırakıldığı an çağrılır
void doBase(uint8_t m) {
  // Kilitli katmanlara giriş
  if (m == (B_R|B_E|B_I)) { lockedL = L_NAV;   return; }
  if (m == (B_A|B_T|B_Y)) { lockedL = L_MOUSE; return; }

  // 7 Günlük Sağ-El Güç Kısayolu (Boşta kalan satırlar-arası ARTSEY v0.9 komboları)
  if (m == (B_E|B_R|B_Y)) { tapCombo(KEY_LEFT_CTRL,  KEY_BACKSPACE); return; } // Kelime Sil
  if (m == (B_A|B_E|B_Y)) { tapCombo(KEY_LEFT_SHIFT, KEY_RETURN);    return; } // Yeni Satır
  if (m == (B_A|B_E|B_R)) { tapCombo(KEY_LEFT_CTRL,  'a');           return; } // Tümünü Seç
  if (m == (B_O|B_S))     { tapCombo(KEY_LEFT_CTRL,  'z');           return; } // Geri Al
  if (m == (B_T|B_O))     { tapCombo(KEY_LEFT_CTRL,  'y');           return; } // İleri Al
  if (m == (B_R|B_Y))     { tapCombo(KEY_LEFT_CTRL,  'c');           return; } // Kopyala
  if (m == (B_T|B_Y))     { tapCombo(KEY_LEFT_CTRL,  'v');           return; } // Yapıştır

  // One-Shot ve Lock Modifier'lar
  if (m == (B_E|B_R|B_T|B_S)) { osShift   = !osShift;   return; }
  if (m == (B_A|B_Y|B_I|B_O)) { shiftLock = !shiftLock; return; }
  if (m == (B_S|B_E))         { osCtrl    = !osCtrl;    return; }
  if (m == (B_S|B_Y))         { osGui     = !osGui;     return; }
  if (m == (B_S|B_I))         { osAlt     = !osAlt;     return; }

  runTable(BASE_TBL, sizeof(BASE_TBL)/sizeof(Chord), m, false);
}

// Hold katmanlarında (S, O, A, E) alt-tuş aksiyonlarını çalıştırır
void doHold(uint8_t l, uint8_t m) {
  if (l == L_NUM)   runTable(NUM_TBL,   sizeof(NUM_TBL)/sizeof(Chord),   m, true);
  if (l == L_TR)    runTable(TR_TBL,    sizeof(TR_TBL)/sizeof(Chord),    m, true);
  if (l == L_PAREN) runTable(PAREN_TBL, sizeof(PAREN_TBL)/sizeof(Chord), m, true);
  if (l == L_SYM)   runTable(SYM_TBL,   sizeof(SYM_TBL)/sizeof(Chord),   m, true);
}

// Nav modundaki 8 tuşun karşılıkları
uint8_t navKeyFor(uint8_t m) {
  if (m == B_R) return KEY_UP_ARROW;
  if (m == B_Y) return KEY_DOWN_ARROW;
  if (m == B_E) return KEY_LEFT_ARROW;
  if (m == B_I) return KEY_RIGHT_ARROW;
  if (m == B_A) return KEY_HOME;
  if (m == B_T) return KEY_END;
  if (m == B_S) return KEY_PAGE_UP;
  if (m == B_O) return KEY_PAGE_DOWN;
  return 0;
}

// LOCK NAV modu: Tek tıkta bırakınca (immediate after release) basar;
// basılı tutunca 280 ms sonra 55 ms aralıkla seri tekrarlar.
// Böylece 5+ tuş Panic veya R+E+I çıkış kombosu basılırken araya ok tuşu kaçmaz.
void doNav(uint8_t m) {
  unsigned long now = millis();
  navM |= m;
  uint8_t k = navKeyFor(m);
  if (k && m == navM) {
    if (prevM != m) navHoldT = now;
    else if (now - navHoldT >= NAV_REPEAT_DELAY_MS && now - navRepT >= NAV_REPEAT_RATE_MS) {
      tapRaw(k, 0);
      navRepT = now;
      navRep = 1;
    }
  }
  if (m == 0 && navM != 0) {
    if (!navRep) {
      if (navM == (B_R|B_E|B_I)) lockedL = L_BASE;
      else { uint8_t rk = navKeyFor(navM); if (rk) tapRaw(rk, 0); }
    }
    navM = 0;
    navRep = 0;
  }
}

// LOCK MOUSE modu: Sol/sağ tık basılı tutularak metin seçme/sürükleme desteklenir.
// 4+ tuş algılandığında (Panic hazırlığı) hareket ve tıklama dondurulur.
void doMouse(uint8_t m) {
  if (m == (B_A|B_T|B_Y)) { clearAll(); panicWait = 1; return; }
  if (bitCount(m) >= 4) return;
  unsigned long now = millis();

  // Sol tık (A) ve Sağ tık (T): Yön tuşlarıyla aynı anda basılı tutulabilir (drag-select!)
  bool wantL = (m & B_A) && !(m & B_T);
  bool wantR = (m & B_T) && !(m & B_A);
  if (wantL) {
    if (!lBtnT) lBtnT = now;
    else if (!lDown && now - lBtnT >= MOUSE_CLICK_GUARD_MS) { Mouse.press(MOUSE_LEFT); lDown = 1; }
  } else {
    if (lDown) { Mouse.release(MOUSE_LEFT); lDown = 0; }
    lBtnT = 0;
  }
  if (wantR) {
    if (!rBtnT) rBtnT = now;
    else if (!rDown && now - rBtnT >= MOUSE_CLICK_GUARD_MS) { Mouse.press(MOUSE_RIGHT); rDown = 1; }
  } else {
    if (rDown) { Mouse.release(MOUSE_RIGHT); rDown = 0; }
    rBtnT = 0;
  }

  // İmleç ve tekerlek hareketi
  uint8_t moveMask = m & (B_R|B_Y|B_E|B_I|B_S|B_O);
  if (moveMask) {
    if (!mouseMoveT) mouseMoveT = now;
    if (now - mouseMoveT >= MOUSE_MOVE_GUARD_MS && now - lastMouse >= MOUSE_TICK_MS) {
      lastMouse = now;
      int dx = ((m & B_I) ? 6 : 0) - ((m & B_E) ? 6 : 0);
      int dy = ((m & B_Y) ? 6 : 0) - ((m & B_R) ? 6 : 0);
      int wh = ((m & B_S) ? 1 : 0) - ((m & B_O) ? 1 : 0);
      if (dx || dy || wh) Mouse.move(dx, dy, wh);
    }
  } else {
    mouseMoveT = 0;
  }
}

/**
 * ASİMETRİK HIZLI KENAR DEBOUNCE (Eager-Edge with Lockout):
 * - Bir pinin durumu değiştiğinde ve o pinin önceki sekme kilidi (lockoutUntil)
 *   dolmuşsa, yeni durumu 0 ms gecikmeyle ANINDA kabul eder.
 * - Hemen ardından o pini kısa süreliğine (basışta 12 ms, bırakışta 8 ms)
 *   kilitler; böylece mekanik switch yayının 2-5 ms'lik sekmesi (chatter)
 *   tamamen yoksayılır ama gerçek bırakış ANINDA (0 ms) aksiyon üretir!
 */
uint8_t readMask() {
  uint8_t m = 0;
  unsigned long now = millis();
  for (int i = 0; i < 8; i++) {
    bool r = digitalRead(PINS[i]);
    if (r != stableSt[i] && now >= lockoutUntil[i]) {
      stableSt[i] = r;
      lockoutUntil[i] = now + (r == LOW ? DEBOUNCE_PRESS_LOCKOUT_MS : DEBOUNCE_RELEASE_LOCKOUT_MS);
    }
    if (stableSt[i] == LOW) m |= (1 << i);
  }
  return m;
}

void setup() {
  for (int i = 0; i < 8; i++) pinMode(PINS[i], INPUT_PULLUP);
  Keyboard.begin();
  Mouse.begin();
}

void loop() {
  uint8_t rawM = readMask();

  // 1) KÜRESEL PANIC / CLEAR: Hangi modda olursan ol 5+ tuşa basınca her şeyi sıfırla
  if (bitCount(rawM) >= 5) { clearAll(); panicWait = 1; prevM = rawM; return; }
  if (panicWait) { if (rawM == 0) panicWait = 0; prevM = rawM; return; }

  // 2) ROLLOVER LEAK FİLTRESİ:
  // Hold tuşu alt-tuştan önce bırakıldıysa, hâlâ basılı kalan eski alt-tuşları
  // parmak tamamen kalkana kadar yoksay; ama yeni basılan tuşları hemen geçir!
  ignoreMask &= rawM;
  uint8_t m = rawM & ~ignoreMask;
  uint8_t rising = m & ~prevM;

  // 3) KİLİTLİ MODLAR (NAV / MOUSE)
  if (lockedL == L_NAV)   { doNav(m);   prevM = m; return; }
  if (lockedL == L_MOUSE) { doMouse(m); prevM = m; return; }

  // 4) E+R UZUN BASIŞTA SERİ SİLME (BACKSPACE AUTO-REPEAT)
  if (!holdAct && m == (B_E|B_R)) {
    if (prevM != (B_E|B_R)) bsStart = millis();
    else if (millis() - bsStart >= BS_REPEAT_DELAY_MS && millis() - bsLast >= BS_REPEAT_RATE_MS) {
      tapRaw(KEY_BACKSPACE, 0);
      bsLast = millis();
      bsRep = 1;
      chordM = 0;
    }
  } else if (bsRep) {
    if (m == 0) bsRep = 0;
    prevM = m;
    return;
  }

  // 5) HOLD KATMANI TETİKLEYİCİ (Tuşa özel ms eşiği)
  if (!holdAct) {
    if (prevM == 0 && (m == B_S || m == B_O || m == B_A || m == B_E)) {
      holdBit = m;
      holdStart = millis();
    } else if (m != holdBit) {
      // Başka bir tuş daha eklendiyse (örn. A+E kombosu) Hold adaylığını anında iptal et
      holdBit = 0;
    }
    if (holdBit && millis() - holdStart >= holdThresholdFor(holdBit)) {
      holdAct = 1;
      holdUsed = 0;
      chordM = 0;
      activeL = (holdBit == B_S) ? L_NUM : (holdBit == B_O) ? L_TR : (holdBit == B_A) ? L_PAREN : L_SYM;
    }
  }

  // 6) AKTİF HOLD KATMANI İŞLEYİCİ
  if (holdAct) {
    uint8_t sub = m & ~holdBit;
    uint8_t subRise = rising & ~holdBit;
    if (activeL == L_NUM) {
      // Sayı katmanında 7, 8, 9, 0 iki tuşlu olduğu için alt-tuş bırakıldığı an basar
      if (sub) { chordM |= sub; holdUsed = 1; }
      else if (chordM) { doHold(activeL, chordM); chordM = 0; }
    } else {
      // TR / Parantez / Sembol katmanlarında her tuş tekil olduğu için
      // alt-tuşa basıldığı an (subRise) dinamik ve kaydırmalı (rolling) basar
      if (subRise) {
        for (int i = 0; i < 8; i++) {
          if (subRise & (1 << i)) { doHold(activeL, 1 << i); holdUsed = 1; }
        }
      }
    }
    // Hold tuşu bırakıldı!
    if (!(m & holdBit)) {
      if (!holdUsed) doBase(holdBit); // Hiçbir alt-tuşa basılmadıysa kendi harfini (o/s/a/e) yaz!
      if (sub != 0) ignoreMask |= sub; // Alt-tuş hâlâ basılıysa taban katmana sızmasını engelle!
      holdAct = 0;
      activeL = L_BASE;
      holdBit = 0;
      chordM = 0;
    }
  } else {
    // 7) TABAN KATMAN: "IMMEDIATE ACTION AFTER RELEASE"
    // Basılı tüm tuşlar biriktirilir; parmaklar kalktığı (m == 0) İLK milisaniyede ateşlenir.
    chordM |= m;
    if (m == 0 && chordM != 0) {
      doBase(chordM);
      chordM = 0;
    }
  }
  prevM = m;
}

// ============================================================================
// BÖLÜM 3: OTOMATİK TEST KOŞUCUSU (TEST HARNESS)
// ============================================================================

// Belirli bir tuş maskesini verilen süre boyunca milisaniye milisaniye simüle eder
void step(uint8_t mask, unsigned long durationMs) {
  g_pinMask = mask;
  unsigned long end = g_millis + durationMs;
  while (g_millis < end) {
    loop();
    g_millis += 1;
  }
}

// Tüm donanım ve yazılım durumunu sıfırlar
void resetSim() {
  g_millis = 0;
  g_pinMask = 0;
  g_mouseLeftHeld = false;
  g_mouseRightHeld = false;
  g_events.clear();
  g_eventTs.clear();
  g_pressedKeys.clear();
  for (int i = 0; i < 8; i++) { stableSt[i] = 1; lockoutUntil[i] = 0; }
  prevM = 0;
  clearAll();
  panicWait = 0;
  setup();
  step(0, 20);
}

int fails = 0;
void check(const char* name, bool cond) {
  printf("[%s] %s\n", cond ? "PASS" : "FAIL", name);
  if (!cond) {
    fails++;
    printf("   Events (%zu):", g_events.size());
    for (size_t i = 0; i < g_events.size(); i++) {
      printf(" [%lums]%s", g_eventTs[i], g_events[i].c_str());
    }
    printf("\n");
  }
}

int main() {
  printf("=== ARTSEY v0.9 (TR) Edge-Case Simulator ===\n\n");

  // TEST 1: Maske çakışma denetimi (52 farklı kombonun hiçbiri aynı bit maskesini paylaşmamalı)
  {
    int counts[256] = {0};
    for (auto& c : BASE_TBL) counts[c.mask]++;
    uint8_t specials[] = {
      B_R|B_E|B_I, B_A|B_T|B_Y,
      B_E|B_R|B_Y, B_A|B_E|B_Y, B_A|B_E|B_R, B_O|B_S, B_T|B_O, B_R|B_Y, B_T|B_Y,
      B_E|B_R|B_T|B_S, B_A|B_Y|B_I|B_O, B_S|B_E, B_S|B_Y, B_S|B_I
    };
    for (auto s : specials) counts[s]++;
    bool noCollision = true;
    for (int i = 0; i < 256; i++) if (counts[i] > 1) { printf("COLLISION at mask %d\n", i); noCollision = false; }
    check("1. Zero mask collisions across all 52 Base/Shortcut/Mod combos", noCollision);
  }

  // TEST 2: Immediate Action After Release (Bırakışta 0 ms gecikme + 5 ms arayla hızlı art arda yazım)
  resetSim();
  step(B_A, 40);
  unsigned long releaseT = g_millis;
  step(0, 5);   // Sadece 5 ms ara! (Eski 20 ms debounce burada 'a' ile 'r'yi birleştirip 'f' yapıyordu!)
  step(B_R, 40);
  step(0, 15);
  bool fastOk = (g_events.size() == 2 && g_events[0] == "KEY:a" && g_events[1] == "KEY:r");
  bool zeroReleaseLag = (!g_eventTs.empty() && g_eventTs[0] <= releaseT + TAP_HOLD_MS + 1);
  check("2. Immediate action after release (0ms release lag, 5ms gap 'a'->'r' no fusion)", fastOk && zeroReleaseLag);

  // TEST 3: Mekanik tuş sekmesi (Contact Bounce) dayanıklılığı
  // Fiziksel switch basılırken 4 ms boyunca 1-0-1-0 titrer, bırakılırken yine 3 ms titrer -> sadece 1 harf çıkmalı
  resetSim();
  step(B_E, 1); step(0, 1); step(B_E, 1); step(0, 1); step(B_E, 35); // Basışta sekme
  step(0, 1); step(B_E, 1); step(0, 1); step(B_E, 1); step(0, 20);   // Bırakışta sekme
  check("3. Mechanical switch bounce (press + release chatter) -> exactly 1 'e'",
        g_events.size() == 1 && g_events[0] == "KEY:e");

  // TEST 4: Azaltılmış Hold süresi (O = 150 ms) ve boş bırakınca harf yazma
  resetSim();
  step(B_O, 155);            // 150 ms eşiği aşıldı -> TR katmanı aktif
  step(B_O | B_A, 25);       // 'ç' ('.' scancode) anında ateşlenir
  step(B_O, 15);
  step(0, 15);
  bool fastHoldOk = (g_events.size() == 1 && g_events[0] == "KEY:.");
  g_events.clear();
  step(B_O, 200);            // O basılı tutuldu ama hiçbir alt-tuşa basılmadan bırakıldı
  step(0, 15);
  bool emptyHoldOk = (g_events.size() == 1 && g_events[0] == "KEY:o");
  check("4. Reduced O-Hold (150ms) triggers TR layer + empty O-Hold outputs 'o'", fastHoldOk && emptyHoldOk);

  // TEST 5: Hold-Release Rollover Leak Koruması
  // Kullanıcı O basılı tutar -> A'ya basar ('ç' çıkar) -> O'yu A'dan 15 ms ÖNCE bırakır -> fazladan 'a' ÇIKMAMALI!
  resetSim();
  step(B_O, 160);
  step(B_O | B_A, 25);       // 'ç' çıkar
  step(B_A, 15);             // O bırakıldı ama A hâlâ basılı!
  step(0, 15);               // A şimdi bırakıldı
  check("5. Hold-release rollover leak guard (release O before A -> NO stray 'a')",
        g_events.size() == 1 && g_events[0] == "KEY:.");

  // TEST 6: Dinamik O-Hold kaydırmalı (overlapping roll) 6 Türkçe harf
  resetSim();
  step(B_O, 160);
  step(B_O|B_A, 25);
  step(B_O|B_A|B_R, 25); // Üst üste binen hızlı geçiş
  step(B_O|B_R, 25);
  step(B_O|B_T, 25);
  step(B_O|B_E, 25);
  step(B_O|B_Y, 25);
  step(B_O|B_I, 25);
  step(B_O, 20);
  step(0, 20);
  check("6. Dynamic O-Hold rolling taps -> 6 TR letters, no trailing 'o'", g_events.size() == 6);

  // TEST 7: Dinamik S-Hold sürekli sayı yazımı (1, 7, 0)
  resetSim();
  step(B_S, 170);
  step(B_S|B_A, 30); step(B_S, 20);           // 1
  step(B_S|B_A|B_R, 30); step(B_S, 20);       // 7
  step(B_S|B_Y|B_I, 30); step(B_S, 20);       // 0
  step(0, 20);
  check("7. Dynamic S-Hold (160ms) continuous 1, 7, 0 -> no trailing 's'",
        g_events.size()==3 && g_events[0]=="KEY:1" && g_events[1]=="KEY:7" && g_events[2]=="KEY:0");

  // TEST 8: Fare sol tık basılı tutarak sağa sürükleyip seçme (Drag-Select)
  resetSim();
  step(B_A|B_T|B_Y, 40); step(0, 20); // Mouse moduna gir
  step(B_A, 65);                      // Sol tık basılı (50 ms kalkanı geçer)
  step(B_A|B_I, 90);                  // Sol tık basılıyken sağa sürükle
  step(B_A, 25);                      // Sürüklemeyi durdur, sol tık hâlâ basılı
  step(0, 20);                        // Sol tıkı bırak
  bool sawDown=false, sawDragWithL1=false, sawUp=false;
  for (auto& e : g_events) {
    if (e == "M:L_DOWN") sawDown = true;
    if (e.find("M:MOVE(6,0,0,L=1)") != std::string::npos) sawDragWithL1 = true;
    if (e == "M:L_UP") sawUp = true;
  }
  check("8. Mouse left-click drag-select (A held + I right)", sawDown && sawDragWithL1 && sawUp);

  // TEST 9: Fare ve Nav modunda kademeli 5 tuş Panic/Clear (8 ms/parmak -> 0 kaçak aksiyon)
  resetSim();
  step(B_A|B_T|B_Y, 40); step(0, 20);
  g_events.clear();
  step(B_A, 8); step(B_A|B_R, 8); step(B_A|B_R|B_T, 8);
  step(B_A|B_R|B_T|B_S, 8); step(B_A|B_R|B_T|B_S|B_E, 30); step(0, 20);
  bool mousePanicOk = g_events.empty() && lockedL == L_BASE;

  resetSim();
  step(B_R|B_E|B_I, 40); step(0, 20);
  g_events.clear();
  step(B_R, 8); step(B_R|B_E, 8); step(B_R|B_E|B_Y, 8);
  step(B_R|B_E|B_Y|B_I, 8); step(B_R|B_E|B_Y|B_I|B_O, 30); step(0, 20);
  bool navPanicOk = g_events.empty() && lockedL == L_BASE;
  check("9. Staggered 5-key Panic/Clear in MOUSE & NAV (8ms/finger) -> ZERO stray actions",
        mousePanicOk && navPanicOk);

  // TEST 10: E+R kısa basış (1 BS), uzun basış (seri BS), E+R+Y (Ctrl+BS) ve O+S (Ctrl+Z)
  resetSim();
  step(B_E|B_R, 40); step(0, 20);
  bool shortOk = (g_events.size() == 1 && g_events[0] == "KEY:BS");
  g_events.clear();
  step(B_E|B_R, 520); step(0, 20);
  bool longOk = (g_events.size() >= 3 && g_events[0] == "KEY:BS");
  g_events.clear();
  step(B_E|B_R|B_Y, 40); step(0, 20);
  step(B_O|B_S, 40); step(0, 20);
  step(B_A|B_E|B_Y, 40); step(0, 20);
  bool shortcutsOk = (g_events.size()==3 &&
                      g_events[0]=="KEY:CTRL+BS" &&
                      g_events[1]=="KEY:CTRL+z" &&
                      g_events[2]=="KEY:SHIFT+ENTER");
  check("10. E+R tap/repeat + power shortcuts (CTRL+BS, CTRL+z, SHIFT+ENTER)",
        shortOk && longOk && shortcutsOk);

  // TEST 11: One-Shot Shift + normal harf (tek harf büyük, sonraki harf küçük olmalı)
  resetSim();
  step(B_E|B_R|B_T|B_S, 40); step(0, 15); // One-Shot Shift aç
  step(B_A, 30); step(0, 15);             // SHIFT+a
  step(B_R, 30); step(0, 15);             // r (Shift kapanmış olmalı)
  check("11. One-Shot Shift applies to 1st char only (SHIFT+a, then r)",
        g_events.size()==2 && g_events[0]=="KEY:SHIFT+a" && g_events[1]=="KEY:r");

  // BİLGİ (STRES TESTİ): Çok yavaş 5 tuş Panic (parmaklar arası 25 ms = toplam 100 ms)
  resetSim();
  step(B_A|B_T|B_Y, 40); step(0, 20);
  g_events.clear();
  step(B_A, 25); step(B_A|B_R, 25); step(B_A|B_R|B_T, 25);
  step(B_A|B_R|B_T|B_S, 25); step(B_A|B_R|B_T|B_S|B_E, 30); step(0, 20);
  printf("[INFO] 12. Stress test — very slow 5-key Clear in MOUSE (25ms/finger, 100ms spread): %zu stray events\n",
         g_events.size());
  for (auto& e : g_events) printf("   -> %s\n", e.c_str());

  printf("\nTOTAL FAILURES: %d\n", fails);
  return fails;
}
