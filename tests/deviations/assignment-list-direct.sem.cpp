// expect: ill-formed
// [expr.assign]/8: `x = {v}` copy-list-initializes an invented variable, which an enumeration cannot be from an int ([dcl.init.list]/3)
enum class E : int { a }; int main() { E e = E::a; e = {5}; return static_cast<int>(e); }
