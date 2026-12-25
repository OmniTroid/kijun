// expect: exit 0
// [class.virtual]/8, /9: covariant return types whose class reaches the overridden function's through a
// virtual base class: the result of the final overrider converted to the selected function's return
// type by the conversion [conv.ptr]/3 (or [dcl.init.ref]/5) makes, to the shared virtual base class
// subobject; and the final overrider in a virtual base class subobject, called through the other
// path's B, with `this` adjusted to it.
extern "C" int putchar(int);
struct R { char c = 'r'; virtual ~R() { } };
struct S : virtual R { char s = 's'; };
struct T : S { char t = 't'; };
struct X { virtual R* get() { return nullptr; } };
struct Y : X { T tt; T* get() override { return &tt; } };
struct V { virtual R& ref() = 0; };
struct A : virtual V { S s; S& ref() override { return s; } };
struct B : virtual V { };
struct D : B, A { };
int main() {
  Y y; X* px = &y;
  R* p = px->get();
  if (p != static_cast<R*>(&y.tt) || p->c != 'r') return 1;
  T* q = y.get();
  if (q != &y.tt) return 2;
  D d; V& v = d; B& b = d;
  R& r1 = v.ref(); R& r2 = b.ref(); S& r3 = d.ref();
  if (&r1 != static_cast<R*>(&d.s) || &r2 != &r1 || &r3 != &d.s) return 3;
  putchar(r1.c); putchar(r3.s); putchar('\n');
  return 0;
}
