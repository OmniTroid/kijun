// expect: exit 0
// [class.cdtor]/6: in B's constructor, the object under construction is considered a most derived object
// of class B: a cast to B& from its shared V succeeds, to D& fails; in a base class's destructor a
// downcast to the derived class fails ([expr.dynamic.cast]/10)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct V { virtual ~V() {} };
struct A : virtual V { };
struct B : virtual V { B(V& v); };
struct D : A, B { D() : B(static_cast<V&>(*this)) { } };
B::B(V& v) {
  B& b = dynamic_cast<B&>(v);
  out(&b == this ? "B" : "bad");
  try { dynamic_cast<D&>(v); out("no"); } catch (std::bad_cast&) { out("D fails"); }
}
struct Y;
struct X { virtual ~X(); };
struct Y : X { };
X::~X() { try { dynamic_cast<Y&>(*this); out("no"); } catch (std::bad_cast&) { out("destructor fails"); } }
int main() { D d; { Y y; } return 0; }
