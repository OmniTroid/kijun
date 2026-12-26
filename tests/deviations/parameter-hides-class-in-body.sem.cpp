// expect: exit 8
// [basic.scope.param]/1, [basic.scope.block]/1, [basic.lookup.unqual]/2: the function body's block scope,
// which holds the class x, is searched before the function parameter scope that holds the parameter x, so
// `x` names the class
int f(int x) {
  struct x { long long v; };
  return (int)sizeof(x);
}
int main() { return f(1); }
