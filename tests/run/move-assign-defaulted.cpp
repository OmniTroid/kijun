// expect: exit 0
// [class.copy.assign]/12, [dcl.fct.def.default]/2, /5 (S91): move assignment operators defaulted in the class and outside it
// (with the `&` ref-qualifier) assign member by member from xvalues, selecting the members' move assignment operators
extern "C" int putchar(int);
struct M { int v = 2; M& operator=(const M& o) { v = o.v; putchar(99); return *this; } M& operator=(M&& o) { v = o.v; putchar(109); return *this; } };
struct S { M m; int k = 1; S& operator=(S&&) = default; S& operator=(const S&) = default; };
struct T { M m; T& operator=(T&&) &; };
T& T::operator=(T&&) & = default;
int main() { S a, b; a = static_cast<S&&>(b); a = b; putchar(10); T c, d; c = static_cast<T&&>(d); putchar(10); return a.k - 1; }
