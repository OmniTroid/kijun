// expect: undefined: a non-static member of an object referred to after its destructor finished [class.cdtor]/1
// [class.cdtor]/1, [class.dtor]/13: c's members are destroyed in the reverse order of their
// declaration, so m2 is destroyed before m1; m1's destructor applies a pointer to member to m2 through
// a pointer kept from c's constructor, after m2's destructor finished. Clang and GCC do not diagnose it
// at run time.
struct M { int v; M* other; M(int x) : v(x), other(nullptr) {} ~M(); };
int M::* pv = &M::v;
M::~M() { if (other) v = (*other).*pv; }
struct C { M m1; M m2; C() : m1(1), m2(2) { m1.other = &m2; } };
int main() { { C c; } return 0; }
