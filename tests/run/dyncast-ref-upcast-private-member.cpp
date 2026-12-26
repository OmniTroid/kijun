// expect: exit 0
// [expr.dynamic.cast]/4: the access to the base class is checked at the point of the cast, as for the
// implicit conversion: in a member of the derived class a private base is accessible
struct A { int a = 3; };
struct B : private A { A& up() { return dynamic_cast<A&>(*this); } };
int main() { B b; return b.up().a - 3; }
