// expect: exit 0
// [new.delete.single]/11, [basic.life]/1.4 (S68): a sized deallocation of storage holding objects implicit object creation created:
// their lifetimes end with the storage, no destructor called
#include <new>
struct S { int a, b; };
int main() { S* s = static_cast<S*>(operator new(2 * sizeof(S))); s[1].b = 3; int r = s[1].b; operator delete(s, 2 * sizeof(S)); return r - 3; }
