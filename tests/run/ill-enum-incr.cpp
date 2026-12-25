// expect: ill-formed
// [expr.pre.incr]/1: not an arithmetic or pointer type
enum E { a, b }; int main() { E e = a; ++e; return e; }
