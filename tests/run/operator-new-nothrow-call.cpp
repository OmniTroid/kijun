// expect: exit 0
// [new.delete.single]/5 to /7, /17 (S67): operator new(std::size_t, const std::nothrow_t&) returns storage as if obtained from
// operator new(std::size_t), released by operator delete(void*, const std::nothrow_t&) or operator delete(void*); never null
// (DESIGN.md component 1: allocation never fails); the array forms likewise ([new.delete.array]/4 to /7, /15)
#include <new>
int main() {
  void* p = operator new(4, std::nothrow);
  void* q = operator new(4, std::nothrow);
  void* r = operator new[](16, std::nothrow);
  operator delete(p, std::nothrow);
  operator delete(q);
  operator delete[](r, std::nothrow);
  return p && q && r ? 0 : 1;
}
