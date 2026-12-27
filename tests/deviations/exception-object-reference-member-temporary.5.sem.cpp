// expect: exit 0
// [class.temporary]/6 and its second note: the reference members of the exception object's subobjects, a member
// aggregate and a base class, the latter caught through the base class (S45)
int n = 0;
struct M { int v; ~M() { n++; } };
struct T0 { const M& m; };
struct N { T0 t; int k; };
struct D : T0 { int k; };
int main() {
  int a = 9, b = 9;
  try { throw N{{M{1}}, 2}; } catch (const N& x) { a = n + (x.t.m.v - 1); }
  try { throw D{{M{2}}, 3}; } catch (const T0& x) { b = n - 1 + (x.m.v - 2); }
  return a + b;
}
