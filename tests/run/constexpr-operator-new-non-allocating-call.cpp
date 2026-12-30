// expect: exit 0
// [intro.object]/16, [new.syn], [expr.const.core]/2 (S70): the non-allocating form is constexpr and, during constant evaluation,
// implicitly creates nothing: it returns its argument, which points to x, whose type is similar to int, so the conversion from void*
// and the write are constant
#include <new>
constexpr int f() { int x = 1; int* p = static_cast<int*>(operator new(sizeof(int), &x)); *p = 7; return x; }
static_assert(f() == 7);
constexpr bool g() { int x = 1; return operator new(sizeof(int), &x) == &x; }
static_assert(g());
// [new.delete.placement]/2: no precondition; the null pointer value gives itself (MODEL.md 9.1's S70 [I], docs/UNCLEAR.md)
constexpr bool h() { return operator new(sizeof(int), static_cast<void*>(nullptr)) == nullptr; }
static_assert(h());
int main() { return 0; }
