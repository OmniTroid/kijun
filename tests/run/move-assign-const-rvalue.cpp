// expect: exit 0
// [class.copy.assign]/3 (S91): `operator=(const S&&)` is a move assignment operator, better than the copy assignment
// operator for an xvalue
extern "C" int putchar(int);
struct S { int v = 1; S& operator=(const S& o) { v = o.v; putchar(99); return *this; } S& operator=(const S&& o) { v = o.v; putchar(107); return *this; } };
int main() { S a, b; a = static_cast<S&&>(b); a = b; putchar(10); return a.v - 1; }
