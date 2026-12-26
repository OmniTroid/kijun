// expect: ill-formed
// [basic.scope.scope]/6: a namespace alias at block scope named like a variable of the block
namespace N { }
int main() {
  int A = 0;
  namespace A = N;
  return A;
}
