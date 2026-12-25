// expect: ill-formed
// [basic.lookup.elab]/1, [class.access.general]/4, [class.access.spec]/4 (example): the type-only
// lookup of A in the scope of C finds the injected-class-name of A through the private base B, which
// is not accessible there; it does not go on to the class A of the namespace.
struct A { int v; };
struct B : private A {};
struct C : B { struct A* p; };
int main() { return 0; }
