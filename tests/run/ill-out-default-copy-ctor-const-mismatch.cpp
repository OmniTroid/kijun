// expect: ill-formed: line 5: the copy constructor of 'S' explicitly defaulted after its first declaration takes 'const S&' where the implicitly declared one would take 'S&' ([dcl.fct.def.default]/2)
// [dcl.fct.def.default]/2: a copy constructor explicitly defaulted after its first declaration takes `const S&` where the implicitly declared one would take `S&` (a member whose copy constructor takes `M&`, [class.copy.ctor]/7): ill-formed, not deleted (S86)
struct M { M(); M(M&); };
struct S { M m; S(); S(const S&); };
S::S(const S&) = default;
int main() {}
