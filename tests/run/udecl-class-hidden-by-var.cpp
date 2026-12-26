// expect: exit 0
// [basic.scope.scope]/4, [basic.lookup.general]/4: a class named by a using-declaration and a variable
// declared in the same scope do not correspond; the class is hidden, and an elaborated-type-specifier
// finds it; in either order
namespace N { struct S { int v; }; struct T { int w; }; }
int main() {
  using N::S;
  int S = 3;
  int T = 4;
  using N::T;
  struct S s;
  s.v = 1;
  struct T t;
  t.w = 2;
  return S + T + s.v + t.w == 10 ? 0 : 1;
}
