// expect: ill-formed
// [dcl.link]/8: a declaration directly contained in a linkage-specification has no storage-class-specifier, after
// a type name too
struct S { int a; };
extern "C" S static f();
int main() { return 0; }
