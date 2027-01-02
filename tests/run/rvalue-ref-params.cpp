// expect: exit 35
// [over.ics.ref], [dcl.init.ref]/5 (S90): parameters of rvalue reference type bound to prvalues, xvalues, braced lists
// ([dcl.init.list]/3.10), in calls of functions, of member functions with the `&&` ref-qualifier, of converting and
// inherited constructors
struct T { int v; };
struct S { int w; S(T&& t) : w(t.v) {} };
struct B { int v; B(int&& x) : v(x) {} };
struct D : B { using B::B; };
struct U { int v; int h(U&& o) && { return v + o.v; } };
int f(int&& x) { return x; }
int g(int&& x) { return x + 1; }
int main() {
  int i = 1;
  S s = T{7};
  S u(T{8});
  D d(5);
  return f(2) + f(static_cast<int&&>(i)) + U{1}.h(U{2}) + s.w + u.w + d.v + g({}) + g({4}) + 3;
}
