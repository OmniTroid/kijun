// expect: exit 0
// [dcl.enum]/5, /7, /8 and [conv.prom]/3: underlying types, value ranges and promotions
extern "C" int putchar(int);
void show(long v) {
  if (v < 0) { putchar('-'); v = -v; }
  if (v >= 10) show(v / 10);
  putchar('0' + v % 10);
}
void line(long a, long b, long c) { show(a); putchar(' '); show(b); putchar(' '); show(c); putchar('\n'); }
enum Small { s0, s1 };
enum Neg { n0 = -3, n1 = 2 };
enum UMax { u0 = 4294967295 };
enum Over { o0 = 2147483647, o1 };
enum Big { b0 = -1, b1 = 4294967296 };
enum Huge { h0 = 18446744073709551615u };
enum Empty {};
enum Mixed { m0 = 'a', m1, m2 = true, m3 = sizeof(m1), m4 = 5u, m5 = sizeof(m4) };
enum class Fix : short { f0 = -5, f1 };
enum Chain { c0 = 255, c1, c2 = c1 * 2, c3 = c2 - c0 };
int main() {
  line(sizeof(Small), sizeof(Neg), sizeof(UMax));
  line(sizeof(Over), sizeof(Big), sizeof(Huge));
  line(sizeof(Empty), sizeof(Mixed), sizeof(Fix));
  line(sizeof(s0 + 0), sizeof(u0 + 0), sizeof(o1 + 0));
  line(sizeof(b0 + 0), sizeof(h0 + 0), sizeof(Fix::f0));
  line(o1 > 0, u0 > 0, n0 < 0);
  line(u0 - 1 > 0, -u0 > 0, h0 + 1 == 0);
  line(m1, m3, m5);
  line(static_cast<Small>(1), static_cast<Neg>(-4), static_cast<Neg>(3));
  line(static_cast<long>(static_cast<Fix>(65534)), static_cast<int>(Fix::f1), static_cast<Empty>(1));
  line(c1, c2, c3);
  line(static_cast<int>(static_cast<Fix>(n0)), static_cast<UMax>(123), (Small)s1 == s1);
  return 0;
}
