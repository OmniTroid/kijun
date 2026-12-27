// expect: exit 0
// [expr.unary.op]/1, [expr.const.init]/8: indirection through a constant pointer to an object usable in constant
// expressions reads its value: `*p`, `p[i]`, `*(p + i)`, `p->m`, and the elements of a string literal object
constexpr int c = 5;
constexpr const int* pc = &c;
constexpr int ca[3] = {7, 8, 9};
constexpr const int* pa = ca;
struct S { int m; int n; };
constexpr S cs{1, 2};
constexpr const S* ps = &cs;
constexpr const char* str = "ab";
static_assert(*pc == 5 && pc[0] == 5);
static_assert(pa[2] == 9 && *(pa + 1) == 8 && *pa == 7);
static_assert(ps->n == 2 && (*ps).m == 1);
static_assert(str[1] == 'b' && *(str + 1) == 'b' && str[2] == 0);
static_assert(&*pc == &c && &pa[1] == &ca[1]);
int main() { return *pc + pa[0] - 12; }
