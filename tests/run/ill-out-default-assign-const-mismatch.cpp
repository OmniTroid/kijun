// expect: ill-formed: line 5: the copy assignment operator of 'S' explicitly defaulted after its first declaration takes 'const S&' where the implicitly declared one would take 'S&' ([dcl.fct.def.default]/2)
// [dcl.fct.def.default]/2: a copy assignment operator explicitly defaulted after its first declaration takes `const S&` where the implicitly declared one would take `S&` ([class.copy.assign]/2) (S86)
struct M { M& operator=(M&); };
struct S { M m; S& operator=(const S&); };
S& S::operator=(const S&) = default;
int main() {}
