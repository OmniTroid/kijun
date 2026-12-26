// expect: ill-formed
// [namespace.udecl]/10, [basic.scope.scope]/4: a type alias is not a type for the exception of /4, so
// the typedef-name A::T, named by the using-declaration, and the variable T declared after it correspond
namespace A { typedef int T; }
int main() {
  using A::T;
  int T = 0;
  return T;
}
