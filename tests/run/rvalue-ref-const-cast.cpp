// expect: exit 4
// [expr.const.cast]/1, /4 (S90): const_cast to an rvalue reference type, of a glvalue and of a class prvalue (materialized),
// an xvalue of the same object
struct S { int v; };
int main() {
  const int c = 1;
  int&& r = const_cast<int&&>(c);
  S&& s = const_cast<S&&>(S{3});
  return r + s.v;
}
