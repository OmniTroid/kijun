// expect: exit 2
// [dcl.init.general]/16.6.2.1, [over.match.ctor]: copy-initialization of a base class from a derived
// class considers every constructor with the derived object as the argument; one taking the derived
// class is an identity, better than the copy constructor's derived-to-base Conversion
// ([over.best.ics.general]/7, [over.ics.rank]/3.2.2).
struct D;
struct B {
  int k;
  B() : k(0) {}
  B(const B&) : k(1) {}
  B(const D&) : k(2) {}
};
struct D : B {};
int main() {
  D d;
  B b = d;
  return b.k;
}
