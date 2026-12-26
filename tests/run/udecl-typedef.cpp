// expect: exit 0
// [namespace.udecl]/1: a using-declarator names a type alias ([dcl.typedef]), which then names its type
namespace N {
  typedef int I;
  using L = long;
  struct S { int v; };
  typedef S T;
}
using N::I;
int main() {
  using N::L;
  using N::T;
  I i = 2;
  L l = 3;
  T t;
  t.v = 4;
  N::S s = t;
  return (i + l + s.v == 9 && sizeof(L) == sizeof(long)) ? 0 : 1;
}
