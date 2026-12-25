// expect: ill-formed
// [basic.link]/8, /11: in a block scope, `class-key identifier ;` after an enumeration of its name
int main() {
  enum E { a };
  struct E;
  return 0;
}
