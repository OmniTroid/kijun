// expect: exit 30
// [expr.typeid]/5, [expr.sizeof]/2, [expr.alignof]/3 (S90): for a reference type, the referenced type
#include <typeinfo>
struct S { double d; };
int main() {
  return (typeid(int&&) == typeid(int)) + (typeid(const int&&) == typeid(int)) + sizeof(int&&) + sizeof(double&&) +
    alignof(S&&) + sizeof(S&&);
}
