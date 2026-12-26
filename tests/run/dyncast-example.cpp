// expect: exit 0
// [expr.dynamic.cast]/10, its example with the casts to a reference type replaced by casts to pointer
// types (and the ill-formed lines left out, in ill-dyncast-example-*.cpp): `dynamic_cast<D*>(bp)` fails,
// B being a private base of D (the first step of /9 needs a public base class subobject, the second
// one of the most derived object); `dynamic_cast<A*>(bp)` and `dynamic_cast<B*>(ap)` fail; in F, with
// two D subobjects, `dynamic_cast<D*>(ap)` fails and `dynamic_cast<E*>(ap)` finds the unique E.
extern "C" int putchar(int);
class A { virtual void f() {} };
class B { virtual void g() {} };
class D : public virtual A, private B { };
void g() {
  D   d;
  B*  bp = (B*)&d;                  // cast needed to break protection
  A*  ap = &d;                      // public derivation, no cast needed
  D*  dr = dynamic_cast<D*>(bp);    // fails
  putchar(dr == nullptr ? '0' : '1');
  ap = dynamic_cast<A*>(bp);        // fails
  putchar(ap == nullptr ? '0' : '1');
  bp = dynamic_cast<B*>(ap);        // fails
  putchar(bp == nullptr ? '0' : '1');
  ap = dynamic_cast<A*>(&d);        // succeeds
  putchar(ap == (A*)&d ? '1' : '0');
}
class E : public D, public B { };
class F : public E, public D { };
void h() {
  F   f;
  A*  ap  = &f;                     // succeeds: finds unique A
  D*  dp  = dynamic_cast<D*>(ap);   // fails: yields null; f has two D subobjects
  putchar(dp == nullptr ? '0' : '1');
  E*  ep1 = dynamic_cast<E*>(ap);   // succeeds
  putchar(ep1 == (E*)&f ? '1' : '0');
}
int main() { g(); h(); putchar('\n'); return 0; }
