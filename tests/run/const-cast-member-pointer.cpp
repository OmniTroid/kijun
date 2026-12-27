// expect: exit 9
// [expr.const.cast]/3: a pointer to data member of type const int S::* to int S::*, the same member; the null member
// pointer value to the null member pointer value
struct S { int a; int b; };
int main() {
  const int S::* cpm = &S::b;
  int S::* pm = const_cast<int S::*>(cpm);
  S s{1, 2};
  s.*pm = 9;
  const int S::* cn = nullptr;
  int S::* n = const_cast<int S::*>(cn);
  return n == nullptr && pm == &S::b ? s.b : 0;
}
