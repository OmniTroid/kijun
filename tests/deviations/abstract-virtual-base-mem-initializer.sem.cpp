// expect: ill-formed
// [class.base.init]/7, /9 (note), [special]/7: a mem-initializer naming a virtual base class in a
// constructor of an abstract class is ignored during execution, which never initializes the virtual
// base class, but it is still a direct-initialization of V that must be well-formed; `V(nullptr)` has
// no viable constructor ([over.match.ctor]/1). GCC does not check it (catalogue entry
// abstract-virtual-base-mem-initializer).
struct V { V(int) { } };
struct A : virtual V { virtual void f() = 0; A() : V(nullptr) { } };
struct D : A { D() : V(1) { } void f() override { } };
int main() { D d; return 0; }
