// expect: ill-formed
// [class.access.base]/5: x is public as a member of B, but B is a private base class of C, so x as a
// member of C is private
struct A { protected: int x = 3; };
struct B : A { public: using A::x; };
struct C : private B { };
int main() {
  C c;
  return c.x;
}
