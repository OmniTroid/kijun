// expect: ill-formed
// [class.virtual]/2, [I] per subobject: B1::f overrides A::f, but not for B2's A subobject, which is
// not a base class subobject of B1, so for the V subobject they share both B1::f and A::f of B2's A
// are final overriders: ill-formed, as Clang and GCC say. (Read literally, "the most derived class
// ... has another member function that overrides V", B1::f, would leave only B1::f; but the second
// example of /2 keeps A::f as the final overrider of B's A in `D : B, C` although C::f overrides A::f.)
struct V { virtual int f() { return 1; } };
struct A : virtual V { int f() { return 2; } };
struct B1 : A { int f() { return 3; } };
struct B2 : A { };
struct D : B1, B2 { };
int main() { return 0; }
