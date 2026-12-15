#include <Keyboard.h>
#include <Mouse.h>

#define TURKISH_Q_OS 1
const uint8_t PINS[8] = {4, 3, 8, 6, 5, 2, 9, 7}; // A, R, T, S, E, Y, I, O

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

bool rawSt[8]={1,1,1,1,1,1,1,1}, stableSt[8]={1,1,1,1,1,1,1,1};
unsigned long lastChg[8]={0}, holdStart=0, lastMouse=0;
uint8_t prevM=0, chordM=0, holdBit=0, lockedL=L_BASE, activeL=L_BASE;
bool holdAct=0, panicWait=0, lDown=0, rDown=0;
bool osShift=0, shiftLock=0, osCtrl=0, osAlt=0, osGui=0;

void clearAll() {
  Keyboard.releaseAll(); Mouse.release(MOUSE_LEFT); Mouse.release(MOUSE_RIGHT);
  lDown=rDown=0; osShift=shiftLock=osCtrl=osAlt=osGui=0;
  lockedL=activeL=L_BASE; holdAct=0; holdBit=chordM=0;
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

void doBase(uint8_t m) {
  if (m == (B_R|B_E|B_I)) { lockedL = L_NAV;   return; }
  if (m == (B_A|B_T|B_Y)) { lockedL = L_MOUSE; return; }
  if (m == (B_E|B_R|B_T|B_S)) { osShift = !osShift; return; }
  if (m == (B_A|B_Y|B_I|B_O)) { shiftLock = !shiftLock; return; }
  if (m == (B_S|B_E)) { osCtrl = !osCtrl; return; }
  if (m == (B_S|B_Y)) { osGui  = !osGui;  return; }
  if (m == (B_S|B_I)) { osAlt  = !osAlt;  return; }

  if (m == B_A) sendMapped('a', 0);
  else if (m == B_R) sendMapped('r', 0);
  else if (m == B_T) sendMapped('t', 0);
  else if (m == B_S) sendMapped('s', 0);
  else if (m == B_E) sendMapped('e', 0);
  else if (m == B_Y) sendMapped('y', 0);
  else if (m == B_I) sendMapped('i', 0);
  else if (m == B_O) sendMapped('o', 0);
  else if (m == (B_E|B_O)) sendMapped('b', 0);
  else if (m == (B_E|B_Y)) sendMapped('c', 0);
  else if (m == (B_A|B_R|B_T)) sendMapped('d', 0);
  else if (m == (B_A|B_R)) sendMapped('f', 0);
  else if (m == (B_R|B_T)) sendMapped('g', 0);
  else if (m == (B_E|B_I)) sendMapped('h', 0);
  else if (m == (B_T|B_S)) sendMapped('j', 0);
  else if (m == (B_Y|B_O)) sendMapped('k', 0);
  else if (m == (B_E|B_Y|B_I)) sendMapped('l', 0);
  else if (m == (B_Y|B_I|B_O)) sendMapped('m', 0);
  else if (m == (B_I|B_O)) sendMapped('n', 0);
  else if (m == (B_E|B_I|B_O)) sendMapped('p', 0);
  else if (m == (B_A|B_T|B_S)) sendMapped('q', 0);
  else if (m == (B_Y|B_I)) sendMapped('u', 0);
  else if (m == (B_R|B_S)) sendMapped('v', 0);
  else if (m == (B_A|B_S)) sendMapped('w', 0);
  else if (m == (B_R|B_T|B_S)) sendMapped('x', 0);
  else if (m == (B_A|B_R|B_T|B_S)) sendMapped('z', 0);
  else if (m == (B_E|B_Y|B_I|B_O)) sendMapped(' ', 0);
  else if (m == (B_A|B_E)) sendMapped(KEY_RETURN, 0);
  else if (m == (B_E|B_R)) sendMapped(KEY_BACKSPACE, 0);
  else if (m == (B_I|B_R)) sendMapped(KEY_DELETE, 0);
  else if (m == (B_A|B_R|B_O)) sendMapped(KEY_ESC, 0);
  else if (m == (B_A|B_R|B_T|B_O)) sendMapped(KEY_TAB, 0);
  else if (m == (B_A|B_Y)) sendMapped(',', 0);
  else if (m == (B_A|B_I)) sendMapped('.', 0);
  else if (m == (B_A|B_O)) sendMapped('/', 0);
  else if (m == (B_A|B_Y|B_I)) sendMapped('\'', 0);
  else if (m == (B_T|B_I)) sendMapped('!', 0);
  else if (m == (B_A|B_T|B_I)) sendMapped('?', 0);
}

void doHold(uint8_t l, uint8_t m) {
  if (l == L_NUM) {
    if (m == B_A) tapRaw('1', 0);
    else if (m == B_R) tapRaw('2', 0);
    else if (m == B_T) tapRaw('3', 0);
    else if (m == B_E) tapRaw('4', 0);
    else if (m == B_Y) tapRaw('5', 0);
    else if (m == B_I) tapRaw('6', 0);
  } else if (l == L_TR) {
    if (m == B_A) tapRaw('.', 0);
    else if (m == B_R) tapRaw('[', 0);
    else if (m == B_T) tapRaw('i', 0);
    else if (m == B_E) tapRaw(',', 0);
    else if (m == B_Y) tapRaw(';', 0);
    else if (m == B_I) tapRaw(']', 0);
  } else if (l == L_PAREN) {
#if TURKISH_Q_OS
    if (m == B_R) tapRaw('8', M_SHIFT);
    else if (m == B_T) tapRaw('8', M_ALTGR);
    else if (m == B_S) tapRaw('7', M_ALTGR);
    else if (m == B_Y) tapRaw('9', M_SHIFT);
    else if (m == B_I) tapRaw('9', M_ALTGR);
    else if (m == B_O) tapRaw('0', M_ALTGR);
#else
    if (m == B_R) tapRaw('(', 0);
    else if (m == B_T) tapRaw('[', 0);
    else if (m == B_S) tapRaw('{', 0);
    else if (m == B_Y) tapRaw(')', 0);
    else if (m == B_I) tapRaw(']', 0);
    else if (m == B_O) tapRaw('}', 0);
#endif
  } else if (l == L_SYM) {
#if TURKISH_Q_OS
    if (m == B_A) tapRaw('3', M_ALTGR);
    else if (m == B_R) tapRaw('\\', M_ALTGR);
    else if (m == B_T) tapRaw('\\', M_SHIFT);
    else if (m == B_S) tapRaw('-', M_ALTGR);
    else if (m == B_Y) tapRaw('q', M_ALTGR);
    else if (m == B_I) tapRaw('=', 0);
    else if (m == B_O) tapRaw('0', M_SHIFT);
#else
    if (m == B_A) tapRaw('#', 0);
    else if (m == B_R) tapRaw('`', 0);
    else if (m == B_T) tapRaw(';', 0);
    else if (m == B_S) tapRaw('\\', 0);
    else if (m == B_Y) tapRaw('@', 0);
    else if (m == B_I) tapRaw('-', 0);
    else if (m == B_O) tapRaw('=', 0);
#endif
  }
}

void doNav(uint8_t m) {
  if (m == (B_R|B_E|B_I)) { lockedL = L_BASE; panicWait = 1; return; }
  if (m != prevM && m != 0) {
    if (m == B_R) tapRaw(KEY_UP_ARROW, 0);
    else if (m == B_Y) tapRaw(KEY_DOWN_ARROW, 0);
    else if (m == B_E) tapRaw(KEY_LEFT_ARROW, 0);
    else if (m == B_I) tapRaw(KEY_RIGHT_ARROW, 0);
    else if (m == B_A) tapRaw(KEY_HOME, 0);
    else if (m == B_T) tapRaw(KEY_END, 0);
    else if (m == B_S) tapRaw(KEY_PAGE_UP, 0);
    else if (m == B_O) tapRaw(KEY_PAGE_DOWN, 0);
  }
}

void doMouse(uint8_t m) {
  if (m == (B_A|B_T|B_Y)) { clearAll(); panicWait = 1; return; }
  if (m == B_A) { if (!lDown) { Mouse.press(MOUSE_LEFT); lDown = 1; } }
  else if (lDown) { Mouse.release(MOUSE_LEFT); lDown = 0; }
  if (m == B_T) { if (!rDown) { Mouse.press(MOUSE_RIGHT); rDown = 1; } }
  else if (rDown) { Mouse.release(MOUSE_RIGHT); rDown = 0; }

  unsigned long now = millis();
  if (now - lastMouse >= 12) {
    lastMouse = now;
    int dx = ((m & B_I) ? 6 : 0) - ((m & B_E) ? 6 : 0);
    int dy = ((m & B_Y) ? 6 : 0) - ((m & B_R) ? 6 : 0);
    int wh = ((m & B_S) ? 1 : 0) - ((m & B_O) ? 1 : 0);
    if (dx || dy || wh) Mouse.move(dx, dy, wh);
  }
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
  if (m == 0xFF) { clearAll(); panicWait = 1; prevM = m; return; }
  if (panicWait) { if (m == 0) panicWait = 0; prevM = m; return; }
  if (lockedL == L_NAV)   { doNav(m);   prevM = m; return; }
  if (lockedL == L_MOUSE) { doMouse(m); prevM = m; return; }

  if (!holdAct) {
    if (prevM == 0 && (m==B_S || m==B_O || m==B_A || m==B_E)) { holdBit = m; holdStart = millis(); }
    else if (m != holdBit) holdBit = 0;
    if (holdBit && millis() - holdStart >= 220) {
      holdAct = 1; chordM = 0;
      activeL = (holdBit==B_S) ? L_NUM : (holdBit==B_O) ? L_TR : (holdBit==B_A) ? L_PAREN : L_SYM;
    }
  }

  if (holdAct) {
    uint8_t sub = m & ~holdBit;
    if (sub) { chordM |= sub; }
    else if (chordM) { doHold(activeL, chordM); chordM = 0; }
    if (!(m & holdBit)) {
      holdAct = 0; activeL = L_BASE; holdBit = 0; chordM = 0;
    }
  } else {
    chordM |= m;
    if (m == 0 && chordM != 0) { doBase(chordM); chordM = 0; }
  }
  prevM = m;
}
