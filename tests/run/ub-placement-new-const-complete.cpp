// expect: undefined
// [basic.life]/12: creating an object within the storage of a const complete object with automatic storage duration
#include <new>
int main() { const int ci = 1; new (const_cast<int*>(&ci)) int(2); return 0; }
