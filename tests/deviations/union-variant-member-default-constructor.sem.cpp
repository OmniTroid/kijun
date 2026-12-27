// expect: exit 0
// [class.default.ctor]/2, /3, [class.base.init]/9: the defaulted default constructor of a union is not
// deleted for a variant member with a non-trivial default constructor; it is trivial, and
// default-initialization initializes no member
struct S { int x; S() : x(3) {} };
union U { S s; int i; };
int main() { U u; u.i = 0; return u.i; }
