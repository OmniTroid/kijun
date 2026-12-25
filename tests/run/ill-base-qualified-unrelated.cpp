// expect: ill-formed
// [expr.ref]/7, [class.member.lookup]: the nested-name-specifier designates a class that is not a base
struct A { int x; }; struct B { int x; }; int main() { B b{1}; return b.A::x; }
