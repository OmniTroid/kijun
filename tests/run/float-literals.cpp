// expect: exit 255
// [lex.fcon]/4, [basic.fundamental]/12, [expr.sizeof]: literal values rounded to nearest
int main() {
  int r = 0;
  if (sizeof(float) == 4 && sizeof(double) == 8) r += 1;
  if (sizeof(1.5f) == 4 && sizeof(1.5) == 8 && sizeof(1.5L) == sizeof(long double)) r += 2;
  if (0.1f != 0.1) r += 4;                        // 0.1f is promoted exactly, and differs
  if (0x1.8p1 == 3.0 && 1e2 == 100 && .5 == 0.5 && 5. == 5) r += 8;
  if (0x1p-1074 > 0 && 0x1p-1074 / 2 == 0) r += 16;  // the least subnormal; half of it ties to 0
  if (1e-400 == 0 && 1e-50f == 0) r += 32;        // too small: rounds to zero
  if (9007199254740993.0 == 9007199254740992.0) r += 64;   // ties to even
  if (16777217.0f == 16777216.0f && 16777219.0f == 16777220.0f) r += 128;
  return r;
}
