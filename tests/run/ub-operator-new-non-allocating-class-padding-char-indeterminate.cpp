// expect: undefined
// [obj.lifetime]/5, [basic.indet]/2 (S84): as ub-operator-new-non-allocating-class-padding-over-new-indeterminate.cpp with a char
// created over the indeterminate padding byte: char is no unsigned ordinary character type, so the read is undefined
#include <new>
struct S { char a; int b; };
struct Q { char a; int b; };
int main() {
  Q* w = new Q;
  w->a = 1; w->b = 2;
  S* q = static_cast<S*>(operator new(sizeof(S), w));
  char* p = static_cast<char*>(operator new(1, &q->a + 1));
  char c = *p;
  (void)c;
  new (w) Q{1, 2};
  delete w;
  return 0;
}
