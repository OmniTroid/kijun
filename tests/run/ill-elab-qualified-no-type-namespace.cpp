// expect: ill-formed
// [basic.lookup.elab]/2: the type-only lookup of the qualified terminal name finds no type-name, only a
// variable, so the elaborated-type-specifier is ill-formed (it does not declare a class)
namespace A { int x; }
struct A::x* p = nullptr;
int main() { return 0; }
