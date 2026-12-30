// expect: exit 7
// [expr.new]/1's note, [basic.life]/9 (S66): an array placement new-expression creating an array of const int in place of an array
// of int that is not const (transparently replaceable: of the same type ignoring cv), read through the result and the old name
#include <new>
int main() { int buf[2] = {1, 2}; const int* p = new (buf) const int[2]{3, 4}; return p[0] + buf[1]; }
