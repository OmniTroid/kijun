// expect: exit 10
// [expr.const.core]/2 (S64): an array new-expression whose selected allocation function is the replaceable global
// operator new[](std::size_t) and whose storage an array delete expression deallocates within the evaluation, with a bound
// evaluated within it
constexpr int f(int n) {
  int* p = new int[n]{};
  for (int i = 0; i < n; ++i) p[i] = i + 1;
  int v = 0;
  for (int i = 0; i < n; ++i) v += p[i];
  delete[] p;
  return v;
}
static_assert(f(3) == 6);
static_assert(f(0) == 0);
int main() { return f(4); }
