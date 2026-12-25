// expect: ill-formed
// [class.ctor.general]/1: `virtual` is not among the decl-specifiers of a constructor
struct A { virtual A(); };
int main() { return 0; }
