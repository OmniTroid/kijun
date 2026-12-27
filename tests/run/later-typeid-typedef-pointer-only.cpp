// expect: not in the reference yet
// [type.info], [dcl.typedef]/4: an unnamed class defined in a typedef declaration whose declarators all give
// other types has no typedef name for linkage purposes, and its name is that of an unnamed class of a namespace
// (Clang P3$_0, GCC P9._anon_0)
#include <typeinfo>
typedef struct { int z; } *OnlyP;
int main() { return typeid(OnlyP).name()[0] == 80 ? 0 : 1; }
