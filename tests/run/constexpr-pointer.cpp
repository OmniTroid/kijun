// expect: exit 109
// [dcl.constexpr]/6, [expr.const.init]/3, /4: constexpr pointers to objects with static storage duration, to an
// element of an array, to a string literal, and null; the pointer is const, not what it points to
int g;
int a[3] = {1, 2, 3};
constexpr int* p = &g;
constexpr int* n = nullptr;
constexpr int* q = &a[1];
constexpr const char* s = "hi";
int main() {
  *p = 2;
  static constexpr int* r = &a[2];
  *r = 4;
  return g + (n == nullptr) + (q - a) + s[1] + a[2] - 4;   // 2 + 1 + 1 + 105 + 4 - 4
}
