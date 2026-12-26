// expect: ill-formed
// [namespace.udecl]/7, example: X::i is a class member and this is not a member-declaration
struct X {
  int i;
  static int s;
};
void f() {
  using X::i;                   // error
}
int main() { f(); return 0; }
