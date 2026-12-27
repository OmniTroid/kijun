// expect: ill-formed
// [namespace.udecl]/10: the variable a using-declarator names and a member of a static anonymous union of
// its name declared after it in that scope potentially conflict
namespace M { int a; }
using M::a;
static union { int a; };
int main() { return 0; }
