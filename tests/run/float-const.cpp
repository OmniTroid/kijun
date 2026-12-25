// expect: exit 63
// [expr.const.core]/2, [dcl.init.list]/7: floating operands in constant expressions
enum E { A = (int)(1.0 / 3 * 3), B = (int)2.5 };
int main() {
  int r = 0;
  const int n = 2.5 * 2;                           // a constant initializer: usable in constant expressions
  switch (5) { case n: r += 1; }
  switch (2) { case B: r += 2; }
  switch (1) {
    case (int)(0.1 + 0.2 > 0.3): r += 4;           // 1
    case (int)(1e-30f * 1e-30f == 0) + 1: break;   // underflow to zero is finite: 2
  }
  switch (1) { case (int)((float)1e300 > 0): r += 8; }   // a conversion, not an arithmetic expression
  float f{1.0 / 3};                                // constant and finite after the conversion
  float g{1e-50};
  double h{16777216};
  float k = {2.5};
  double arr[3] = {1, 2.5f, 3};
  char c{(int)65.7};
  const double& cr{1};
  float m{(float)1e300};                           // no conversion: already float
  if (f > 0.33f && g == 0 && h == 16777216 && k == 2.5f && arr[2] == 3 && c == 'A' && cr == 1 && m > 1) r += 16;
  double e{9007199254740992LL};
  float big{3.4028234663852886e38};
  if (e == 9007199254740992.0 && big > 3e38f && A == 1) r += 32;
  return r;
}
