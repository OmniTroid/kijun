// expect: exit 4
// [class.dtor]/14: the destructor a block-scope variable invokes is checked from the context of its
// construction, here a member function of the class, which can name its private destructor.
extern "C" int putchar(int);
class X {
  ~X() { putchar('d'); }
public:
  int v = 4;
  static int make() { X x; return x.v; }
};
int main() { int r = X::make(); putchar('\n'); return r; }
