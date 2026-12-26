// expect: undefined: a pointer that does not point to an object of the derived class converted to a base class [conv.ptr]/3, [defns.undefined]
// [conv.ptr]/3: V is a transitively virtual base class of D, and pd, cast from a void* that points to u,
// an object of the unrelated class U ([expr.static.cast]/12: no object of type D is
// pointer-interconvertible with it, so the value is unchanged), does not point to an object whose type
// is similar to D: converting it to V* is undefined. Clang's and GCC's binaries read u's bytes as D's
// virtual table pointer.
struct V { int v = 1; };
struct D : virtual V { int d = 2; };
struct U { long a = 0; long b = 0; long c = 0; };
int main() {
  U u;
  void* p = &u;
  D* pd = static_cast<D*>(p);
  V* pv = pd;
  return pv->v;
}
