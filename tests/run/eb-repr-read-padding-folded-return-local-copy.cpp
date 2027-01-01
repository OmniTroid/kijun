// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [stmt.return]/2, [class.copy.elision]/1, [class.copy.ctor]/15, [basic.indet]/1 (S81's [I], S85; docs/UNCLEAR.md's
// [class.copy.elision]/1 entry): `S s = S(); return s;` in a constant expression copies the local into the result object (copy elision
// is not permitted there, [dcl.constexpr]/4), a memberwise copy that leaves the destination's padding: the automatic constexpr
// variable's erroneous byte
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; };
constexpr S f() { S s = S(); return s; }
int main() { constexpr S s = f(); return rd(&s) == 0 ? 7 : 8; }
