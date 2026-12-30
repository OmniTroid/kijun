// expect: exit 4
// [basic.life]/2, /9, /10 (S69): a float created in the storage of an int ends the int's lifetime; an int created there again
// through the float's pointer transparently replaces the original int (its storage exactly overlaid, of its type), so the name
// `i` designates the new int (MODEL.md 9.1's S69 [I], docs/UNCLEAR.md: the reuse that ended i's lifetime does not close /10's
// window, as [ptr.launder]'s example has it)
#include <new>
int main() { int i = 0; float* f = new (&i) float(1.5f); int* j = new (f) int(2); return *j + i; }
