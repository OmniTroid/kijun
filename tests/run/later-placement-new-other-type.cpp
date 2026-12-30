// expect: not in the reference yet
// [intro.object]/2, [basic.life]/9: an object of another type created in the storage of an int, which needs a model of
// storage below objects
#include <new>
int main() { int i = 0; float* f = new (&i) float(1.5f); return *f > 1; }
