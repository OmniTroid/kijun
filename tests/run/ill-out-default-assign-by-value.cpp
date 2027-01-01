// expect: ill-formed: line 4: a defaulted assignment operator does not have the type of the implicitly declared one ([dcl.fct.def.default]/2)
// [dcl.fct.def.default]/2: an explicitly-defaulted copy assignment operator takes `const S&` or `S&`, not `S` (S86)
struct S { int x; S& operator=(S); };
S& S::operator=(S) = default;
int main() {}
