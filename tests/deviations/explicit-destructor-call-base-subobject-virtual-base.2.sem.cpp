// expect: exit 0
// [class.dtor]/13, /16, [class.virtual]/16 (S61): the same through a pointer to the base class subobject, the qualified call not
// virtual although the destructor is
int g;
struct V { ~V() { g = 1; } };
struct B : virtual V { virtual ~B() {} };
struct D : B { ~D() {} };
union U { D d; int i; U() : d() {} ~U() {} };
int main() { U u; B* p = &u.d; p->B::~B(); u.i = 0; return g; }
