// expect: ill-formed: line 4: the function 'g' is deleted
// [dcl.fct.def.delete]/2, [basic.lookup.argdep]: argument-dependent lookup finds a deleted function that overload resolution selects (S86)
namespace N { struct A {}; void g(A) = delete; }
int main() { N::A a; g(a); }
