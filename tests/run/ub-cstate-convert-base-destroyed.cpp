// expect: undefined: a conversion to a base class through a base class subobject whose destruction has completed [class.cdtor]/3
// [class.cdtor]/3: D's base class subobjects are destroyed in the reverse order of their construction
// ([class.dtor]/13), C before B; in B's destructor the conversion of D* to A* goes through C, derived from
// A, whose destruction has completed, while D's has not. Clang and GCC do not diagnose it at run time.
struct A { int a = 1; ~A() {} };
struct C : A { ~C() {} };
struct D;
struct B { D* d = nullptr; ~B(); };
struct D : B, C { D() { d = this; } };
A* up(D* p) { return p; }
B::~B() { if (d) up(d); }
int main() { D d; return 0; }
