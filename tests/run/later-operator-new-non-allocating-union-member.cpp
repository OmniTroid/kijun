// expect: not in the reference yet: implicit object creation by a call of the non-allocating operator new(std::size_t, void*) or operator new[](std::size_t, void*), where a member of a union of the type, whose storage is exactly that of the object created at the region's start, is there, which it would become, making it active (implicit object creation begins no union member's lifetime, MODEL.md 9.4's S69 [I]), is not in the reference yet
// [intro.object]/2, /13, [basic.life]/2 (S76): a float written through the result of the call on u.i would be created in the storage of
// the inactive member u.f, which [intro.object]/2 makes it, while implicit object creation begins no union member's lifetime (S69)
#include <new>
union U { int i; float f; };
int main() {
  U u;
  u.i = 1;
  float* f = static_cast<float*>(operator new(sizeof(float), &u.i));
  *f = 2.0f;
  return u.f == 2.0f ? 0 : 1;
}
