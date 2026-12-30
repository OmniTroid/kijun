// expect: exit 0
// [class.prop]/8, [dcl.fct.def.default]/5 (S68, docs/UNCLEAR.md): an aggregate whose destructor is deleted on its first
// declaration is an implicit-lifetime class (its destructor is not user-provided), against the example of
// [ub:intro.object.implicit.pointer]; Clang's and GCC's __builtin_is_implicit_lifetime agree
struct X { int a, b; ~X() = delete; };
int main() { X* p = static_cast<X*>(operator new(sizeof(X))); p->a = 1; int r = p->a; operator delete(p); return r - 1; }
