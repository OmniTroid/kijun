// expect: undefined
// [expr.delete]/3 (S64): in an array delete expression a virtual destructor does not help: the static type of the elements
// is not similar to their dynamic type
struct B { virtual ~B() {} };
struct D : B { ~D() {} };
int main() { B* p = new D[2]; delete[] p; return 0; }
