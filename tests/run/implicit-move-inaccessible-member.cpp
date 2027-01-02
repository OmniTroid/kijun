// expect: exit 0
// [class.copy.ctor]/8, /10 (S91): the implicit move constructor of `S` is deleted by a member whose move constructor is
// private (no usable candidate), and then no candidate: the copy constructor copies the xvalue
extern "C" int putchar(int);
struct M { int v = 2; M() {} M(const M& o) : v(o.v) { putchar(67); } private: M(M&&) { putchar(77); } };
struct S { M m; };
int main() { S a; S b = static_cast<S&&>(a); putchar(10); return b.m.v - 2; }
