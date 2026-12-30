// expect: ill-formed
// [expr.new]/1 and its note: references are not objects and cannot be created by new-expressions
#include <new>
int main() { int i; new (&i) int&; return 0; }
