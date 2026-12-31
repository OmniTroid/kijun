// expect: exit 0
// [new.delete.single]/11 (S78): storage a new-expression of a type with new-extended alignment obtained from operator
// new(std::size_t, std::align_val_t), its object destroyed by an explicit destructor call, deallocated by a call of operator
// delete(void*, std::size_t, std::align_val_t) by its operator-function-id with the size and alignment arguments the
// allocation function was passed: defined
#include <new>
int d = 0;
struct alignas(32) S { int v = 3; ~S() { d = 1; } };
int main() {
  S* p = new S;
  int r = p->v;
  p->~S();
  operator delete(p, sizeof(S), std::align_val_t(32));
  return r + d - 4;
}
