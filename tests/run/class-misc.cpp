// expect: exit 63
// [basic.start.static], [basic.indet]/2, [expr.assign]/8, [dcl.init.aggr]/5, [class.copy.ctor]/15,
// [expr.mptr.oper]: zero-initialized members, an unsigned char member copied while it carries an
// erroneous value, assignments of class prvalues, nested designators, arrays copied inside classes
struct P { int* p; int n; double d; } gp;
struct U { unsigned char c; int i; };
struct S { int a, b; };
struct In { int a, b; }; struct Out { In in; int z; };
int g(const S& s) { return s.a * 10 + s.b; }
S f(int k) { return {k, k}; }
int main() {
  int r = 0;
  if (gp.p == nullptr && gp.n == 0 && gp.d == 0) r += 1;
  U a; a.i = 1; U b = a;          // the unsigned char carries its erroneous value
  if (b.i == 1) r += 2;
  S s = {1, 2}; S* ps = &s; *ps = f(3); s = s;
  if (s.a == 3 && g(S{1, 2}) == 12 && (f(4).a ? 1 : 0)) r += 4;
  Out o = {.in = {.b = 5}, .z = 6};
  if (o.in.a == 0 && o.in.b == 5 && o.z == 6) r += 8;
  struct W { S arr[2]; } w1 = {{{1, 2}, {3, 4}}}, w2 = w1;
  w2.arr[0].a = 9;
  if (w1.arr[0].a == 1 && w2.arr[1].b == 4) r += 16;
  int S::* m = &S::b;
  S arr[2] = {{1, 2}, {3, 4}};
  int sum = 0;
  for (S* q = arr; q < arr + 2; ++q) sum += q->*m;
  if (sum == 6) r += 32;
  return r;
}
