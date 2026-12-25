// expect: ill-formed
// [class.member.lookup]: a qualified name in a base class does not find members of the derived class
struct A { int x; }; struct B : A { int y; }; int main() { B b{{1}, 2}; return b.A::y; }
