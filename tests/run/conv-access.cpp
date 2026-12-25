// expect: exit 31
// [class.access.base]/4, /6: a base class is accessible in the members of the derived class, so
// conversions to it are; [expr.cast]/4: a cast in C-style notation converts to and from an
// inaccessible base class (the example of [class.access.base]/3)
struct B { int mi = 3; };
typedef B Base;                                  // not the injected-class-name, inaccessible in DD
class D : private B {
public:
  B* self() { return this; }                     // B is accessible in a member of D
  const B& ref() const { return *this; }
  static D* from(B* p) { return static_cast<D*>(p); }
};
class DD : public D {
public:
  Base* cast() { return (Base*)this; }           // inaccessible: a C-style cast all the same
};
struct P : protected B {
  int f(P& other) { B& b = other; return b.mi; } // through P: protected, accessible here
};
int main() {
  int r = 0;
  D d;
  if (d.self()->mi == 3 && d.ref().mi == 3) r += 1;
  if (D::from(d.self()) == &d) r += 2;
  DD dd;
  B* bp = dd.cast();
  bp->mi = 4;
  if (dd.cast()->mi == 4) r += 4;
  B* q = (B*)&d;
  D* back = (D*)q;
  if (back == &d) r += 8;
  P p;
  if (p.f(p) == 3) r += 16;
  return r;
}
