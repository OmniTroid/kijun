// expect: ill-formed
// [basic.link]/8, /11, [class.mem.general]/3: a member class after a member enumeration of its name
struct A {
  enum B { x };
  struct B;
};
int main() { return 0; }
