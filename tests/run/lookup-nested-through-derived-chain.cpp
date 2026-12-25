// expect: exit 7
// [class.qual]/1: a nested-name-specifier naming a member type of a base class through the derived class
struct A { struct N { typedef int U; int v = 1; }; };
struct B : A { };
int main() { B::N::U u = 6; B::A::N n; return u + n.v; }
