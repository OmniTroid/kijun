// expect: undefined
// [basic.life]/12: the temporary a reference to const binds is a const object ([dcl.init.ref]/5: of type cv1 T4) with
// automatic storage duration ([basic.stc.general]/2); creating an object within its storage is undefined
#include <new>
struct S { int v; };
int main() { const S& r = S{1}; new (const_cast<S*>(&r)) S{2}; return 0; }
