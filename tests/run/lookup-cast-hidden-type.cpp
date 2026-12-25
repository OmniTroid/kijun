// expect: exit 9
// [expr.cast]/2, [basic.scope.hiding]/1: `(T)-1` is a cast while T names a type, and a subtraction
// once a variable hides it
typedef unsigned char T;
int main() {
  int a = (T)-1;
  int T = 5;
  int b = (T)-1;
  return a - 250 + b;
}
