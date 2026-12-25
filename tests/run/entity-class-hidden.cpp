// expect: exit 63
// [basic.scope.scope]/4, [basic.link]/8: a class of one name in an inner block is another class,
// which hides the outer one ([basic.scope.hiding]/1); local classes of one name in two functions
// are distinct entities ([basic.link]/8: different target scopes)
struct A { int v; };
int f() {
  struct B { int b; };
  B x = {1};
  return x.b + (int)sizeof(B);
}
int g() {
  struct B { char c[3]; };
  B y = {{'a', 'b', 'c'}};
  return y.c[2] == 'c' ? (int)sizeof(B) : 0;
}
int main() {
  int r = 0;
  A a = {2};
  {
    struct A { char c; long l; };
    A inner = {'x', 4};
    if (sizeof(A) == 2 * sizeof(long) && inner.l == 4) r += 1;
    {
      struct A { int p, q, s; };
      A deeper = {1, 2, 3};
      if (sizeof(A) == 3 * sizeof(int) && deeper.s == 3) r += 2;
    }
    if (sizeof(A) == 2 * sizeof(long)) r += 4;
  }
  if (sizeof(A) == sizeof(int) && a.v == 2) r += 8;
  if (f() == 1 + (int)sizeof(int)) r += 16;
  if (g() == 3) r += 32;
  return r;
}
