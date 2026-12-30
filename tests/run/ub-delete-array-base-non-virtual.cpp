// expect: undefined
// [expr.delete]/3 (S64): the static type of the elements, B, is not similar to their dynamic type, D
struct B { int b; };
struct D : B { int d; };
int main() { B* p = new D[2]; delete[] p; return 0; }
