// expect: exit 42
// [stmt.pre]/5, /6, [stmt.if]/1: an if statement's condition that declares a variable: its value the decision variable
// contextually converted to bool; the variable in scope in both substatements and destroyed when the if statement ends
// ([stmt.if]/3's equivalence, [basic.scope.block]/1), after the else branch; a pointer, a reference to const binding a
// temporary whose class temporary it extends ([class.temporary]/6)
extern "C" int putchar(int);
struct S { int v; ~S() { putchar('d'); putchar('0' + v); putchar(' '); } };
int g = 7;
int* find(int k) { return k ? &g : nullptr; }
int main() {
  int s = 0;
  if (int x = 3) s += x; else s -= 100;
  if (int x = 0) s -= 100; else s += 10 + x;
  if (int* p = find(1)) s += *p; else s -= 100;
  if (int* p = find(0)) s -= 100; else s += p == nullptr ? 2 : 0;
  putchar('a');
  if (const int& r = S{1}.v) { putchar('t'); s += r; } else putchar('e');
  putchar('b');
  if (const int& r = S{0}.v) putchar('t'); else { putchar('e'); s += r + 4; }
  putchar('c');
  bool b = false;
  if (bool c = !b) s += c ? 5 : 0;
  if (double d = 0.5) s += d > 0 ? 10 : 0;
  putchar('\n');
  return s;
}
