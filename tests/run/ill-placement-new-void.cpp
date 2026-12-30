// expect: ill-formed
// [expr.new]/1: the allocated type shall be a complete object type, which void is not
#include <new>
int main() { int i; new (&i) void; return 0; }
