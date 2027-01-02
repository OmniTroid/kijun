// expect: exit 0
// [expr.cond]/5 (S92): two function lvalues of one type give a function lvalue, called or bound to a reference
int g(int x) { return x + 1; }
int h(int x) { return x + 2; }
bool b = false;
int main() {
  int (&r)(int) = b ? g : h;
  return (b ? g : h)(1) == 3 && r(1) == 3 ? 0 : 1;
}
