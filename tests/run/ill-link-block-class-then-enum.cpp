// expect: ill-formed
// [basic.link]/8, /11: in a block scope, an enumeration after a class of its name
int main() {
  struct S { int x; };
  enum S { a };
  return 0;
}
