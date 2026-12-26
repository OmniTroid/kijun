// expect: not in the reference yet
// [class.virtual]/2: a using-declaration declares no member function, so it overrides nothing: c.f()
// calls the final overrider B::f, c.C::f() calls A::f
struct A { virtual int f() { return 1; } };
struct B : virtual A { virtual int f() { return 2; } };
struct C : B, virtual A {
  using A::f;
};
int main() {
  C c;
  if (c.f() != 2) return 1;     // calls B::f, the final overrider
  if (c.C::f() != 1) return 2;  // calls A::f because of the using-declaration
  return 0;
}
