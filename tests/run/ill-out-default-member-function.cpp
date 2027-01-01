// expect: ill-formed: line 4: 'f' is not a special member function and cannot be explicitly defaulted ([dcl.fct.def.default]/1)
// [dcl.fct.def.default]/1: only a special member function (or a comparison or postfix increment or decrement operator function) is explicitly defaulted (S86)
struct S { void f(); };
void S::f() = default;
int main() {}
