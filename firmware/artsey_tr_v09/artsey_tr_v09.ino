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
