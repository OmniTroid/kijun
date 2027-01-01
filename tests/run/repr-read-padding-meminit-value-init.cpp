// expect: exit 7
// [class.base.init]/7, [dcl.init.general]/5, /8 (S83): a mem-initializer `s()` value-initializes the member: S's default
// constructor is not user-provided, so s is zero-initialized first, its padding bits zero; an unsigned char created over its
// byte 1, padding, by a non-allocating call at the pointer past the end of its first member (S77), reads 0. Before S83 a stop: the
// zero step of the mem-initializer was the machine's, which may or may not be a zero-initialization
#include <new>
struct S { char a; int b; };
struct T { S s; T() : s() {} };
int main() {
  T t;
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &t.s.a + 1));
  int r = *p + 7;
  new (&t) T;
  return r;
}
