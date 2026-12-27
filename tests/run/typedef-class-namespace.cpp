// expect: exit 0
// [dcl.typedef]/4, [basic.link]/4: classes defined in typedef declarations at namespace scope, unnamed (with
// a typedef name for linkage purposes) and named, in the global, a named, a nested, an inline and an unnamed
// namespace; used by their typedef-names: aggregate initialization, copies, member access, sizeof, pointers
// and references, parameters and results, a base class of a later class, the class-key `union`
typedef struct { int a; int b; } T;
typedef union { int i; char c; } U;
typedef class { public: int k; long l; } C;
typedef struct S { int s; } TS, *PTS;
namespace N {
  typedef struct { int x; } X;
  namespace M { typedef struct { X x; int y; } Y; }
  inline namespace I { typedef struct { int z; } Z; }
}
namespace { typedef struct { int q; } Q; }
int sum(T t) { return t.a + t.b; }
T make(int a, int b) { return T{a, b}; }
int deref(const T* p, const T& r) { return p->a + r.b; }
struct D : T { int d; };
int main() {
  T t{1, 2};
  T u = t;
  u.a = 5;
  if (sum(t) != 3 || sum(u) != 7 || make(3, 4).b != 4 || deref(&t, u) != 3) return 1;
  U v{7};
  if (v.i != 7 || sizeof(U) != sizeof(int)) return 2;
  C c{3, 4};
  if (c.k + c.l != 7) return 3;
  TS s{8};
  PTS ps = &s;
  struct S s2 = *ps;
  S s3 = s2;
  if (s3.s != 8 || ps->s != 8) return 4;
  N::X x{9};
  N::M::Y y{{10}, 11};
  N::Z z{12};
  N::I::Z z2 = z;
  Q q{13};
  if (x.x + y.x.x + y.y + z2.z + q.q != 55) return 5;
  D d{{1, 2}, 3};
  T& base = d;
  if (base.a + base.b + d.d != 6 || sizeof(D) != 3 * sizeof(int)) return 6;
  if (sizeof(T) != 2 * sizeof(int) || alignof(T) != alignof(int)) return 7;
  return 0;
}
