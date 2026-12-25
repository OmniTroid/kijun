// expect: exit 0
// [class.dtor]/13, as semantic analysis plans it for each class: after the destructor's body, the
// direct non-variant members in the reverse order of their declaration, an array member's
// elements in the reverse order of their construction (a two-dimensional one included), then the
// base class subobject; members without a destructor are passed over. A complete object of array
// type: its elements in reverse order.
extern "C" int putchar(int);
struct X {
  char c;
  X() : c('?') {}
  X(char k) : c(k) {}
  ~X() { putchar(c); }
};
struct B {
  X b{'b'};
  ~B() { putchar('B'); }
};
struct D : B {
  X first{'1'};
  int plain = 0;
  X arr[2][2];
  X last{'9'};
  D() {
    arr[0][0].c = 'p'; arr[0][1].c = 'q'; arr[1][0].c = 'r'; arr[1][1].c = 's';
  }
  ~D() { putchar('D'); }
};
int main() {
  { D d; }
  putchar('\n');
  { X xs[3] = {'x', 'y', 'z'}; }
  putchar('\n');
  return 0;
}
