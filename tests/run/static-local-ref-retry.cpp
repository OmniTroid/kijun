// expect: exit 6
// prints xSms3
// [stmt.dcl]/3: the initialization of r exits via an exception the first time (S's constructor throws, so the temporary is
// not constructed and nothing is destroyed), and is tried again the next time control passes through the declaration;
// the third time it is initialized already
extern "C" int putchar(int);
int n = 0;
struct S { int v; S(int x) : v(x) { if (n++ == 0) throw 1; putchar('S'); } ~S() { putchar('s'); putchar('0' + v); } };
int f() { static const S& r = S(3); return r.v; }
int main() {
  try { f(); } catch (int) { putchar('x'); }
  int v = f();
  putchar('m');
  return v + f();
}
