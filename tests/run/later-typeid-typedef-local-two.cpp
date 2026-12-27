// expect: not in the reference yet
// [type.info], [dcl.typedef]/4: the name of a local unnamed class with a typedef name for linkage purposes whose
// function declares another: Clang numbers them together in the order it mangles them (Z1fvE1A, Z1fvE1B_0 for
// B mangled after A), GCC by name (Z1fvE1B)
#include <typeinfo>
int f() { typedef struct {} A; typedef enum { k } B; return typeid(A).name()[0] + typeid(B).name()[0]; }
int main() { return f() == 2 * 90 ? 0 : 1; }
