// expect: exit 63
// Lookup in member function bodies: parameters and locals hide members, members hide
// namespace-scope names; a namespace-scope name declared before the class is found from
// an in-class body, and one declared before an out-of-class definition from that body
// ([basic.lookup.unqual]/2, [class.member.lookup]/3, [basic.scope.class]/1)
int x = 100;
int early = 7;
struct S {
  int x;
  int member() { return x; }
  int param(int x) { return x; }
  int local() { int x = 3; return x; }
  int outer() { return early; }
  int later();
};
int late = 9;
int S::later() { return late + x; }
int main() {
  int r = 0;
  S s = {1};
  if (s.member() == 1) r += 1;
  if (s.param(2) == 2) r += 2;
  if (s.local() == 3) r += 4;
  if (s.outer() == 7) r += 8;
  if (s.later() == 10) r += 16;
  if (x == 100) r += 32;
  return r;
}
