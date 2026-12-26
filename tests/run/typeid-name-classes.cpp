// expect: exit 0
// [expr.typeid]/6, [type.info]: name() of classes, unions and enumerations of the global namespace, of named,
// nested, inline and unnamed namespaces and of classes, with the Itanium ABI's nested names and
// substitutions, and the implementation's std::type_info and std::bad_cast (`St`)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct D {}; enum E { e0 }; enum class F { f0 }; union U { int a; };
namespace N { struct C {}; enum G { g0 }; namespace M { struct H {}; } }
namespace { struct I {}; namespace J { struct K {}; } }
namespace A { inline namespace B { struct L {}; } }
struct O { struct P { struct Q {}; }; enum R { r0 }; union S { int s; }; };
namespace N { struct T { struct V {}; }; }
int main() {
  out(typeid(D).name()); out(typeid(E).name()); out(typeid(F).name()); out(typeid(U).name());
  out(typeid(N::C).name()); out(typeid(N::G).name()); out(typeid(N::M::H).name()); out(typeid(I).name());
  out(typeid(J::K).name()); out(typeid(A::L).name()); out(typeid(A::B::L).name()); out(typeid(O::P).name());
  out(typeid(O::P::Q).name()); out(typeid(O::R).name()); out(typeid(O::S).name()); out(typeid(N::T::V).name());
  out(typeid(N::C*).name()); out(typeid(N::M::H N::M::H::*).name()); out(typeid(O::P::Q O::P::*).name());
  out(typeid(N::T::V N::T::*).name()); out(typeid(I J::K::*).name()); out(typeid(const N::C* N::C::*).name());
  out(typeid(std::type_info).name()); out(typeid(std::bad_cast).name()); out(typeid(std::bad_typeid).name());
  out(typeid(const std::type_info*).name());
  return 0;
}
