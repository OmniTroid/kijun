// expect: exit 0
// [new.delete.placement]/5, [intro.object]/16 (S70): the array form operator new[](std::size_t, void*) in an array of unsigned char;
// the subscripts need an array of int, which implicit object creation creates at the first one (int[2], the maximal array within the
// region); its past-the-end pointer is two elements on
#include <new>
struct B { int pad; unsigned char buf[8]; };
int main() {
  B b;
  int* p = static_cast<int*>(operator new[](8, b.buf));
  p[0] = 1;
  p[1] = 2;
  int* q = p + 2;
  return p[0] + p[1] == 3 && q - p == 2 ? 0 : 1;
}
