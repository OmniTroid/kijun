// expect: exit 1023
// [basic.fundamental]/13: every real number is in the range of an ISO/IEC 60559 type, so
// overflow gives an infinity and the arithmetic is defined ([expr.pre]/4); NaNs are
// unordered ([expr.rel]/6, [expr.eq]/9); subnormals are values
int main() {
  int r = 0;
  double big = 1e308;
  double inf = big * 10;
  if (inf > big && inf == inf * 2 && inf + 1 == inf) r += 1;
  double ninf = -inf;
  if (ninf < -big && ninf * ninf == inf && inf / -2 == ninf) r += 2;
  double nan = inf - inf;
  if (nan != nan && !(nan == nan) && !(nan < 1) && !(nan > 1) && !(nan <= nan)) r += 4;
  double nan2 = inf * 0;
  if (nan2 != nan2 && nan2 + 1 != nan2 + 1) r += 8;
  if (nan && inf && !(0.0 * 1)) r += 16;          // [conv.bool]: only zeros are false
  if (1 / inf == 0 && -1 / inf == 0) r += 32;
  double tiny = 0x1p-1074;
  double t2 = tiny * 3;
  if (t2 / 2 == tiny * 2 && tiny * 0.5 == 0) r += 64;   // 1.5 ulp ties to 2; 0.5 ulp to 0
  double minNormal = 0x1p-1022;
  if (minNormal / 4 > 0 && minNormal / 4 * 4 == minNormal) r += 128;   // exact subnormal
  float ftiny = 1e-45f;
  float fu = ftiny / 2;
  if (ftiny > 0 && fu == 0) r += 256;
  float fbig = 3e38f;
  float finf = fbig * 2;
  if (finf > fbig && finf == fbig * 4) r += 512;
  return r;
}
