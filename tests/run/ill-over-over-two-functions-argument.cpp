// expect: ill-formed: line 8
// [over.over]/2, /5, [over.best.ics.general]/1 (S93; before, a function was taken, a bug of S92): an argument naming an
// overload set of which two functions have the parameter's function type gives no implicit conversion sequence
namespace A { int f(int) { return 1; } }
namespace B { int f(int) { return 2; } int f(double) { return 3; } }
int use(int (*p)(int)) { return p(1); }
int main() {
  using B::f; using A::f; return use(f);
}
