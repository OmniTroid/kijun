// expect: exit 0
// [class.protected]/1: x, protected in A, is public as a member of B through its using-declaration, so
// naming it in B with an object of class B needs no further check, even in a member of C : A
struct A { protected: int x = 8; };
struct B : A { public: using A::x; };
struct C : A {
  int f(B& b) { return b.x; }
};
int main() {
  B b;
  C c;
  return c.f(b) == 8 ? 0 : 1;
}
