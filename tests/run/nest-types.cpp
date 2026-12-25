// expect: exit 255
// [class.mem.general]/5, [dcl.typedef]/1, /2, [dcl.enum]/12, [expr.prim.id.qual]/9,
// [expr.ref]/8, [class.access.general]/4: member typedefs, alias-declarations and member
// enumerations, and type aliases at namespace and block scope
typedef int Int, *IntP;
using Long = long;
typedef const char* Str;
typedef int Arr[3];
struct S { int a; };
typedef struct S S;            // the same type: no new entity
typedef S T;
class A {
  class B { };
public:
  typedef B BB;                // public, though B is private
  using I = int;
  enum Color { red, green = 5, blue };
  enum class Mode : short { off, on };
  I count = 2;
  Color c = green;
  Mode m = Mode::on;
  static const int k = blue;   // an enumerator declared before, in the class scope
  int shade() const { return c + blue; }
};
int main() {
  int r = 0;
  Int i = 3; IntP p = &i;
  Long l = 4;
  Str s = "x";
  Arr arr = {1, 2, 3};
  if (*p + l == 7 && s[0] == 'x' && sizeof(Arr) == 3 * sizeof(int) && arr[2] == 3) r += 1;
  T t = {9};
  if (t.a == 9) r += 2;
  A a;
  A::BB bb;
  (void)bb;
  A::I n = a.count;
  if (n == 2 && A::k == 6) r += 4;
  if (a.c == A::green && A::green == A::Color::green && a.red == 0) r += 8;
  if (a.m == A::Mode::on && static_cast<int>(A::Mode::off) == 0) r += 16;
  if (a.shade() == 11) r += 32;
  {
    typedef double D;
    using P = A*;
    D d = 1.5;
    P pa = &a;
    if (d * 2 == 3 && pa->count == 2) r += 64;
  }
  A::Color col = A::blue;
  switch (col) { case A::blue: r += 128; break; default: break; }
  return r;
}
