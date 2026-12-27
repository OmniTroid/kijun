// expect: not in the reference yet
// [dcl.typedef]/2, /4: an unnamed enumeration defined in an alias-declaration (Clang 2UE, GCC Uej2ua)
using UE = enum { ua };
int main() { UE e = ua; return e; }
