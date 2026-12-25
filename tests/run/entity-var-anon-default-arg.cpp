// expect: exit 8
// An anonymous union variable is an unnamed variable ([class.union.anon]/1), keyed by its union,
// with an object in each call of a recursive function ([basic.stc.auto]/1). A parameter of a
// declaration that is not the definition is a variable of its own ([basic.link]/8: a function
// parameter scope gives no two declarations one entity), which a default argument names in an
// unevaluated operand ([dcl.fct.default]/9); the definition names its parameters otherwise.
extern "C" int putchar(int);
int rec(int n) {
  union {
    int i;
    char c;
  };
  i = n;
  if (n > 0) rec(n - 1);
  putchar('0' + i);
  return i;
}
int f(int a, int b = sizeof(a));
int f(int c, int d) { return c + d; }
int main() {
  rec(3);
  putchar('\n');
  return f(1) + f(1, 2);
}
