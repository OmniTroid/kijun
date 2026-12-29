// expect: exit 9
// [expr.const.core]/2, [class.cdtor]/4, [class.dtor]/13: locals, array elements and temporaries of a polymorphic class with
// constexpr constructors and a constexpr virtual destructor, created and destroyed within the evaluation; the records of
// the dynamic type are set by the constructors' steps and the plans of destruction (S56)
struct A {
  int* log; int v;
  constexpr A(int* l, int x) : log(l), v(x) {}
  constexpr virtual int id() const { return 1; }
  constexpr virtual ~A() { *log = *log * 10 + v; }
};
struct B : A {
  constexpr B(int* l, int x) : A(l, x) {}
  constexpr int id() const override { return 2; }
};
constexpr int f() {
  int r = 0;
  {
    A a(&r, 1);
    B c[2] = {B(&r, 2), B(&r, 3)};
    r = a.id() + c[1].id() + A(&r, 4).id();
  }
  return r;
}
static_assert(f() == 44321);
int main() { return f() % 10 + 8; }
