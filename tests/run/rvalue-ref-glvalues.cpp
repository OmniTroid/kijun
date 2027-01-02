// expect: exit 18
// [expr.cond]/5, [expr.comma]/1 (S90): a conditional of two xvalues of one non-class type and a comma with an xvalue right
// operand are xvalues; an rvalue reference binds the base class subobject of a class prvalue
struct B { int v; };
struct D : B {};
int main() {
  int x = 1, y = 2;
  bool b = true;
  int&& r = b ? static_cast<int&&>(x) : static_cast<int&&>(y);
  r = 9;
  int&& s = (x, static_cast<int&&>(y));
  s = 9;
  B&& d = D{};
  return x + y + d.v;
}
