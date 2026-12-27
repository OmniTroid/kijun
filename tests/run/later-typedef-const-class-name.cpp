// expect: not in the reference yet
// [dcl.typedef]/4: `typedef const struct { } CT;` gives the class no typedef name for linkage purposes (`CT`
// is of type `const C`), so its type_info object's name is that of an unnamed class of a namespace, which
// Clang (`3$_0`) and GCC (`8._anon_0`) give differently (S37's stop)
#include <typeinfo>
typedef const struct { int a; } CT;
int main() { return typeid(CT).name()[0] == '\0'; }
