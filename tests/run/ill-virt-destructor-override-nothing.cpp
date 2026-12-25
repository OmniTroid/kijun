// expect: ill-formed
// [class.mem.general]/19: a virt-specifier on a destructor that is not virtual, the base class's not
// being virtual
struct B { ~B() {} };
struct D : B { ~D() override {} };
int main() { return 0; }
