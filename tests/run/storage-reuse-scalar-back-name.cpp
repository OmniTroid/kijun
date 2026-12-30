// expect: exit 2
// [basic.life]/9, /10 (S69): after a float reused its storage, a placement new-expression of int at `&i` transparently replaces
// the original int, and `i` designates the new one
#include <new>
int main() { int i = 0; float* f = new (&i) float(1.5f); if (*f < 1) return 9; new (&i) int(2); return i; }
