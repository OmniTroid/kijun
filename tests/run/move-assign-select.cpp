// expect: exit 0
// [class.copy.assign]/3, [over.ics.rank]/3.2.3 (S91): with copy and move assignment operators, an xvalue or prvalue is
// assigned by the move assignment operator, an lvalue by the copy assignment operator
extern "C" int putchar(int);
struct S { int v = 1; S& operator=(const S& o) { v = o.v; putchar(99); return *this; } S& operator=(S&& o) { v = o.v; putchar(109); return *this; } };
S g() { return S(); }
int main() { S a, b; a = static_cast<S&&>(b); a = b; a = S(); a = g(); putchar(10); return a.v - 1; }
