// expect: exit 15
// [expr.new]/11, /21, /24, [new.delete.placement]/5, [basic.life]/9, /10 (S66): array placement new-expressions whose allocation
// function is operator new[](std::size_t, void*) create an array object "array of 2 int" in place of a complete array object of
// that type: braced, value-initialized by `{}` and `()`, and with the bound deduced from the initializer (/7); the result points
// to the initial element, the placement argument's, and the name of the old array designates the new one
#include <new>
int main() {
  int buf[2] = {1, 2};
  int* p = new (buf) int[2]{3, 4};
  int r = (p[1] == 4) + 2 * (buf[1] == 4) + 4 * (p == buf);
  int* q = new (buf) int[2]{};
  r += q[1] + buf[0];
  q = new (buf) int[2]();
  r += q[0] + buf[1];
  int* s = new (buf) int[]{3, 5};
  return r + s[0] + buf[1];
}
