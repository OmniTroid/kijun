// expect: exit 50
// [class.copy.ctor]/15: the implicit copy constructor copies the virtual base class subobject once;
// [class.copy.assign]/12: whether the implicit copy assignment assigns it more than once is unspecified;
// policy (MODEL.md 14, component 1): once by each assignment of a direct base class that has it, as
// Clang and GCC do
extern "C" int putchar(int);
struct V { int v; V() : v(0) { } V(const V& o) : v(o.v + 1) { putchar('c'); }
           V& operator=(const V& o) { v = o.v + 10; putchar('a'); return *this; } };
struct A : virtual V { int a = 1; };
struct B : virtual V { int b = 2; };
struct D : A, B { int d = 3; };
int main() { D x; x.v = 5; x.a = 6; D y = x; putchar('\n'); D z; z = y; putchar('\n'); return y.v * 10 + z.v - 6 - 26 + y.a; }
