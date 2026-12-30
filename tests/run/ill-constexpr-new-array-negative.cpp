// expect: ill-formed
// [expr.new]/8, [expr.const.core]/2 (S64): a bound evaluated within a constant evaluation whose value is less than zero: the
// new-expression would throw a std::bad_array_new_length where no definition of the exception type is reachable
constexpr int f(int n) { int* p = new int[n]; delete[] p; return 1; }
static_assert(f(-1) == 1);
int main() { return 0; }
