// expect: undefined: a member function called through a glvalue that does not designate an object of the class [expr.ref]/10
// [expr.ref]/10: a member function called for an object of another type
struct A { int a; int get() const { return 1; } }; struct B { long b; }; int main() { B b{2}; A* p = static_cast<A*>(static_cast<void*>(&b)); return p->get(); }
