// expect: exit 1
// [intro.object]/13, [obj.lifetime]/5, [basic.start.static]/2 (S81; MODEL.md 9.4's S81 [I], reading (a): the contents of the
// storage, the padding's included; before S81 a stop): an int created over a static S's first member (1) and its three bytes of
// padding (zero) is 1; S recreated in its storage before termination, whose implicit destruction of the ended S would be undefined
// (S61's [I])
#include <new>
struct S { char a; int b; };
S s{1, 2};
int main() {
  int* p = static_cast<int*>(operator new(sizeof(int), &s));
  int r = *p;
  new (&s) S{1, 2};
  return r;
}
