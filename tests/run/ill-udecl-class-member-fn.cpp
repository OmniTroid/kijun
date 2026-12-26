// expect: ill-formed
// [namespace.udecl]/7: a member function is a class member other than an enumerator
struct X { static int f() { return 1; } };
int main() {
  using X::f;
  return 0;
}
