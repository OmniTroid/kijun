// expect: exit 0
// [class.copy.ctor]/8, /15 (S91): the implicit move constructor moves the base class subobject, the members and each element
// of an array member from xvalues, selecting their move constructors; the implicit copy constructor copies
extern "C" int putchar(int);
struct M { int v = 2; M() {} M(const M& o) : v(o.v) { putchar(67); } M(M&& o) : v(o.v) { putchar(77); } };
struct B { int w = 3; B() {} B(const B& o) : w(o.w) { putchar(99); } B(B&& o) : w(o.w) { putchar(109); } };
struct S : B { M m; M n[2]; int k = 1; };
int main() { S a; S b = static_cast<S&&>(a); putchar(10); S c = a; putchar(10); return b.m.v + b.w + b.k + c.n[1].v - 8; }
