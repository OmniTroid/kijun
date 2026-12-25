// expect: undefined: member access through a glvalue that does not designate an object of the class [expr.ref]/10
// [expr.ref]/10, [expr.static.cast]/12: a class with members of different access is not standard-layout, so the pointer still points to the first member
struct S { int a; private: int b; }; int main() { S s{}; void* v = &s; int x = 5; S* p = static_cast<S*>(static_cast<void*>(&x)); return p->a; }
