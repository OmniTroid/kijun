// expect: exit 0
// [class.access.base]/5: in C, derived from B, x is accessible as a member of B through the
// using-declarator's public access, though protected in A
struct A { protected: int x = 3; };
struct B : A { public: using A::x; };
struct C : B { };
int main() {
  C c;
  return c.x == 3 ? 0 : 1;
}
