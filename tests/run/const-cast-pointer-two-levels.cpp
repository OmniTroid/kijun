// expect: exit 3
// [expr.const.cast]/3: similar types with the same levels: const int* const* to int**, and int** to const int**, which
// no implicit conversion performs ([conv.qual]/3) and a const_cast may
int x = 3;
int main() {
  int* p = &x;
  int** pp = &p;
  const int* const* cpp = pp;
  int** back = const_cast<int**>(cpp);
  const int** w = const_cast<const int**>(pp);
  return back == pp && *w == p ? **back : 0;
}
