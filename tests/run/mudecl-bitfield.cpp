// expect: exit 0
// [namespace.udecl]/3, [class.bit]: a using-declarator names a bit-field of the base class, which d.b
// designates with its width
struct B { unsigned b : 3; unsigned c : 5; };
struct D : B { using B::b; };
int main() {
  D d;
  d.b = 9;
  d.c = 1;
  return d.b == 1 && d.c == 1 ? 0 : 1;
}
