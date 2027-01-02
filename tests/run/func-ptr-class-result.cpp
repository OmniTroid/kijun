// expect: exit 0
// [expr.call] (S92): a call through a pointer to a function returning a class initializes the result object in place; its
// parameter of class type is destroyed in the context of the call
extern "C" int putchar(int);
struct T { int v; T(int x) : v(x) { putchar('c'); } T(const T& o) : v(o.v) { putchar('k'); } ~T() { putchar('d'); } };
T make(T t) { return T(t.v + 1); }
int main() {
  T (*p)(T) = make;
  T r = p(T(1));
  putchar('\n');
  return r.v == 2 ? 0 : 1;
}
