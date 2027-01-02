// expect: exit 38
// [dcl.ref]/2, [dcl.init.ref]/5.3, /5.4 (S90): rvalue reference variables bound directly to an xvalue, to the temporary
// of a prvalue, and to a temporary of a converted lvalue of a type the referenced type is not reference-related to
// (`long`, `int` to `double`); braced initializers by [dcl.init.list]/3.9, /3.10
struct S { int v; };
int main() {
  int&& a = 3;
  const int&& b = 4;
  int i = 1;
  int&& c = static_cast<int&&>(i);
  c = 5;
  long l = 5;
  int&& d = l;
  d = 2;
  double&& e = i;
  S&& s = S{1};
  s.v += 1;
  int&& f{3};
  int&& g = {3};
  int&& h{};
  return a + b + i + l + d + (int)e + s.v + f + g + h + 6;
}
