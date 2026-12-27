// expect: exit 0
// [class.local]/1, [expr.typeid]/4: typeid of a glvalue of a polymorphic class names the most derived
// object's type, a local class of a function or of a member function; and a program with a polymorphic
// typeid has a type_info object for every polymorphic class (Program.typeInfos), a local one unrelated to
// it included; [type.info]/8: their names (<local-name>)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct P { virtual ~P() {} };
struct Q { void g() const { struct D : P { }; D d; const P& r = d; out(typeid(r).name()); } };
void f(int) { struct B { virtual void v() {} }; struct D : B { }; D d; B* p = &d; out(typeid(*p).name()); out(typeid(p).name());
  if (typeid(*p) != typeid(D)) out("wrong"); }
void unrelated() { struct L { virtual ~L() {} }; L l; (void)l; }
int main() { P p; P* q = &p; out(typeid(*q).name()); f(0); Q().g(); unrelated(); return 0; }
