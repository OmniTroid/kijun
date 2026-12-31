// expect: exit 0
// [intro.object]/13, /16, [basic.life]/2 (S76): a float written through the result of the call on s.a needs a float created in s.a's
// storage, which ends the lifetimes of s.a and s (part of whose storage it reuses); an S created at &s transparently replaces s
// before its lifetime would be needed again
#include <new>
struct S { int a; float f; };
int main() {
  S s{1, 2.0f};
  float* g = static_cast<float*>(operator new(sizeof(float), &s.a));
  *g = 3.0f;
  bool ok = *g == 3.0f;
  new (&s) S{4, 5.0f};
  return ok && s.a == 4 ? 0 : 1;
}
