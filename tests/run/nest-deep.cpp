// expect: exit 7
// [class.nest]/2, [class.pre]/3, [class.access.nest]/1, [basic.scope.class]/1: classes nested
// two deep, defined and given member functions outside
class A {
  static int hidden;
public:
  struct B {
    struct C;
    enum class E { X = 4 };
  };
};
int A::hidden = 1;
struct A::B::C {
  int c = static_cast<int>(E::X);   // B's member E, in the scope of the definition
  int peek() const;
};
int A::B::C::peek() const { return hidden + c; }   // A's private member, through nesting
int main() {
  A::B::C c;
  int r = 0;
  if (c.peek() == 5) r += 1;
  if (A::B::E::X == A::B::E::X && static_cast<int>(A::B::E::X) == 4) r += 2;
  A::B::C* p = &c;
  if (p->c == 4) r += 4;
  return r;
}
