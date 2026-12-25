// expect: exit 0
// [class.virtual]/8, /9: a covariant return type whose class is an unambiguous, accessible base of
// the overrider's return class through its second base; the result converted to that base class
// subobject changes the address; the overrider of a secondary base's function, called through it
struct X { int x; virtual ~X() { } };
struct Y { int y; virtual Y* self() { return this; } virtual ~Y() { } };
struct Z : X, Y { int z; Z* self() override { return this; } };
int main() {
  Z z;
  Y* py = &z;
  Y* r = py->self();
  if (r != py || (void*)r == (void*)&z) return 1;
  Z* rz = z.self();
  return rz == &z ? 0 : 2;
}
