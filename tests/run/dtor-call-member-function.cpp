// expect: exit 0
// [class.dtor]/16's note, [expr.prim.id.general]/2 (S61): `this->~X()` and the qualified-id `X::~X()`, `(*this).X::~X()`, are
// explicit destructor calls in a member function; `~X()` there would be the unary operator ([expr.unary.op]/10)
extern "C" int putchar(int);
struct X { X() {} ~X() { putchar('x'); } void f() { this->~X(); } void g() { X::~X(); } };
union U { X x; int i; U() : x() {} ~U() {} };
int main() {
  { U u; u.x.f(); putchar('|'); u.i = 0; }
  { U u; u.x.g(); putchar('|'); u.i = 0; }
  return 0;
}
