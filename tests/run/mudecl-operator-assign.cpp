// expect: exit 0
// [namespace.udecl]/3, /4 (note), [over.match.oper]/3: a member using-declarator naming the assignment
// operator of the base class, which does not suppress the implicit declaration of D's own; d = 3 calls
// B::operator=(int), d = {4} too ([expr.assign]/8)
struct B { int v = 0; B& operator=(int x) { v = x; return *this; } };
struct D : B { using B::operator=; };
int main() {
  D d;
  d = 3;
  if (d.v != 3) return 1;
  d = {4};
  if (d.v != 4) return 2;
  D e;
  e = d;
  if (e.v != 4) return 3;
  return 0;
}
