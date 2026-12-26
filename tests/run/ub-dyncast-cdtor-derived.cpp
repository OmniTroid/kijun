// expect: undefined: the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not a pointer to the constructor's or destructor's own class or one of its bases [class.cdtor]/6
// [class.cdtor]/6: in B's constructor, a pointer to the D under construction, of static type D*, which is
// not B nor one of its bases
struct D;
struct B { B(D* d); virtual ~B() {} };
struct D : B { D() : B(this) {} };
B::B(D* d) { dynamic_cast<void*>(d); }
int main() { D d; return 0; }
