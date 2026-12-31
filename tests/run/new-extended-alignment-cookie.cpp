// expect: exit 0
// [expr.new]/16, /17 (S78): the array allocation overhead of elements with new-extended alignment and a non-trivial destructor,
// max(sizeof(std::size_t), alignof(T)) bytes (the Itanium C++ ABI's array cookie, 2.7; DESIGN.md component 1), keeps the
// elements aligned to 64 in storage aligned to 64 ([new.delete.array]/1): an object of a type aligned to 64 placed in an
// element's storage meets its alignment requirement ([basic.align]/1, [basic.life]/2)
#include <new>
struct alignas(64) S { unsigned char b[64]; ~S() {} };
struct alignas(64) T { int v; };
int main() {
  S* a = new S[2];
  T* t = new (a[1].b) T{5};
  int r = t->v;
  t->~T();
  new (&a[1]) S;
  delete[] a;
  return r - 5;
}
