// expect: exit 0
// [namespace.udecl]/10, [basic.scope.scope]/6, [class.mem.general]/4, /8: the type alias B::T named by the
// using-declaration and the member typedef D::T denote the same type, so they do not potentially
// conflict, and D::T is the class's only member of the name
struct B { typedef int T; };
struct D : B {
  using B::T;
  typedef int T;
  T t = 4;
};
int main() {
  D d;
  return d.t == 4 ? 0 : 1;
}
