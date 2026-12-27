// expect: exit 0
// [class.temporary]/6, [expr.static.cast]/2: the reference downcast of a temporary expression in C-style notation,
// under a const_cast, at namespace scope and bound to an aggregate's reference member: the complete object is extended
// (S44, TExpr.downcastRef)
extern "C" int putchar(int);
struct B { int b; ~B() { putchar('b'); } };
struct D : B { int d; ~D() { putchar('d'); } };
struct TD { const D& r; };
const D& n = static_cast<const D&>(static_cast<const B&>(D{{1}, 2}));
int main() {
  {
    const D& a = (const D&)(const B&)D{{3}, 4};
    const D& c = const_cast<const D&>(static_cast<const D&>(static_cast<const B&>(D{{5}, 6})));
    TD t{static_cast<const D&>(static_cast<const B&>(D{{7}, 8}))};
    putchar('|');
    if (a.d != 4 || c.d != 6 || t.r.d != 8 || n.d != 2) return 1;
  }
  putchar('\n');
  return 0;
}
