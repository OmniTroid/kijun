// expect: not in the reference yet
// [namespace.udecl]/3, /4 (note): a member using-declarator naming the assignment operator of the base
// class, which does not suppress the implicit declaration of D's own
struct B { int v = 0; B& operator=(int x) { v = x; return *this; } };
struct D : B { using B::operator=; };
int main() {
  D d;
  d = 3;
  return d.v - 3;
}
