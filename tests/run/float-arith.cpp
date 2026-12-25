// expect: exit 2047
// [expr.add], [expr.mul], [expr.unary.op]/8, [expr.rel]/6, [expr.eq]/9, [expr.arith.conv]/1
int main() {
  int r = 0;
  double a = 0.1, b = 0.2;
  if (a + b != 0.3 && a + b == 0.30000000000000004) r += 1;
  float f = 1.0f / 3;
  float g = f * 3;
  if (g == 1.0f && f != 1.0 / 3) r += 2;          // float arithmetic stays float
  double big = 9007199254740992.0;
  if (big + 1 == big && big + 2 != big) r += 4;
  if (-a == -0.1 && +a == a && - -a == a) r += 8;
  double third = 1.0 / 3;
  double back = third * 3;
  if (back == 1) r += 16;
  if (7.0 / 2 == 3.5 && 7 / 2.0 == 3.5 && 7 / 2 == 3) r += 32;
  double z = 0.0;
  double nz = -z;
  if (nz == z && !(nz < z) && nz <= z) r += 64;   // the zeros compare equal
  if (a < b && b > a && a <= a && b >= a && a != b) r += 128;
  double sum = 0;
  for (int i = 0; i < 10; i++) sum += 0.1;
  if (sum != 1 && sum < 1 && sum == 0.9999999999999999) r += 256;
  float fs = 0;
  for (int i = 0; i < 10; i++) fs += 0.1f;
  if (fs != 1 && fs > 1) r += 512;                // 1.0000001f
  if (1.5 * 2 == 3 && 2.5 - 3 == -0.5) r += 1024;
  return r;
}
