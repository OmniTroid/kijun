// expect: exit 29
// [expr.call]/15 (S90): a call of a function whose return type is an rvalue reference to an object type is an xvalue: it binds
// an rvalue reference and a reference to const, member access on it is an xvalue ([expr.ref]/7)
struct S { int m; };
S s{3};
int x = 7;
int&& f(int& y) { return static_cast<int&&>(y); }
S&& h() { return static_cast<S&&>(s); }
int&& gx() { return static_cast<int&&>(x); }
int main() {
  int i = 1;
  int&& r = f(i);
  r = 5;
  const int& c = gx();
  int&& m = h().m;
  m += 10;
  return i + h().m + c + 4;
}
