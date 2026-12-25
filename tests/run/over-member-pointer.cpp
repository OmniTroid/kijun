// expect: exit 12
// [over.ics.rank]/3.2.1: int S::* to int S::* is the identity, better than the qualification
// conversion to const int S::* ([conv.qual]); a pointer to member converts to bool by a boolean
// conversion ([conv.bool])
struct S { int m; };
int f(int S::*) { return 1; }
int f(const int S::*) { return 2; }
int g(bool b) { return b ? 2 : 3; }
int main() {
  int S::* p = &S::m;
  return f(p) * 10 + g(p);
}
