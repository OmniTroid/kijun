// expect: exit 4095
// [conv.fpint], [conv.double], [conv.fpprom], [conv.bool], [expr.static.cast]/9
int main() {
  int r = 0;
  double d = 2.9;
  int i = d;
  if (i == 2 && (int)-2.9 == -2 && int(-0.9) == 0) r += 1;      // truncation
  if ((unsigned char)255.9 == 255 && (unsigned)-0.9 == 0) r += 2;
  if ((float)16777217 == 16777216 && (double)9007199254740993LL == 9007199254740992.0) r += 4;
  if ((double)18446744073709551615ull == 18446744073709551616.0) r += 8;   // rounds up to 2^64
  float f = 0.1;
  if (f != 0.1 && (double)f == 0.100000001490116119384765625) r += 16;
  double fromFloat = 0.1f;
  if (fromFloat == f) r += 32;                     // promotion keeps the value
  float inf = 1e300;                               // beyond the largest float: infinity
  if (inf > 3.4028234663852886e38 && inf == inf * 2) r += 64;
  float fmax = 3.4028235677973362e38;              // just below the midpoint: the largest float
  float over = 3.4028235677973366e38;              // the midpoint ties to even: infinity
  if (fmax == 3.4028234663852886e38 && over > fmax && over == over + 1) r += 128;
  bool b1 = 0.5, b2 = -0.0, b3 = 1e-300;
  if (b1 && !b2 && b3) r += 256;
  if (true + 0.5 == 1.5 && 'A' + 0.5 == 65.5) r += 512;
  long long big = 1LL << 62;
  float fb = big;
  if (fb == 4611686018427387904.0f && (long long)fb == big) r += 1024;
  if (static_cast<float>(0.1) == 0.1f && static_cast<double>(1) / 4 == 0.25) r += 2048;
  return r;
}
