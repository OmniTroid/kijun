// expect: ill-formed: line 7: more than one function of the overload set 'f' has the function type of the target type
// [over.over]/2, /5 (S93; before, a function was taken, a bug of S92): a static_cast's target selects two functions of its
// type, `A::f` and `B::f`, named through using-declarations
namespace A { int f(int) { return 1; } }
namespace B { int f(int) { return 2; } int f(double) { return 3; } }
int main() {
  using B::f; using A::f; return static_cast<int(*)(int)>(f)(1);
}
