// expect: exit 0
// [dcl.fct.def.default]/2: a copy assignment operator defaulted on its first declaration with the `&` ref-qualifier; an lvalue
// object expression is viable for its implicit object parameter ([over.match.funcs.general]/5; S89)
struct S { int v; S& operator=(const S&) & = default; };
int main() { S a{1}, b{2}; a = b; return a.v == 2 ? 0 : 1; }
