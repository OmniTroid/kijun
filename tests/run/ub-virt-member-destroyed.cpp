// expect: undefined
// [basic.life]/7: in the destructor of the base class, a member of the derived class has been
// destroyed ([class.dtor]/13), and a virtual call for it is outside its lifetime
struct M { virtual int f() { return 1; } virtual ~M() {} };
struct A { M* p = 0; virtual ~A() { if (p) p->f(); } };
struct B : A { M m; B() { p = &m; } };
int main() { B b; return 0; }
