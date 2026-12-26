// expect: ill-formed
// [namespace.udecl]/7, example: X::s is a class member and this is not a member-declaration
struct X {
  int i;
  static int s;
};
int X::s = 1;
void f() {
  using X::s;                   // error
}
int main() { f(); return 0; }
