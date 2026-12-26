// expect: exit 0
// [over.match.oper]/3, [namespace.udecl]/11: B::operator=(long) does not correspond to D::operator=(int), so
// both are candidates of d = x, and overload resolution chooses ([over.ics.rank]/3.2)
struct B { int v = 0; B& operator=(long) { v = 1; return *this; } };
struct D : B { using B::operator=; D& operator=(int) { v = 2; return *this; } };
int main() {
  D d;
  d = 3;
  if (d.v != 2) return 1;
  d = 3L;
  if (d.v != 1) return 2;
  d = 'c';
  if (d.v != 2) return 3;
  return 0;
}
