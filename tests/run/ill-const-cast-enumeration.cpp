// expect: ill-formed
// [expr.const.cast]/1: nor to an enumeration
enum E { e };
int main() { E x = const_cast<E>(e); (void)x; }
