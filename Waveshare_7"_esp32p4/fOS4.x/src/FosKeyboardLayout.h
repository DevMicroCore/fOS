#pragma once
#include <stdint.h>

namespace fos_keyboard {
enum Layout : uint8_t { German, US, UK, French, Count };
// USB HID usage IDs describe physical positions, not characters.
inline uint16_t character(Layout layout, uint8_t key, uint8_t mods, bool caps, bool num) {
  const bool shift = mods & 0x22, altgr = mods & 0x40;
  if ((mods & 0x88) || (mods & 0x04) || ((mods & 0x11) && !altgr)) return 0;
  if (altgr) {
    if (layout == German) {
      switch (key) {
        case 0x14: return '@'; case 0x08: return 0x20ac; case 0x10: return 0xb5;
        case 0x1f: return 0xb2; case 0x20: return 0xb3; case 0x24: return '{';
        case 0x25: return '['; case 0x26: return ']'; case 0x27: return '}';
        case 0x2d: return '\\'; case 0x30: return '~'; case 0x64: return '|';
      }
    } else if (layout == French) {
      switch (key) {
        case 0x08: return 0x20ac; case 0x1f: return '~'; case 0x20: return '#';
        case 0x21: return '{'; case 0x22: return '['; case 0x23: return '|';
        case 0x24: return '`'; case 0x25: return '\\'; case 0x26: return '^';
        case 0x27: return '@'; case 0x2d: return ']'; case 0x2e: return '}';
      }
    } else if (layout == UK && key == 0x21) return 0x20ac;
    return 0;
  }
  if (key >= 4 && key <= 29) {
    char c = 'a' + key - 4;
    if (layout == German) { if (c == 'y') c = 'z'; else if (c == 'z') c = 'y'; }
    if (layout == French) {
      switch(c) { case 'a': c='q'; break; case 'q': c='a'; break;
        case 'w': c='z'; break; case 'z': c='w'; break; case 'm': return shift ? '?' : ','; }
    }
    return shift != caps ? c - 32 : c;
  }
  if (key >= 0x1e && key <= 0x27) {
    const uint8_t i = key - 0x1e;
    static const uint16_t fr[] = {'&',0xe9,'"','\'', '(', '-',0xe8,'_',0xe7,0xe0};
    static const uint16_t de[] = {'!', '"',0xa7,'$','%','&','/','(',')','='};
    static const uint16_t us[] = {'!','@','#','$','%','^','&','*','(',')'};
    if (layout == French) return shift ? "1234567890"[i] : fr[i];
    if (!shift) return "1234567890"[i];
    if (layout == German) return de[i];
    if (layout == UK && i == 1) return '"';
    if (layout == UK && i == 2) return 0xa3;
    return us[i];
  }
  if (key == 0x2c) return ' ';
  if (key >= 0x54 && key <= 0x57) return "/*-+"[key-0x54];
  if (num && key >= 0x59 && key <= 0x62) return "1234567890"[key-0x59];
  if (num && key == 0x63) return layout == German || layout == French ? ',' : '.';
  if (key >= 0x2d && key <= 0x38) {
    const uint8_t i = key-0x2d;
    static const uint16_t de[] = {0xdf,0xb4,0xfc,'+','#','#',0xf6,0xe4,'^',',','.','-'};
    static const uint16_t deS[] = {'?', '`',0xdc,'*','\'','\'',0xd6,0xc4,0xb0,';',':','_'};
    static const uint16_t fr[] = {')','=', '^','$','*','*','m',0xf9,0xb2,';',':','!'};
    static const uint16_t frS[] = {0xb0,'+',0xa8,0xa3,0xb5,0xb5,'M','%',0xb2,'.','/',0xa7};
    static const uint16_t us[] = {'-','=','[',']','\\','#',';','\'','`',',','.','/'};
    static const uint16_t usS[] = {'_','+','{','}','|','~',':','"','~','<','>','?'};
    if (layout == German) {
      bool upper = (key == 0x2f || key == 0x33 || key == 0x34) ? shift != caps : shift;
      if (key == 0x2d && caps && !shift) return 0x1e9e;
      return upper ? deS[i] : de[i];
    }
    if (layout == French) return ((key == 0x33) ? shift != caps : shift) ? frS[i] : fr[i];
    if (layout == UK) {
      if (key == 0x32 || key == 0x31) return shift ? '~' : '#';
      if (key == 0x34) return shift ? '@' : '\'';
      if (key == 0x35) return shift ? 0xac : '`';
    }
    return shift ? usS[i] : us[i];
  }
  if (key == 0x64) return layout == German || layout == French ? (shift ? '>' : '<') : (shift ? '|' : '\\');
  return 0;
}
struct Report { uint8_t mods; uint8_t reserved; uint8_t keys[6]; };
inline bool contains(const Report &r, uint8_t key) {
  if (!key) return false;
  for (uint8_t k : r.keys) if (k == key) return true;
  return false;
}
inline bool valid(const Report &r) { for (uint8_t k : r.keys) if (k >= 1 && k <= 3) return false; return true; }
// Parse a configuration descriptor for a boot keyboard's interrupt IN endpoint.
struct Interface { uint8_t number, endpoint; uint16_t packet; };
inline bool findBootKeyboard(const uint8_t *p, uint16_t bytes, Interface &out) {
  bool keyboard = false; uint8_t number = 0;
  while (bytes >= 2) {
    const uint8_t n = p[0], type = p[1];
    if (n < 2 || n > bytes) return false;
    if (type == 4) {
      keyboard = n >= 9 && p[3] == 0 && p[5] == 3 && p[6] == 1 && p[7] == 1;
      if (keyboard) number = p[2];
    } else if (type == 5 && keyboard && n >= 7 && (p[2]&0x80) && (p[3]&3)==3) {
      const uint16_t size = (uint16_t(p[5])<<8 | p[4]) & 0x7ff;
      if (size >= 8 && size <= 1024) { out = {number,p[2],size}; return true; }
    }
    p += n; bytes -= n;
  }
  return false;
}
}
