/**
 * ============================================================================
 * ARTSEY.IO v0.9 (Sağ El - Türkçe Q) Firmware & Kenar Durum (Edge-Case) Simülatörü
 * ============================================================================
 *
 * DERLEME VE ÇALIŞTIRMA:
 *   g++ -std=c++17 -Wall -Wextra -O2 simulator/artsey_simulator.cpp -o simulator/artsey_simulator
 *   ./simulator/artsey_simulator
 */

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// ============================================================================
// BÖLÜM 1: MOCK (SAHTE) ARDUINO DONANIM & USB HID KATMANI
// ============================================================================
#define INPUT_PULLUP 2
#define LOW 0
#define HIGH 1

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

static unsigned long g_millis = 0;
static uint8_t g_pinMask = 0;
static bool g_mouseLeftHeld = false;
static bool g_mouseRightHeld = false;
static std::vector<std::string> g_events;
static std::vector<unsigned long> g_eventTs;
static std::vector<uint8_t> g_pressedKeys;

unsigned long millis() { return g_millis; }
void delay(unsigned long ms) { g_millis += ms; }

const uint8_t PINS[8] = {4, 3, 8, 6, 5, 2, 9, 7};

int digitalRead(uint8_t pin) {
  for (int i = 0; i < 8; i++) {
    if (PINS[i] == pin) return (g_pinMask & (1 << i)) ? LOW : HIGH;
  }
  return HIGH;
}
void pinMode(uint8_t, uint8_t) {}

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

void recordEvent(const std::string& ev) {
  g_events.push_back(ev);
  g_eventTs.push_back(g_millis);
}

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
// BÖLÜM 2: ASIL ARTSEY FIRMWARE MANTIĞI (FIRMWARE UNDER TEST)
// ============================================================================
#define TURKISH_Q_OS 1

#define B_A 1
#define B_R 2
#define B_T 4
#define B_S 8
#define B_E 16
#define B_Y 32
#define B_I 64
#define B_O 128

#define L_BASE 0
#define L_NUM 1
#define L_PAREN 2
#define L_SYM 3
#define L_TR 4
#define L_NAV 5
#define L_MOUSE 6
#define M_NONE 0
#define M_SHIFT 1
#define M_ALTGR 2

struct Chord { uint8_t mask; uint8_t key; uint8_t mod; };

const Chord BASE_TBL[] = {
  {B_A,'a',0},{B_R,'r',0},{B_T,'t',0},{B_S,'s',0},{B_E,'e',0},{B_Y,'y',0},{B_I,'i',0},{B_O,'o',0},
  {B_E|B_O,'b',0},{B_E|B_Y,'c',0},{B_A|B_R|B_T,'d',0},{B_A|B_R,'f',0},{B_R|B_T,'g',0},{B_E|B_I,'h',0},
  {B_T|B_S,'j',0},{B_Y|B_O,'k',0},{B_E|B_Y|B_I,'l',0},{B_Y|B_I|B_O,'m',0},{B_I|B_O,'n',0},{B_E|B_I|B_O,'p',0},
  {B_A|B_T|B_S,'q',0},{B_Y|B_I,'u',0},{B_R|B_S,'v',0},{B_A|B_S,'w',0},{B_R|B_T|B_S,'x',0},{B_A|B_R|B_T|B_S,'z',0},
  {B_E|B_Y|B_I|B_O,' ',0},{B_A|B_E,KEY_RETURN,0},{B_E|B_R,KEY_BACKSPACE,0},{B_I|B_R,KEY_DELETE,0},
  {B_A|B_R|B_O,KEY_ESC,0},{B_A|B_R|B_T|B_O,KEY_TAB,0},
  {B_A|B_Y,',',0},{B_A|B_I,'.',0},{B_A|B_O,'/',0},{B_A|B_Y|B_I,'\'',0},{B_T|B_I,'!',0},{B_A|B_T|B_I,'?',0}
};

const Chord NUM_TBL[] = {
  {B_A,'1',0},{B_R,'2',0},{B_T,'3',0},{B_E,'4',0},{B_Y,'5',0},{B_I,'6',0},
  {B_A|B_R,'7',0},{B_R|B_T,'8',0},{B_E|B_Y,'9',0},{B_Y|B_I,'0',0}
};

const Chord TR_TBL[] = {
  {B_A,'.',0},{B_R,'[',0},{B_T,'i',0},{B_E,',',0},{B_Y,';',0},{B_I,']',0}
};

const Chord PAREN_TBL[] = {
#if TURKISH_Q_OS
  {B_R,'8',M_SHIFT},{B_T,'8',M_ALTGR},{B_S,'7',M_ALTGR},{B_Y,'9',M_SHIFT},{B_I,'9',M_ALTGR},{B_O,'0',M_ALTGR}
#else
  {B_R,'(',0},{B_T,'[',0},{B_S,'{',0},{B_Y,')',0},{B_I,']',0},{B_O,'}',0}
#endif
};

const Chord SYM_TBL[] = {
#if TURKISH_Q_OS
  {B_A,'3',M_ALTGR},{B_R,'\\',M_ALTGR},{B_T,'\\',M_SHIFT},{B_S,'-',M_ALTGR},{B_Y,'q',M_ALTGR},{B_I,'=',0},{B_O,'0',M_SHIFT}
#else
  {B_A,'#',0},{B_R,'`',0},{B_T,';',0},{B_S,'\\',0},{B_Y,'@',0},{B_I,'-',0},{B_O,'=',0}
#endif
};

bool rawSt[8]={1,1,1,1,1,1,1,1}, stableSt[8]={1,1,1,1,1,1,1,1};
unsigned long lastChg[8]={0}, holdStart=0, lastMouse=0, bsStart=0, bsLast=0;
unsigned long lBtnT=0, rBtnT=0, mouseMoveT=0, navHoldT=0, navRepT=0;
uint8_t prevM=0, chordM=0, holdBit=0, navM=0, lockedL=L_BASE, activeL=L_BASE;
bool holdAct=0, holdUsed=0, panicWait=0, bsRep=0, lDown=0, rDown=0, navRep=0;
bool osShift=0, shiftLock=0, osCtrl=0, osAlt=0, osGui=0;

uint8_t bitCount(uint8_t x) { uint8_t c=0; while (x) { c += (x & 1); x >>= 1; } return c; }

void clearAll() {
  Keyboard.releaseAll(); Mouse.release(MOUSE_LEFT); Mouse.release(MOUSE_RIGHT);
  lDown=rDown=0; lBtnT=rBtnT=mouseMoveT=0; osShift=shiftLock=osCtrl=osAlt=osGui=0;
  lockedL=activeL=L_BASE; holdAct=holdUsed=bsRep=navRep=0; holdBit=chordM=navM=0;
}

void tapCombo(uint8_t modKey, uint8_t k) {
  Keyboard.press(modKey); Keyboard.press(k); delay(8); Keyboard.releaseAll();
}

void tapRaw(uint8_t k, uint8_t mod) {
  if (mod == M_ALTGR) Keyboard.press(KEY_RIGHT_ALT);
  else if (osShift || shiftLock || mod == M_SHIFT) Keyboard.press(KEY_LEFT_SHIFT);
  if (osCtrl) Keyboard.press(KEY_LEFT_CTRL);
  if (osAlt)  Keyboard.press(KEY_LEFT_ALT);
  if (osGui)  Keyboard.press(KEY_LEFT_GUI);
  Keyboard.press(k); delay(8); Keyboard.releaseAll();
  osShift = osCtrl = osAlt = osGui = 0;
}

void sendMapped(uint8_t k, uint8_t mod) {
#if TURKISH_Q_OS
  if (k == 'i')  { tapRaw('\'', mod);     return; }
  if (k == '.')  { tapRaw('/',  0);       return; }
  if (k == ',')  { tapRaw('\\', 0);       return; }
  if (k == '/')  { tapRaw('7',  M_SHIFT); return; }
  if (k == '!')  { tapRaw('1',  M_SHIFT); return; }
  if (k == '?')  { tapRaw('-',  M_SHIFT); return; }
  if (k == '\'') { tapRaw('2',  M_SHIFT); return; }
#endif
  tapRaw(k, mod);
}

void runTable(const Chord* t, size_t n, uint8_t m, bool raw) {
  for (size_t i=0; i<n; i++) if (t[i].mask == m) {
    if (raw) tapRaw(t[i].key, t[i].mod); else sendMapped(t[i].key, t[i].mod);
    return;
  }
}

void doBase(uint8_t m) {
  if (m == (B_R|B_E|B_I)) { lockedL = L_NAV;   return; }
  if (m == (B_A|B_T|B_Y)) { lockedL = L_MOUSE; return; }
  if (m == (B_E|B_R|B_Y)) { tapCombo(KEY_LEFT_CTRL,  KEY_BACKSPACE); return; }
  if (m == (B_A|B_E|B_Y)) { tapCombo(KEY_LEFT_SHIFT, KEY_RETURN);    return; }
  if (m == (B_A|B_E|B_R)) { tapCombo(KEY_LEFT_CTRL,  'a');           return; }
  if (m == (B_O|B_S))     { tapCombo(KEY_LEFT_CTRL,  'z');           return; }
  if (m == (B_T|B_O))     { tapCombo(KEY_LEFT_CTRL,  'y');           return; }
  if (m == (B_R|B_Y))     { tapCombo(KEY_LEFT_CTRL,  'c');           return; }
  if (m == (B_T|B_Y))     { tapCombo(KEY_LEFT_CTRL,  'v');           return; }
  if (m == (B_E|B_R|B_T|B_S)) { osShift = !osShift; return; }
  if (m == (B_A|B_Y|B_I|B_O)) { shiftLock = !shiftLock; return; }
  if (m == (B_S|B_E)) { osCtrl = !osCtrl; return; }
  if (m == (B_S|B_Y)) { osGui  = !osGui;  return; }
  if (m == (B_S|B_I)) { osAlt  = !osAlt;  return; }
  runTable(BASE_TBL, sizeof(BASE_TBL)/sizeof(Chord), m, false);
}

void doHold(uint8_t l, uint8_t m) {
  if (l == L_NUM)   runTable(NUM_TBL,   sizeof(NUM_TBL)/sizeof(Chord),   m, true);
  if (l == L_TR)    runTable(TR_TBL,    sizeof(TR_TBL)/sizeof(Chord),    m, true);
  if (l == L_PAREN) runTable(PAREN_TBL, sizeof(PAREN_TBL)/sizeof(Chord), m, true);
  if (l == L_SYM)   runTable(SYM_TBL,   sizeof(SYM_TBL)/sizeof(Chord),   m, true);
}

uint8_t navKeyFor(uint8_t m) {
  if (m == B_R) return KEY_UP_ARROW;    if (m == B_Y) return KEY_DOWN_ARROW;
  if (m == B_E) return KEY_LEFT_ARROW;  if (m == B_I) return KEY_RIGHT_ARROW;
  if (m == B_A) return KEY_HOME;        if (m == B_T) return KEY_END;
  if (m == B_S) return KEY_PAGE_UP;     if (m == B_O) return KEY_PAGE_DOWN;
  return 0;
}

void doNav(uint8_t m) {
  unsigned long now = millis(); navM |= m;
  uint8_t k = navKeyFor(m);
  if (k && m == navM) {
    if (prevM != m) navHoldT = now;
    else if (now - navHoldT >= 300 && now - navRepT >= 60) {
      tapRaw(k, 0); navRepT = now; navRep = 1;
    }
  }
  if (m == 0 && navM != 0) {
    if (!navRep) {
      if (navM == (B_R|B_E|B_I)) lockedL = L_BASE;
      else { uint8_t rk = navKeyFor(navM); if (rk) tapRaw(rk, 0); }
    }
    navM = 0; navRep = 0;
  }
}

void doMouse(uint8_t m) {
  if (m == (B_A|B_T|B_Y)) { clearAll(); panicWait = 1; return; }
  if (bitCount(m) >= 4) return;
  unsigned long now = millis();

  bool wantL = (m & B_A) && !(m & B_T);
  bool wantR = (m & B_T) && !(m & B_A);
  if (wantL) { if (!lBtnT) lBtnT = now; else if (!lDown && now - lBtnT >= 50) { Mouse.press(MOUSE_LEFT); lDown = 1; } }
  else { if (lDown) { Mouse.release(MOUSE_LEFT); lDown = 0; } lBtnT = 0; }
  if (wantR) { if (!rBtnT) rBtnT = now; else if (!rDown && now - rBtnT >= 50) { Mouse.press(MOUSE_RIGHT); rDown = 1; } }
  else { if (rDown) { Mouse.release(MOUSE_RIGHT); rDown = 0; } rBtnT = 0; }

  uint8_t moveMask = m & (B_R|B_Y|B_E|B_I|B_S|B_O);
  if (moveMask) {
    if (!mouseMoveT) mouseMoveT = now;
    if (now - mouseMoveT >= 45 && now - lastMouse >= 12) {
      lastMouse = now;
      int dx = ((m & B_I) ? 6 : 0) - ((m & B_E) ? 6 : 0);
      int dy = ((m & B_Y) ? 6 : 0) - ((m & B_R) ? 6 : 0);
      int wh = ((m & B_S) ? 1 : 0) - ((m & B_O) ? 1 : 0);
      if (dx || dy || wh) Mouse.move(dx, dy, wh);
    }
  } else mouseMoveT = 0;
}

uint8_t readMask() {
  uint8_t m = 0; unsigned long now = millis();
  for (int i=0; i<8; i++) {
    bool r = digitalRead(PINS[i]);
    if (r != rawSt[i]) { rawSt[i] = r; lastChg[i] = now; }
    if (now - lastChg[i] >= 20) stableSt[i] = rawSt[i];
    if (stableSt[i] == LOW) m |= (1 << i);
  }
  return m;
}

void setup() {
  for (int i=0; i<8; i++) pinMode(PINS[i], INPUT_PULLUP);
  Keyboard.begin(); Mouse.begin();
}

void loop() {
  uint8_t m = readMask();
  uint8_t rising = m & ~prevM;
  if (bitCount(m) >= 5) { clearAll(); panicWait = 1; prevM = m; return; }
  if (panicWait) { if (m == 0) panicWait = 0; prevM = m; return; }
  if (lockedL == L_NAV)   { doNav(m);   prevM = m; return; }
  if (lockedL == L_MOUSE) { doMouse(m); prevM = m; return; }

  if (!holdAct && m == (B_E|B_R)) {
    if (prevM != (B_E|B_R)) bsStart = millis();
    else if (millis() - bsStart >= 350 && millis() - bsLast >= 65) {
      tapRaw(KEY_BACKSPACE, 0); bsLast = millis(); bsRep = 1; chordM = 0;
    }
  } else if (bsRep) { if (m == 0) bsRep = 0; prevM = m; return; }

  if (!holdAct) {
    if (prevM == 0 && (m==B_S || m==B_O || m==B_A || m==B_E)) { holdBit = m; holdStart = millis(); }
    else if (m != holdBit) holdBit = 0;
    if (holdBit && millis() - holdStart >= 220) {
      holdAct = 1; holdUsed = 0; chordM = 0;
      activeL = (holdBit==B_S) ? L_NUM : (holdBit==B_O) ? L_TR : (holdBit==B_A) ? L_PAREN : L_SYM;
    }
  }

  if (holdAct) {
    uint8_t sub = m & ~holdBit;
    uint8_t subRise = rising & ~holdBit;
    if (activeL == L_NUM) {
      if (sub) { chordM |= sub; holdUsed = 1; }
      else if (chordM) { doHold(activeL, chordM); chordM = 0; }
    } else if (subRise) {
      for (int i=0; i<8; i++) if (subRise & (1 << i)) { doHold(activeL, 1 << i); holdUsed = 1; }
    }
    if (!(m & holdBit)) {
      if (!holdUsed) doBase(holdBit);
      holdAct = 0; activeL = L_BASE; holdBit = 0; chordM = 0;
    }
  } else {
    chordM |= m;
    if (m == 0 && chordM != 0) { doBase(chordM); chordM = 0; }
  }
  prevM = m;
}

// ============================================================================
// BÖLÜM 3: OTOMATİK TEST KOŞUCUSU (TEST HARNESS)
// ============================================================================
void step(uint8_t mask, unsigned long durationMs) {
  g_pinMask = mask;
  unsigned long end = g_millis + durationMs;
  while (g_millis < end) {
    loop();
    g_millis += 1;
  }
}

void resetSim() {
  g_millis = 0;
  g_pinMask = 0;
  g_mouseLeftHeld = false;
  g_mouseRightHeld = false;
  g_events.clear();
  g_eventTs.clear();
  g_pressedKeys.clear();
  for (int i = 0; i < 8; i++) { rawSt[i] = 1; stableSt[i] = 1; lastChg[i] = 0; }
  prevM = 0;
  clearAll();
  panicWait = 0;
  setup();
  step(0, 30);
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

  // TEST 1: Maske çakışma denetimi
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

  // TEST 2: Boş bırakılan Hold tuşu kendi harfini yazar
  resetSim();
  step(B_O, 260);
  step(0, 30);
  check("2. Empty O-Hold outputs 'o'", g_events.size() == 1 && g_events[0] == "KEY:o");

  // TEST 3: Dinamik O-Hold kaydırmalı 6 Türkçe harf
  resetSim();
  step(B_O, 260);
  step(B_O|B_A, 35);
  step(B_O|B_A|B_R, 35);
  step(B_O|B_R, 35);
  step(B_O|B_T, 35);
  step(B_O|B_E, 35);
  step(B_O|B_Y, 35);
  step(B_O|B_I, 35);
  step(B_O, 30);
  step(0, 30);
  check("3. Dynamic O-Hold rolling taps -> 6 TR letters, no trailing 'o'", g_events.size() == 6);

  // TEST 4: Dinamik S-Hold sürekli sayı yazımı (1, 7, 0)
  resetSim();
  step(B_S, 260);
  step(B_S|B_A, 40); step(B_S, 30);
  step(B_S|B_A|B_R, 40); step(B_S, 30);
  step(B_S|B_Y|B_I, 40); step(B_S, 30);
  step(0, 30);
  check("4. Dynamic S-Hold continuous 1, 7, 0 -> no trailing 's'",
        g_events.size()==3 && g_events[0]=="KEY:1" && g_events[1]=="KEY:7" && g_events[2]=="KEY:0");

  // TEST 5: Fare sol tık basılı tutarak sağa sürükleyip seçme (Drag-Select)
  resetSim();
  step(B_A|B_T|B_Y, 50); step(0, 30);
  step(B_A, 85);
  step(B_A|B_I, 100);
  step(B_A, 35);
  step(0, 30);
  bool sawDown=false, sawDragWithL1=false, sawUp=false;
  for (auto& e : g_events) {
    if (e == "M:L_DOWN") sawDown = true;
    if (e.find("M:MOVE(6,0,0,L=1)") != std::string::npos) sawDragWithL1 = true;
    if (e == "M:L_UP") sawUp = true;
  }
  check("5. Mouse left-click drag-select (A held + I right)", sawDown && sawDragWithL1 && sawUp);

  // TEST 6: Fare ve Nav modunda kademeli 5 tuş Panic/Clear
  resetSim();
  step(B_A|B_T|B_Y, 50); step(0, 30);
  g_events.clear();
  step(B_A, 8); step(B_A|B_R, 8); step(B_A|B_R|B_T, 8);
  step(B_A|B_R|B_T|B_S, 8); step(B_A|B_R|B_T|B_S|B_E, 40); step(0, 30);
  bool mousePanicOk = g_events.empty() && lockedL == L_BASE;

  resetSim();
  step(B_R|B_E|B_I, 50); step(0, 30);
  g_events.clear();
  step(B_R, 8); step(B_R|B_E, 8); step(B_R|B_E|B_Y, 8);
  step(B_R|B_E|B_Y|B_I, 8); step(B_R|B_E|B_Y|B_I|B_O, 40); step(0, 30);
  bool navPanicOk = g_events.empty() && lockedL == L_BASE;
  check("6. Staggered 5-key Panic/Clear in MOUSE & NAV (8ms/finger) -> ZERO stray actions",
        mousePanicOk && navPanicOk);

  // TEST 7: E+R kısa basış, uzun basış ve kısayollar
  resetSim();
  step(B_E|B_R, 50); step(0, 30);
  bool shortOk = (g_events.size() == 1 && g_events[0] == "KEY:BS");
  g_events.clear();
  step(B_E|B_R, 560); step(0, 30);
  bool longOk = (g_events.size() >= 3 && g_events[0] == "KEY:BS");
  g_events.clear();
  step(B_E|B_R|B_Y, 50); step(0, 30);
  step(B_O|B_S, 50); step(0, 30);
  step(B_A|B_E|B_Y, 50); step(0, 30);
  bool shortcutsOk = (g_events.size()==3 &&
                      g_events[0]=="KEY:CTRL+BS" &&
                      g_events[1]=="KEY:CTRL+z" &&
                      g_events[2]=="KEY:SHIFT+ENTER");
  check("7. E+R tap/repeat + power shortcuts (CTRL+BS, CTRL+z, SHIFT+ENTER)",
        shortOk && longOk && shortcutsOk);

  // TEST 8: One-Shot Shift
  resetSim();
  step(B_E|B_R|B_T|B_S, 50); step(0, 30);
  step(B_A, 40); step(0, 30);
  step(B_R, 40); step(0, 30);
  check("8. One-Shot Shift applies to 1st char only (SHIFT+a, then r)",
        g_events.size()==2 && g_events[0]=="KEY:SHIFT+a" && g_events[1]=="KEY:r");

  printf("\nTOTAL FAILURES: %d\n", fails);
  return fails;
}
