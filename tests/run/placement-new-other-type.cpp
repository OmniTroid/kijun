// expect: exit 1
// [basic.life]/2, [expr.new]/10 (S69; before, not in the reference yet): an object of another type created in the storage of an
// int ends the int's lifetime, the float not nested within it; the float is a complete object of its own
#include <new>
int main() { int i = 0; float* f = new (&i) float(1.5f); return *f > 1; }
