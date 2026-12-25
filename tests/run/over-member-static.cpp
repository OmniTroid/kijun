// expect: exit 33
// [over.match.funcs.general]/4: a static member function's implicit object parameter matches any
// object, neither better nor worse than another sequence ([over.best.ics.general]/8); the arguments
// decide between the static f(int) and the non-static f(double). An unqualified call in a member
// function has `(*this)` as the implied object argument; in a static member function the argument is
// contrived, and selecting a non-static function there would be ill-formed ([over.call.func]/3).
struct X {
  int v = 3;
  static int f(int) { return 10; }
  int f(double) { return v; }
  int g() { return f(1) + f(1.0); }
  static int h() { return f(2); }
};
int main() {
  X x;
  return x.g() + X::h() + x.f(0) - 0 * X::f(1);
}
