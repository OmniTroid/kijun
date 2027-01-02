// expect: exit 122
// [over.ics.rank]/3.2.3 (S90): a reference binding of an rvalue reference to an rvalue is better than one of an lvalue
// reference to const; an lvalue has no viable `int&&` (/3, [dcl.init.ref]/5.4); `f(int&)` and `f(int&&)` are two
// functions ([dcl.fct]/5); the `&&` and `&` ref-qualifiers of a member function on an xvalue and an lvalue
int f(const int&) { return 1; }
int f(int&&) { return 2; }
int k(int&) { return 1; }
int k(int&&) { return 2; }
struct S { int v; int m() && { return v; } int m() & { return v + 10; } };
int main() {
  int i = 0;
  int&& r = 3;
  S s{1};
  int a = f(i) * 100 + f(3) * 10 + f(static_cast<int&&>(i));
  int b = k(r) * 10 + k(static_cast<int&&>(r));
  int c = static_cast<S&&>(s).m() + s.m() * 10;
  return a + b + c - 123;
}
