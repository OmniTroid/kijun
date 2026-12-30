// expect: ill-formed
// [expr.new]/1, [dcl.name]/1: the parenthesized form takes a nofun-type-id, which `int()` (a function type) is not
#include <new>
int main() { int i; new (&i) (int()); return 0; }
