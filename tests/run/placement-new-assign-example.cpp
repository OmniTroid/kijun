// expect: exit 2
// [basic.life]/10's example as written: C::operator= ends the lifetime of *this by an explicit destructor call and creates a
// new object of type C in its storage by a placement new-expression; c1 is transparently replaceable by it (/9: complete
// objects, not const, of the same type), so `f()`, `c1.f()` and `c1.i` refer to the new object
#include <new>
extern "C" int putchar(int);
struct C {
  int i;
  void f() { putchar('0' + i); }
  const C& operator=( const C& );
};
const C& C::operator=( const C& other) {
  if ( this != &other ) {
    this->~C();                 // lifetime of *this ends
    new (this) C(other);        // new object of type C created
    f();                        // well-defined
  }
  return *this;
}
C c1;
C c2;
int main() {
  c1.i = 1;
  c2.i = 2;
  c1 = c2;                      // well-defined
  c1.f();                       // well-defined; c1 refers to a new object of type C
  return c1.i;
}
