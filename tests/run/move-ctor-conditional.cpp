// expect: exit 0
// [expr.cond]/4, /5 (S91): a conditional of two xvalues of class type is an xvalue, moved from
extern "C" int putchar(int);
struct S { int v = 1; S() {} S(const S& o) : v(o.v) { putchar(67); } S(S&& o) : v(o.v) { putchar(77); } };
bool t = true;
int main() { S a, b; S c = t ? static_cast<S&&>(a) : static_cast<S&&>(b); putchar(10); return c.v - 1; }
