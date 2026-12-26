// expect: exit 10
// [basic.lookup.argdep]: in its own namespace, a call finds the function by ordinary lookup and by
// argument-dependent lookup, one function; overloads of the namespace declared before the call
namespace N {
  struct S { int n; };
  int sum(S s, int acc) { if (s.n == 0) return acc; S t{s.n - 1}; return sum(t, acc + s.n); }
}
int main() { N::S s{4}; return sum(s, 0); }
