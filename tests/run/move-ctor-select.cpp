// expect: exit 0
// [class.copy.ctor]/2, [over.ics.rank]/3.2.3 (S91): with `S(const S&)` and `S(S&&)` overload resolution selects the move
// constructor for an xvalue (a cast, a by-value argument, direct- and list-initialization) and the copy constructor for an
// lvalue; a prvalue initializes the object itself ([dcl.init.general]/16.6.1); `const S&&` binds only `const S&`
extern "C" int putchar(int);
struct S { int v = 1; S() {} S(const S& o) : v(o.v) { putchar(67); } S(S&& o) : v(o.v) { putchar(77); } };
S g() { return S(); }
void f(S) { putchar(102); }
int main() {
  S a; S b = static_cast<S&&>(a); putchar(10); S c = a; putchar(10); S d = g(); putchar(10);
  f(static_cast<S&&>(a)); putchar(10); f(a); putchar(10); f(S()); putchar(10); S e(static_cast<S&&>(a)); putchar(10);
  S h{static_cast<S&&>(a)}; putchar(10); const S ca; S i = static_cast<const S&&>(ca); putchar(10);
  return b.v + c.v + d.v + e.v + h.v + i.v - 6;
}
