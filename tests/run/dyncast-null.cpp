// expect: exit 0
// [expr.dynamic.cast]/4, /6: a null pointer value gives the null pointer value, upcast, downcast and to void
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct D : A { };
int main() {
  D* dp = nullptr; A* ap = nullptr;
  putchar(dynamic_cast<A*>(dp) == nullptr ? 'n' : 'x');
  putchar(dynamic_cast<D*>(ap) == nullptr ? 'n' : 'x');
  putchar(dynamic_cast<void*>(ap) == nullptr ? 'n' : 'x');
  putchar(dynamic_cast<const void*>(dp) == nullptr ? 'n' : 'x');
  putchar('\n'); return 0;
}
