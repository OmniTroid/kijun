// expect: ill-formed
// [expr.new]/20, [over.match.viable]: no allocation function of <new> takes the argument list (sizeof(int), 1, &i)
#include <new>
int main() { int i; new (1, &i) int; return 0; }
