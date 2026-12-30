// expect: exit 0
// [class.dtor]/13, /16 (S61): a qualified explicit destructor call for a base class subobject runs that class's destructor for an
// object that is not a most derived object, which destroys no virtual base class subobject ("if X is the most derived class ...,
// its destructor calls the destructors for X's virtual base classes")
int g;
struct V { ~V() { g = 1; } };
struct B : virtual V { ~B() {} };
struct D : B { ~D() {} };
union U { D d; int i; U() : d() {} ~U() {} };
int main() { U u; u.d.B::~B(); u.i = 0; return g; }
