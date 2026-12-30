// expect: undefined
// [basic.life]/2, /8 (S69): a float created in the storage of an int ends the int's lifetime, the float not nested within it;
// the name `i` still designates the int, which a float does not transparently replace ([basic.life]/9), so reading it is
// undefined whatever happens afterwards
#include <new>
int main() { int i = 0; float* f = new (&i) float(1.5f); return *f > 1 ? i : 7; }
