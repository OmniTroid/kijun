// expect: exit 0
// [class.cdtor]/6: in B's constructor and destructor a downcast of `this` to D gives the null pointer
// value, the object being considered a most derived object of class B, and the cast to void* gives B's
// subobject, also at a nonzero offset (D2 : X, B); in D's constructor and destructor the cast finds D
extern "C" int putchar(int);
struct B { B(); virtual ~B(); int b = 0; };
struct D : B { D() { putchar(dynamic_cast<D*>(static_cast<B*>(this)) == this ? 'Y' : 'N'); } ~D() { putchar(dynamic_cast<D*>(static_cast<B*>(this)) == this ? 'Y' : 'N'); } };
struct X { virtual ~X() {} int x = 0; };
struct D2 : X, B { D2() { putchar(dynamic_cast<void*>(static_cast<B*>(this)) == static_cast<void*>(this) ? 'Y' : 'N'); } };
B::B() {
  putchar(dynamic_cast<D*>(this) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<D2*>(this) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<X*>(this) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<void*>(this) == static_cast<void*>(this) ? 'y' : 'n');
}
B::~B() { putchar(dynamic_cast<D*>(this) == nullptr ? 'y' : 'n'); putchar(dynamic_cast<void*>(this) == static_cast<void*>(this) ? 'y' : 'n'); }
int main() { { D d; } putchar('|'); { D2 d2; } putchar('\n'); return 0; }
