// expect: exit 63
// [expr.arith.conv], [conv.prom], [conv.integral]
int main() {
  int r = 0;
  unsigned u = 1;
  int i = -1;
  if (i < u) r += 0; else r += 1;          // -1 converts to unsigned: not less
  long l = -1;
  if (l < u) r += 2;                        // unsigned fits in long: signed comparison
  short s = -1;
  unsigned short us = 65535;
  if (s < us) r += 4;                       // both promote to int
  char c = -1;
  if (c + 1 == 0) r += 8;
  unsigned char uc = 255;
  uc = uc + 1;                              // promoted, then converted back modulo 256
  if (uc == 0) r += 16;
  unsigned long long big = 0;
  big = big - 1;
  if (big == 18446744073709551615ull) r += 32;
  return r;
}
