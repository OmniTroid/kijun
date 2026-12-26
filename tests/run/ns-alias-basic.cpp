// expect: exit 0
// [namespace.alias]/1 to /4: a namespace alias at namespace scope and one at block scope, of a nested
// namespace by a qualified-namespace-specifier, used in nested-name-specifiers
namespace A { namespace B { int x = 2; } }
namespace AB = A::B;
int main() {
  namespace L = A;
  return AB::x + L::B::x == 4 ? 0 : 1;
}
