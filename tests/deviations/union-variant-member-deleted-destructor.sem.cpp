// expect: exit 1
// [class.default.ctor]/2, [class.dtor]/7, /8 (S60): a variant member whose destructor is deleted makes neither the union's
// default constructor (it has no default member initializer) nor its destructor deleted
struct D { ~D() = delete; };
union U { D d; int i; };
int main() { U u; u.i = 1; return u.i; }
