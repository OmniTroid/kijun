// expect: exit 0
// [class.copy.ctor]/2, /3's note (S91): `S(const S&&)` is a move constructor; for an xvalue, const or not, it is better than
// `S(const S&)` ([over.ics.rank]/3.2.3)
extern "C" int putchar(int);
struct S { int v = 1; S() {} S(const S& o) : v(o.v) { putchar(67); } S(const S&& o) : v(o.v + 1) { putchar(75); } };
int main() { S a; S b = static_cast<S&&>(a); const S c; S d = static_cast<const S&&>(c); S e = a; putchar(10); return b.v + d.v + e.v - 5; }
