// expect: exit 0
// [expr.new]/20 (S77): for a type with new-extended alignment the first resolution, (std::size_t, std::align_val_t, void*), finds
// no function of <new>, and the second, without the alignment argument, the non-allocating form: a placement new-expression into an
// aligned buffer
#include <new>
struct alignas(32) S { int v = 3; };
int main() {
  alignas(32) unsigned char buf[64];
  S* p = new (buf + 32) S;
  return p->v - 3;
}
