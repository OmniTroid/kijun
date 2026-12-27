// expect: exit 3
// [expr.typeid]/4: typeid of a member of a static anonymous union of a block and of a namespace
#include <typeinfo>
namespace N { static union { long l; char c; }; }
int f() { static union { int n; float x; }; return typeid(x) == typeid(float) ? 1 : 0; }
int main() { return f() + (typeid(N::l) == typeid(long) ? 2 : 0); }
