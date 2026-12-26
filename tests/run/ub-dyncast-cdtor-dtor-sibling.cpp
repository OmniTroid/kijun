// expect: undefined: the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not a pointer to the constructor's or destructor's own class or one of its bases [class.cdtor]/6
// [class.cdtor]/6 in a destructor: in B's destructor, a pointer to its sibling A, destroyed after it
struct A { virtual ~A() {} };
struct B { A* a = nullptr; virtual ~B(); };
struct D : A, B { D() { a = this; } };
B::~B() { dynamic_cast<void*>(a); }
int main() { { D d; } return 0; }
