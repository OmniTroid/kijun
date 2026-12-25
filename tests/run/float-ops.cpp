// expect: exit 8191
// [expr.assign]/6, [expr.pre.incr], [expr.post.incr], [expr.cond]/7, [expr.arith.conv]/1,
// [expr.call]/7, [dcl.init.ref]/5, [expr.static.cast]/7 and /8
enum E { A, B, C };
enum F : unsigned char { X = 10 };
enum class S { P = 3 };
double half(double x) { return x / 2; }
float twice(float x) { return x * 2; }
int truncated(double x) { return x; }
double global;
double globals[3] = {1.5};
int main() {
  int r = 0;
  int i = 5;
  i += 2.7;                                        // i = int(5 + 2.7)
  if (i == 7) r += 1;
  i *= 0.5;
  if (i == 3) r += 2;
  double d = 1;
  d /= 4;
  d -= 0.25;
  if (d == 0) r += 4;
  float f = 0.5f;
  f++;
  ++f;
  float old = f--;
  if (old == 2.5f && f == 1.5f && --f == 0.5f) r += 8;
  double x = 1e16;
  x++;
  if (x == 1e16) r += 16;                          // 1e16 + 1 ties to even
  if (sizeof(true ? 1 : 2.5) == 8 && (true ? 1 : 2.5) == 1) r += 32;
  if (sizeof(1.0f + 1) == 4 && sizeof(1.0f + 1.0) == 8 && sizeof('a' + 1.0f) == 4 && sizeof(1L + 1.0f) == 4) r += 64;
  if (half(3) == 1.5 && twice(1.25f) == 2.5f && truncated(-3.99) == -3) r += 128;
  if (global == 0 && globals[0] == 1.5 && globals[2] == 0) r += 256;   // zero-initialized
  const double& cr = 1;
  double& ref = d;
  ref += 0.5;
  if (cr == 1.0 && d == 0.5) r += 512;
  if (!0.0 && 0.5 && !(0.0 || 0.0) && (0.0 ? 0 : 1)) r += 1024;
  E e = static_cast<E>(1.9);
  F fx = static_cast<F>(10.5);
  double fromEnum = B;
  if (e == B && fx == X && fromEnum == 1 && static_cast<double>(S::P) == 3) r += 2048;
  long double ld = 0.5L;
  ld += 0.25;
  if (ld == 0.75L && (double)ld == 0.75 && sizeof(ld + 1.0) == sizeof(long double)) r += 4096;
  return r;
}
