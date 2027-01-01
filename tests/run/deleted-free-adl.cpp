// expect: exit 5
// [basic.lookup.argdep], [dcl.fct.def.delete]/2: a deleted function found by argument-dependent lookup that overload
// resolution does not select (S86)
namespace N { struct A {}; void g(A, int) = delete; int g(A, long) { return 5; } }
int main() { N::A a; return g(a, 1L); }
