// expect: exit 98
// [expr.unary.op]/7: the operand of unary + is a prvalue of arithmetic, unscoped enumeration or pointer type, after the
// array-to-pointer conversion; for a pointer the result is its value (S53: before, `+p` was called ill-formed)
int a[2] = {1, 2};
constexpr int g = 7;
constexpr const int* p = +&g;
static_assert(*+p == 7);
int main() {
  int* q = +a;
  const char* s = +"abc";
  return *+q + *(+a + 1) + (+q == a) + s[1] - 3 - 1 + (*p - 7);
}
