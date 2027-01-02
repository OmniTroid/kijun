// expect: exit 8
// [class.temporary]/6, [dcl.init.aggr] (S90): a reference member of rvalue reference type of an aggregate bound to a
// temporary; member access and `.*` on an xvalue of class type are xvalues
struct A { int&& m; };
struct S { int m; };
int main() {
  A a{3};
  S s{3};
  int&& r = static_cast<S&&>(s).m;
  int S::* pm = &S::m;
  int&& q = static_cast<S&&>(s).*pm;
  r = 5;
  return q + a.m;
}
