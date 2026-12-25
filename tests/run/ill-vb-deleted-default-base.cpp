// expect: ill-formed
// [special]/7, [class.default.ctor]/2: V is a potentially constructed subobject of A and has no default
// constructor, so A's implicit default constructor is deleted; D's constructor default-initializes its
// A subobject by it ([dcl.fct.def.delete]/2), though A's constructor would not initialize V there.
// (Before S17 both tools accepted this, as Clang and GCC do not.)
struct V { V(int) { } };
struct A : virtual V { };
struct D : A { D() : V(4) { } };
int main() { D d; return 0; }
