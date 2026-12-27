// expect: exit 0
// [class.local]/1, [type.info]/8, [expr.typeid]/6: name() of local classes and enumerations of main and of
// free functions, the Itanium <local-name> Z <encoding> E <entity name> (MODEL.md 14): main and a
// function with C language linkage without parameter types (in a namespace too, without its name), the
// parameter-type-list of the key otherwise (adjusted, [dcl.fct]/5), named, nested and inline namespaces,
// and L for a function declared static in a namespace with external linkage, by its first declaration
// ([dcl.stc]/6); a main of a namespace with its parameter types, a definition by a qualified name, and a
// function whose first declaration gives it C language linkage
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct S { int a; }; enum E { e0 }; enum class F { f0 };
namespace N { struct T {}; namespace M { void h() { struct A {}; out(typeid(A).name()); } }
              inline namespace I { void h2() { struct A {}; out(typeid(A).name()); } } }
static void st() { struct A {}; out(typeid(A).name()); }
namespace N { static void s() { struct A {}; out(typeid(A).name()); } }
extern "C" void cf() { struct A {}; out(typeid(A).name()); }
extern "C" void cf2(int) { struct A {}; out(typeid(A).name()); }
namespace N { extern "C" void ec(int) { struct A {}; out(typeid(A).name()); } }
void f0() { struct A {}; out(typeid(A).name()); }
void f1(int, char*, const int&, const int, S, E, int S::*, F, const char* const) { struct A {}; out(typeid(A).name()); }
void ov() { struct A {}; out(typeid(A).name()); }
void ov(int) { struct A {}; out(typeid(A).name()); }
namespace N { void ov(long) { struct A {}; out(typeid(A).name()); } }
namespace N { int main() { struct A {}; out(typeid(A).name()); return 0; } void q(); }
void N::q() { struct A {}; out(typeid(A).name()); }
static void g();
void g() { struct A {}; out(typeid(A).name()); }
extern "C" void h();
void h() { struct A {}; out(typeid(A).name()); }
int main() {
  struct A {}; out(typeid(A).name());
  N::M::h(); N::h2(); st(); N::s(); cf(); cf2(0); N::ec(0); f0(); f1(0, 0, 0, 0, S(), e0, 0, F::f0, 0);
  ov(); ov(0); N::ov(0); N::main(); N::q(); g(); h();
  return 0;
}
