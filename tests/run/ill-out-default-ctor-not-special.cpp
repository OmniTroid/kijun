// expect: ill-formed: line 4: 'S' is not a special member function and cannot be explicitly defaulted ([dcl.fct.def.default]/1)
// [dcl.fct.def.default]/1: `S(int)` is not a special member function (S86)
struct S { int x; S(int); };
S::S(int) = default;
int main() {}
