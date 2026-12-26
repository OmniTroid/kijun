// expect: ill-formed
// [namespace.udecl]/3: a using-declarator in a member-declaration names neither an enumerator nor a
// member of a base class: a variable of a namespace
namespace N { int v; }
struct D {
  using N::v;
};
int main() { return 0; }
