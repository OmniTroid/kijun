// expect: exit 52
// [over.ics.list]/7: a list converts to a class that is not an aggregate by the constructor
// [over.match.list] chooses, a user-defined sequence; from one element of the class itself it has
// Exact Match rank
struct P { P(int a, int b) : s(a + b) {} int s; };
int f(P p) { return p.s; }
int f(int) { return 1; }
int g(P) { return 2; }
int g(long) { return 3; }
int main() {
  P p{1, 1};
  return f({20, 30}) + g({p});
}
