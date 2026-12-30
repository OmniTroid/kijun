// expect: ill-formed
// [expr.new]/1: the allocated type shall be a complete object type
#include <new>
struct X;
int main() { int i; new (&i) X; return 0; }
