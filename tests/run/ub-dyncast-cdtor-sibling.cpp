// expect: undefined: the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not a pointer to the constructor's or destructor's own class or one of its bases [class.cdtor]/6
// [class.cdtor]/6: in B's constructor, a pointer to its sibling A in D (A* from `(A*)this`): A is not B
// nor one of its bases
struct A { virtual ~A() {} };
struct B { B(A* a); virtual ~B() {} };
struct D : A, B { D() : B((A*)this) {} };
B::B(A* a) { dynamic_cast<D*>(a); }
int main() { D d; return 0; }
