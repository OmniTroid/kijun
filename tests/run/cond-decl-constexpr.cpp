// expect: exit 9
// [stmt.pre]/8: `constexpr` in a condition's decl-specifier-seq; [dcl.constexpr]/6: a constexpr decision variable, usable in
// constant expressions in its scope; constant evaluation of loops whose condition declares a variable, the variable's class
// temporary destroyed each iteration by its constexpr destructor ([expr.const.core]/2; with a while statement Clang's constant
// evaluator omits the last destruction, catalogue `constexpr-while-condition-variable-destruction`)
struct D { int v; int* c; constexpr ~D() { ++*c; } };
constexpr int sum(int n) { int s = 0; while (int k = n--) s += k; return s; }
constexpr int dtors(int n) { int cnt = 0; for (; const int& k = D{n, &cnt}.v; --n) {} return cnt; }
constexpr int fsum(int n) { int s = 0; for (int i = 0; int k = n - i; ++i) s += k; return s; }
constexpr int sw(int v) { switch (int k = v * 2; int m = k + 1) { case 5: return m; default: return 0; } }
static_assert(sum(3) == 6);
static_assert(dtors(3) == 4);
static_assert(fsum(3) == 6);
static_assert(sw(2) == 5);
int main() {
  int s = 0;
  if (constexpr int c = 3) { static_assert(c == 3); s += c; }
  if (int constexpr c = 2) { enum { e = c }; s += e; }
  switch (constexpr int k = 1) { case k: s += 4; }
  return s;
}
