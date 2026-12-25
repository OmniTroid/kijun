// expect: exit 127
// [class.member.lookup]/4, [basic.scope.class]/1: the names of the base classes are found in the
// scope of the derived class: in member function bodies defined in and outside the class, in
// default member initializers, and in the widths of bit-fields
struct A {
  int x = 4;
  static int count() { return 2; }
  enum E { One = 1, Three = 3 };
  typedef short S;
  int twice() const { return 2 * x; }
};
struct B : A {
  int y = x + 1;                 // a default member initializer naming A::x through this
  unsigned w : Three;            // A::Three in the width of a bit-field
  E e = One;
  S get() const;
  int calls() const { return twice() + count() + this->twice(); }
  static int scount() { return count() + Three; }
  struct N {
    int n = Three;               // a nested class finds the names of the enclosing class's base
  };
};
B::S B::get() const { return S(x + y); }   // after the declarator-id, B's scope with A's names
int main() {
  int r = 0;
  B b;
  b.w = 7;
  if (b.y == 5 && b.w == 7 && b.e == A::One) r += 1;
  if (b.get() == 9 && sizeof(b.get()) == sizeof(short)) r += 2;
  if (b.calls() == 18 && B::scount() == 5 && b.scount() == 5) r += 4;
  B::N n;
  if (n.n == 3) r += 8;
  b.x = 10;
  if (b.calls() == 42 && b.get() == 15) r += 16;
  B::E e = B::Three;
  if (e == 3 && B::One == 1) r += 32;
  b.w = 9;                       // three bits
  if (b.w == 1) r += 64;
  return r;
}
