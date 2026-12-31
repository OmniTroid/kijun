// expect: exit 34
// [stmt.switch]/2: the value of a condition that declares a variable is the value of the decision variable, converted and
// promoted as an expression's; the variable in scope in the substatement and its case labels, destroyed when the switch
// statement ends ([stmt.switch]/7's equivalence)
extern "C" int putchar(int);
struct S { int v; ~S() { putchar('d'); putchar('0' + v); } };
enum E { a, b, c };
enum class F : short { x = 1, y = 2 };
int main() {
  int s = 0;
  switch (int k = 2) { case 1: s -= 100; break; case 2: s += k; break; default: s -= 100; }
  switch (E e = c) { case a: break; case c: s += e * 2; break; default: break; }
  switch (F f = F::y) { case F::x: break; case F::y: s += static_cast<int>(f) * 3; break; }
  switch (const int& r = S{3}.v) { case 3: putchar('c'); s += r;
  default: putchar('f'); s += 10; }
  switch (char ch = 'a') { case 'a': s += 9; }
  switch (int z = 9) { default: s += z - 9; }
  putchar('\n');
  return s;
}
