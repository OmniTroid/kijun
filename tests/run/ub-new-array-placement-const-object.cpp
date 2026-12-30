// expect: undefined
// [basic.life]/12 (S66): creating an array object within the storage that a const complete object with automatic storage
// duration occupies
#include <new>
int main() { const int c[2] = {1, 2}; int* p = new ((void*)c) int[2]{3, 4}; return p[0]; }
