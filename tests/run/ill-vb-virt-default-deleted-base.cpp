// expect: ill-formed
// [special]/7, [class.default.ctor]/2: A is not abstract, so V is a potentially constructed subobject
// of it and A's defaulted default constructor is deleted, V having no default constructor; D's
// constructor default-initializes its A subobject by it ([dcl.fct.def.delete]/2), though A's
// constructor would not initialize V there.
struct V { V(int) { } };
struct A : virtual V { virtual int f() { return 0; } };
struct D : A { D() : V(4) { } };
int main() { D d; return 0; }
