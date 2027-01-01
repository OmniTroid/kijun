// expect: ill-formed: line 4: a defaulted assignment operator does not have the type of the implicitly declared one ([dcl.fct.def.default]/2)
// [dcl.fct.def.default]/2: an explicitly-defaulted copy assignment operator has the type of the implicitly declared one, `S& (const S&)`, not a const member function (S86)
struct S { int x; S& operator=(const S&) const; };
S& S::operator=(const S&) const = default;
int main() {}
