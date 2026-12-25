// expect: exit 2
// [dcl.fct.default]/5 (example): the names in a default argument are bound where it appears, so g()
// calls g(f(::a)) even where a local a hides ::a; it is evaluated at each call (/9), seeing a == 2
int a = 1;
int f(int x) { return x; }
int g(int x = f(a)) { return x; }
int main() {
  a = 2;
  {
    int a = 3;
    return g() + a - 3;
  }
}
