// expect: ill-formed
// [class.default.ctor]/2, [special]/7: the virtual base class V is a potentially constructed subobject
// of D, which is not abstract, and V has no usable default constructor: D's defaulted default
// constructor is deleted, though A initializes V itself
struct V { V() = delete; V(int) { } };
struct A : virtual V { A() : V(1) { } };
struct D : A { };
int main() { D d; return 0; }
