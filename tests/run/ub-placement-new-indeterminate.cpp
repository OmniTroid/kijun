// expect: undefined
// [basic.indet]/1, /2 (MODEL.md 9.1 [I], docs/UNCLEAR.md): the int a placement new-expression without a new-initializer
// creates has dynamic storage duration ([expr.new]/10) and no initialization: its value is indeterminate, and reading it is
// undefined
#include <new>
int main() { int i = 1; new (&i) int; return i; }
