// expect: ill-formed
// [dcl.meaning.general]/3, [class.mfct]/2: the definition of a member function outside its class has its
// declaration's return type, its const included
struct S { int a; S g(); };
const S S::g() { return *this; }
int main() { return 0; }
