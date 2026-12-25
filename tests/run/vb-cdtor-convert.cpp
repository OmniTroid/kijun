// expect: exit 0
// [class.cdtor]/3 (its example): converting this to A* for X is defined, the C/B/D/A sublattice being
// constructed
struct A { };
struct B : virtual A { };
struct C : B { };
struct D : virtual A { D(A*) { } };
struct X { X(A*) { } };
struct E : C, D, X { E() : D((C*)this), X(this) { } };
int main() { E e; return 0; }
