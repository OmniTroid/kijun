// expect: ill-formed: line 8: more than one function of the overload set 'f' has the function type of the target type
// [over.over]/2, /5 (S93; before, the first function of the target's type was taken, and the two tools took different ones, a
// bug of S92): two functions of one type named through using-declarations, `A::f` and `B::f`, are both selected, and "there
// shall remain exactly one selected function"
namespace A { int f(int) { return 1; } }
namespace B { int f(int) { return 2; } int f(double) { return 3; } }
int main() {
  using B::f; using A::f; int (*p)(int) = f;
  return p(1);
}
