// expect: undefined: value outside the range of the enumeration [expr.static.cast]/8
// [expr.static.cast]/8: converted to the underlying type, then to the enumeration
enum E { A, B };
int main() { double d = 5.5; E e = static_cast<E>(d); return e; }
