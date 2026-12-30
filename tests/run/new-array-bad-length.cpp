// expect: exit 0
// [expr.new]/8, [new.badlength] (S64): a bound whose value is less than zero, or a new-initializer providing more elements
// than the bound, is invalid: no allocation function is called and the new-expression throws an exception of a type that
// would match a handler of type std::bad_array_new_length, so also one of type std::bad_alloc, std::exception or `...`;
// a valid bound allocates
#include <new>
extern "C" int putchar(int);
int t(int n) { try { int* p = new int[n]; delete[] p; return 0; } catch (std::bad_alloc&) { return 1; } }
int u(int n) { try { int* p = new int[n]{1, 2, 3}; delete[] p; return 0; } catch (std::exception&) { return 2; } }
int v(long n) { try { int* p = new int[n]; delete[] p; return 0; } catch (...) { return 3; } }
int main() {
  putchar('0' + t(-1)); putchar('0' + t(2)); putchar('0' + u(2)); putchar('0' + u(3)); putchar('0' + v(-5));
  putchar('\n');
  return 0;
}
// output: 10203
