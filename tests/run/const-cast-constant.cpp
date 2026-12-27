// expect: exit 3
// [expr.const.core]: no rule excludes a const_cast; the result points to the same object or member
// ([expr.const.cast]/3) and refers to the same object (/4), so these are constant expressions and the object
// read through them is usable in constant expressions ([expr.const.init]/6, /7)
const int c = 1;
constexpr int* p = const_cast<int*>(&c);
constexpr const int* q = const_cast<const int*>(p);
static_assert(*p == 1);
static_assert(*q == 1 && p == q);
struct S { int a; int b; };
constexpr S s{1, 2};
constexpr int S::* pm = const_cast<int S::*>(&S::b);
static_assert(s.*pm == 2);
const int d = 3;
const int& r = d;
static_assert(const_cast<int&>(r) == 3);
constexpr int* pd = &const_cast<int&>(r);
int main() { return *pd + *p - 1; }
