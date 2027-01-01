// expect: ill-formed
// [basic.def.odr]/1, [dcl.fct.def.delete]/4: a special member function defaulted on its first declaration in its class is defined there, so a deleted definition outside the class is a second definition (and not the first declaration) (S89; before, "no ... is declared in the class")
struct S { S& operator=(const S&) = default; };
S& S::operator=(const S&) = delete;
int main() { return 0; }
