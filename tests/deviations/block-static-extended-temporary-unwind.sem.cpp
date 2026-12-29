// expect: exit 1
// [stmt.dcl]/3, [except.ctor]/2, [class.temporary]/6: the first initialization of r exits via an exception after the temporary
// S(1), bound to the reference member a of the temporary r extends, is constructed; S(1) is destroyed then, and the
// initialization is tried again the next time control passes through the declaration: one destruction before main returns.
int n = 0, d = 0;
struct S { int v; S(int x) : v(x) {} ~S() { d++; } };
struct P { const S& a; int b; };
int thr(int k) { if (n++ == 0) throw 1; return k; }
int f() { static const P& r = P{S(1), thr(2)}; return r.a.v + r.b; }
int main() {
  try { f(); } catch (int) {}
  f();
  return d;
}
