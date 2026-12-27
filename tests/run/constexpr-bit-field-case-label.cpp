// expect: exit 3
// [stmt.label]/2: a case label that reads a bit-field of a constexpr object (S49; before, called ill-formed)
struct S { int a; unsigned b : 3; int c : 2; };
constexpr S s{1, 5, 3};
int g(int x) {
  switch (x) {
    case s.b: return 1;
    case s.c: return 2;   // -1
    default: return 3;
  }
}
int main() { return g(5) + (g(-1) == 2 ? 2 : 10); }
