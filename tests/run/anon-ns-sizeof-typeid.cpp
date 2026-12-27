// expect: exit 3
// [expr.sizeof], [expr.typeid]: a member of an anonymous union of a namespace as an operand
#include <typeinfo>
namespace { static union { int a; double d; }; }
int main() {
  int r = 0;
  if (sizeof(a) == sizeof(int) && sizeof d == sizeof(double)) r += 1;
  if (typeid(d) == typeid(double)) r += 2;
  return r;
}
