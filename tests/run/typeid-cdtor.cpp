// expect: exit 0
// [class.cdtor]/5: typeid in a constructor, a destructor, a mem-initializer, a default member initializer and
// a function they call, of the object under construction or destruction, gives the constructor's or
// destructor's class; the well-defined part of its example (*this and *v in B's constructor)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct V { virtual void f() {} };
struct A : virtual V { };
struct B : virtual V { B(V*, A*); ~B() { out(typeid(*this).name()); } };
struct D : A, B { D() : B((A*)this, this) { out(typeid(*this).name()); } };
B::B(V* v, A*) { out(typeid(*this).name()); out(typeid(*v).name()); }
void g(V& v) { out(typeid(v).name()); }
struct E : V { const char* n = typeid(*this).name(); E() { g(*this); } ~E() { g(*this); } };
struct F : E { F() { g(*this); } ~F() { g(*this); } };
struct G { const char* m; G(V& v) : m(typeid(v).name()) { } };
struct H : V { G x; H() : x(*this) { out(x.m); } };
int main() { { D d; } { F f; out(f.n); } { H h; } return 0; }
