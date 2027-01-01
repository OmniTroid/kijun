// expect: ill-formed
// [dcl.fct.def.delete]/4: a deleted definition of a copy assignment operator outside its class
struct S { S& operator=(const S&); };
S& S::operator=(const S&) = delete;
int main() { return 0; }
