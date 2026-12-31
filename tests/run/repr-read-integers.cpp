// expect: exit 0
// [basic.lval]/11, [conv.lval]/3.4 (CWG2901: the value of type T congruent to the object's value), [basic.fundamental]/3, /5
// (S80): objects of integer types read through unsigned char and char, the value congruent modulo 256, byte 0 little-endian
int main() {
  short s = -2;
  unsigned u = 0x12345678u;
  long l = -1;
  long long q = 0x1ff;
  unsigned short us = 0xabcd;
  char16_t c16 = u'\x1234';
  char32_t c32 = U'\x10ffff';
  wchar_t w = L'\x7f';
  int r = 0;
  if (*static_cast<unsigned char*>(static_cast<void*>(&s)) != 254) r |= 1;
  if (*static_cast<unsigned char*>(static_cast<void*>(&u)) != 0x78) r |= 2;
  if (*static_cast<char*>(static_cast<void*>(&l)) != -1) r |= 4;
  if (*static_cast<unsigned char*>(static_cast<void*>(&q)) != 0xff) r |= 8;
  if (*static_cast<char*>(static_cast<void*>(&us)) != -51) r |= 16;
  if (*static_cast<unsigned char*>(static_cast<void*>(&c16)) != 0x34) r |= 32;
  if (*static_cast<unsigned char*>(static_cast<void*>(&c32)) != 0xff) r |= 64;
  if (*static_cast<char*>(static_cast<void*>(&w)) != 0x7f) r |= 128;
  return r;
}
