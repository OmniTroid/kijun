// expect: undefined
// [basic.life]/12: within the storage of a member of a const complete object
#include <new>
struct S { int a; int b; };
const S s{1, 2};
int main() { new (const_cast<int*>(&s.b)) int(3); return 0; }
