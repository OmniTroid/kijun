// expect: exit 0
// [expr.static.cast]/12: a pointer to D converted to void* and back points to the original D object
// ([expr.static.cast]/12: "the result points to b" for the object b of type similar to D at that
// address), also through `const D*` (similar, [conv.qual]); [conv.ptr]/3: it then converts to V*, a
// virtual base class, defined for an object within its lifetime, a D subobject of an E included, which
// is an object of type D; and from inside D's constructor and destructor (within its period of
// construction or destruction, [class.cdtor]/3).
extern "C" int putchar(int);
struct V { int v = 1; };
struct D;
int viaVoid(void* p);
struct D : virtual V { int d = 2; D() { putchar('0' + viaVoid(this)); } ~D() { putchar('0' + viaVoid(this)); } };
struct E : D { int e = 3; };
int viaVoid(void* p) { D* pd = static_cast<D*>(p); V* pv = pd; return pv->v; }
int main() {
  D d;
  void* p = &d;
  const D* cd = static_cast<const D*>(p);
  const V* cv = cd;
  E e;
  D* inE = &e;
  void* q = inE;
  V* ev = static_cast<D*>(q);
  putchar('0' + cv->v + ev->v);
  putchar('\n');
  return 0;
}
