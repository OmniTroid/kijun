// expect: ill-formed
// [dcl.link]/8, its example: a declaration directly contained in a linkage-specification has no
// storage-class-specifier
extern "C" static int f() { return 1; }
namespace A { extern "C" int f() { return 2; } }
int main() { return f() + A::f(); }
