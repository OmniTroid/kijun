// expect: exit 0
// [dcl.fct.def.default]/2: a parameter `S&` where the implicit one takes `const S&`, with the `&` ref-qualifier (S89)
struct S { int v; S& operator=(S&) & = default; };
int main() { S a{1}, b{2}; a = b; return a.v == 2 ? 0 : 1; }
