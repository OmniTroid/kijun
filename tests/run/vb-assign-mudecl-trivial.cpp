// expect: exit 0
// [namespace.udecl]/3, /12, [conv.ptr]/3: V, an indirect virtual base class, has its trivial copy assignment operator
// named by D's using-declarator; d = x assigns the shared V subobject only
struct V { int v = 0; };
struct A : virtual V { int a = 1; };
struct B : virtual V { int b = 2; };
struct D : A, B { using V::operator=; int w = 3; };
int main() {
  D d; V x; x.v = 7;
  d = x;
  if (d.v != 7 || d.a != 1 || d.b != 2 || d.w != 3) return 1;
  A& ra = d; B& rb = d;
  if (ra.v != 7 || rb.v != 7) return 2;
  return 0;
}
