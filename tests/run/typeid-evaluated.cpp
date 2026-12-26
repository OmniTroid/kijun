// expect: exit 0
// [expr.typeid]/4, /5: the operand is evaluated only if it is a glvalue of a polymorphic class type;
// otherwise it is an unevaluated operand ([term.unevaluated.operand]): i++, a call returning a reference to a
// class that is not polymorphic and a call returning a pointer used for a prvalue are not evaluated
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct A { virtual ~A() {} }; struct B : A {}; struct N { }; struct M : N {};
int k = 0;
A& ra() { k += 1; static B b; return b; }
N& rn() { k += 10; static M m; return m; }
B* pb() { k += 100; static B b; return &b; }
A* pa() { k += 1000; return nullptr; }
int main() {
  int i = 0;
  typeid(i++);
  out(typeid(ra()).name());
  out(typeid(rn()).name());
  typeid(*pb());
  out(typeid(pa()).name());
  out(typeid(pb() == pb()).name());
  return i == 0 && k == 101 ? 0 : 1;
}
