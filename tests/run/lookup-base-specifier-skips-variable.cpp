// expect: exit 7
// [class.derived.general]/2: the name in a base-specifier is found by a lookup that considers only
// types, so the variable B of the block scope does not hide the class B.
struct B { int v; };
int main() {
  int B = 2;
  struct D : B { int w; };
  D d{{5}, 0};
  return B + d.v;
}
