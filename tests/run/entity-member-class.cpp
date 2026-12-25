// expect: exit 31
// [class.pre]/3, [class.nest]/2, [class.mem.general]/3: a member class declared in its class and
// defined later inside it, and one declared in its class and defined by `struct A::B { ... };`,
// are each one class, a member of its class; a member class of one name in another class is
// another class
struct A {
  struct In;
  struct Out;
  struct In { int i; };
  In made() const { return In{4}; }
  Out* out;
};
struct A::Out { long o; A::In in; };
struct Z {
  struct In { char z; };
};
int main() {
  int r = 0;
  A::In x = {2};
  if (x.i == 2) r += 1;
  A::Out o = {5, {6}};
  A a = {&o};
  if (a.out->in.i == 6 && a.out->o == 5) r += 2;
  if (a.made().i == 4) r += 4;
  Z::In z = {'q'};
  if (sizeof(Z::In) == 1 && z.z == 'q') r += 8;
  if (sizeof(A::Out) == 2 * sizeof(long)) r += 16;
  return r;
}
