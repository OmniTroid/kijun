// expect: exit 0
// [dcl.align]/6, [class.static.data]/3, /4 (S77): a static data member's declaration in its class and its definition outside it
// specify equivalent alignments; a definition with alignment-specifiers after a declaration without them is allowed (/6's first
// sentence); a const one initialized in its class is defined without an initializer; a constexpr one's declaration in the class is
// its definition, and a redeclaration outside it specifies the same alignment ([depr.static.constexpr])
#include <new>
struct S {
  alignas(16) static const int a = 1;
  alignas(8) static constexpr int b = 2;
  static unsigned char c[8];
};
alignas(16) const int S::a;
alignas(8) constexpr int S::b;
alignas(8) unsigned char S::c[8];
int main() {
  long* p = new (S::c) long(3);
  return S::a + S::b + *p - 6;
}
