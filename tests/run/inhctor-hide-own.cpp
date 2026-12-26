// expect: exit 0
// [namespace.udecl]/11: a constructor of the class with the parameters of an inherited one hides it, declared
// before or after the using-declarator; the others are still inherited
struct B { int v; B(int) : v(1) { } B(char) : v(2) { } };
struct D1 : B { using B::B; D1(int) : B('x') { v = 3; } };
struct D2 : B { D2(int) : B('x') { v = 4; } using B::B; };
int main() {
  D1 a(1), b('c');
  D2 c(1), d('c');
  return a.v == 3 && b.v == 2 && c.v == 4 && d.v == 2 ? 0 : 1;
}
