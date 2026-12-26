// expect: exit 0
// [namespace.udecl]/12, [class.copy.assign]/9, /12: B's trivial copy assignment operator, named by D's
// using-declarator, assigns the B subobject of d, not D's member c, which may be in B's tail padding
struct B { int a = 1; char b = 2; };
struct D : B { using B::operator=; char c = 3; };
int main() {
  D d;
  B x; x.a = 4; x.b = 5;
  d = x;
  return d.a == 4 && d.b == 5 && d.c == 3 ? 0 : 1;
}
