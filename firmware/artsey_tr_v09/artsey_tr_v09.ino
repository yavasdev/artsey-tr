/*
 * ============================================================================
 * ARTSEY.IO v0.9 (Sağ El - Türkçe Q) Arduino Pro Micro USB HID Firmware
 * ============================================================================
 *
 * Kart: Arduino Pro Micro 5V (ATmega32U4)
 * Pin Dizilimi {A, R, T, S, E, Y, I, O}: {4, 3, 8, 6, 5, 2, 9, 7} (INPUT_PULLUP)
 *
 * MİMARİ ÖZETİ ("Immediate Action After Release" Felsefesi):
 *   - Asimetrik Hızlı Kenar Debounce (Eager-Edge with Lockout):
 *     İlk kenar değişimini 0 ms gecikmeyle anında kabul eder, ardından yalnızca
 *     mekanik yay sekmesi (bounce) süresince (basışta 12 ms, bırakışta 8 ms)
 *     pini kilitleyerek gürültüyü yutar.
 *   - Tuşa Özel Hold Süreleri:
 *     O (TR harfler: 150 ms), S (Sayılar: 160 ms), A/E (Parantez/Sembol: 180 ms).
 *   - Rollover Leak (Taşma) Koruması (`ignoreMask`):
 *     Hold tuşu alt-tuştan erken bırakıldığında hâlâ basılı kalan alt-tuşun
 *     taban katmana sızıp fazladan harf basmasını engeller.
 */

#include <Keyboard.h>
#include <Mouse.h>

// İşletim sistemi Türkçe Q ise 1, US QWERTY ise 0 yapılır.
// Arduino Keyboard.h her zaman US scancode gönderdiği için, Türkçe Q'da
// doğru karakterin çıkması adına tuş eşleme (mapping) katmanı kullanılır.
#define TURKISH_Q_OS 1

// Doğrulanmış Pro Micro pin dizilimi: {A, R, T, S, E, Y, I, O}
const uint8_t PINS[8] = {4, 3, 8, 6, 5, 2, 9, 7};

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

// Veri odaklı (Data-Driven) Kombo Tablosu Yapısı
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
 * İlk kenar değişimini 0 ms gecikmeyle ANINDA kabul eder, ardından pini
 * basışta 12 ms / bırakışta 8 ms kilitleyerek mekanik sekmeyi (bounce) yutar.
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
    chordM |= m;
    if (m == 0 && chordM != 0) {
      doBase(chordM);
      chordM = 0;
    }
  }
  prevM = m;
}
