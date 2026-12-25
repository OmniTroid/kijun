// expect: undefined: a conversion to a virtual base class through a base class subobject whose construction has not started [class.cdtor]/3
// [class.cdtor]/3 (its example): E* to A* in the mem-initializer of D, whose construction has not
// started; the path through C would be defined
struct A { };
struct B : virtual A { };
struct C : B { };
struct D : virtual A { D(A*) { } };
struct X { X(A*) { } };
struct E : C, D, X { E() : D(this), X(this) { } };
int main() { E e; return 0; }
