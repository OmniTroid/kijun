// expect: exit 11
// [class.qual]/1, [dcl.enum]/12: nested classes and member enumerations named by qualified names; a
// scoped enumerator through its enumeration
struct O { struct I { int v = 2; }; enum E { a = 3, b }; enum class K { x = 5 }; };
int main() { O::I i; O::E e = O::b; return i.v + e + (int)O::K::x; }
