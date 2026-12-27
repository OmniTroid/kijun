// expect: exit 15
// [expr.eq]/4, [expr.rel]/4, /5: constant pointers compared by their addresses: equal to themselves, unequal to
// other objects and to null; within one array by their subscripts, past the end included; two members of one
// object by their order of declaration; and in enumerators, case labels and bit-field widths
int g, h;
int a[3];
struct S { int m; int n; int k[2]; } s;
constexpr int* pg = &g;
constexpr int* pa1 = &a[1];
constexpr int* pa2 = a + 2;
constexpr int* end = a + 3;
constexpr int* null = nullptr;
static_assert(pg == &g && pg != &h && pg != null && null == nullptr);
static_assert(pa1 != pa2 && pa1 < pa2 && pa2 <= end && end > pa1 && end >= end && !(pa1 > pa2));
static_assert(&s.m < &s.n && &s.n < &s.k[0] && &s.k[0] < &s.k[1] && &s.m <= &s.m);
static_assert(&a[0] == a && end == &a[0] + 3);
enum { E = pa1 < pa2 ? 4 : 0 };
struct B { unsigned w : (end > a ? 3 : 1); };
int main() {
  B b{7};
  switch (1) {
    case (pg == &g): return E + b.w + 4;
  }
  return 0;
}
