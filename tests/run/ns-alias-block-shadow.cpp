// expect: exit 0
// [namespace.alias]/3, [basic.scope.block]: an alias at block scope hides a namespace of the global
// namespace with its name, and ends with the block
namespace A { int v = 1; }
namespace B { int v = 2; }
int main() {
  int r;
  {
    namespace A = B;
    r = A::v;
  }
  return r == 2 && A::v == 1 ? 0 : 1;
}
