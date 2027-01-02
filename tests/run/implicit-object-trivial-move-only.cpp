// expect: exit 0
// [class.prop]/8, [special]/6 (S91): a class whose only trivial eligible constructor is its defaulted move constructor (its
// default constructor user-provided, its copy constructor deleted) is an implicit-lifetime class, so accessing a member
// through the storage an allocation function returned creates an object of it ([intro.object]/13)
#include <new>
struct S { int v; S() {} S(const S&) = delete; S(S&&) = default; };
int main() { void* p = operator new(sizeof(S)); S* s = static_cast<S*>(p); s->v = 3; int r = s->v; operator delete(p); return r - 3; }
