// expect: ill-formed
// [class.protected]/1: x is a protected member of its designating class B through the using-declaration;
// in a member of C, the object expression of class B is neither C nor derived from C
struct A { protected: int x = 8; };
struct B : A { protected: using A::x; };
struct C : B {
  int f(B& b) { return b.x; }
};
int main() { return 0; }
