// expect: exit 15
// [expr.new]/8 (S64): the bound is implicitly converted to std::size_t: from int, unsigned, long, bool and an unscoped
// enumeration, each value evaluated at run time
enum E { two = 2 };
int main() {
  int n = 2; unsigned u = 3; long l = 4; bool t = true; E e = two;
  int* p = new int[n]{1, 1}; int r = p[0] + p[1]; delete[] p;
  p = new int[u]{1, 1, 1}; r += p[0] + p[1] + p[2]; delete[] p;
  p = new int[l](); p[3] = 4; r += p[3]; delete[] p;
  p = new int[t]{5}; r += p[0]; delete[] p;
  p = new int[e]{1}; r += p[0] + p[1]; delete[] p;
  return r;
}
