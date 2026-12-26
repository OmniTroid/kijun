// expect: exit 3
// [class.cdtor]/3, the well-defined conversions of its example: `D((C*)this)`, E* to C* defined because
// E() has started and C* to A* because C is fully constructed; and `X(this)`, upon whose construction the
// C/B/D/A sublattice is fully constructed (MODEL.md 9.1)
struct A { int a = 1; };
struct B : virtual A { };
struct C : B { };
struct D : virtual A { int d; D(A* p) : d(p->a) { } };
struct X { int x; X(A* p) : x(p->a + 1) { } };
struct E : C, D, X {
  E() : D((C*)this),    // defined
  X(this) {}            // defined
};
int main() { E e; return e.d + e.x; }
