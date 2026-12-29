// expect: exit 21
// [class.cdtor]/4, [expr.const.core]/2: a virtual call from a constructor or destructor, directly or through a member
// initializer, calls the final overrider in the constructor's or destructor's class, in the constant evaluation as at run
// time (12221: A's constructor, B's, the call on the complete object, B's destructor, A's)
struct A {
  int* log; int k;
  constexpr virtual int id() const { return 1; }
  constexpr A(int* l) : log(l), k(id()) { *log = *log * 10 + id(); }
  constexpr virtual ~A() { *log = *log * 10 + id(); }
};
struct B : A {
  constexpr int id() const override { return 2; }
  constexpr B(int* l) : A(l) { *log = *log * 10 + id(); }
  constexpr ~B() override { *log = *log * 10 + id(); }
};
constexpr int f() { int r = 0; { B b(&r); r = r * 10 + b.id() + (b.k - 1); } return r; }
static_assert(f() == 12221);
int main() { return f() % 100; }
