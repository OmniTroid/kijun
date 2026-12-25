// expect: exit 0
// [class.virtual]/1: a class polymorphic only by its virtual destructor used as a virtual base class
// ([class.mi]/4); D's destructor overrides it, and destroys V's subobject last ([class.dtor]/13). V
// is nearly empty, D's primary base, sharing its virtual table pointer (Itanium C++ ABI 2.4 I-2b).
extern "C" int putchar(int);
struct V { virtual ~V() { putchar('v'); } int v = 3; };
struct D : virtual V { ~D() { putchar('d'); } };
struct E { virtual ~E() { putchar('e'); } };
struct F : virtual E { int f = 1; };
int main() {
  { D d; if (d.v != 3) return 1; }
  { F f; if (sizeof(F) != 16 || (void*)static_cast<E*>(&f) != (void*)&f) return 2; }
  putchar('\n');
  return 0;
}
