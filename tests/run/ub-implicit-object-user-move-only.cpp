// expect: undefined
// [class.prop]/8, [intro.object]/13 (S91): with its move constructor user-provided, the class has no trivial eligible
// constructor and is not an aggregate, so it is not an implicit-lifetime class and no object of it is created in the storage
#include <new>
struct S { int v; S() {} S(const S&) = delete; S(S&&) {} };
int main() { void* p = operator new(sizeof(S)); S* s = static_cast<S*>(p); s->v = 3; int r = s->v; operator delete(p); return r - 3; }
