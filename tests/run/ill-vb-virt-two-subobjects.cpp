// expect: ill-formed
// [class.virtual]/2: the V subobject shared by D's two A subobjects (B1's and B2's) has two final
// overriders, A::f of each A subobject ([I] final overriders are counted per subobject of their
// `this`: "a virtual member function V of a class object S"), so D is ill-formed, as Clang and GCC
// say.
struct V { virtual int f() { return 1; } };
struct A : virtual V { int f() { return 2; } };
struct B1 : A { };
struct B2 : A { };
struct D : B1, B2 { };
int main() { return 0; }
