// expect: exit 7
// [expr.call]/8: the postfix-expression, with its object expression, is sequenced before the
// arguments ([intro.execution]/12: function executions do not interleave)
struct S {
  int v;
  S& pick(S* arr, int& i) { i++; return arr[i]; }
  int add(int k) { v += k; return v; }
};
int main() {
  int r = 0;
  S arr[3] = {{1}, {2}, {3}};
  int i = 0;
  if (arr[i].pick(arr, i).v == 2 && i == 1) r += 1;   // arr[0] is the object, chosen before i++
  S s = {1};
  if (s.add(s.v) == 2) r += 2;                        // the argument is read before the body runs
  if (s.add(s.add(1)) == 6) r += 4;
  return r;
}
