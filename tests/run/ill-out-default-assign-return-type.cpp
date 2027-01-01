// expect: ill-formed: line 4: a defaulted assignment operator does not have the type of the implicitly declared one ([dcl.fct.def.default]/2)
// [dcl.fct.def.default]/2: an explicitly-defaulted copy assignment operator returns `S&` (S86)
struct S { int x; S operator=(const S&); };
S S::operator=(const S&) = default;
int main() {}
