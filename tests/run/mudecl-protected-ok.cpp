// expect: exit 0
// [class.protected]/1: the object expression is of class C, derived from the class whose member it is
struct A { protected: int x = 8; };
struct B : A { protected: using A::x; };
struct C : B {
  int f(C& c) { return c.x; }
};
int main() {
  C c;
  return c.f(c) == 8 ? 0 : 1;
}
