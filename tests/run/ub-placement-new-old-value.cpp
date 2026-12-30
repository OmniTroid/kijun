// expect: undefined
// [basic.life]/2's example: "storage is considered reused after it is returned from the allocation function, but before the
// evaluation of the new-initializer", so x.m in the new-initializer reads an object whose lifetime has ended
#include <new>
struct S { int m; };
int main() { S x{1}; new (&x) S{x.m}; return x.m; }
