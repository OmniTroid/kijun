// expect: exit 0
// MODEL.md 9.1: objects no constructor of theirs initializes are within their lifetime once their
// initialization is complete, and [I] an aggregate during its aggregate initialization may be used
// (`S s{1, s.a}`, as Clang's and GCC's constant evaluators accept); arrays of classes with
// constructors, temporaries and parameters are constructed by their constructors before use
extern "C" int putchar(int);
struct S { int a, b; int sum() const { return a + b; } };
struct T { int v; T(int x) : v(x) {} int get() const { return v; } };
int take(T t, S s) { return t.get() + s.sum(); }
T make(int x) { return T(x); }
int main() {
  S s{1, s.a};
  T arr[3] = {T(1), T(arr[0].get() + 1), T(arr[1].get() + 1)};
  int r = take(T(arr[2].get()), S{s.b, 1}) + make(4).get() + T(5).get();
  putchar('0' + r % 10);
  putchar('\n');
  return (s.b == 1 && arr[2].get() == 3 && r == 3 + 2 + 4 + 5) ? 0 : 1;
}
