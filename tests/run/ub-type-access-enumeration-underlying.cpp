// expect: undefined
// [basic.lval]/11 (S70; before, the value 7 was read): an object of an enumeration type read through a glvalue of its
// underlying type int: int is not similar to the enumeration, is not the signed or unsigned type corresponding to it (an
// enumeration is not an integer type, [basic.fundamental]/2, /11), and is not char or unsigned char; no object of type int is
// pointer-interconvertible with e, so the static_cast from void* leaves the pointer pointing to e ([expr.static.cast]/12), and
// no implicit object creation happens here: undefined whatever the choice
enum E : int { a = 1, b = 7 };
int main() { E e = b; return *static_cast<int*>(static_cast<void*>(&e)); }
