// expect: exit 0
// [namespace.def.general]/6: a class of an inline namespace used as a member of the enclosing one, in a
// base-specifier, an elaborated-type-specifier and a qualified name
namespace N {
  inline namespace V2 { struct S { int v = 2; static int k; }; }
  struct T : N::S { int w = 3; };
}
int N::S::k = 4;
int main() {
  N::T t;
  struct N::S* p = &t;
  return p->v + t.w + N::S::k == 9 ? 0 : 1;
}
