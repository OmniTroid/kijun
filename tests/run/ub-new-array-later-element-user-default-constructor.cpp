// expect: undefined: read of an indeterminate value: an object with dynamic storage duration a new-expression created ([expr.new]/10, [basic.indet]/1) whose initialization wrote no value [basic.indet]/2
// [expr.new]/9: p[1], with no initializer, is copy-initialized from an empty initializer list, value-initialized by S's
// user-provided default constructor, so default-initialized without zero-initialization ([dcl.init.general]/9.1); its
// storage has dynamic storage duration, so x has an indeterminate value ([basic.indet]/1), whose read is undefined
// (/2). Before S65 the later elements were zeroed first and this returned 0.
#include <new>
struct S { int x; S() {} };
int main() { S* p = new S[2]{S()}; int v = p[1].x; delete[] p; return v; }
