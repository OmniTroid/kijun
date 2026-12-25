// expect: undefined: a pointer to member converted to a class that neither contains its member nor is a base class of the class containing it, per subobject [conv.mem]/2
// [conv.mem]/2: a pointer to member of X that refers to a member of D0 (after a cast to the base class
// X) converted to `int M::*` for a class M derived from X but unrelated to D0
struct X { int x; };
struct D0 : X { int m; };
struct M : X { int q; };
int main() { int X::* px = static_cast<int X::*>(&D0::m); int M::* pm = px; return pm != 0; }
