// expect: ill-formed
// [over.call.func]/3: in a static member function the implied object argument of an unqualified call
// is contrived; overload resolution selects the non-static f(double), so the call is ill-formed.
struct X {
  static int f(int) { return 1; }
  int f(double) { return 2; }
  static int h() { return f(1.0); }
};
int main() { return X::h(); }
