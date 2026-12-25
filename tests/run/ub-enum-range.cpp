// expect: undefined: value outside the range of the enumeration [expr.static.cast]/8
// [dcl.enum]/8: the values of E are 0 to 3
enum E { a, b, c };
int main() { int v = 4; E e = static_cast<E>(v); return e; }
