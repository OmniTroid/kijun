// expect: undefined
// [basic.life]/8, [expr.new]/27 (S66): after the initialization of the array an array placement new-expression creates ends by an
// exception, the storage holds no object, and reading an element through the old array's name accesses none
#include <new>
struct T { int v; T(int x) : v(x) { if (x == 2) throw 1; } };
int main() { T buf[2] = {T(5), T(6)}; try { new (buf) T[2]{T(1), T(2)}; } catch (int) {} return buf[0].v; }
