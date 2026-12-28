// expect: exit 0
// [class.virtual]/2: a constexpr virtual function overridden by a non-constexpr one, a non-constexpr virtual function
// overridden by a constexpr one, and a constexpr virtual destructor overridden by a non-constexpr one ([dcl.constexpr]
// asks nothing of overriders), called virtually at run time
extern "C" int putchar(int);
struct A {
  constexpr virtual int f() const { return 1; }
  virtual int g() const { return 2; }
  constexpr virtual ~A() { putchar('a'); }
};
struct B : A {
  int f() const override { return 3; }
  constexpr int g() const override { return 4; }
  ~B() override { putchar('b'); }
};
int main() {
  { B b; A& a = b; putchar('0' + a.f() + a.g()); }
  putchar('\n');
  return 0;
}
