// expect: undefined
// [dcl.type.cv]/4: a modification of a const object through a static_cast followed by a const_cast in C-style notation ([expr.cast]/4)
struct B { int b; };
struct D : B { int d; };
const D dd{{1}, 2};
int main() { const B* p = &dd; ((D*)p)->d = 3; return 0; }
