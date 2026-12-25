// expect: exit 0
// [class.copy.ctor]/15, [class.copy.assign]/12: the implicitly defined copy constructor and
// assignment operator copy and assign the base class subobjects in declaration order, then the
// members; [class.default.ctor]/4: the default constructor initializes them in that order
extern "C" int putchar(int);
struct A { int a; A() : a(1) { putchar('a'); } A(const A& o) : a(o.a) { putchar('A'); }
           A& operator=(const A& o) { a = o.a; putchar('='); return *this; } };
struct B { int b; B() : b(2) { putchar('b'); } B(const B& o) : b(o.b) { putchar('B'); }
           B& operator=(const B& o) { b = o.b; putchar('+'); return *this; } };
struct C : B, A { int c = 3; };
int main() {
  C x;
  putchar('\n');
  x.a = 4; x.b = 5; x.c = 6;
  C y = x;
  putchar('\n');
  C z;
  z = y;
  putchar('\n');
  return z.a + z.b + z.c - 15;
}
