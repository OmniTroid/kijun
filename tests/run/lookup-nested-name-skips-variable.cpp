// expect: exit 4
// [basic.lookup.qual.general]/1: the name before :: is found by a lookup that considers only types,
// so the variable A does not hide the class A.
struct A { static int v; };
int A::v = 3;
int main() {
  int A = 1;
  return A::v + A;
}
