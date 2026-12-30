// expect: undefined
// [basic.life]/12 (S69): creating an object of another type within the storage of a const complete object with automatic
// storage duration (S62's check, reached by another type)
#include <new>
int main() { const int c = 1; float* f = new (const_cast<int*>(&c)) float(1.5f); return *f > 1; }
