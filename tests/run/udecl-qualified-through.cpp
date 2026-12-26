// expect: exit 0
// [namespace.qual]/1, [basic.lookup.general]/3: qualified lookup M::x searches M, whose using-declarator
// is replaced by the declaration of N it names
namespace N { int x = 2; int f(int) { return 3; } struct S { int v; }; }
namespace M { using N::x; using N::f; using N::S; }
int main() {
  M::S s;
  s.v = 4;
  return M::x + M::f(0) + s.v == 9 && &M::x == &N::x ? 0 : 1;
}
