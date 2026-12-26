// expect: exit 0
// [namespace.udecl]/3: in a member-declaration a using-declarator may name an enumerator, here of a
// scoped enumeration that is not a member of a base class (the example)
enum class button { up, down };
struct S {
  using button::up;
  button b = up;                // OK
};
int main() {
  S s;
  return s.b == button::up ? 0 : 1;
}
